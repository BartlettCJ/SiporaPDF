/* SiporaPDF copies of a document: views with their own place. License: GPLv3. */
#pragma once

// A document open in more than one window at once keeps each view as a copy
// with its own place (FileStates -> Copies). Without entries a document has
// one copy, with id 0, whose place is the FileState's own. With entries, they
// hold every copy, the most recently read first, and the FileState's own place
// fields equal the first entry's. Needs Settings.h.

// a view linked to no copy (it gets an entry of its own when it records its place)
constexpr int kDocCopyNone = -1;
// a view opened the usual way: it links to the most recently read copy
constexpr int kDocCopyAuto = -2;
// at most this many copies per document; beyond that the least recently read is dropped
constexpr int kMaxDocCopies = 4;
// DocCopyToDrop: no copy may be dropped
constexpr int kNoDocCopyToDrop = -2;

inline int DocCopyCount(const FileState* fs) {
    int n = fs->copies ? fs->copies->Size() : 0;
    return n > 0 ? n : 1;
}

// id of the i-th copy, the most recently read first
inline int DocCopyIdAt(const FileState* fs, int i) {
    if (!fs->copies || fs->copies->Size() == 0) {
        return 0;
    }
    return fs->copies->at(i)->id;
}

inline int FindDocCopyIdx(const FileState* fs, int id) {
    if (!fs->copies) {
        return -1;
    }
    for (int i = 0; i < fs->copies->Size(); i++) {
        if (fs->copies->at(i)->id == id) {
            return i;
        }
    }
    return -1;
}

inline DocCopy* FindDocCopy(const FileState* fs, int id) {
    int idx = FindDocCopyIdx(fs, id);
    return idx < 0 ? nullptr : fs->copies->at(idx);
}

inline bool HasDocCopy(const FileState* fs, int id) {
    if (!fs->copies || fs->copies->Size() == 0) {
        return id == 0;
    }
    return FindDocCopyIdx(fs, id) >= 0;
}

// a new id, larger than every id in use
inline int NewDocCopyId(const FileState* fs) {
    int maxId = 0;
    if (fs->copies) {
        for (DocCopy* c : *fs->copies) {
            maxId = std::max(maxId, c->id);
        }
    }
    return maxId + 1;
}

// The copy a newly opened view links to. `wanted` is a copy id or kDocCopyAuto
// (the most recently read copy); `taken` holds the copies other open views are
// linked to. A copy another view already shows is not shared: the new view is
// then unlinked and becomes a copy of its own. An id that no longer exists
// (dropped, or removed by an older version rewriting the settings) falls back
// to the most recently read copy.
inline int ChooseDocCopyLink(const FileState* fs, int wanted, const Vec<int>& taken) {
    if (wanted == kDocCopyNone) {
        return kDocCopyNone;
    }
    if (wanted != kDocCopyAuto && HasDocCopy(fs, wanted)) {
        return taken.Contains(wanted) ? kDocCopyNone : wanted;
    }
    int recent = DocCopyIdAt(fs, 0);
    return taken.Contains(recent) ? kDocCopyNone : recent;
}

// Index of the entry to drop before a view last used at `useStamp` gets a copy of
// its own, or -1 if there is room: the least recently read copy (the last entry),
// if the view was used after that copy was recorded, else kNoDocCopyToDrop (the
// view is the least recently read and gets no copy).
inline int DocCopyToDrop(const FileState* fs, u64 useStamp) {
    int n = fs->copies ? fs->copies->Size() : 0;
    if (n < kMaxDocCopies) {
        return -1;
    }
    return useStamp > fs->copies->at(n - 1)->lastUse ? n - 1 : kNoDocCopyToDrop;
}

// Index of an entry a settings file should not have held (a negative or
// repeated id, or one beyond kMaxDocCopies), or -1.
inline int InvalidDocCopyIdx(const FileState* fs) {
    int n = fs->copies ? fs->copies->Size() : 0;
    for (int i = 0; i < n; i++) {
        int id = fs->copies->at(i)->id;
        if (id < 0 || i >= kMaxDocCopies) {
            return i;
        }
        for (int j = 0; j < i; j++) {
            if (fs->copies->at(j)->id == id) {
                return i;
            }
        }
    }
    return -1;
}

