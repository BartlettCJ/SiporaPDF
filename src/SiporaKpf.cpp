/* License: Simplified BSD (see COPYING.BSD) */

// Kindle Create packages (.kpf) are ZIP files with a resources/ManifestFile
// that starts with "AmazonYJManifest". A print replica package stores the
// complete print PDF as one of its resources; it is found by its content and
// opened with the PDF engine. Packages without a PDF hold reflowable KFX
// content, which is not supported.

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include "utils/BaseUtil.h"
#include "utils/ByteOrderDecoder.h"

#include <zlib.h>

#include "utils/WinUtil.h"

#include "wingui/UIModels.h"

#include "Annotation.h"
#include "DocProperties.h"
#include "DocController.h"
#include "EngineBase.h"
#include "EngineMupdf.h"
#include "EngineAll.h"
#include "SiporaOpenError.h"
#include "Translations.h"

#include "utils/Log.h"

constexpr size_t kMaxZipEntries = 100000;
constexpr size_t kMaxCentralDirectory = 64 * 1024 * 1024;
constexpr size_t kMaxKpfPdfSize = 1024 * 1024 * 1024;
// A large deflated PDF may expand at most this much, which bounds the memory
// a small package can ask for; print PDFs are mostly compressed already.
constexpr size_t kKpfRatioFloor = 64 * 1024 * 1024;
constexpr size_t kMaxKpfPdfRatio = 100;
constexpr size_t kReadChunk = 1024 * 1024;
// Compressed bytes read to inflate the first bytes of an entry; the first
// deflate block header is a few hundred bytes at most.
constexpr size_t kPrefixInput = 4 * 1024;
constexpr const char* kManifestName = "resources/ManifestFile";
constexpr const char* kManifestMagic = "AmazonYJManifest";

namespace {

struct ZipEntry {
    char* name = nullptr;
    u16 flags = 0;
    u16 method = 0;
    u32 compressedSize = 0;
    u32 size = 0;
    u32 localOffset = 0;
};

struct ZipFile {
    HANDLE h = INVALID_HANDLE_VALUE;
    u64 fileSize = 0;
    Vec<ZipEntry> entries;

    ZipFile() = default;
    ZipFile(const ZipFile&) = delete;
    ZipFile& operator=(const ZipFile&) = delete;
    ~ZipFile() {
        for (ZipEntry& e : entries) {
            str::Free(e.name);
        }
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
        }
    }

    bool ReadAt(u64 off, void* dst, size_t n) {
        if (off > fileSize || n > fileSize - off) {
            return false;
        }
        u8* p = (u8*)dst;
        while (n > 0) {
            DWORD chunk = n > (64u << 20) ? (64u << 20) : (DWORD)n;
            OVERLAPPED ov{};
            ov.Offset = (DWORD)(off & 0xFFFFFFFF);
            ov.OffsetHigh = (DWORD)(off >> 32);
            DWORD read = 0;
            if (!ReadFile(h, p, chunk, &read, &ov) || read != chunk) {
                return false;
            }
            p += chunk;
            off += chunk;
            n -= chunk;
        }
        return true;
    }

