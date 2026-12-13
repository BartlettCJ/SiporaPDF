/* License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/ByteOrderDecoder.h"

#include "SiporaKf8Index.h"

namespace kf8 {

constexpr size_t kIndexHeaderMinSize = 56;
constexpr size_t kMaxTagxTags = 64;
constexpr size_t kMaxControlBytes = 8;
// Distance searched around an insert position for the enclosing tag.
constexpr size_t kMaxTagScan = 64 * 1024;
constexpr int kMaxMediaDepth = 8;

static bool IsSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f';
}

static const char* FindBytes(const char* s, size_t len, const char* find, size_t findLen) {
    if (findLen == 0 || findLen > len) {
        return nullptr;
    }
    for (size_t i = 0; i + findLen <= len; i++) {
        if (s[i] == find[0] && memeq(s + i, find, findLen)) {
            return s + i;
        }
    }
    return nullptr;
}

static const char* FindBytesI(const char* s, size_t len, const char* find, size_t findLen) {
    if (findLen == 0 || findLen > len) {
        return nullptr;
    }
    for (size_t i = 0; i + findLen <= len; i++) {
        if (str::EqNI(s + i, find, findLen)) {
            return s + i;
        }
    }
    return nullptr;
}

bool ReadVwi(const u8* data, size_t size, size_t& pos, u32& value) {
    u32 v = 0;
    for (int i = 0; i < 5; i++) {
        if (pos >= size || v > 0x1FFFFFF) {
            return false;
        }
        u8 b = data[pos++];
        v = (v << 7) | (b & 0x7F);
        if (b & 0x80) {
            value = v;
            return true;
        }
    }
    return false;
}

bool ParseBase32(const char* s, size_t len, u32& value) {
    if (len == 0) {
        return false;
    }
    u32 v = 0;
    for (size_t i = 0; i < len; i++) {
        char c = s[i];
        u32 d;
        if (c >= '0' && c <= '9') {
            d = c - '0';
        } else if (c >= 'A' && c <= 'V') {
            d = c - 'A' + 10;
        } else if (c >= 'a' && c <= 'v') {
            d = c - 'a' + 10;
        } else {
            return false;
        }
        if (v > (0xFFFFFFFFu - d) / 32) {
            return false;
        }
        v = v * 32 + d;
    }
    value = v;
    return true;
}

Index::~Index() {
    for (ByteSlice& d : cncx) {
        d.Free();
    }
}

const char* Index::Name(size_t entry, size_t* len) const {
    if (entry >= entries.size()) {
        *len = 0;
        return "";
    }
    *len = entries[entry].nameLen;
    return names.Get() + entries[entry].name;
}

size_t Index::Values(size_t entry, u32 tag, const u32** out) const {
    *out = nullptr;
    if (entry >= entries.size()) {
        return 0;
    }
    const IndexEntry& e = entries[entry];
    for (size_t i = 0; i < e.tagCount; i++) {
        const IndexTagValues& t = tags[e.firstTag + i];
        if (t.tag == tag) {
            *out = values.LendData() + t.first;
            return t.count;
        }
    }
    return 0;
}

u32 Index::Value(size_t entry, u32 tag, size_t idx, u32 def) const {
    const u32* v = nullptr;
    size_t n = Values(entry, tag, &v);
    return idx < n ? v[idx] : def;
}

bool Index::CncxString(u32 offset, str::Str& out, size_t maxLen) const {
    size_t rec = offset >> 16;
    size_t pos = offset & 0xFFFF;
    if (rec >= cncx.size()) {
        return false;
    }
    const ByteSlice& d = cncx[rec];
    u32 len32 = 0;
    if (!ReadVwi(d.data(), d.size(), pos, len32) || len32 > d.size() - pos) {
        return false;
    }
    size_t len = len32;
    if (len > maxLen) {
        len = maxLen;
        // d[pos + len] is the first byte left out; do not cut a UTF-8 sequence
        while (len > 0 && (d.data()[pos + len] & 0xC0) == 0x80) {
            len--;
        }
    }
    return out.Append((const char*)d.data() + pos, len);
}

bool ReadIndexHeader(const ByteSlice& header, u32* dataRecords, u32* cncxRecords) {
    if (header.size() < kIndexHeaderMinSize || !memeq(header.data(), "INDX", 4)) {
        return false;
    }
    *dataRecords = UInt32BE(header.data() + 24);
    *cncxRecords = UInt32BE(header.data() + 52);
    return *dataRecords <= 65535 && *cncxRecords <= 65535;
}

static int CountBits(u8 v) {
    int n = 0;
    for (; v; v >>= 1) {
        n += v & 1;
    }
    return n;
}

struct TagHead {
    u8 tag;
    u8 perEntry;
    bool isByteCount;
    u32 count; // value count, or byte count when isByteCount
};

static bool ParseEntries(const ByteSlice& rec, const IndexTag* tagx, size_t nTags, size_t cbCount, Index& out) {
    const u8* d = rec.data();
    size_t size = rec.size();
    if (size < 28 || !memeq(d, "INDX", 4)) {
        return false;
    }
    size_t hdrLen = UInt32BE(d + 4);
    size_t idxt = UInt32BE(d + 20);
    size_t count = UInt32BE(d + 24);
    if (idxt > size || size - idxt < 4 || !memeq(d + idxt, "IDXT", 4) || count > (size - idxt - 4) / 2 ||
        hdrLen > idxt) {
        return false;
    }
    if (count > kMaxIndexEntries - out.entries.size()) {
        return false;
    }
    for (size_t j = 0; j < count; j++) {
        size_t start = UInt16BE(d + idxt + 4 + 2 * j);
        size_t end = j + 1 < count ? UInt16BE(d + idxt + 4 + 2 * (j + 1)) : idxt;
        if (start < hdrLen || start >= end || end > idxt) {
            return false;
        }
        size_t nameLen = d[start];
        size_t p = start + 1;
        if (nameLen > end - p) {
            return false;
        }
        IndexEntry entry;
        entry.name = out.names.size();
        entry.nameLen = nameLen;
        if (!out.names.Append((const char*)d + p, nameLen)) {
            return false;
        }
        p += nameLen;
        if (cbCount > end - p) {
            return false;
        }
        const u8* cbytes = d + p;
        p += cbCount;

        TagHead heads[kMaxTagxTags];
        size_t nHeads = 0;
        size_t cbIdx = 0;
        for (size_t t = 0; t < nTags; t++) {
            const IndexTag& tg = tagx[t];
            if (tg.endFlag) {
                cbIdx++;
                continue;
            }
            if (tg.mask == 0) {
                continue;
            }
            if (cbIdx >= cbCount) {
                return false;
            }
            u8 v = cbytes[cbIdx] & tg.mask;
            if (v == 0) {
                continue;
            }
            TagHead h{tg.tag, tg.valuesPerEntry, false, 0};
            if (v == tg.mask && CountBits(tg.mask) > 1) {
                u32 nBytes = 0;
                if (!ReadVwi(d, end, p, nBytes)) {
                    return false;
                }
                h.isByteCount = true;
                h.count = nBytes;
            } else {
                u8 m = tg.mask;
                while (!(m & 1)) {
                    m >>= 1;
                    v >>= 1;
                }
                h.count = v;
            }
            heads[nHeads++] = h;
        }

        entry.firstTag = out.tags.size();
        for (size_t h = 0; h < nHeads; h++) {
            IndexTagValues tv;
            tv.tag = heads[h].tag;
            tv.first = out.values.size();
            if (heads[h].isByteCount) {
                size_t consumed = 0;
                while (consumed < heads[h].count) {
                    size_t before = p;
                    u32 v = 0;
                    if (!ReadVwi(d, end, p, v) || out.values.size() >= kMaxIndexValues || !out.values.Append(v)) {
                        return false;
                    }
                    consumed += p - before;
                }
            } else {
                size_t n = (size_t)heads[h].count * heads[h].perEntry;
                for (size_t k = 0; k < n; k++) {
                    u32 v = 0;
                    if (!ReadVwi(d, end, p, v) || out.values.size() >= kMaxIndexValues || !out.values.Append(v)) {
                        return false;
                    }
                }
            }
            tv.count = out.values.size() - tv.first;
            if (!out.tags.Append(tv)) {
                return false;
            }
        }
        entry.tagCount = out.tags.size() - entry.firstTag;
        if (!out.entries.Append(entry)) {
            return false;
        }
    }
    return true;
}

bool ParseIndex(const ByteSlice& header, const ByteSlice* data, size_t nData, const ByteSlice* cncx, size_t nCncx,
                Index& out) {
    const u8* d = header.data();
    size_t size = header.size();
    if (size < kIndexHeaderMinSize || !memeq(d, "INDX", 4)) {
        return false;
    }
    size_t hdrLen = UInt32BE(d + 4);
    if (hdrLen > size || size - hdrLen < 12 || !memeq(d + hdrLen, "TAGX", 4)) {
        return false;
    }
    size_t tagxLen = UInt32BE(d + hdrLen + 4);
    size_t cbCount = UInt32BE(d + hdrLen + 8);
    if (tagxLen < 12 || tagxLen > size - hdrLen || cbCount == 0 || cbCount > kMaxControlBytes) {
        return false;
    }
    size_t nTags = (tagxLen - 12) / 4;
    if (nTags > kMaxTagxTags) {
        return false;
    }
    IndexTag tagx[kMaxTagxTags];
    for (size_t i = 0; i < nTags; i++) {
        const u8* t = d + hdrLen + 12 + 4 * i;
        tagx[i] = IndexTag{t[0], t[1], t[2], t[3]};
    }
    for (size_t i = 0; i < nData; i++) {
        if (!ParseEntries(data[i], tagx, nTags, cbCount, out)) {
            return false;
        }
    }
    for (size_t i = 0; i < nCncx; i++) {
        ByteSlice copy = cncx[i].Clone();
        if (!cncx[i].empty() && copy.empty()) {
            return false;
        }
        if (!out.cncx.Append(copy)) {
            copy.Free();
            return false;
        }
    }
    return true;
}

bool AidFromSelector(const char* s, size_t len, str::Str& aid) {
    const char* end = s + len;
    const char* p = FindBytes(s, len, "@aid=", 5);
    if (!p || end - p < 7) {
        return false;
    }
    p += 5;
    char quote = *p++;
    if (quote != '\'' && quote != '"') {
        return false;
    }
    const char* q = p;
    while (q < end && *q != quote) {
        q++;
    }
    if (q == end || q == p || (size_t)(q - p) > kMaxAidLength) {
        return false;
    }
    return aid.Append(p, q - p);
}

// Sets *inside when the insert position is inside a tag: the nearest angle
// bracket before it is '<', or the nearest one after it is '>'. The bytes
// looked at are taken from budget; returns false when it runs out.
static bool InsideTag(const str::Str& html, size_t pos, size_t& budget, bool* inside) {
    const char* s = html.Get();
    size_t n = html.size();
    *inside = false;
    size_t steps = 0;
    for (size_t i = pos; i > 0 && steps < kMaxTagScan; i--) {
        char c = s[i - 1];
        steps++;
        if (c == '>') {
            break;
        }
        if (c == '<') {
            *inside = true;
            break;
        }
    }
    for (size_t i = pos, k = 0; !*inside && i < n && k < kMaxTagScan; i++, k++) {
        char c = s[i];
        steps++;
        if (c == '<') {
            break;
        }
        if (c == '>') {
            *inside = true;
        }
    }
    if (steps > budget) {
        return false;
    }
    budget -= steps;
    return true;
}

// Finds the end ('>') of the start tag that carries aid="X". The work is
// taken from budget; returns false when it runs out.
static bool FindAidTagEnd(const str::Str& html, const str::Str& aid, size_t& budget, size_t* tagEnd) {
    const char* s = html.Get();
    size_t n = html.size();
    size_t aidLen = aid.size();
    if (aidLen == 0 || n > budget) {
        return false;
    }
    budget -= n;
    for (size_t i = 0; i + 6 + aidLen < n; i++) {
        if (s[i] != 'a' || !str::EqN(s + i, "aid=", 4)) {
            continue;
        }
        char q = s[i + 4];
        if (q != '"' && q != '\'') {
            continue;
        }
        if (aidLen > budget) {
            return false;
        }
        budget -= aidLen;
        if (!memeq(s + i + 5, aid.Get(), aidLen) || s[i + 5 + aidLen] != q) {
            continue;
        }
        const char* gt = (const char*)memchr(s + i, '>', n - i);
        if (!gt) {
            return false;
        }
        *tagEnd = gt - s;
        return true;
    }
    return false;
}

static bool InsertBytes(str::Str& s, size_t at, const u8* data, size_t len) {
    size_t oldLen = s.size();
    if (at > oldLen || !s.Append(data, len)) {
        return false;
    }
    char* p = s.Get();
    memmove(p + at + len, p + at, oldLen - at);
    memcpy(p + at, data, len);
    return true;
}

bool BuildParts(const ByteSlice& flow, const Vec<Skeleton>& skeletons, const Vec<Fragment*>& fragments,
                Vec<Part*>& parts, Vec<int>& fragmentPart) {
    size_t size = flow.size();
    if (size > kMaxTextSize) {
        return false;
    }
    const u8* text = flow.data();
    // Bytes moved, scanned or compared while inserting fragments. Well-formed
    // books insert next to a tag near the end of the growing document and use
    // a small part of it.
    size_t budget = 64 * 1024 * 1024 + 4 * size;
    size_t nextFragment = 0;
    size_t prevEnd = 0;
    for (const Skeleton& sk : skeletons) {
        if (parts.size() >= kMaxParts || sk.pos < prevEnd || sk.pos > size || sk.len > size - sk.pos) {
            return false;
        }
        Part* part = new Part();
        if (!parts.Append(part)) {
            delete part;
            return false;
        }
        part->start = sk.pos;
        if (!part->html.Append(text + sk.pos, sk.len)) {
            return false;
        }
        size_t base = (size_t)sk.pos + sk.len;
        for (u32 k = 0; k < sk.fragmentCount; k++) {
            if (nextFragment >= fragments.size()) {
                return false;
            }
            const Fragment* f = fragments[nextFragment++];
            if (f->len > size - base || f->insertPos < sk.pos || !fragmentPart.Append((int)parts.size() - 1)) {
                return false;
            }
            size_t at = f->insertPos - sk.pos;
            bool inside = false;
            if (at <= part->html.size() && !InsideTag(part->html, at, budget, &inside)) {
                return false;
            }
            if (at > part->html.size() || inside) {
                // The recorded position is wrong; insert after the start tag
                // of the element the fragment belongs to.
                size_t tagEnd = 0;
                if (!FindAidTagEnd(part->html, f->aid, budget, &tagEnd)) {
                    return false;
                }
                at = tagEnd + 1;
            }
            size_t moved = part->html.size() - at;
            if (moved > budget) {
                return false;
            }
            budget -= moved;
            if (!InsertBytes(part->html, at, text + base, f->len)) {
                return false;
            }
            base += f->len;
        }
        part->end = (u32)base;
        prevEnd = base;
    }
    return true;
}

int FindPart(const Vec<Part*>& parts, u64 pos) {
    // the last part that starts at or before pos is the only one that can hold it
    size_t lo = 0;
    size_t hi = parts.size();
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (parts[mid]->start <= pos) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == 0 || pos >= parts[lo - 1]->end) {
        return -1;
    }
    return (int)(lo - 1);
}

static bool IsUrlEnd(char c) {
    return c == '"' || c == '\'' || c == ')' || c == '(' || c == '<' || c == '>' || c == ' ' || c == '\t' ||
           c == '\r' || c == '\n' || c == '\0';
}

// Parses base-32 digits up to the first ':' or '?' or the end.
static bool ParseNumberField(const char*& p, const char* end, u32& value) {
    const char* start = p;
    while (p < end && *p != ':' && *p != '?') {
        p++;
    }
    return ParseBase32(start, p - start, value);
}

// Parses the Kindle URL text s[0..e), which holds no terminator. The number
// fields end at the next ':', so the work is bounded by the distance to the
// next "kindle:" or to e.
static Url ParseUrlText(const char* s, const char* e) {
    Url url;
    url.len = e - s;
    const char* p = s;
    if (str::EqN(p, "kindle:embed:", 13) && e - p > 13) {
        p += 13;
        if (ParseNumberField(p, e, url.a) && (p == e || *p == '?')) {
            url.kind = UrlKind::Embed;
        }
    } else if (str::EqN(p, "kindle:flow:", 12) && e - p > 12) {
        p += 12;
        if (ParseNumberField(p, e, url.a) && (p == e || *p == '?')) {
            url.kind = UrlKind::Flow;
        }
    } else if (str::EqN(p, "kindle:pos:fid:", 15) && e - p > 15) {
        p += 15;
        if (ParseNumberField(p, e, url.a) && e - p > 5 && str::EqN(p, ":off:", 5)) {
            p += 5;
            if (ParseNumberField(p, e, url.b) && (p == e || *p == '?')) {
                url.kind = UrlKind::Pos;
            }
        }
    }
    return url;
}

Url ParseUrl(const char* s, const char* end) {
    const char* e = s;
    while (e < end && !IsUrlEnd(*e)) {
        e++;
    }
    return ParseUrlText(s, e);
}

// Skips a comment or a quoted string starting at s[i]; returns false if s[i] starts neither.
static bool SkipCommentOrString(const char* s, size_t len, size_t& i) {
    if (s[i] == '/' && i + 1 < len && s[i + 1] == '*') {
        const char* e = FindBytes(s + i + 2, len - i - 2, "*/", 2);
        i = e ? (e - s) + 2 : len;
        return true;
    }
    if (s[i] == '"' || s[i] == '\'') {
        char q = s[i++];
        while (i < len && s[i] != q && s[i] != '\n') {
            if (s[i] == '\\' && i + 1 < len) {
                i++;
            }
            i++;
        }
        if (i < len) {
            i++;
        }
        return true;
    }
    return false;
}

