/* SiporaPDF start page: tile order and grid arithmetic. License: GPLv3. */
#pragma once

// The start page shows one tile per copy of a document (SiporaDocCopies.h) in
// three groups: pinned tiles, then frequently opened documents, then the rest,
// most recently opened first. Dragging a tile gives it a position (an order)
// within its group; tiles without one are placed automatically. Needs BaseUtil.h.

// a document joins the frequent group with at least this score (its open
// count, halved once per week that passes)
constexpr int kHomeFrequentMinScore = 3;
// at most this many documents in the frequent group
constexpr int kHomeFrequentMaxDocs = 5;

struct HomeTile {
    // position of the document in the history, 0 for the most recently opened
    int doc = 0;
    // the copy of the document the tile shows
    int copyId = 0;
    bool pinned = false;
    // position given by dragging, from 1, within the tile's group; 0 if none
    int order = 0;
    // the document's open count
    int score = 0;
    // file name, for sorting pinned tiles without an order
    const char* name = nullptr;
};

namespace homeorder {

// appends the tiles of `tiles` listed in `idx` to `out`, a document's tiles together
// in the order of their copy ids, documents in the order they first appear in `idx`
inline void AppendByDoc(const Vec<HomeTile>& tiles, const Vec<int>& idx, Vec<int>& out) {
    Vec<bool> done;
    for (int i = 0; i < idx.Size(); i++) {
        done.Append(false);
    }
    for (int i = 0; i < idx.Size(); i++) {
        if (done[i]) {
            continue;
        }
        int doc = tiles[idx[i]].doc;
        // this document's tiles, by copy id
        while (true) {
            int best = -1;
            for (int j = i; j < idx.Size(); j++) {
                if (!done[j] && tiles[idx[j]].doc == doc &&
                    (best < 0 || tiles[idx[j]].copyId < tiles[idx[best]].copyId)) {
                    best = j;
                }
            }
            if (best < 0) {
                break;
            }
            done[best] = true;
            out.Append(idx[best]);
        }
    }
}

inline bool PinnedNameBefore(const HomeTile& a, const HomeTile& b) {
    int cmp = str::CmpNatural(a.name ? a.name : "", b.name ? b.name : "");
    if (cmp != 0) {
        return cmp < 0;
    }
    return a.doc < b.doc;
}

inline bool ScoreBefore(const HomeTile& a, const HomeTile& b) {
    if (a.score != b.score) {
        return a.score > b.score;
    }
    return a.doc < b.doc;
}

// insertion sort of `idx` by `before` (lists are short; keeps equal items in place)
template <typename Before>
inline void SortIdx(const Vec<HomeTile>& tiles, Vec<int>& idx, Before before) {
    for (int i = 1; i < idx.Size(); i++) {
        int v = idx[i];
        int j = i;
        while (j > 0 && before(tiles[v], tiles[idx[j - 1]])) {
            idx[j] = idx[j - 1];
            j--;
        }
        idx[j] = v;
    }
}

// one of the documents' representative tile (the first in `idx` of each document)
inline void FirstTileOfEachDoc(const Vec<HomeTile>& tiles, const Vec<int>& idx, Vec<int>& firsts) {
    for (int i : idx) {
        bool seen = false;
        for (int f : firsts) {
            if (tiles[f].doc == tiles[i].doc) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            firsts.Append(i);
        }
    }
}

// The automatic order of tiles without an order. Pinned: by file name. Unpinned:
// the frequent group (or, with `byFrequency`, every document by score), then the
// rest, most recently opened first.
inline void AutoOrder(const Vec<HomeTile>& tiles, const Vec<int>& idx, bool pinned, bool byFrequency, Vec<int>& out) {
    Vec<int> docs;
    FirstTileOfEachDoc(tiles, idx, docs);
    if (pinned) {
        SortIdx(tiles, docs, PinnedNameBefore);
    } else {
        // most recently opened first
        SortIdx(tiles, docs, [](const HomeTile& a, const HomeTile& b) { return a.doc < b.doc; });
        Vec<int> frequent;
        for (int d : docs) {
            if (byFrequency || tiles[d].score >= kHomeFrequentMinScore) {
                frequent.Append(d);
            }
        }
        SortIdx(tiles, frequent, ScoreBefore);
        if (!byFrequency && frequent.Size() > kHomeFrequentMaxDocs) {
            frequent.RemoveAt(kHomeFrequentMaxDocs, frequent.Size() - kHomeFrequentMaxDocs);
        }
        Vec<int> rest;
        for (int d : frequent) {
            rest.Append(d);
        }
        for (int d : docs) {
            if (!frequent.Contains(d)) {
                rest.Append(d);
            }
        }
        docs = rest;
    }
    // expand each document to its tiles
    Vec<int> all;
    for (int d : docs) {
        for (int i : idx) {
            if (tiles[i].doc == tiles[d].doc) {
                all.Append(i);
            }
        }
    }
    AppendByDoc(tiles, all, out);
}

// One group in display order: tiles with an order (each followed by the tiles of
// its document that have none), and the other tiles in the automatic order,
// before them (unpinned) or after them (pinned).
inline void OrderGroup(const Vec<HomeTile>& tiles, bool pinned, bool byFrequency, Vec<int>& out) {
    Vec<int> ranked;
    Vec<int> attached;
    Vec<int> free;
    for (int i = 0; i < tiles.Size(); i++) {
        if (tiles[i].pinned != pinned) {
            continue;
        }
        if (tiles[i].order > 0) {
            ranked.Append(i);
        }
    }
    for (int i = 0; i < tiles.Size(); i++) {
        if (tiles[i].pinned != pinned || tiles[i].order > 0) {
            continue;
        }
        bool hasRankedSibling = false;
        for (int r : ranked) {
            if (tiles[r].doc == tiles[i].doc) {
                hasRankedSibling = true;
                break;
            }
        }
        if (hasRankedSibling) {
            attached.Append(i);
        } else {
            free.Append(i);
        }
    }
    SortIdx(tiles, ranked, [](const HomeTile& a, const HomeTile& b) {
        if (a.order != b.order) {
            return a.order < b.order;
        }
        if (a.doc != b.doc) {
            return a.doc < b.doc;
        }
        return a.copyId < b.copyId;
    });
    Vec<int> rankedOut;
    for (int k = 0; k < ranked.Size(); k++) {
        int r = ranked[k];
        rankedOut.Append(r);
        // the last tile with an order of its document takes the tiles without one
        bool last = true;
        for (int m = k + 1; m < ranked.Size(); m++) {
            if (tiles[ranked[m]].doc == tiles[r].doc) {
                last = false;
                break;
            }
        }
        if (!last) {
            continue;
        }
        Vec<int> mine;
        for (int a : attached) {
            if (tiles[a].doc == tiles[r].doc) {
                mine.Append(a);
            }
        }
        SortIdx(tiles, mine, [](const HomeTile& x, const HomeTile& y) { return x.copyId < y.copyId; });
        for (int a : mine) {
            rankedOut.Append(a);
        }
    }
    Vec<int> autoOut;
    AutoOrder(tiles, free, pinned, byFrequency, autoOut);
    Vec<int>& first = pinned ? rankedOut : autoOut;
    Vec<int>& second = pinned ? autoOut : rankedOut;
    for (int i : first) {
        out.Append(i);
    }
    for (int i : second) {
        out.Append(i);
    }
}

} // namespace homeorder