    bool Open(const char* path) {
        WCHAR* pathW = ToWStrTemp(path);
        h = CreateFileW(pathW, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            return false;
        }
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(h, &size) || size.QuadPart < 22) {
            return false;
        }
        fileSize = (u64)size.QuadPart;
        u8 sig[4];
        if (!ReadAt(0, sig, 4) || !memeq(sig, "PK\x03\x04", 4)) {
            return false;
        }
        return ReadCentralDirectory();
    }

    bool ReadCentralDirectory() {
        // the end of central directory record is in the last 64 KiB + 22 bytes
        size_t tailSize = fileSize < 65557 ? (size_t)fileSize : 65557;
        u8* tail = AllocArray<u8>(tailSize);
        if (!tail) {
            return false;
        }
        bool ok = ReadAt(fileSize - tailSize, tail, tailSize);
        size_t eocd = (size_t)-1;
        for (size_t i = tailSize - 22 + 1; ok && i > 0; i--) {
            if (memeq(tail + i - 1, "PK\x05\x06", 4)) {
                eocd = i - 1;
                break;
            }
        }
        u32 count = 0;
        u32 cdSize = 0;
        u32 cdOffset = 0;
        if (eocd != (size_t)-1) {
            count = UInt16LE(tail + eocd + 10);
            cdSize = UInt32LE(tail + eocd + 12);
            cdOffset = UInt32LE(tail + eocd + 16);
        }
        free(tail);
        if (eocd == (size_t)-1 || count == 0xFFFF || cdOffset == 0xFFFFFFFF || count > kMaxZipEntries ||
            cdSize > kMaxCentralDirectory || (u64)cdOffset + cdSize > fileSize) {
            return false;
        }
        u8* cd = AllocArray<u8>(cdSize + 1);
        if (!cd) {
            return false;
        }
        ok = ReadAt(cdOffset, cd, cdSize);
        size_t pos = 0;
        for (u32 i = 0; ok && i < count; i++) {
            if (cdSize - pos < 46 || !memeq(cd + pos, "PK\x01\x02", 4)) {
                ok = false;
                break;
            }
            const u8* e = cd + pos;
            size_t nameLen = UInt16LE(e + 28);
            size_t extraLen = UInt16LE(e + 30);
            size_t commentLen = UInt16LE(e + 32);
            if (46 + nameLen + extraLen + commentLen > cdSize - pos) {
                ok = false;
                break;
            }
            ZipEntry entry;
            entry.flags = UInt16LE(e + 8);
            entry.method = UInt16LE(e + 10);
            entry.compressedSize = UInt32LE(e + 20);
            entry.size = UInt32LE(e + 24);
            entry.localOffset = UInt32LE(e + 42);
            entry.name = str::Dup((const char*)e + 46, nameLen);
            if (!entry.name || !entries.Append(entry)) {
                str::Free(entry.name);
                ok = false;
                break;
            }
            pos += 46 + nameLen + extraLen + commentLen;
        }
        free(cd);
        return ok;
    }

    // Offset of the entry's data, after its local header.
    bool DataOffset(const ZipEntry& e, u64* off) {
        u8 hdr[30];
        if (!ReadAt(e.localOffset, hdr, sizeof(hdr)) || !memeq(hdr, "PK\x03\x04", 4)) {
            return false;
        }
        u64 o = (u64)e.localOffset + 30 + UInt16LE(hdr + 26) + UInt16LE(hdr + 28);
        if (o > fileSize || e.compressedSize > fileSize - o) {
            return false;
        }
        *off = o;
        return true;
    }

    // Reads the first n bytes of an entry's data, or all of it when it is
    // smaller. Returns the number of bytes read.
    size_t ReadPrefix(const ZipEntry& e, u8* dst, size_t n) {
        u64 off = 0;
        if ((e.flags & 1) || !DataOffset(e, &off)) {
            return 0;
        }
        if (n > e.size) {
            n = e.size;
        }
        if (e.method == 0) {
            if (n > e.compressedSize) {
                n = e.compressedSize;
            }
            return ReadAt(off, dst, n) ? n : 0;
        }
        if (e.method != 8 || n == 0) {
            return 0;
        }
        u8 in[kPrefixInput];
        size_t inSize = e.compressedSize < sizeof(in) ? e.compressedSize : sizeof(in);
        size_t got = 0;
        z_stream zs{};
        if (ReadAt(off, in, inSize) && inflateInit2(&zs, -MAX_WBITS) == Z_OK) {
            zs.next_in = in;
            zs.avail_in = (uInt)inSize;
            zs.next_out = dst;
            zs.avail_out = (uInt)n;
            int res = inflate(&zs, Z_SYNC_FLUSH);
            if (res == Z_OK || res == Z_STREAM_END || res == Z_BUF_ERROR) {
                got = n - zs.avail_out;
            }
            inflateEnd(&zs);
        }
        return got;
    }

    // Reads all of an entry's data into dst, which has room for e.size + 1 bytes.
    bool ReadAll(const ZipEntry& e, u8* dst) {
        u64 off = 0;
        if ((e.flags & 1) || !DataOffset(e, &off)) {
            return false;
        }
        if (e.method == 0) {
            return e.compressedSize == e.size && ReadAt(off, dst, e.size);
        }
        if (e.method != 8) {
            return false;
        }
        u8* in = AllocArray<u8>(kReadChunk);
        if (!in) {
            return false;
        }
        z_stream zs{};
        bool ok = inflateInit2(&zs, -MAX_WBITS) == Z_OK;
        bool initialized = ok;
        zs.next_out = dst;
        // one spare byte shows data beyond the declared size
        zs.avail_out = e.size + 1;
        u64 left = e.compressedSize;
        int res = Z_OK;
        while (ok && res != Z_STREAM_END) {
            if (zs.avail_in == 0) {
                if (left == 0) {
                    ok = false;
                    break;
                }
                size_t n = left < kReadChunk ? (size_t)left : kReadChunk;
                if (!ReadAt(off, in, n)) {
                    ok = false;
                    break;
                }
                off += n;
                left -= n;
                zs.next_in = in;
                zs.avail_in = (uInt)n;
            }
            res = inflate(&zs, Z_NO_FLUSH);
            ok = (res == Z_OK || res == Z_STREAM_END) && zs.avail_out > 0;
        }
        ok = ok && zs.total_out == e.size;
        if (initialized) {
            inflateEnd(&zs);
        }
        free(in);
        return ok;
    }
};