// True for a query the KF8 renderer applies unconditionally.
static bool MediaQueryApplies(const char* q, size_t len) {
    size_t i = 0;
    while (i <= len) {
        size_t start = i;
        while (i < len && q[i] != ',') {
            i++;
        }
        size_t a = start, b = i;
        while (a < b && IsSpace(q[a])) {
            a++;
        }
        while (b > a && IsSpace(q[b - 1])) {
            b--;
        }
        size_t n = b - a;
        const char* item = q + a;
        if (n >= 5 && str::EqNI(item, "only", 4) && IsSpace(item[4])) {
            item += 5;
            n -= 5;
            while (n > 0 && IsSpace(*item)) {
                item++;
                n--;
            }
        }
        if ((n == 3 && str::EqNI(item, "all", 3)) || (n == 6 && str::EqNI(item, "screen", 6)) ||
            (n == 8 && str::EqNI(item, "amzn-kf8", 8))) {
            return true;
        }
        i++;
    }
    return false;
}

static void UnwrapMedia(const char* css, size_t len, str::Str& out, int depth) {
    size_t i = 0;
    size_t copied = 0;
    while (i < len) {
        if (SkipCommentOrString(css, len, i)) {
            continue;
        }
        if (css[i] != '@' || len - i < 6 || !str::EqNI(css + i + 1, "media", 5)) {
            i++;
            continue;
        }
        out.Append(css + copied, i - copied);
        size_t q = i + 6;
        size_t open = q;
        while (open < len && css[open] != '{' && css[open] != ';') {
            open++;
        }
        if (open >= len || css[open] == ';') {
            // not a block; drop the statement
            i = open < len ? open + 1 : len;
            copied = i;
            continue;
        }
        bool keep = MediaQueryApplies(css + q, open - q);
        size_t j = open + 1;
        int level = 1;
        while (j < len && level > 0) {
            if (SkipCommentOrString(css, len, j)) {
                continue;
            }
            if (css[j] == '{') {
                level++;
            } else if (css[j] == '}') {
                level--;
            }
            j++;
        }
        size_t innerEnd = level == 0 ? j - 1 : len;
        if (keep) {
            if (depth < kMaxMediaDepth) {
                UnwrapMedia(css + open + 1, innerEnd - open - 1, out, depth + 1);
            }
            out.AppendChar('\n');
        }
        i = j;
        copied = i;
    }
    out.Append(css + copied, len - copied);
}

