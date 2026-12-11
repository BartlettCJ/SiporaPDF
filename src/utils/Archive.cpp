/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"
#include "utils/ScopedWin.h"
#include "utils/WinUtil.h"

#include "utils/Archive.h"
#include "SiporaArchiveLimits.h"

extern "C" {
#include <unarr.h>
}

// we pad data read with 3 zeros for convenience. That way returned
// data is a valid null-terminated string or WCHAR*.
// 3 is for absolute worst case of WCHAR* where last char was partially written
#define ZERO_PADDING_COUNT 3

FILETIME MultiFormatArchive::FileInfo::GetWinFileTime() const {
    FILETIME ft = {(DWORD)-1, (DWORD)-1};
    LocalFileTimeToFileTime((FILETIME*)&fileTime, &ft);
    return ft;
}

MultiFormatArchive::MultiFormatArchive(archive_opener_t opener, MultiFormatArchive::Format format)
    : format(format), opener_(opener) {
    ReportIf(!opener);
    if (format == Format::Tar) loadOnOpen = true;
}

bool MultiFormatArchive::Open(ar_stream* data) {
    data_ = data;
    if (!data) {
        return false;
    }
    ar_ = opener_(data);
    if (!ar_ || ar_at_eof(ar_)) {
        return false;
    }

    SiporaArchiveBudget budget(loadOnOpen);
    while (ar_parse_entry(ar_)) {
        size_t size = ar_entry_get_size(ar_);
        if (!budget.Add(size)) {
            return false;
        }
        const char* name = ar_entry_get_name(ar_);
        if (!name) {
            name = "";
        }
        FileInfo* i = allocator_.AllocStruct<FileInfo>();
        if (!i) {
            return false;
        }
        i->fileId = fileInfos_.size();
        i->fileSizeUncompressed = size;
        i->filePos = ar_entry_get_offset(ar_);
        i->fileTime = ar_entry_get_filetime(ar_);
        i->name = str::Dup(&allocator_, name);
        if (!i->name) {
            return false;
        }
        i->data = nullptr;
        fileInfos_.Append(i);
        // doesn't benchmark faster for .zip files but not much slower either
        // is probably faster for .tar.gz files
        if (loadOnOpen) {
            i->data = AllocArray<char>(size + ZERO_PADDING_COUNT);
            if (i->data) {
                bool ok = ar_entry_uncompress(ar_, (void*)i->data, size);
                if (!ok) {
                    free(i->data);
                    i->data = nullptr;
                }
            }
        }
    }
    return ar_at_eof(ar_);
}

MultiFormatArchive::~MultiFormatArchive() {
    ar_close_archive(ar_);
    ar_close(data_);
    for (auto& fi : fileInfos_) {
        free((void*)fi->data);
    }
}

size_t getFileIdByName(Vec<MultiFormatArchive::FileInfo*>& fileInfos, const char* name) {
    for (auto fileInfo : fileInfos) {
        if (str::EqI(fileInfo->name, name)) {
            return fileInfo->fileId;
        }
    }
    return (size_t)-1;
}

Vec<MultiFormatArchive::FileInfo*> const& MultiFormatArchive::GetFileInfos() {
    return fileInfos_;
}

size_t MultiFormatArchive::GetFileId(const char* fileName) {
    return getFileIdByName(fileInfos_, fileName);
}

ByteSlice MultiFormatArchive::GetFileDataByName(const char* fileName) {
    size_t fileId = getFileIdByName(fileInfos_, fileName);
    return GetFileDataById(fileId);
}

// the caller must free()
ByteSlice MultiFormatArchive::GetFileDataById(size_t fileId) {
    if (fileId >= fileInfos_.size()) {
        return {};
    }

    auto* fileInfo = fileInfos_[fileId];
    ReportIf(fileInfo->fileId != fileId);

    if (fileInfo->data != nullptr) {
        // the caller takes ownership
        ByteSlice res{(u8*)fileInfo->data, fileInfo->fileSizeUncompressed};
        fileInfo->data = nullptr;
        return res;
    }

    if (!ar_ && !readRarFallback_) {
        return {};
    }

    auto filePos = fileInfo->filePos;
    size_t size = fileInfo->fileSizeUncompressed;
    if (size > SiporaArchiveBudget::MaxMemberBytes ||
        (!readRarFallback_ && (!ar_parse_entry_at(ar_, filePos) || ar_entry_get_size(ar_) != size))) {
        return {};
    }
    u8* data = AllocArray<u8>(size + ZERO_PADDING_COUNT);
    if (!data) {
        return {};
    }
    bool ok = readRarFallback_ ? readRarFallback_(data_, *fileInfo, data) : ar_entry_uncompress(ar_, data, size);
    if (!ok) {
        free(data);
        return {};
    }

    return {data, size};
}

