/* License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/Archive.h"
#include "SiporaArchiveLimits.h"
#include "SiporaRar5.h"

#include <archive.h>
#include <archive_entry.h>

extern "C" {
#include <unarr.h>
}

namespace {

struct Rar5Reader {
    ar_stream* stream = nullptr;
    i64 length = 0;
    archive* reader = nullptr;
    SiporaArchiveBudget budget{false};
    u8 buffer[64 * 1024];

    ~Rar5Reader() {
        if (reader) {
            archive_read_free(reader);
        }
    }

    static la_ssize_t Read(archive*, void* context, const void** output) {
        auto& self = *static_cast<Rar5Reader*>(context);
        *output = self.buffer;
        return (la_ssize_t)ar_read(self.stream, self.buffer, sizeof(self.buffer));
    }

    static la_int64_t Skip(archive*, void* context, la_int64_t count) {
        auto& self = *static_cast<Rar5Reader*>(context);
        i64 pos = ar_tell(self.stream);
        if (pos < 0 || pos > self.length || count <= 0 || count > self.length - pos) {
            return 0;
        }
        return ar_seek(self.stream, count, SEEK_CUR) ? count : 0;
    }

    bool Open(ar_stream* input) {
        stream = input;
        if (!ar_seek(stream, 0, SEEK_END)) {
            return false;
        }
        length = ar_tell(stream);
        if (length < 0 || !ar_seek(stream, 0, SEEK_SET)) {
            return false;
        }
        const u8 signature[] = {'R', 'a', 'r', '!', 0x1a, 0x07, 0x01, 0x00};
        u8 header[sizeof(signature)];
        if (ar_read(stream, header, sizeof(header)) != sizeof(header) ||
            memcmp(header, signature, sizeof(header)) != 0 || !ar_seek(stream, 0, SEEK_SET)) {
            return false;
        }
        reader = archive_read_new();
        return reader && archive_read_support_format_rar5(reader) == ARCHIVE_OK &&
               archive_read_open2(reader, this, nullptr, Read, Skip, nullptr) == ARCHIVE_OK;
    }

    int Next(archive_entry** entry) {
        int result = archive_read_next_header(reader, entry);
        if (result != ARCHIVE_OK) {
            return result;
        }
        la_int64_t size = archive_entry_size(*entry);
        if (size < 0 || !budget.Add((uint64_t)size)) {
            return ARCHIVE_FATAL;
        }
        return ARCHIVE_OK;
    }
};

bool ReadEntry(archive* reader, size_t expectedSize, u8* output = nullptr) {
    size_t read = 0;
    for (;;) {
        const void* block = nullptr;
        size_t size = 0;
        la_int64_t offset = 0;
        int result = archive_read_data_block(reader, &block, &size, &offset);
        if (result == ARCHIVE_EOF) {
            return read == expectedSize;
        }
        if (result != ARCHIVE_OK || !block || size == 0 || offset < 0 || (u64)offset != read ||
            size > expectedSize - read) {
            return false;
        }
        if (size && output) {
            memcpy(output + read, block, size);
        }
        read += size;
    }
}

bool ReadRar5File(ar_stream* stream, const MultiFormatArchive::FileInfo& info, u8* output) {
    Rar5Reader rar;
    if (!rar.Open(stream)) {
        return false;
    }
    archive_entry* entry = nullptr;
    // RAR 5 solid streams can depend on data from preceding entries.
    for (i64 i = 0; i <= info.filePos; ++i) {
        if (rar.Next(&entry) != ARCHIVE_OK) {
            return false;
        }
    }
    return archive_entry_filetype(entry) == AE_IFREG && !archive_entry_is_encrypted(entry) &&
           archive_entry_size_is_set(entry) && archive_entry_size(entry) >= 0 &&
           (u64)archive_entry_size(entry) == info.fileSizeUncompressed &&
           ReadEntry(rar.reader, info.fileSizeUncompressed, output);
}

i64 EntryFileTime(archive_entry* entry) {
    constexpr i64 epochOffset = 11644473600;
    constexpr i64 ticksPerSecond = 10000000;
    i64 seconds = archive_entry_mtime(entry);
    if (!archive_entry_mtime_is_set(entry) || seconds < -epochOffset ||
        seconds > (INT64_MAX - (ticksPerSecond - 1)) / ticksPerSecond - epochOffset) {
        return 0;
    }
    ULARGE_INTEGER time;
    time.QuadPart = (seconds + epochOffset) * ticksPerSecond + archive_entry_mtime_nsec(entry) / 100;
    FILETIME utc{time.LowPart, time.HighPart};
    FILETIME local{};
    if (!FileTimeToLocalFileTime(&utc, &local)) {
        return 0;
    }
    time.LowPart = local.dwLowDateTime;
    time.HighPart = local.dwHighDateTime;
    return (i64)time.QuadPart;
}

} // namespace

bool OpenSiporaRar5(MultiFormatArchive* archive, ar_stream* stream) {
    Rar5Reader rar;
    if (!rar.Open(stream)) {
        return false;
    }
    archive_entry* entry = nullptr;
    i64 entryIndex = 0;
    int result = ARCHIVE_OK;
    while ((result = rar.Next(&entry)) == ARCHIVE_OK) {
        i64 position = entryIndex++;
        if (archive_entry_is_encrypted(entry)) {
            return false;
        }
        if (archive_entry_filetype(entry) != AE_IFREG || archive_entry_hardlink_utf8(entry)) {
            continue;
        }
        la_int64_t size = archive_entry_size(entry);
        // Validate checksums and sizes on open without keeping decoded pages in memory.
        if (!archive_entry_size_is_set(entry) || !ReadEntry(rar.reader, (size_t)size)) {
            return false;
        }
        const char* name = archive_entry_pathname_utf8(entry);
        if (str::IsEmpty(name)) {
            return false;
        }
        auto* info = archive->allocator_.AllocStruct<MultiFormatArchive::FileInfo>();
        if (!info) {
            return false;
        }
        *info = {};
        info->name = str::Dup(&archive->allocator_, name);
        if (!info->name) {
            return false;
        }
        info->fileId = archive->fileInfos_.size();
        info->filePos = position;
        info->fileSizeUncompressed = (size_t)size;
        info->fileTime = EntryFileTime(entry);
        archive->fileInfos_.Append(info);
    }
    if (result != ARCHIVE_EOF || archive->fileInfos_.size() == 0) {
        return false;
    }
    archive->readRarFallback_ = ReadRar5File;
    return true;
}
