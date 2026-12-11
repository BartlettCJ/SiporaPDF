/* Based on the SumatraPDF Print Replica extractor (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/ByteOrderDecoder.h"
#include "utils/FileUtil.h"
#include "utils/ScopedWin.h"

#include "PalmDbReader.h"
#include "SiporaPrintReplica.h"

static bool ReadAt(HANDLE file, u32 offset, void* data, DWORD size) {
    LARGE_INTEGER pos{};
    pos.QuadPart = offset;
    DWORD read = 0;
    return SetFilePointerEx(file, pos, nullptr, FILE_BEGIN) && ReadFile(file, data, size, &read, nullptr) && read == size;
}

bool IsPrintReplicaFile(const char* path) {
    // Read only the PDB header and the first two table entries. The records
    // themselves may be far from the beginning of the file.
    AutoCloseHandle file = file::OpenReadOnly(path);
    if (!file.IsValid()) {
        return false;
    }
    u8 table[94];
    DWORD read = 0;
    if (!ReadFile(file, table, sizeof(table), &read, nullptr) || read != sizeof(table) ||
        !memeq(table + 0x3c, "BOOKMOBI", 8) || UInt16BE(table + 76) < 2) {
        return false;
    }
    u8 rec0[kPrintReplicaMobiPrefixSize];
    u32 off0 = UInt32BE(table + 78);
    if (off0 >= sizeof(table) && ReadAt(file, off0, rec0, sizeof(rec0)) && memeq(rec0 + 16, "MOBI", 4) &&
        UInt32BE(rec0 + 24) == kPrintReplicaMobiType) {
        return true;
    }
    u8 rec1[4];
    u32 off1 = UInt32BE(table + 86);
    return off1 >= sizeof(table) && ReadAt(file, off1, rec1, sizeof(rec1)) && memeq(rec1, "%MOP", sizeof(rec1));
}

// The first section of the first %MOP table contains the PDF.
static ByteSlice FindPrintReplicaPdf(const ByteSlice& raw) {
    u8* data = raw.data();
    size_t size = raw.size();
    if (size < 5) {
        return {};
    }
    if (!memeq(data, "%MOP", 4)) {
        // Some type-8 files contain a PDF without a %MOP section table.
        return memeq(data, "%PDF-", 5) ? raw : ByteSlice{};
    }

    ByteOrderDecoder reader(data, size, ByteOrderDecoder::BigEndian);
    reader.Skip(4);
    u32 tables = reader.UInt32();
    if (tables == 0 || tables > 32 || reader.UInt32() == 0) {
        return {};
    }
    // All section counts precede the section index.
    reader.Skip((tables - 1) * sizeof(u32));
    u32 offset = reader.UInt32();
    u32 length = reader.UInt32();
    if (!reader.IsOk() || offset < reader.Offset() || offset > size || length < 5 || length > size - offset ||
        !memeq(data + offset, "%PDF-", 5)) {
        return {};
    }
    return {data + offset, length};
}

ByteSlice ExtractPrintReplicaPdf(const char* path) {
    AutoDelete pdb(PdbReader::CreateFromFile(path));
    if (!pdb) {
        return {};
    }
    ByteSlice raw = ReadPrintReplicaRecords(pdb);
    ByteSlice pdf = FindPrintReplicaPdf(raw).Clone();
    raw.Free();
    return pdf;
}