const char* MultiFormatArchive::GetComment() {
    if (!ar_) {
        return nullptr;
    }

    size_t n = ar_get_global_comment(ar_, nullptr, 0);
    if (0 == n || (size_t)-1 == n) {
        return nullptr;
    }
    char* comment = Allocator::AllocArray<char>(&allocator_, n + 1);
    if (!comment) {
        return nullptr;
    }
    size_t nRead = ar_get_global_comment(ar_, comment, n);
    if (nRead != n) {
        return nullptr;
    }
    return comment;
}

///// format specific handling /////

static ar_archive* ar_open_zip_archive_any(ar_stream* stream) {
    return ar_open_zip_archive(stream, false);
}
static ar_archive* ar_open_zip_archive_deflated(ar_stream* stream) {
    return ar_open_zip_archive(stream, true);
}

static MultiFormatArchive* open(MultiFormatArchive* archive, ar_stream* stream, RarArchiveFallback fallback) {
    bool ok = archive->Open(stream) ||
              (stream && fallback && archive->GetFileInfos().size() == 0 && fallback(archive, stream));
    if (!ok) {
        delete archive;
        return nullptr;
    }
    return archive;
}

static MultiFormatArchive* open(MultiFormatArchive* archive, const char* path, RarArchiveFallback fallback = nullptr) {
    return open(archive, ar_open_file_w(ToWStrTemp(path)), fallback);
}

static MultiFormatArchive* open(MultiFormatArchive* archive, IStream* stream, RarArchiveFallback fallback = nullptr) {
    return open(archive, ar_open_istream(stream), fallback);
}

MultiFormatArchive* OpenZipArchive(const char* path, bool deflatedOnly) {
    auto opener = ar_open_zip_archive_any;
    if (deflatedOnly) {
        opener = ar_open_zip_archive_deflated;
    }
    auto* archive = new MultiFormatArchive(opener, MultiFormatArchive::Format::Zip);
    return open(archive, path);
}

MultiFormatArchive* Open7zArchive(const char* path) {
    auto* archive = new MultiFormatArchive(ar_open_7z_archive, MultiFormatArchive::Format::SevenZip);
    return open(archive, path);
}

MultiFormatArchive* OpenTarArchive(const char* path) {
    auto* archive = new MultiFormatArchive(ar_open_tar_archive, MultiFormatArchive::Format::Tar);
    return open(archive, path);
}

MultiFormatArchive* OpenRarArchive(const char* path, RarArchiveFallback fallback) {
    auto* archive = new MultiFormatArchive(ar_open_rar_archive, MultiFormatArchive::Format::Rar);
    return open(archive, path, fallback);
}

MultiFormatArchive* OpenZipArchive(IStream* stream, bool deflatedOnly) {
    auto opener = ar_open_zip_archive_any;
    if (deflatedOnly) {
        opener = ar_open_zip_archive_deflated;
    }
    auto* archive = new MultiFormatArchive(opener, MultiFormatArchive::Format::Zip);
    return open(archive, stream);
}

MultiFormatArchive* Open7zArchive(IStream* stream) {
    auto* archive = new MultiFormatArchive(ar_open_7z_archive, MultiFormatArchive::Format::SevenZip);
    return open(archive, stream);
}

MultiFormatArchive* OpenTarArchive(IStream* stream) {
    auto* archive = new MultiFormatArchive(ar_open_tar_archive, MultiFormatArchive::Format::Tar);
    return open(archive, stream);
}

MultiFormatArchive* OpenRarArchive(IStream* stream, RarArchiveFallback fallback) {
    auto* archive = new MultiFormatArchive(ar_open_rar_archive, MultiFormatArchive::Format::Rar);
    return open(archive, stream, fallback);
}
