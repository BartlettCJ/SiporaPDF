/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

extern "C" {
typedef struct ar_stream_s ar_stream;
typedef struct ar_archive_s ar_archive;
}

typedef ar_archive* (*archive_opener_t)(ar_stream*);
class MultiFormatArchive;
using RarArchiveFallback = bool (*)(MultiFormatArchive*, ar_stream*);

class MultiFormatArchive {
  public:
    enum class Format {
        Zip,
        Rar,
        SevenZip,
        Tar
    };

    struct FileInfo {
        size_t fileId = 0;
        const char* name = nullptr;
        i64 fileTime = 0;
        size_t fileSizeUncompressed = 0;

        // internal use
        i64 filePos = 0;
        char* data = nullptr;

        FILETIME GetWinFileTime() const;
    };

    MultiFormatArchive(archive_opener_t opener, Format format);
    ~MultiFormatArchive();

    Format format;

    bool Open(ar_stream* data);

    Vec<FileInfo*> const& GetFileInfos();

    size_t GetFileId(const char* fileName);

    ByteSlice GetFileDataByName(const char* filename);
    ByteSlice GetFileDataById(size_t fileId);

    const char* GetComment();

    // if true, will load and uncompress all files on open
    bool loadOnOpen = false;

  protected:
    // used for allocating strings that are referenced by ArchFileInfo::name
    PoolAllocator allocator_;
    Vec<FileInfo*> fileInfos_;

    archive_opener_t opener_ = nullptr;
    ar_stream* data_ = nullptr;
    ar_archive* ar_ = nullptr;

  private:
    friend bool OpenSiporaRar5(MultiFormatArchive*, ar_stream*);
    bool (*readRarFallback_)(ar_stream*, const FileInfo&, u8*) = nullptr;
};

MultiFormatArchive* OpenZipArchive(const char* path, bool deflatedOnly);
MultiFormatArchive* Open7zArchive(const char* path);
MultiFormatArchive* OpenTarArchive(const char* path);
MultiFormatArchive* OpenRarArchive(const char* path, RarArchiveFallback fallback = nullptr);

MultiFormatArchive* OpenZipArchive(IStream* stream, bool deflatedOnly);
MultiFormatArchive* Open7zArchive(IStream* stream);
MultiFormatArchive* OpenTarArchive(IStream* stream);
MultiFormatArchive* OpenRarArchive(IStream* stream, RarArchiveFallback fallback = nullptr);
