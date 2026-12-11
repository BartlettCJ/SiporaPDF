/* Copyright the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

class PdbReader;

constexpr size_t kPrintReplicaMobiPrefixSize = 28;
constexpr u32 kPrintReplicaMobiType = 8;

bool IsPrintReplicaFile(const char* path);
ByteSlice ExtractPrintReplicaPdf(const char* path);
// Owned data assembled from the MOBI text records.
ByteSlice ReadPrintReplicaRecords(PdbReader* pdb);