// Keeps the entries in the order they were last read after copy `id` recorded
// its view: first if `toFront` (its view also wrote the FileState's place), else
// after the copies recorded by views used later (DocCopy::lastUse). A copy not
// recorded by a view used since startup keeps its place.
inline void OrderDocCopyByUse(FileState* fs, int id, bool toFront) {
    int idx = FindDocCopyIdx(fs, id);
    if (idx < 0) {
        return;
    }
    DocCopy* c = fs->copies->at(idx);
    if (!toFront && c->lastUse == 0) {
        return;
    }
    fs->copies->RemoveAt(idx);
    int pos = 0;
    if (!toFront) {
        while (pos < fs->copies->Size() && fs->copies->at(pos)->lastUse > c->lastUse) {
            pos++;
        }
    }
    fs->copies->InsertAt(pos, c);
}

inline void CopyPlaceToDocCopy(const FileState* from, DocCopy* to) {
    str::ReplaceWithCopy(&to->displayMode, from->displayMode);
    to->scrollPos = from->scrollPos;
    to->pageNo = from->pageNo;
    str::ReplaceWithCopy(&to->zoom, from->zoom);
    to->rotation = from->rotation;
    to->displayR2L = from->displayR2L;
}

inline void CopyPlaceFromDocCopy(const DocCopy* from, FileState* to) {
    str::ReplaceWithCopy(&to->displayMode, from->displayMode);
    to->scrollPos = from->scrollPos;
    to->pageNo = from->pageNo;
    str::ReplaceWithCopy(&to->zoom, from->zoom);
    to->rotation = from->rotation;
    to->displayR2L = from->displayR2L;
}

// --- start page tiles: one per copy; a pin and an order belong to a tile

// true if the copy's tile is pinned (FileStates -> IsPinned without entries)
inline bool IsDocCopyPinned(const FileState* fs, int id) {
    if (!fs->copies || fs->copies->Size() == 0) {
        return fs->isPinned;
    }
    DocCopy* c = FindDocCopy(fs, id);
    return c && c->isPinned;
}

// the position the copy's tile was given by dragging, 0 for none
inline int DocCopyTileOrder(const FileState* fs, int id) {
    if (!fs->copies || fs->copies->Size() == 0) {
        return fs->tileOrder;
    }
    DocCopy* c = FindDocCopy(fs, id);
    return c ? c->tileOrder : 0;
}

// With entries, the document counts as pinned while any of its tiles is (older
// versions and the history limits only read FileStates -> IsPinned).
inline void SyncDocPinFromCopies(FileState* fs) {
    if (!fs->copies || fs->copies->Size() == 0) {
        return;
    }
    bool any = false;
    for (DocCopy* c : *fs->copies) {
        any = any || c->isPinned;
    }
    fs->isPinned = any;
}

inline void SetDocCopyPinned(FileState* fs, int id, bool pinned) {
    if (!fs->copies || fs->copies->Size() == 0) {
        fs->isPinned = pinned;
        return;
    }
    DocCopy* c = FindDocCopy(fs, id);
    if (c) {
        c->isPinned = pinned;
    }
    SyncDocPinFromCopies(fs);
}

inline void SetDocCopyTileOrder(FileState* fs, int id, int order) {
    if (!fs->copies || fs->copies->Size() == 0) {
        fs->tileOrder = order;
        return;
    }
    DocCopy* c = FindDocCopy(fs, id);
    if (c) {
        c->tileOrder = order;
    }
}

// After loading: a file rewritten by an older version keeps the document's pin
// but not those of its copies; a pinned document then has all its tiles pinned.
inline void ReconcileDocCopyPins(FileState* fs) {
    if (!fs->copies || fs->copies->Size() == 0) {
        return;
    }
    bool any = false;
    for (DocCopy* c : *fs->copies) {
        any = any || c->isPinned;
    }
    if (any != fs->isPinned) {
        for (DocCopy* c : *fs->copies) {
            c->isPinned = fs->isPinned;
        }
    }
}