void UnwrapMediaBlocks(const char* css, size_t len, str::Str& out) {
    UnwrapMedia(css, len, out, 0);
}

// Appends n bytes unless out would grow past maxOut.
static bool AppendWithin(str::Str& out, const char* s, size_t n, size_t maxOut) {
    return out.size() <= maxOut && n <= maxOut - out.size() && out.Append(s, n);
}

bool ReplaceUrls(const char* s, size_t len, UrlMapper* mapper, str::Str& out, size_t maxOut) {
    size_t i = 0;
    size_t copied = 0;
    // The URL text runs to the first terminator. After a "kindle:" that is not
    // a URL the search goes on inside that text, so the terminator found last
    // is reused there instead of being searched for again (as ParseUrl would).
    size_t urlEnd = 0;
    while (i < len) {
        const char* k = FindBytes(s + i, len - i, "kindle:", 7);
        if (!k) {
            break;
        }
        size_t at = k - s;
        if (urlEnd <= at) {
            urlEnd = at;
            while (urlEnd < len && !IsUrlEnd(s[urlEnd])) {
                urlEnd++;
            }
        }
        Url url = ParseUrlText(s + at, s + urlEnd);
        if (url.kind == UrlKind::None) {
            i = at + 7;
            continue;
        }
        if (!AppendWithin(out, s + copied, at - copied, maxOut)) {
            return false;
        }
        if (!mapper->Map(url, out) && !out.Append(s + at, url.len)) {
            return false;
        }
        if (out.size() > maxOut) {
            return false;
        }
        i = at + url.len;
        copied = i;
    }
    return AppendWithin(out, s + copied, len - copied, maxOut);
}