// Sets `out` to the indexes of `tiles` in display order: the pinned group, then
// the unpinned group.
inline void OrderHomeTiles(const Vec<HomeTile>& tiles, bool byFrequency, Vec<int>& out) {
    out.Reset();
    homeorder::OrderGroup(tiles, true, byFrequency, out);
    homeorder::OrderGroup(tiles, false, byFrequency, out);
}

// true if the tiles have the automatic order (no tile has an order)
inline bool HomeOrderIsAutomatic(const Vec<HomeTile>& tiles) {
    for (const HomeTile& t : tiles) {
        if (t.order > 0) {
            return false;
        }
    }
    return true;
}

// Whether a tile dropped at position `slot` of the other tiles' display order is
// pinned: positions next to a pinned tile pin it (before any pinned tile, between
// two, or right after the last; the pinned tiles come first). A pinned tile
// dropped at the front stays pinned even when it is the only one.
inline bool HomeDropPins(int pinnedOthers, bool wasPinned, int slot) {
    return slot <= pinnedOthers && (pinnedOthers > 0 || wasPinned);
}

// Drops tiles[dragged] at position `slot` of `others` (the display order of the
// other tiles): sets its pin, and gives every tile of the group it joins its new
// position. The other group keeps its orders.
inline void ApplyHomeDrop(Vec<HomeTile>& tiles, const Vec<int>& others, int dragged, int slot) {
    int pinnedOthers = 0;
    for (int i : others) {
        if (tiles[i].pinned) {
            pinnedOthers++;
        }
    }
    slot = std::max(0, std::min(slot, others.Size()));
    bool pins = HomeDropPins(pinnedOthers, tiles[dragged].pinned, slot);
    tiles[dragged].pinned = pins;
    Vec<int> order;
    for (int i = 0; i < others.Size(); i++) {
        if (i == slot) {
            order.Append(dragged);
        }
        order.Append(others[i]);
    }
    if (slot == others.Size()) {
        order.Append(dragged);
    }
    int pos = 1;
    for (int i : order) {
        if (tiles[i].pinned == pins) {
            tiles[i].order = pos++;
        }
    }
}

