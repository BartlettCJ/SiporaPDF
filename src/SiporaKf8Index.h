/* License: Simplified BSD (see COPYING.BSD) */

// Building blocks of the Kindle KF8 reader that work on byte ranges in memory:
// index records (INDX, TAGX, IDXT, CNCX), skeleton and fragment reassembly,
// Kindle URLs and the style sheet media blocks. Every offset, count and length
// read from the file is checked against the buffer it refers to, and the work
// and output of each step is bounded.

namespace kf8 {

constexpr size_t kMaxIndexEntries = 65536;
constexpr size_t kMaxIndexValues = 4 * 1024 * 1024;
constexpr size_t kMaxTextSize = 256 * 1024 * 1024;
constexpr size_t kMaxParts = 65535;
// Longest aid value that is used; longer ones are not plain ids.
constexpr size_t kMaxAidLength = 256;

// Reads a forward variable-width integer: 7 bits per byte, most significant
// first, ended by the byte with its high bit set. At most 5 bytes.
bool ReadVwi(const u8* data, size_t size, size_t& pos, u32& value);

// Parses 0-9 and A-V (either case) as a base-32 number.
bool ParseBase32(const char* s, size_t len, u32& value);

struct IndexTag {
    u8 tag = 0;
    u8 valuesPerEntry = 0;
    u8 mask = 0;
    u8 endFlag = 0;
};

struct IndexEntry {
    size_t name = 0; // offset in Index::names
    size_t nameLen = 0;
    size_t firstTag = 0; // first item in Index::tags
    size_t tagCount = 0;
};

struct IndexTagValues {
    u32 tag = 0;
    size_t first = 0; // offset in Index::values
    size_t count = 0;
};

struct Index {
    str::Str names;
    Vec<IndexEntry> entries;
    Vec<IndexTagValues> tags;
    Vec<u32> values;
    // CNCX string records, copied
    Vec<ByteSlice> cncx;

    Index() = default;
    ~Index();
    Index(const Index&) = delete;
    Index& operator=(const Index&) = delete;

    size_t Count() const { return entries.size(); }
    // Returns the entry name (not zero-terminated) and its length.
    const char* Name(size_t entry, size_t* len) const;
    // Returns the number of values of tag in entry and a pointer to them.
    size_t Values(size_t entry, u32 tag, const u32** values) const;
    u32 Value(size_t entry, u32 tag, size_t idx, u32 def) const;
    // Copies the string at a CNCX offset, cut to at most maxLen bytes at a
    // UTF-8 character boundary.
    bool CncxString(u32 offset, str::Str& out, size_t maxLen) const;
};

// Reads the data record and CNCX record counts from an index header record.
bool ReadIndexHeader(const ByteSlice& header, u32* dataRecords, u32* cncxRecords);

// Parses an index from its header record, its data records and its CNCX records.
bool ParseIndex(const ByteSlice& header, const ByteSlice* data, size_t nData, const ByteSlice* cncx, size_t nCncx,
                Index& out);

struct Skeleton {
    u32 fragmentCount = 0;
    u32 pos = 0;
    u32 len = 0;
};

struct Fragment {
    u32 insertPos = 0;
    u32 len = 0;
    str::Str aid; // value of the aid attribute of the element the fragment belongs to
};

struct Part {
    str::Str html;
    // range of the flow text that this part was built from
    u32 start = 0;
    u32 end = 0;
};

// Rebuilds the XHTML documents of the first flow by inserting each fragment
// into its skeleton. Parts are appended to `parts`, which owns them, and the
// part each fragment went into is appended to `fragmentPart`.
bool BuildParts(const ByteSlice& flow, const Vec<Skeleton>& skeletons, const Vec<Fragment*>& fragments,
                Vec<Part*>& parts, Vec<int>& fragmentPart);

// Returns the part whose flow range holds pos, or -1. The parts must be in
// flow order and must not overlap, as BuildParts makes them.
int FindPart(const Vec<Part*>& parts, u64 pos);

// Extracts X from the selector P-//*[@aid='X'] (at most kMaxAidLength bytes).
bool AidFromSelector(const char* s, size_t len, str::Str& aid);

// Kindle URL parsed from markup or a style sheet.
enum class UrlKind {
    None,
    Embed, // kindle:embed:NNNN
    Flow,  // kindle:flow:NNNN
    Pos,   // kindle:pos:fid:NNNN:off:NNNNNNNNNN
};

struct Url {
    UrlKind kind = UrlKind::None;
    u32 a = 0;      // resource, flow or fragment number
    u32 b = 0;      // offset for kindle:pos
    size_t len = 0; // length of the URL text, including any ?mime=... part
};

// Parses the Kindle URL at s (which starts with "kindle:"); `end` bounds it.
Url ParseUrl(const char* s, const char* end);

// Copies a style sheet, replacing @media blocks for the KF8 renderer (all,
// screen, amzn-kf8) by their contents and dropping all other @media blocks.
void UnwrapMediaBlocks(const char* css, size_t len, str::Str& out);

// Maps Kindle URLs to entry names: appends the replacement and returns true,
// or returns false to keep the URL as it is.
struct UrlMapper {
    virtual ~UrlMapper() = default;
    virtual bool Map(const Url& url, str::Str& out) = 0;
};

// Copies s, replacing every Kindle URL that the mapper knows. Returns false
// when out grows past maxOut bytes or memory runs out.
bool ReplaceUrls(const char* s, size_t len, UrlMapper* mapper, str::Str& out, size_t maxOut);

// Copies an XHTML document: adds id="aid-X" to elements that have an aid
// attribute and no id, unwraps @media blocks in <style> elements and, when
// viewport is not null and the document has no viewport meta element, adds one.
// Returns false when out grows past maxOut bytes or memory runs out.
bool RewriteMarkup(const char* s, size_t len, const char* viewport, str::Str& out, size_t maxOut);

// A start tag that has an id or aid usable as a link target.
struct IdAnchor {
    u32 tag = 0;   // offset of its '<'
    u16 value = 0; // offset of the attribute value from the '<'
    u16 len = 0;   // length of the value, with kAidAnchor set for an aid
};
constexpr u16 kAidAnchor = 0x8000;

// Lists, in document order, the start tags of a document that have an id or
// aid usable as a link target, reading the markup as RewriteMarkup does.
// Returns false if there are more than maxAnchors or memory runs out.
bool FindIdAnchors(const char* s, size_t len, Vec<IdAnchor>& anchors, size_t maxAnchors);

// Appends the id to link to for offset off of a document, given its anchors:
// the id of the element starting there (or "aid-X" for its aid), else that of
// the nearest preceding element that has one, at most 64 KiB before off.
bool AnchorId(const char* s, const Vec<IdAnchor>& anchors, size_t off, str::Str& id);

// FindIdAnchors and AnchorId for a single lookup.
bool TargetId(const char* s, size_t len, size_t off, str::Str& id);

} // namespace kf8