static bool IsStartTag(const char* s, size_t len, size_t i) {
    if (i + 1 >= len || s[i] != '<') {
        return false;
    }
    char c = s[i + 1];
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// Finds the '>' that ends the tag starting at s[start], skipping quoted
// attribute values.
static bool FindTagEnd(const char* s, size_t len, size_t start, size_t* end) {
    size_t limit = len - start > kMaxTagScan ? start + kMaxTagScan : len;
    for (size_t i = start + 1; i < limit; i++) {
        char c = s[i];
        if (c == '>') {
            *end = i;
            return true;
        }
        if (c == '=') {
            size_t j = i + 1;
            while (j < limit && IsSpace(s[j])) {
                j++;
            }
            if (j < limit && (s[j] == '"' || s[j] == '\'')) {
                const char* q = (const char*)memchr(s + j + 1, s[j], limit - j - 1);
                if (!q) {
                    return false;
                }
                i = q - s;
            }
        }
    }
    return false;
}

// Finds an attribute of the start tag s[start..end] (end is the '>').
static bool FindAttribute(const char* s, size_t start, size_t end, const char* name, size_t nameLen, size_t* valStart,
                          size_t* valLen) {
    size_t i = start + 1;
    while (i < end && !IsSpace(s[i]) && s[i] != '/') {
        i++;
    }
    while (i < end) {
        while (i < end && (IsSpace(s[i]) || s[i] == '/')) {
            i++;
        }
        size_t a = i;
        while (i < end && !IsSpace(s[i]) && s[i] != '=' && s[i] != '/') {
            i++;
        }
        size_t aLen = i - a;
        while (i < end && IsSpace(s[i])) {
            i++;
        }
        size_t vs = i;
        size_t vl = 0;
        if (i < end && s[i] == '=') {
            i++;
            while (i < end && IsSpace(s[i])) {
                i++;
            }
            if (i < end && (s[i] == '"' || s[i] == '\'')) {
                char q = s[i++];
                vs = i;
                while (i < end && s[i] != q) {
                    i++;
                }
                vl = i - vs;
                if (i < end) {
                    i++;
                }
            } else {
                vs = i;
                while (i < end && !IsSpace(s[i])) {
                    i++;
                }
                vl = i - vs;
            }
        }
        if (i == a) {
            i++;
            continue;
        }
        if (aLen == nameLen && str::EqNI(s + a, name, nameLen)) {
            *valStart = vs;
            *valLen = vl;
            return true;
        }
    }
    return false;
}

// Ids are copied into attributes and URLs, so only plain values are used.
static bool IsPlainId(const char* s, size_t len) {
    if (len == 0 || len > 256) {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        u8 c = (u8)s[i];
        if (c <= ' ' || c == '"' || c == '\'' || c == '<' || c == '>' || c == '&' || c == '#' || c == '%') {
            return false;
        }
    }
    return true;
}

// Returns the end of the content of the <style> element whose start tag ends
// before s[i].
static size_t StyleContentEnd(const char* s, size_t len, size_t i) {
    const char* close = FindBytesI(s + i, len - i, "</style", 7);
    return close ? close - s : len;
}

bool FindIdAnchors(const char* s, size_t len, Vec<IdAnchor>& anchors, size_t maxAnchors) {
    if (len > 0xFFFFFFFF) {
        return false;
    }
    // The same reading of the markup as in RewriteMarkup: comments and CDATA
    // sections are skipped, style sheets are not markup, and an unterminated
    // tag ends the markup.
    size_t i = 0;
    while (i < len) {
        const char* lt = (const char*)memchr(s + i, '<', len - i);
        if (!lt) {
            break;
        }
        i = lt - s;
        if (len - i >= 4 && memeq(s + i, "<!--", 4)) {
            const char* e = FindBytes(s + i + 4, len - i - 4, "-->", 3);
            i = e ? (e - s) + 3 : len;
            continue;
        }
        if (len - i >= 9 && memeq(s + i, "<![CDATA[", 9)) {
            const char* e = FindBytes(s + i + 9, len - i - 9, "]]>", 3);
            i = e ? (e - s) + 3 : len;
            continue;
        }
        if (!IsStartTag(s, len, i)) {
            i++;
            continue;
        }
        size_t tagEnd = 0;
        if (!FindTagEnd(s, len, i, &tagEnd)) {
            break;
        }
        size_t vs = 0;
        size_t vl = 0;
        u16 flags = 0;
        if (!FindAttribute(s, i, tagEnd, "id", 2, &vs, &vl) || !IsPlainId(s + vs, vl)) {
            flags = kAidAnchor;
            if (!FindAttribute(s, i, tagEnd, "aid", 3, &vs, &vl) || !IsPlainId(s + vs, vl)) {
                vl = 0;
            }
        }
        if (vl > 0) {
            // tagEnd - i < kMaxTagScan and vl <= 256, so the fields fit
            IdAnchor a;
            a.tag = (u32)i;
            a.value = (u16)(vs - i);
            a.len = (u16)vl | flags;
            if (anchors.size() >= maxAnchors || !anchors.Append(a)) {
                return false;
            }
        }
        size_t nameEnd = i + 1;
        while (nameEnd < tagEnd && !IsSpace(s[nameEnd]) && s[nameEnd] != '/') {
            nameEnd++;
        }
        bool isStyle = nameEnd - i - 1 == 5 && str::EqNI(s + i + 1, "style", 5);
        bool selfClosing = s[tagEnd - 1] == '/';
        i = tagEnd + 1;
        if (isStyle && !selfClosing) {
            i = StyleContentEnd(s, len, i);
        }
    }
    return true;
}

bool AnchorId(const char* s, const Vec<IdAnchor>& anchors, size_t off, str::Str& id) {
    // the last anchor at or before off
    size_t lo = 0;
    size_t hi = anchors.size();
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (anchors[mid].tag <= off) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == 0) {
        return false;
    }
    const IdAnchor& a = anchors[lo - 1];
    if (off - a.tag > kMaxTagScan) {
        return false;
    }
    const char* v = s + a.tag + a.value;
    size_t n = a.len & ~kAidAnchor;
    if (a.len & kAidAnchor) {
        return id.Append("aid-") && id.Append(v, n);
    }
    return id.Append(v, n);
}