// --- grid arithmetic (all sizes in pixels at the page's scale)

// start with at most this many columns, widening only when rows run out
constexpr int kHomeStartCols = 5;

struct HomeGridMetrics {
    int clientDx = 0;
    int clientDy = 0;
    // top of the first row of tiles
    int gridTop = 0;
    int marginLeft = 0;
    int marginRight = 0;
    int marginBottom = 0;
    // a tile's picture area, and the gaps between tiles (the vertical gap holds the label)
    int tileDx = 0;
    int tileDy = 0;
    int spaceX = 0;
    int spaceY = 0;
};

struct HomeGrid {
    int cols = 0;
    int rows = 0;
    // number of tiles shown (the first ones in display order)
    int shown = 0;
    // left edge of the first column
    int x = 0;
};

inline int HomeColsThatFit(const HomeGridMetrics& m) {
    int n = (m.clientDx - m.marginLeft - m.marginRight + m.spaceX) / (m.tileDx + m.spaceX);
    return std::max(1, n);
}

inline int HomeRowsThatFit(const HomeGridMetrics& m) {
    int n = (m.clientDy - m.gridTop - m.marginBottom + m.spaceY) / (m.tileDy + m.spaceY);
    return std::max(0, n);
}

// Lays out `nTiles` tiles: up to kHomeStartCols columns, centred; when they need
// more rows than fit, the columns widen up to the window's width; tiles beyond
// that are not shown.
inline HomeGrid LayoutHomeGrid(const HomeGridMetrics& m, int nTiles) {
    HomeGrid g;
    int colsFit = HomeColsThatFit(m);
    int rowsFit = HomeRowsThatFit(m);
    g.cols = std::min(kHomeStartCols, colsFit);
    if (rowsFit > 0 && nTiles > g.cols * rowsFit) {
        int need = (nTiles + rowsFit - 1) / rowsFit;
        g.cols = std::min(colsFit, need);
    }
    if (rowsFit > 0 && nTiles > 0) {
        g.rows = std::min(rowsFit, (nTiles + g.cols - 1) / g.cols);
    }
    g.shown = std::min(nTiles, g.cols * g.rows);
    int gridDx = g.cols * m.tileDx + (g.cols - 1) * m.spaceX;
    g.x = m.marginLeft + (m.clientDx - gridDx - m.marginLeft - m.marginRight) / 2;
    return g;
}

