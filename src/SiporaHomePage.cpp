/* SiporaPDF start page: tile order, pins and dragging. License: GPLv3. */

#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"
#include "utils/WinUtil.h"

#include "wingui/UIModels.h"

#include "Settings.h"
#include "GlobalPrefs.h"
#include "FileHistory.h"
#include "AppSettings.h"
#include "MainWindow.h"
#include "Canvas.h"
#include "SiporaDocCopies.h"
#include "SiporaHomeOrder.h"
#include "SiporaHomePage.h"
#include "SiporaLastView.h"

// all the tiles that may be shown, in history order, with the document of each
static void CollectHomeTiles(Vec<HomeTile>& tiles, Vec<FileState*>& tileFs) {
    Vec<FileState*>* states = gFileHistory.states;
    if (!states) {
        return;
    }
    bool saving = gGlobalPrefs->rememberOpenedFiles;
    for (int i = 0; i < states->Size(); i++) {
        FileState* fs = states->at(i);
        int n = DocCopyTileCount(fs);
        for (int k = 0; k < n; k++) {
            int id = DocCopyIdAt(fs, k);
            bool pinned = IsDocCopyPinned(fs, id);
            // missing documents, and everything while history is not saved, show only pinned tiles
            if (!pinned && (fs->isMissing || !saving)) {
                continue;
            }
            HomeTile t;
            t.doc = i;
            t.copyId = id;
            t.pinned = pinned;
            t.order = DocCopyTileOrder(fs, id);
            t.score = fs->openCount;
            t.name = path::GetBaseNameTemp(fs->filePath);
            tiles.Append(t);
            tileFs.Append(fs);
        }
    }
}

void GetHomeTilesInOrder(Vec<HomeTileRef>& out) {
    Vec<HomeTile> tiles;
    Vec<FileState*> tileFs;
    CollectHomeTiles(tiles, tileFs);
    Vec<int> order;
    OrderHomeTiles(tiles, gGlobalPrefs->homePageSortByFrequentlyRead, order);
    for (int i : order) {
        HomeTileRef r;
        r.fs = tileFs[i];
        r.copyId = tiles[i].copyId;
        r.pinned = tiles[i].pinned;
        out.Append(r);
    }
}

bool IsHomeOrderAutomatic() {
    Vec<HomeTile> tiles;
    Vec<FileState*> tileFs;
    CollectHomeTiles(tiles, tileFs);
    return HomeOrderIsAutomatic(tiles);
}

void SortHomeAutomatically() {
    Vec<FileState*>* states = gFileHistory.states;
    if (!states) {
        return;
    }
    for (FileState* fs : *states) {
        fs->tileOrder = 0;
        for (DocCopy* c : *fs->copies) {
            c->tileOrder = 0;
        }
    }
    SaveSettings();
}

void SetHomeTilePinned(FileState* fs, int copyId, bool pinned) {
    if (!fs) {
        return;
    }
    int order = 0;
    if (pinned) {
        // after the pinned tiles arranged by hand, if they are
        Vec<HomeTile> tiles;
        Vec<FileState*> tileFs;
        CollectHomeTiles(tiles, tileFs);
        for (const HomeTile& t : tiles) {
            if (t.pinned) {
                order = std::max(order, t.order > 0 ? t.order + 1 : 0);
            }
        }
    }
    SetDocCopyPinned(fs, copyId, pinned);
    SetDocCopyTileOrder(fs, copyId, order);
    SaveSettings();
}

// --- dragging

HomeDragState* GetHomeDragState(MainWindow* win) {
    if (!win->homeDrag) {
        win->homeDrag = new HomeDragState();
    }
    return win->homeDrag;
}

void DeleteHomeDragState(MainWindow* win) {
    delete win->homeDrag;
    win->homeDrag = nullptr;
}

bool IsHomeTileDragging(MainWindow* win) {
    return win->homeDrag && win->homeDrag->dragging;
}

// index of the shown entry under the point, or -1
static int ShownEntryAt(HomeDragState* d, Point pt) {
    for (int i = 0; i < d->areas.Size(); i++) {
        if (d->areas[i].Contains(pt)) {
            return i;
        }
    }
    return -1;
}

static void RedrawHome(MainWindow* win) {
    InvalidateRect(win->hwndCanvas, nullptr, FALSE);
}

