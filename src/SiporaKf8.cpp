/* License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/ByteOrderDecoder.h"

#include <zlib.h>

#include "SiporaKf8Index.h"
#include "SiporaKf8.h"

#include "utils/Log.h"

using kf8::Fragment;
using kf8::IdAnchor;
using kf8::Index;
using kf8::Part;
using kf8::Skeleton;
using kf8::Url;
using kf8::UrlKind;

constexpr u32 kNone = 0xFFFFFFFF;
constexpr size_t kPdbHeaderSize = 78;
constexpr size_t kMaxRecordRead = 64 * 1024 * 1024;
constexpr size_t kMaxHeaderRecord = 1024 * 1024;
constexpr size_t kMaxIndexRecord = 1024 * 1024;
constexpr size_t kMaxIndexRecords = 4096;
constexpr size_t kMaxFontSize = 32 * 1024 * 1024;
constexpr size_t kMaxFlows = 4096;
constexpr size_t kMaxExthString = 4096;
constexpr int kMaxTocDepth = 32;
// Strings taken from CNCX records: a fragment selector holds one aid, and a
// table of contents label is a heading.
constexpr size_t kMaxSelector = 1024;
constexpr size_t kMaxTocLabel = 4096;
constexpr size_t kMaxTocLabels = 16 * 1024 * 1024;
// Link targets kept for all parts.
constexpr size_t kMaxAnchors = 8 * 1024 * 1024;
// Size of the rebuilt entries. Rebuilding adds ids and changes links, which
// keeps a book close to the size of its text; the allowance covers small books
// with large tables of contents.
constexpr size_t kMaxEntryOutput = 256 * 1024 * 1024;
constexpr size_t kMaxTotalOutput = 512 * 1024 * 1024;
constexpr size_t kOutputAllowance = 64 * 1024 * 1024;
constexpr u16 kCompressionHuff = 17480;
constexpr u32 kUtf8CodePage = 65001;
// Only the first 1040 bytes of an obfuscated font are XOR-ed.
constexpr size_t kFontXorLength = 1040;
constexpr const char* kEntryDir = "OEBPS/";

namespace {

// Reads records of a Palm database file at their offsets.
struct RecordFile {
    HANDLE h = INVALID_HANDLE_VALUE;
    u64 fileSize = 0;
    Vec<u64> starts; // record offsets followed by the file size

    RecordFile() = default;
    RecordFile(const RecordFile&) = delete;
    RecordFile& operator=(const RecordFile&) = delete;
    ~RecordFile() {
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
        }
    }

    size_t Count() const { return starts.size() > 0 ? starts.size() - 1 : 0; }

    u64 RecordSize(size_t i) const { return i < Count() ? starts[i + 1] - starts[i] : 0; }

    bool ReadAt(u64 off, void* dst, size_t n) {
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
        if (!GetFileSizeEx(h, &size) || size.QuadPart < (LONGLONG)kPdbHeaderSize) {
            return false;
        }
        fileSize = (u64)size.QuadPart;
        u8 hdr[kPdbHeaderSize];
        if (!ReadAt(0, hdr, sizeof(hdr)) || !memeq(hdr + 60, "BOOKMOBI", 8)) {
            return false;
        }
        size_t n = UInt16BE(hdr + 76);
        if (n == 0 || kPdbHeaderSize + 8 * (u64)n > fileSize) {
            return false;
        }
        u8* table = AllocArray<u8>(8 * n);
        if (!table) {
            return false;
        }
        bool ok = ReadAt(kPdbHeaderSize, table, 8 * n);
        u64 prev = kPdbHeaderSize + 8 * (u64)n;
        for (size_t i = 0; ok && i < n; i++) {
            u64 off = UInt32BE(table + 8 * i);
            ok = off >= prev && off <= fileSize && starts.Append(off);
            prev = off;
        }
        free(table);
        return ok && starts.Append(fileSize);
    }

    // Reads a whole record into memory allocated with malloc.
    bool Read(size_t i, size_t maxSize, ByteSlice* out) {
        *out = {};
        if (i >= Count() || RecordSize(i) > maxSize) {
            return false;
        }
        size_t n = (size_t)RecordSize(i);
        u8* d = AllocArray<u8>(n + 1);
        if (!d) {
            return false;
        }
        if (!ReadAt(starts[i], d, n)) {
            free(d);
            return false;
        }
        *out = ByteSlice(d, n);
        return true;
    }

    size_t ReadPrefix(size_t i, u8* dst, size_t n) {
        if (i >= Count()) {
            return 0;
        }
        u64 size = RecordSize(i);
        if (size < n) {
            n = (size_t)size;
        }
        return ReadAt(starts[i], dst, n) ? n : 0;
    }
};

struct HeaderInfo {
    u32 record = 0;
    u16 compression = 0;
    u32 textLength = 0;
    u16 textRecords = 0;
    u16 encryption = 0;
    u32 mobiLength = 0;
    u32 encoding = 0;
    u32 version = 0;
    u32 firstResource = kNone;
    u32 huffFirst = kNone;
    u32 huffCount = 0;
    u32 drmOffset = kNone;
    bool hasExtraFlags = false;
    u16 extraFlags = 0;
    u32 fdst = kNone;
    u32 fdstCount = 0;
    u32 ncx = kNone;
    u32 frag = kNone;
    u32 skel = kNone;
    // EXTH records
    u32 boundary = kNone;
    bool fixedLayout = false;
    str::Str title;
    str::Str language;
    str::Str resolution;
    str::Str progression;
    StrVec authors;
};

void AppendExthString(str::Str& s, const u8* d, size_t n) {
    if (s.size() == 0) {
        s.Append(d, n < kMaxExthString ? n : kMaxExthString);
    }
}

void ParseExth(const u8* p, size_t len, HeaderInfo& h) {
    if (len < 12 || !memeq(p, "EXTH", 4)) {
        return;
    }
    size_t exthLen = UInt32BE(p + 4);
    size_t count = UInt32BE(p + 8);
    if (exthLen > len) {
        exthLen = len;
    }
    size_t pos = 12;
    for (size_t i = 0; i < count && pos <= exthLen && exthLen - pos >= 8; i++) {
        u32 type = UInt32BE(p + pos);
        size_t recLen = UInt32BE(p + pos + 4);
        if (recLen < 8 || recLen > exthLen - pos) {
            break;
        }
        const u8* d = p + pos + 8;
        size_t n = recLen - 8;
        switch (type) {
            case 100:
                if (n > 0 && n < kMaxExthString && h.authors.Size() < 16) {
                    h.authors.Append((const char*)d, (int)n);
                }
                break;
            case 121:
                if (n == 4) {
                    h.boundary = UInt32BE(d);
                }
                break;
            case 122:
                h.fixedLayout = n >= 4 && str::EqNI((const char*)d, "true", 4);
                break;
            case 126:
                AppendExthString(h.resolution, d, n);
                break;
            case 503:
                AppendExthString(h.title, d, n);
                break;
            case 524:
                AppendExthString(h.language, d, n);
                break;
            case 527:
                AppendExthString(h.progression, d, n);
                break;
        }
        pos += recLen;
    }
}

bool ParseHeader(const ByteSlice& rec, u32 recordNo, HeaderInfo& h) {
    const u8* d = rec.data();
    size_t size = rec.size();
    if (size < 24 || !memeq(d + 16, "MOBI", 4)) {
        return false;
    }
    h.record = recordNo;
    h.compression = UInt16BE(d);
    h.textLength = UInt32BE(d + 4);
    h.textRecords = UInt16BE(d + 8);
    h.encryption = UInt16BE(d + 12);
    h.mobiLength = UInt32BE(d + 20);
    if (h.mobiLength < 116 || h.mobiLength > size - 16) {
        return false;
    }
    size_t end = 16 + (size_t)h.mobiLength;
    auto field = [d, end](size_t off) -> u32 { return off + 4 <= end ? UInt32BE(d + off) : kNone; };
    h.encoding = field(0x1C);
    h.version = field(0x24);
    h.firstResource = field(0x6C);
    h.huffFirst = field(0x70);
    h.huffCount = field(0x74);
    u32 exthFlags = field(0x80);
    h.drmOffset = field(0xA8);
    if (end >= 0xF4) {
        h.hasExtraFlags = true;
        h.extraFlags = UInt16BE(d + 0xF2);
    }
    h.fdst = field(0xC0);
    h.fdstCount = field(0xC4);
    h.ncx = field(0xF4);
    h.frag = field(0xF8);
    h.skel = field(0xFC);
    if (exthFlags != kNone && (exthFlags & 0x40)) {
        ParseExth(d + end, size - end, h);
    }
    u32 nameOff = field(0x54);
    u32 nameLen = field(0x58);
    if (h.title.size() == 0 && nameOff != kNone && nameOff < size && nameLen <= size - nameOff) {
        AppendExthString(h.title, d + nameOff, nameLen);
    }
    return true;
}

bool IsDrmProtected(const HeaderInfo& h) {
    return h.encryption != 0 || h.drmOffset != kNone;
}

Kf8Status ReadHeaders(RecordFile& f, HeaderInfo& h0, HeaderInfo& h8) {
    ByteSlice rec;
    if (!f.Read(0, kMaxHeaderRecord, &rec)) {
        return Kf8Status::NotKf8;
    }
    bool ok = ParseHeader(rec, 0, h0);
    rec.Free();
    if (!ok) {
        return Kf8Status::NotKf8;
    }
    if (IsDrmProtected(h0)) {
        return Kf8Status::Drm;
    }
    if (h0.version == 8) {
        ByteSlice again;
        if (!f.Read(0, kMaxHeaderRecord, &again)) {
            return Kf8Status::NotKf8;
        }
        ok = ParseHeader(again, 0, h8);
        again.Free();
        return ok ? Kf8Status::Ok : Kf8Status::NotKf8;
    }
    if (h0.boundary == kNone || h0.boundary == 0 || h0.boundary >= f.Count()) {
        return Kf8Status::NotKf8;
    }
    if (!f.Read(h0.boundary, kMaxHeaderRecord, &rec)) {
        return Kf8Status::NotKf8;
    }
    ok = ParseHeader(rec, h0.boundary, h8);
    rec.Free();
    if (!ok || h8.version != 8) {
        return Kf8Status::NotKf8;
    }
    if (IsDrmProtected(h8)) {
        return Kf8Status::Drm;
    }
    return Kf8Status::Ok;
}

void FreeSlices(Vec<ByteSlice>& v) {
    for (ByteSlice& d : v) {
        d.Free();
    }
    v.Reset();
}

bool ReadRecords(RecordFile& f, size_t first, size_t count, size_t maxSize, Vec<ByteSlice>& out) {
    if (first > f.Count() || count > f.Count() - first) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        ByteSlice d;
        if (!f.Read(first + i, maxSize, &d)) {
            return false;
        }
        if (!out.Append(d)) {
            d.Free();
            return false;
        }
    }
    return true;
}

bool DecodeText(RecordFile& f, const HeaderInfo& h, str::Str& text) {
    size_t base = h.record;
    if (h.textRecords == 0 || h.textRecords >= f.Count() - base) {
        return false;
    }
    Vec<ByteSlice> huff;
    if (h.compression == kCompressionHuff) {
        if (h.huffFirst == kNone || h.huffCount < 2 || h.huffCount > 33 || h.huffFirst >= f.Count() - base ||
            !ReadRecords(f, base + h.huffFirst, h.huffCount, kMaxIndexRecord, huff)) {
            FreeSlices(huff);
            return false;
        }
    }
    MobiTextDecoder* dec =
        NewMobiTextDecoder(h.compression, h.hasExtraFlags, h.extraFlags, huff.LendData(), huff.size());
    bool ok = dec != nullptr;
    // The header's text length covers only the first flow; style sheets and
    // other flows follow it in the same records, so every record is decoded.
    size_t want = kf8::kMaxTextSize;
    for (size_t i = 1; ok && i <= h.textRecords && text.size() < want; i++) {
        ByteSlice rec;
        ok = f.Read(base + i, kMaxIndexRecord, &rec) && MobiTextDecodeRecord(dec, rec.data(), rec.size(), text);
        rec.Free();
    }
    DeleteMobiTextDecoder(dec);
    FreeSlices(huff);
    if (!ok) {
        return false;
    }
    if (text.size() > want) {
        text.RemoveAt(want, text.size() - want);
    }
    return text.size() > 0;
}

struct Range {
    u32 start = 0;
    u32 end = 0;
};

void ReadFlows(RecordFile& f, const HeaderInfo& h, size_t textLen, Vec<Range>& flows) {
    ByteSlice rec;
    if (h.fdst != kNone && h.fdstCount > 1 && h.fdst < f.Count() - h.record &&
        f.Read(h.record + h.fdst, kMaxIndexRecord, &rec)) {
        const u8* d = rec.data();
        size_t size = rec.size();
        if (size >= 12 && memeq(d, "FDST", 4)) {
            size_t off = UInt32BE(d + 4);
            size_t n = UInt32BE(d + 8);
            if (n >= 1 && n <= kMaxFlows && off <= size && (size - off) / 8 >= n) {
                for (size_t i = 0; i < n; i++) {
                    Range r{UInt32BE(d + off + 8 * i), UInt32BE(d + off + 8 * i + 4)};
                    if (r.start > r.end || r.end > textLen || (i == 0 && r.start != 0)) {
                        flows.Reset();
                        break;
                    }
                    flows.Append(r);
                }
            }
        }
        rec.Free();
    }
    if (flows.size() == 0) {
        size_t n = h.textLength < textLen ? h.textLength : textLen;
        flows.Append(Range{0, (u32)n});
    }
}

bool LoadIndex(RecordFile& f, size_t base, u32 rel, Index& idx) {
    if (rel == kNone || rel >= f.Count() - base) {
        return false;
    }
    size_t rec = base + rel;
    ByteSlice header;
    if (!f.Read(rec, kMaxIndexRecord, &header)) {
        return false;
    }
    u32 nData = 0;
    u32 nCncx = 0;
    Vec<ByteSlice> data;
    Vec<ByteSlice> cncx;
    bool ok = kf8::ReadIndexHeader(header, &nData, &nCncx) && nData <= kMaxIndexRecords && nCncx <= kMaxIndexRecords &&
              ReadRecords(f, rec + 1, nData, kMaxIndexRecord, data) &&
              ReadRecords(f, rec + 1 + nData, nCncx, kMaxIndexRecord, cncx);
    ok = ok && kf8::ParseIndex(header, data.LendData(), data.size(), cncx.LendData(), cncx.size(), idx);
    header.Free();
    FreeSlices(data);
    FreeSlices(cncx);
    return ok;
}

bool ParseDecimal(const char* s, size_t len, u32* v) {
    if (len == 0 || len > 10) {
        return false;
    }
    u64 n = 0;
    for (size_t i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
        n = n * 10 + (s[i] - '0');
    }
    if (n > 0xFFFFFFFF) {
        return false;
    }
    *v = (u32)n;
    return true;
}

void AppendXml(str::Str& out, const char* s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        u8 c = (u8)s[i];
        switch (c) {
            case '&':
                out.Append("&amp;");
                break;
            case '<':
                out.Append("&lt;");
                break;
            case '>':
                out.Append("&gt;");
                break;
            case '"':
                out.Append("&quot;");
                break;
            default:
                if (c >= 0x20 || c == '\t' || c == '\n' || c == '\r') {
                    out.AppendChar((char)c);
                }
                break;
        }
    }
}

const char* ResourceExt(const u8* d, size_t n) {
    if (n >= 3 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF) {
        return ".jpg";
    }
    if (n >= 4 && memeq(d, "\x89PNG", 4)) {
        return ".png";
    }
    if (n >= 4 && memeq(d, "GIF8", 4)) {
        return ".gif";
    }
    if (n >= 2 && memeq(d, "BM", 2)) {
        return ".bmp";
    }
    if (n >= 4 && memeq(d, "OTTO", 4)) {
        return ".otf";
    }
    if (n >= 4 && (memeq(d, "FONT", 4) || memeq(d, "\0\1\0\0", 4) || memeq(d, "true", 4))) {
        return ".ttf";
    }
    return ".dat";
}

// Decodes a FONT record: optional XOR obfuscation of the first bytes, then
// optional zlib compression.
bool DecodeFontRecord(const ByteSlice& rec, ByteSlice* out) {
    const u8* d = rec.data();
    size_t size = rec.size();
    if (size < 24 || !memeq(d, "FONT", 4)) {
        return false;
    }
    size_t decodedSize = UInt32BE(d + 4);
    u32 flags = UInt32BE(d + 8);
    size_t dataOff = UInt32BE(d + 12);
    size_t xorLen = UInt32BE(d + 16);
    size_t xorOff = UInt32BE(d + 20);
    if (dataOff < 24 || dataOff > size) {
        return false;
    }
    size_t n = size - dataOff;
    u8* data = AllocArray<u8>(n + 1);
    if (!data) {
        return false;
    }
    memcpy(data, d + dataOff, n);
    if (flags & 2) {
        if (xorLen == 0 || xorOff > size || xorLen > size - xorOff) {
            free(data);
            return false;
        }
        const u8* key = d + xorOff;
        size_t m = n < kFontXorLength ? n : kFontXorLength;
        for (size_t i = 0; i < m; i++) {
            data[i] ^= key[i % xorLen];
        }
    }
    if (!(flags & 1)) {
        *out = ByteSlice(data, n);
        return true;
    }
    if (decodedSize == 0 || decodedSize > kMaxFontSize || n > 0xFFFFFFFF) {
        free(data);
        return false;
    }
    u8* font = AllocArray<u8>(decodedSize);
    if (!font) {
        free(data);
        return false;
    }
    z_stream zs{};
    bool ok = inflateInit(&zs) == Z_OK;
    if (ok) {
        zs.next_in = data;
        zs.avail_in = (uInt)n;
        zs.next_out = font;
        zs.avail_out = (uInt)decodedSize;
        int res = inflate(&zs, Z_FINISH);
        ok = res == Z_STREAM_END && zs.total_out > 0;
        inflateEnd(&zs);
    }
    free(data);
    if (!ok) {
        free(font);
        return false;
    }
    *out = ByteSlice(font, (size_t)zs.total_out);
    return true;
}

} // namespace

enum class EntryKind : u8 {
    Data,
    Record,
};

struct Kf8Entry {
    char* name = nullptr;
    EntryKind kind = EntryKind::Data;
    u32 record = 0;
    str::Str data;
    ~Kf8Entry() { str::Free(name); }
};

struct Kf8Book {
    RecordFile file;
    Vec<Kf8Entry*> entries;
    bool fixedLayout = false;
    int partCount = 0;
    ~Kf8Book() { DeleteVecMembers(entries); }
};

namespace {

struct TocItem {
    str::Str label;
    str::Str href;
    int parent = -1;
    int firstChild = -1;
    int lastChild = -1;
    int next = -1;
};

struct Converter : kf8::UrlMapper {
    Kf8Book* book = nullptr;
    HeaderInfo h0;
    HeaderInfo h8;
    str::Str text;
    Vec<Range> flows;
    Vec<Skeleton> skeletons;
    Vec<Fragment*> fragments;
    Vec<int> fragmentPart;
    Vec<Part*> parts;
    u32 firstResource = 0;
    size_t resourceCount = 0;
    Vec<int> resourceEntry;
    Vec<int> flowEntry;
    Vec<TocItem*> toc;
    // link targets of each part, found when the part is first linked to
    Vec<Vec<IdAnchor>*> partAnchors;
    size_t anchorCount = 0;
    // bytes left for the rebuilt entries
    size_t outputLeft = 0;
    str::Str failure;

    ~Converter() override {
        DeleteVecMembers(fragments);
        DeleteVecMembers(parts);
        DeleteVecMembers(toc);
        DeleteVecMembers(partAnchors);
    }

    bool Fail(const char* reason) {
        failure.Set(reason);
        return false;
    }

    Kf8Entry* AddEntry(const char* name, EntryKind kind) {
        Kf8Entry* e = new Kf8Entry();
        e->name = str::Dup(name);
        e->kind = kind;
        if (!book->entries.Append(e)) {
            delete e;
            return nullptr;
        }
        return e;
    }

    // Finds the part and the offset within it for a position of the flow.
    bool FindPosition(u64 pos, int* partNo, size_t* off) {
        int i = kf8::FindPart(parts, pos);
        if (i < 0) {
            return false;
        }
        Part* p = parts[i];
        *partNo = i;
        *off = (size_t)(pos - p->start);
        return *off <= p->html.size();
    }

    bool FindFragmentPosition(u32 fid, u32 off, int* partNo, size_t* partOff) {
        if (fid >= fragments.size() || fid >= fragmentPart.size()) {
            return false;
        }
        u64 pos = (u64)fragments[(size_t)fid]->insertPos + off;
        int p = fragmentPart[(size_t)fid];
        Part* part = parts[p];
        if (pos >= part->start && pos - part->start <= part->html.size()) {
            *partNo = p;
            *partOff = (size_t)(pos - part->start);
            return true;
        }
        return FindPosition(pos, partNo, partOff);
    }

    const Vec<IdAnchor>& PartAnchors(int partNo) {
        Vec<IdAnchor>*& anchors = partAnchors[partNo];
        if (!anchors) {
            anchors = new Vec<IdAnchor>();
            const str::Str& html = parts[partNo]->html;
            if (!kf8::FindIdAnchors(html.Get(), html.size(), *anchors, kMaxAnchors - anchorCount)) {
                // links into this part go to its start
                anchors->Reset();
            }
            anchorCount += anchors->size();
        }
        return *anchors;
    }

    void AppendHref(int partNo, size_t off, str::Str& out) {
        out.AppendFmt("part%04d.xhtml", partNo);
        str::Str id;
        const str::Str& html = parts[partNo]->html;
        if (off > 0 && off <= html.size() && kf8::AnchorId(html.Get(), PartAnchors(partNo), off, id)) {
            out.AppendChar('#');
            out.Append(id);
        }
    }

    size_t EntryRoom() const { return outputLeft < kMaxEntryOutput ? outputLeft : kMaxEntryOutput; }

    // Takes a finished entry from the output budget.
    bool Charge(const str::Str& data) {
        if (data.size() > EntryRoom()) {
            return false;
        }
        outputLeft -= data.size();
        return true;
    }

    const char* ResourceName(u32 n, str::Str& name) {
        if (n == 0 || n > resourceCount) {
            return nullptr;
        }
        int& entry = resourceEntry[(size_t)n - 1];
        if (entry < 0) {
            u32 record = firstResource + n - 1;
            u8 head[16];
            size_t got = book->file.ReadPrefix(record, head, sizeof(head));
            str::Str entryName;
            entryName.AppendFmt("%sres%05u%s", kEntryDir, n, ResourceExt(head, got));
            Kf8Entry* e = AddEntry(entryName.Get(), EntryKind::Record);
            if (!e) {
                return nullptr;
            }
            e->record = record;
            entry = (int)book->entries.size() - 1;
        }
        name.Append(book->entries[entry]->name + str::Len(kEntryDir));
        return name.Get();
    }

    bool Map(const Url& url, str::Str& out) override {
        if (url.kind == UrlKind::Embed) {
            str::Str name;
            if (!ResourceName(url.a, name)) {
                return false;
            }
            out.Append(name);
            return true;
        }
        if (url.kind == UrlKind::Flow) {
            size_t flow = url.a;
            if (flow == 0 || flow >= flowEntry.size() || flowEntry[flow] < 0) {
                return false;
            }
            out.Append(book->entries[flowEntry[flow]]->name + str::Len(kEntryDir));
            return true;
        }
        if (url.kind == UrlKind::Pos) {
            int partNo = 0;
            size_t off = 0;
            if (!FindFragmentPosition(url.a, url.b, &partNo, &off)) {
                return false;
            }
            AppendHref(partNo, off, out);
            return true;
        }
        return false;
    }

    bool ReadStructure() {
        RecordFile& f = book->file;
        if (h8.encoding != kUtf8CodePage) {
            return Fail("text encoding is not UTF-8");
        }
        if (!DecodeText(f, h8, text)) {
            return Fail("cannot decode the text records");
        }
        ReadFlows(f, h8, text.size(), flows);

        Index skel;
        if (!LoadIndex(f, h8.record, h8.skel, skel)) {
            return Fail("cannot read the skeleton index");
        }
        for (size_t i = 0; i < skel.Count(); i++) {
            Skeleton sk;
            sk.fragmentCount = skel.Value(i, 1, 0, 0);
            sk.pos = skel.Value(i, 6, 0, kNone);
            sk.len = skel.Value(i, 6, 1, kNone);
            if (sk.pos == kNone || sk.len == kNone || !skeletons.Append(sk)) {
                return Fail("bad skeleton entry");
            }
        }
        if (skeletons.size() == 0) {
            return Fail("no skeleton entries");
        }

        Index frag;
        if (!LoadIndex(f, h8.record, h8.frag, frag)) {
            return Fail("cannot read the fragment index");
        }
        for (size_t i = 0; i < frag.Count(); i++) {
            Fragment* fr = new Fragment();
            if (!fragments.Append(fr)) {
                delete fr;
                return Fail("out of memory");
            }
            size_t nameLen = 0;
            const char* name = frag.Name(i, &nameLen);
            fr->len = frag.Value(i, 6, 1, kNone);
            if (!ParseDecimal(name, nameLen, &fr->insertPos) || fr->len == kNone) {
                return Fail("bad fragment entry");
            }
            u32 sel = frag.Value(i, 2, 0, kNone);
            str::Str selector;
            if (sel != kNone && frag.CncxString(sel, selector, kMaxSelector)) {
                kf8::AidFromSelector(selector.Get(), selector.size(), fr->aid);
            }
        }

        const Range& main = flows[0];
        ByteSlice flow((const u8*)text.Get() + main.start, main.end - main.start);
        if (!kf8::BuildParts(flow, skeletons, fragments, parts, fragmentPart) || parts.size() == 0) {
            return Fail("cannot rebuild the parts from skeletons and fragments");
        }
        for (size_t i = 0; i < parts.size(); i++) {
            if (!partAnchors.Append(nullptr)) {
                return Fail("out of memory");
            }
        }

        u32 first = h0.version == 8 ? h8.firstResource : h0.firstResource;
        if (first != kNone && first > 0 && first < f.Count()) {
            firstResource = first;
            resourceCount = f.Count() - first;
            for (size_t i = 0; i < resourceCount; i++) {
                resourceEntry.Append(-1);
            }
        }
        return true;
    }

    void ReadToc() {
        Index ncx;
        if (!LoadIndex(book->file, h8.record, h8.ncx, ncx)) {
            return;
        }
        size_t labelBytes = 0;
        for (size_t i = 0; i < ncx.Count(); i++) {
            TocItem* item = new TocItem();
            if (!toc.Append(item)) {
                delete item;
                return;
            }
            u32 label = ncx.Value(i, 3, 0, kNone);
            if (label == kNone || labelBytes >= kMaxTocLabels || !ncx.CncxString(label, item->label, kMaxTocLabel)) {
                // the entry name, at most 255 bytes
                size_t n = 0;
                const char* name = ncx.Name(i, &n);
                item->label.Append(name, n);
            }
            labelBytes += item->label.size();
            int partNo = 0;
            size_t off = 0;
            u32 fid = ncx.Value(i, 6, 0, kNone);
            u32 fidOff = ncx.Value(i, 6, 1, kNone);
            u32 pos = ncx.Value(i, 1, 0, kNone);
            bool found = false;
            if (fid != kNone && fidOff != kNone) {
                found = FindFragmentPosition(fid, fidOff, &partNo, &off);
            }
            if (!found && pos != kNone) {
                found = FindPosition(pos, &partNo, &off);
            }
            if (found) {
                AppendHref(partNo, off, item->href);
            }
            u32 parent = ncx.Value(i, 21, 0, kNone);
            if (parent != kNone && parent < i) {
                item->parent = (int)parent;
            }
        }
        // Limit the nesting depth by moving deep entries up to the deepest allowed level.
        Vec<int> depth;
        for (size_t i = 0; i < toc.size(); i++) {
            TocItem* item = toc[i];
            int d = item->parent < 0 ? 0 : depth[item->parent] + 1;
            if (d >= kMaxTocDepth) {
                while (d >= kMaxTocDepth) {
                    item->parent = toc[item->parent]->parent;
                    d--;
                }
            }
            depth.Append(d);
            if (item->parent >= 0) {
                TocItem* p = toc[item->parent];
                if (p->lastChild >= 0) {
                    toc[p->lastChild]->next = (int)i;
                } else {
                    p->firstChild = (int)i;
                }
                p->lastChild = (int)i;
            }
        }
    }

    // Returns false once out is larger than maxOut.
    bool AppendNavPoint(str::Str& out, int i, int* order, size_t maxOut) {
        TocItem* item = toc[i];
        if (item->href.size() > 0) {
            out.AppendFmt("<navPoint id=\"nav%d\" playOrder=\"%d\"><navLabel><text>", i, ++*order);
            AppendXml(out, item->label.Get(), item->label.size());
            out.Append("</text></navLabel><content src=\"");
            AppendXml(out, item->href.Get(), item->href.size());
            out.Append("\"/>");
        }
        for (int c = item->firstChild; c >= 0; c = toc[c]->next) {
            if (out.size() > maxOut || !AppendNavPoint(out, c, order, maxOut)) {
                return false;
            }
        }
        if (item->href.size() > 0) {
            out.Append("</navPoint>\n");
        }
        return out.size() <= maxOut;
    }

    bool BuildNcx(str::Str& out, size_t maxOut) {
        out.Append(
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<ncx xmlns=\"http://www.daisy.org/z3986/2005/ncx/\" version=\"2005-1\">\n"
            "<head></head>\n<docTitle><text>");
        const str::Str& title = h8.title.size() > 0 ? h8.title : h0.title;
        AppendXml(out, title.Get(), title.size());
        out.Append("</text></docTitle>\n<navMap>\n");
        int order = 0;
        for (size_t i = 0; i < toc.size(); i++) {
            if (toc[i]->parent < 0 && !AppendNavPoint(out, (int)i, &order, maxOut)) {
                return false;
            }
        }
        out.Append("</navMap>\n</ncx>\n");
        return true;
    }

    void BuildOpf(str::Str& out) {
        const HeaderInfo& h = h8.title.size() > 0 ? h8 : h0;
        out.Append(
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<package xmlns=\"http://www.idpf.org/2007/opf\" version=\"2.0\">\n"
            "<metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\">\n<dc:title>");
        AppendXml(out, h.title.Get(), h.title.size());
        out.Append("</dc:title>\n");
        const StrVec& authors = h8.authors.Size() > 0 ? h8.authors : h0.authors;
        for (int i = 0; i < authors.Size(); i++) {
            out.Append("<dc:creator>");
            const char* a = authors.At(i);
            AppendXml(out, a, str::Len(a));
            out.Append("</dc:creator>\n");
        }
        const str::Str& lang = h8.language.size() > 0 ? h8.language : h0.language;
        if (lang.size() > 0) {
            out.Append("<dc:language>");
            AppendXml(out, lang.Get(), lang.size());
            out.Append("</dc:language>\n");
        }
        out.Append("</metadata>\n<manifest>\n");
        out.Append("<item id=\"ncx\" href=\"toc.ncx\" media-type=\"application/x-dtbncx+xml\"/>\n");
        for (size_t i = 0; i < parts.size(); i++) {
            out.AppendFmt("<item id=\"p%04d\" href=\"part%04d.xhtml\" media-type=\"application/xhtml+xml\"/>\n", (int)i,
                          (int)i);
        }
        out.Append("</manifest>\n<spine toc=\"ncx\"");
        const str::Str& ppd = h8.progression.size() > 0 ? h8.progression : h0.progression;
        if (ppd.size() == 3 && str::EqNI(ppd.Get(), "rtl", 3)) {
            out.Append(" page-progression-direction=\"rtl\"");
        }
        out.Append(">\n");
        for (size_t i = 0; i < parts.size(); i++) {
            out.AppendFmt("<itemref idref=\"p%04d\"/>\n", (int)i);
        }
        out.Append("</spine>\n</package>\n");
    }

    bool BuildEntries() {
        outputLeft = kOutputAllowance + 2 * text.size();
        if (outputLeft > kMaxTotalOutput) {
            outputLeft = kMaxTotalOutput;
        }
        Kf8Entry* container = AddEntry("META-INF/container.xml", EntryKind::Data);
        Kf8Entry* opf = AddEntry("OEBPS/content.opf", EntryKind::Data);
        Kf8Entry* ncx = AddEntry("OEBPS/toc.ncx", EntryKind::Data);
        if (!container || !opf || !ncx) {
            return Fail("out of memory");
        }
        container->data.Append(
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">\n"
            "<rootfiles><rootfile full-path=\"OEBPS/content.opf\" media-type=\"application/oebps-package+xml\"/>"
            "</rootfiles>\n</container>\n");

        // Entries for the flows are added first so that links to them resolve.
        flowEntry.Append(-1);
        for (size_t i = 1; i < flows.size(); i++) {
            const char* s = text.Get() + flows[i].start;
            size_t n = flows[i].end - flows[i].start;
            size_t k = 0;
            while (k < n && (s[k] == ' ' || s[k] == '\t' || s[k] == '\r' || s[k] == '\n')) {
                k++;
            }
            bool isMarkup = k < n && s[k] == '<';
            str::Str name;
            name.AppendFmt("%sflow%04d%s", kEntryDir, (int)i, isMarkup ? ".svg" : ".css");
            Kf8Entry* e = AddEntry(name.Get(), EntryKind::Data);
            if (!e) {
                return Fail("out of memory");
            }
            flowEntry.Append((int)book->entries.size() - 1);
        }
        for (size_t i = 1; i < flows.size(); i++) {
            const char* s = text.Get() + flows[i].start;
            size_t n = flows[i].end - flows[i].start;
            Kf8Entry* e = book->entries[flowEntry[i]];
            bool ok;
            if (str::EndsWith(e->name, ".css")) {
                str::Str css;
                kf8::UnwrapMediaBlocks(s, n, css);
                ok = kf8::ReplaceUrls(css.Get(), css.size(), this, e->data, EntryRoom());
            } else {
                ok = kf8::ReplaceUrls(s, n, this, e->data, EntryRoom());
            }
            if (!ok || !Charge(e->data)) {
                return Fail("the rebuilt flows exceed the size limit");
            }
        }

        str::Str viewport;
        bool fixed = h8.fixedLayout || h0.fixedLayout;
        if (fixed) {
            const str::Str& res = h8.resolution.size() > 0 ? h8.resolution : h0.resolution;
            int w = 0;
            int h = 0;
            if (res.size() > 0 && str::Parse(res.Get(), "%dx%d", &w, &h) && w > 0 && h > 0 && w < 100000 &&
                h < 100000) {
                viewport.AppendFmt("width=%d, height=%d", w, h);
            }
        }
        for (size_t i = 0; i < parts.size(); i++) {
            str::Str name;
            name.AppendFmt("%spart%04d.xhtml", kEntryDir, (int)i);
            Kf8Entry* e = AddEntry(name.Get(), EntryKind::Data);
            if (!e) {
                return Fail("out of memory");
            }
            const str::Str& html = parts[i]->html;
            str::Str markup;
            const char* vp = viewport.size() > 0 ? viewport.Get() : nullptr;
            if (!kf8::RewriteMarkup(html.Get(), html.size(), vp, markup, EntryRoom()) ||
                !kf8::ReplaceUrls(markup.Get(), markup.size(), this, e->data, EntryRoom()) || !Charge(e->data)) {
                return Fail("the rebuilt parts exceed the size limit");
            }
        }

        // The package is bounded by the number of parts and the header
        // strings; it is charged when done.
        ReadToc();
        if (!BuildNcx(ncx->data, EntryRoom()) || !Charge(ncx->data)) {
            return Fail("the table of contents exceeds the size limit");
        }
        BuildOpf(opf->data);
        if (!Charge(opf->data)) {
            return Fail("the package document exceeds the size limit");
        }
        book->fixedLayout = fixed;
        book->partCount = (int)parts.size();
        return true;
    }
};

} // namespace

Kf8Status Kf8ProbeFile(const char* path) {
    RecordFile f;
    if (!f.Open(path)) {
        return Kf8Status::NotKf8;
    }
    HeaderInfo h0;
    HeaderInfo h8;
    return ReadHeaders(f, h0, h8);
}

Kf8Book* Kf8OpenBook(const char* path, Kf8Status* status) {
    Kf8Book* book = new Kf8Book();
    if (!book->file.Open(path)) {
        delete book;
        *status = Kf8Status::NotKf8;
        return nullptr;
    }
    Converter* c = new Converter();
    c->book = book;
    *status = ReadHeaders(book->file, c->h0, c->h8);
    bool ok = *status == Kf8Status::Ok;
    if (ok) {
        ok = c->ReadStructure() && c->BuildEntries();
        if (!ok) {
            *status = Kf8Status::Malformed;
            logf("kf8: conversion failed: %s\n", c->failure.Get());
        }
    }
    delete c;
    if (!ok) {
        delete book;
        return nullptr;
    }
    return book;
}

void Kf8DeleteBook(Kf8Book* book) {
    delete book;
}

int Kf8EntryCount(const Kf8Book* book) {
    return (int)book->entries.size();
}

const char* Kf8EntryName(const Kf8Book* book, int idx) {
    if (idx < 0 || idx >= (int)book->entries.size()) {
        return nullptr;
    }
    return book->entries[idx]->name;
}

int Kf8FindEntry(const Kf8Book* book, const char* name) {
    if (!name) {
        return -1;
    }
    int n = (int)book->entries.size();
    for (int i = 0; i < n; i++) {
        if (str::Eq(book->entries[i]->name, name)) {
            return i;
        }
    }
    for (int i = 0; i < n; i++) {
        if (str::EqI(book->entries[i]->name, name)) {
            return i;
        }
    }
    return -1;
}

bool Kf8ReadEntry(Kf8Book* book, int idx, ByteSlice* data) {
    *data = {};
    if (idx < 0 || idx >= (int)book->entries.size()) {
        return false;
    }
    Kf8Entry* e = book->entries[idx];
    if (e->kind == EntryKind::Data) {
        size_t n = e->data.size();
        u8* d = AllocArray<u8>(n + 1);
        if (!d) {
            return false;
        }
        memcpy(d, e->data.Get(), n);
        *data = ByteSlice(d, n);
        return true;
    }
    ByteSlice rec;
    if (!book->file.Read(e->record, kMaxRecordRead, &rec)) {
        return false;
    }
    if (rec.size() >= 4 && memeq(rec.data(), "FONT", 4)) {
        ByteSlice font;
        bool ok = DecodeFontRecord(rec, &font);
        rec.Free();
        if (!ok) {
            return false;
        }
        *data = font;
        return true;
    }
    *data = rec;
    return true;
}

int Kf8PartCount(const Kf8Book* book) {
    return book->partCount;
}

bool Kf8IsFixedLayout(const Kf8Book* book) {
    return book->fixedLayout;
}