// Finds the PDF stored in a Kindle Create package. Returns its entry index,
// or -1 with *isPackage telling whether the file is a Kindle Create package.
int FindKpfPdf(ZipFile& zip, bool* isPackage) {
    *isPackage = false;
    for (ZipEntry& e : zip.entries) {
        if (!str::Eq(e.name, kManifestName)) {
            continue;
        }
        u8 head[32]{};
        size_t n = zip.ReadPrefix(e, head, str::Len(kManifestMagic));
        *isPackage = n == str::Len(kManifestMagic) && memeq(head, kManifestMagic, n);
        break;
    }
    if (!*isPackage) {
        return -1;
    }
    // Prefer resources, then any entry; the name of the PDF resource varies.
    for (int pass = 0; pass < 2; pass++) {
        for (size_t i = 0; i < zip.entries.size(); i++) {
            ZipEntry& e = zip.entries[i];
            bool isResource = str::StartsWith(e.name, "resources/");
            if ((pass == 0) != isResource || e.size < 8 || e.size > kMaxKpfPdfSize) {
                continue;
            }
            u8 head[8]{};
            if (zip.ReadPrefix(e, head, 5) == 5 && memeq(head, "%PDF-", 5)) {
                return (int)i;
            }
        }
    }
    return -1;
}

bool OpenKpf(fz_context* ctx, const char* path, EngineMupdfSource* src) {
    ZipFile zip;
    if (!zip.Open(path)) {
        return false;
    }
    bool isPackage = false;
    int idx = FindKpfPdf(zip, &isPackage);
    if (idx < 0) {
        return false;
    }
    const ZipEntry& e = zip.entries[idx];
    if (e.method == 8 && e.size > kKpfRatioFloor && e.size / kMaxKpfPdfRatio > e.compressedSize) {
        logf("kpf: '%s' expands more than %dx\n", e.name, (int)kMaxKpfPdfRatio);
        return false;
    }
    fz_buffer* buf = nullptr;
    fz_var(buf);
    fz_try(ctx) {
        buf = fz_new_buffer(ctx, (size_t)e.size + 1);
    }
    fz_catch(ctx) {
        fz_report_error(ctx);
        return false;
    }
    if (!zip.ReadAll(e, buf->data)) {
        fz_drop_buffer(ctx, buf);
        logf("kpf: cannot read '%s' from the package\n", e.name);
        return false;
    }
    buf->len = e.size;
    fz_try(ctx) {
        src->stm = fz_open_buffer(ctx, buf);
    }
    fz_always(ctx) {
        fz_drop_buffer(ctx, buf);
    }
    fz_catch(ctx) {
        fz_report_error(ctx);
        return false;
    }
    logf("kpf: opened print replica PDF '%s' (%u bytes)\n", e.name, e.size);
    src->nameHint = "kindle-print-replica.pdf";
    src->isPrintReplica = true;
    return true;
}

} // namespace

// Translated where it is shown (SumatraPDF.cpp). Kept on one line so the string extraction sees it.
// clang-format off
static const char* kKfxMessage = _TRN("This Kindle Create file holds a reflowable (KFX) book. Only print replica files, which contain a PDF, can be opened.");
// clang-format on

EngineBase* CreateEngineMupdfFromKpf(const char* path, PasswordUI* pwdUI) {
    {
        ZipFile zip;
        if (!zip.Open(path)) {
            return nullptr;
        }
        bool isPackage = false;
        int idx = FindKpfPdf(zip, &isPackage);
        if (!isPackage) {
            logf("kpf: '%s' is not a Kindle Create package\n", path);
            return nullptr;
        }
        if (idx < 0) {
            logf("kpf: '%s' has no PDF (reflowable KFX)\n", path);
            SetOpenFailureReason(path, kKfxMessage);
            return nullptr;
        }
    }
    EngineMupdf* engine = new EngineMupdf();
    if (!engine->LoadWithOpener(path, OpenKpf, pwdUI)) {
        SafeEngineRelease(&engine);
        return nullptr;
    }
    return engine;
}