bool TargetId(const char* s, size_t len, size_t off, str::Str& id) {
    if (off > len) {
        return false;
    }
    Vec<IdAnchor> anchors;
    return FindIdAnchors(s, len, anchors, (size_t)-1) && AnchorId(s, anchors, off, id);
}

bool RewriteMarkup(const char* s, size_t len, const char* viewport, str::Str& out, size_t maxOut) {
    bool needViewport = viewport && !FindBytesI(s, len, "name=\"viewport\"", 15);
    size_t i = 0;
    size_t copied = 0;
    while (i < len) {
        if (out.size() > maxOut) {
            return false;
        }
        const char* lt = (const char*)memchr(s + i, '<', len - i);
        if (!lt) {
            break;
        }
        i = lt - s;
        if (len - i >= 4 && memeq(s + i, "<!--", 4)) {
            const char* e = FindBytes(s + i + 4, len - i - 4, "-->", 3);
            i = e ? (e - s) + 3 : len;
            continue;
        }
        if (len - i >= 9 && memeq(s + i, "<![CDATA[", 9)) {
            const char* e = FindBytes(s + i + 9, len - i - 9, "]]>", 3);
            i = e ? (e - s) + 3 : len;
            continue;
        }
        if (!IsStartTag(s, len, i)) {
            i++;
            continue;
        }
        size_t tagEnd = 0;
        if (!FindTagEnd(s, len, i, &tagEnd)) {
            break;
        }
        size_t nameEnd = i + 1;
        while (nameEnd < tagEnd && !IsSpace(s[nameEnd]) && s[nameEnd] != '/') {
            nameEnd++;
        }
        const char* name = s + i + 1;
        size_t nameLen = nameEnd - i - 1;
        size_t vs = 0;
        size_t vl = 0;
        if (!FindAttribute(s, i, tagEnd, "id", 2, &vs, &vl) && FindAttribute(s, i, tagEnd, "aid", 3, &vs, &vl) &&
            IsPlainId(s + vs, vl)) {
            if (!AppendWithin(out, s + copied, nameEnd - copied, maxOut) || !out.Append(" id=\"aid-") ||
                !out.Append(s + vs, vl) || !out.AppendChar('"')) {
                return false;
            }
            copied = nameEnd;
        }
        bool selfClosing = s[tagEnd - 1] == '/';
        i = tagEnd + 1;
        if (selfClosing) {
            continue;
        }
        if (needViewport && nameLen == 4 && str::EqNI(name, "head", 4)) {
            if (!AppendWithin(out, s + copied, i - copied, maxOut) ||
                !out.Append("<meta name=\"viewport\" content=\"") || !out.Append(viewport) || !out.Append("\"/>")) {
                return false;
            }
            copied = i;
            needViewport = false;
        } else if (nameLen == 5 && str::EqNI(name, "style", 5)) {
            size_t contentEnd = StyleContentEnd(s, len, i);
            // the unwrapped style sheet is no longer than its source
            if (!AppendWithin(out, s + copied, i - copied, maxOut) || contentEnd - i > maxOut - out.size()) {
                return false;
            }
            UnwrapMediaBlocks(s + i, contentEnd - i, out);
            copied = contentEnd;
            i = contentEnd;
        }
    }
    return AppendWithin(out, s + copied, len - copied, maxOut);
}

} // namespace kf8