void HomeDragButtonDown(MainWindow* win, int x, int y, const char* path, int copyId) {
    HomeDragState* d = GetHomeDragState(win);
    if (d->dragging) {
        return;
    }
    d->pressed = path != nullptr;
    d->pressPt = Point(x, y);
    d->dragPath.SetCopy(path);
    d->dragCopy = copyId;
}

static void EndDrag(MainWindow* win) {
    HomeDragState* d = GetHomeDragState(win);
    bool wasDragging = d->dragging;
    d->dragging = false;
    d->pressed = false;
    if (wasDragging && GetCapture() == win->hwndCanvas) {
        ReleaseCapture();
    }
    SetCursorCached(IDC_ARROW);
    RedrawHome(win);
}

static void StartDrag(MainWindow* win) {
    HomeDragState* d = GetHomeDragState(win);
    int idx = -1;
    for (int i = 0; i < d->paths.Size(); i++) {
        const char* p = d->paths[i];
        if (p && str::EqI(p, d->dragPath) && d->copies[i] == d->dragCopy) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        d->pressed = false;
        return;
    }
    d->dragging = true;
    d->slot = idx;
    Rect area = d->areas[idx];
    d->grab = Point(d->pressPt.x - area.x, d->pressPt.y - area.y);
    // the hover pictures and a click on button up no longer apply
    win->homeHoverPath.Set(nullptr);
    win->urlOnLastButtonDown.Set(nullptr);
    win->DeleteToolTip();
    SetCapture(win->hwndCanvas);
    SetCursorCached(IDC_SIZEALL);
}

bool HomeDragMouseMove(MainWindow* win, int x, int y, bool buttonDown) {
    HomeDragState* d = win->homeDrag;
    if (!d || (!d->pressed && !d->dragging)) {
        return false;
    }
    if (!d->dragging) {
        if (!buttonDown) {
            d->pressed = false;
            return false;
        }
        if (!IsDragDistance(x, d->pressPt.x, y, d->pressPt.y)) {
            return false;
        }
        StartDrag(win);
        if (!d->dragging) {
            return false;
        }
    }
    d->pt = Point(x, y);
    // the swap rule: the drop position moves to the tile under the pointer
    int over = ShownEntryAt(d, d->pt);
    if (over >= 0 && d->paths[over] != nullptr) {
        d->slot = over;
    }
    SetCursorCached(IDC_SIZEALL);
    RedrawHome(win);
    return true;
}

static void DropTile(MainWindow* win) {
    HomeDragState* d = GetHomeDragState(win);
    Vec<HomeTile> tiles;
    Vec<FileState*> tileFs;
    CollectHomeTiles(tiles, tileFs);
    Vec<int> order;
    OrderHomeTiles(tiles, gGlobalPrefs->homePageSortByFrequentlyRead, order);
    int dragged = -1;
    for (int i = 0; i < tiles.Size(); i++) {
        if (str::EqI(tileFs[i]->filePath, d->dragPath) && tiles[i].copyId == d->dragCopy) {
            dragged = i;
            break;
        }
    }
    if (dragged < 0) {
        return;
    }
    Vec<int> others;
    for (int i : order) {
        if (i != dragged) {
            others.Append(i);
        }
    }
    ApplyHomeDrop(tiles, others, dragged, d->slot);
    for (int i = 0; i < tiles.Size(); i++) {
        FileState* fs = tileFs[i];
        int id = tiles[i].copyId;
        if (IsDocCopyPinned(fs, id) != tiles[i].pinned) {
            SetDocCopyPinned(fs, id, tiles[i].pinned);
        }
        SetDocCopyTileOrder(fs, id, tiles[i].order);
    }
    SaveSettings();
}

bool HomeDragButtonUp(MainWindow* win, int x, int y) {
    HomeDragState* d = win->homeDrag;
    if (!d) {
        return false;
    }
    if (!d->dragging) {
        d->pressed = false;
        return false;
    }
    Rect rc = ClientRect(win->hwndCanvas);
    if (rc.Contains(Point(x, y))) {
        DropTile(win);
    }
    EndDrag(win);
    return true;
}

void CancelHomeTileDrag(MainWindow* win) {
    if (!win->homeDrag || (!win->homeDrag->dragging && !win->homeDrag->pressed)) {
        return;
    }
    EndDrag(win);
}
