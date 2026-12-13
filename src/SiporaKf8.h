/* License: Simplified BSD (see COPYING.BSD) */

// Reads Kindle KF8 books (AZW3 files and the KF8 part of joint MOBI files)
// and rebuilds them as the entries of an EPUB container: the container,
// package and NCX documents, one XHTML document per KF8 part, the style sheet
// and SVG flows, and the embedded images and fonts. Images and fonts are read
// from the file when an entry is requested.

enum class Kf8Status {
    Ok,
    NotKf8,    // not a Kindle book, or one without a KF8 part
    Drm,       // protected by DRM
    Malformed, // a KF8 book that could not be rebuilt
};

struct Kf8Book;

// Reads the headers only.
Kf8Status Kf8ProbeFile(const char* path);

Kf8Book* Kf8OpenBook(const char* path, Kf8Status* status);
void Kf8DeleteBook(Kf8Book*);

int Kf8EntryCount(const Kf8Book*);
const char* Kf8EntryName(const Kf8Book*, int idx);
int Kf8FindEntry(const Kf8Book*, const char* name);
// Reads an entry into memory allocated with malloc.
bool Kf8ReadEntry(Kf8Book*, int idx, ByteSlice* data);

int Kf8PartCount(const Kf8Book*);
bool Kf8IsFixedLayout(const Kf8Book*);

// Text record decoder of a MOBI or KF8 header (implemented in MobiDoc.cpp).
// huffRecords: the HUFF record followed by its CDIC records; they must
// outlive the decoder.
struct MobiTextDecoder;
MobiTextDecoder* NewMobiTextDecoder(int compression, bool hasExtraFlags, u16 extraFlags, ByteSlice* huffRecords,
                                    size_t nHuffRecords);
bool MobiTextDecodeRecord(MobiTextDecoder*, const u8* data, size_t size, str::Str& out);
void DeleteMobiTextDecoder(MobiTextDecoder*);