// the layout constants at 100%, shared by the start page and the history cap
constexpr int kHomeTileDx = 212;
constexpr int kHomeTileDy = 150;
constexpr int kHomeMarginLeft = 40;
constexpr int kHomeMarginRight = 40;
constexpr int kHomeMarginTop = 50;
constexpr int kHomeMarginBottom = 40;
constexpr int kHomeSpaceX = 38;
constexpr int kHomeSpaceY = 58;

inline HomeGridMetrics HomeGridMetricsAt100(int clientDx, int clientDy) {
    HomeGridMetrics m;
    m.clientDx = clientDx;
    m.clientDy = clientDy;
    m.gridTop = kHomeMarginTop;
    m.marginLeft = kHomeMarginLeft;
    m.marginRight = kHomeMarginRight;
    m.marginBottom = kHomeMarginBottom;
    m.tileDx = kHomeTileDx;
    m.tileDy = kHomeTileDy;
    m.spaceX = kHomeSpaceX;
    m.spaceY = kHomeSpaceY;
    return m;
}

// The most documents the history keeps (not counting pinned ones): 1.5 times the
// tiles that fit on an 8K screen (7680 x 4320) at 100%.
inline int HomeHistoryCap() {
    HomeGridMetrics m = HomeGridMetricsAt100(7680, 4320);
    int fit = HomeColsThatFit(m) * HomeRowsThatFit(m);
    return fit * 3 / 2;
}

// --- tile shadows

// A tile's shadow is drawn in layers around the tile, from `off` - `blur` to `off` +
// `blur` pixels beyond its edges, with corners of `corner` pixels diameter. Along
// each straight side every layer is the same, so the shadow is rendered once around
// a small square page, as a square sprite, and put together for any tile in nine
// pieces (HomeShadowSlices).
struct HomeShadowSprite {
    // the small page's size, the sprite's, and the page's top left corner in the sprite
    int page = 0;
    int size = 0;
    int origin = 0;
    // the corner pieces are this many pixels square; the sprite's rows and columns
    // between them are all alike
    int edge = 0;
};

inline HomeShadowSprite HomeShadowSpriteGeometry(int off, int blur, int corner) {
    HomeShadowSprite s;
    // just larger than the corners, which leaves a straight part on each side
    s.page = corner + 4;
    // the layers' reach, and a pixel more for antialiasing
    s.origin = blur - off + 1;
    s.size = s.page + 2 * blur + 2;
    // the layers' corners end corner / 2 pixels past the page's edge plus `off`
    s.edge = s.origin + off + (corner + 1) / 2 + 1;
    return s;
}

// Where a tile's shadow goes: the bounds of the sprite's pixels for a tile at `tile`.
inline Rect HomeShadowBounds(const HomeShadowSprite& s, Rect tile) {
    int grow = s.size - s.page;
    return Rect(tile.x - s.origin, tile.y - s.origin, tile.dx + grow, tile.dy + grow);
}

// The nine pieces, row by row: from `src` in the sprite to `dst` in the shadow's
// bounds `target`. Corners are copied as they are, sides and middle stretched from
// the sprite's middle. Returns false if `target` is too small for the corners.
inline bool HomeShadowSlices(const HomeShadowSprite& s, Rect target, Rect src[9], Rect dst[9]) {
    int mid = s.size - 2 * s.edge;
    if (s.edge < 1 || mid < 1 || target.dx < 2 * s.edge || target.dy < 2 * s.edge) {
        return false;
    }
    int srcPos[3] = {0, s.edge, s.size - s.edge};
    int srcLen[3] = {s.edge, mid, s.edge};
    int dstX[3] = {target.x, target.x + s.edge, target.x + target.dx - s.edge};
    int dstDx[3] = {s.edge, target.dx - 2 * s.edge, s.edge};
    int dstY[3] = {target.y, target.y + s.edge, target.y + target.dy - s.edge};
    int dstDy[3] = {s.edge, target.dy - 2 * s.edge, s.edge};
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            src[row * 3 + col] = Rect(srcPos[col], srcPos[row], srcLen[col], srcLen[row]);
            dst[row * 3 + col] = Rect(dstX[col], dstY[row], dstDx[col], dstDy[row]);
        }
    }
    return true;
}
