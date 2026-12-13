/* SiporaPDF last-view pictures and copies of documents on the start page. License: GPLv3. */

#include "utils/BaseUtil.h"
#include "utils/DirIter.h"
#include "utils/FileUtil.h"
#include "utils/GdiPlusUtil.h"
#include "utils/Timer.h"
#include "utils/WinUtil.h"

#include "wingui/UIModels.h"

#include "Settings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "DisplayModel.h"
#include "GlobalPrefs.h"
#include "FileHistory.h"
#include "FileThumbnails.h"
#include "FzImgReader.h"
#include "AppTools.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "WindowTab.h"
#include "SiporaDocCopies.h"
#include "SiporaLastView.h"

#include "utils/Log.h"

// pictures are at most twice the size of a start page tile
constexpr int kLastViewMaxDx = 2 * kThumbnailDx;
constexpr int kLastViewMaxDy = 2 * kThumbnailDy;

static bool CanSaveLastViews() {
    return HasPermission(Perm::SavePreferences | Perm::DiskAccess) && gGlobalPrefs->rememberOpenedFiles &&
           gGlobalPrefs->saveThumbnails;
}

// <thumbnail folder>\<fingerprint of the path>-v<copy id>.png, next to the thumbnail
static TempStr GetLastViewPathTemp(const char* filePath, int copyId) {
    TempStr thumb = GetThumbnailPathTemp(filePath);
    if (!thumb || !str::EndsWithI(thumb, ".png")) {
        return nullptr;
    }
    TempStr base = str::DupTemp(thumb, str::Len(thumb) - 4);
    return str::FormatTemp("%s-v%d.png", base, copyId);
}

TempStr GetLastViewPicturePathTemp(const char* filePath, int copyId) {
    return GetLastViewPathTemp(filePath, copyId);
}

// --- pictures held in memory

struct LastViewEntry {
    char* path = nullptr;
    int copyId = 0;
    // nullptr: there is no picture on disk
    RenderedBitmap* bmp = nullptr;
};

static Vec<LastViewEntry*> gLastViews;

static void FreeEntry(LastViewEntry* e) {
    str::Free(e->path);
    delete e->bmp;
    delete e;
}

static int FindEntry(const char* path, int copyId) {
    for (int i = 0; i < gLastViews.Size(); i++) {
        LastViewEntry* e = gLastViews.at(i);
        if (e->copyId == copyId && str::EqI(e->path, path)) {
            return i;
        }
    }
    return -1;
}

static void DropEntries(const char* path, int copyId, bool allCopies) {
    for (int i = gLastViews.Size() - 1; i >= 0; i--) {
        LastViewEntry* e = gLastViews.at(i);
        if ((allCopies || e->copyId == copyId) && str::EqI(e->path, path)) {
            gLastViews.RemoveAt(i);
            FreeEntry(e);
        }
    }
}

// takes ownership of bmp
static void SetEntry(const char* path, int copyId, RenderedBitmap* bmp) {
    DropEntries(path, copyId, false);
    auto e = new LastViewEntry();
    e->path = str::Dup(path);
    e->copyId = copyId;
    e->bmp = bmp;
    gLastViews.Append(e);
}

void ForgetLastViewPictures() {
    for (LastViewEntry* e : gLastViews) {
        FreeEntry(e);
    }
    gLastViews.Reset();
}

RenderedBitmap* GetLastViewPicture(FileState* fs, int copyId) {
    if (!fs || !gGlobalPrefs->saveThumbnails) {
        return nullptr;
    }
    int idx = FindEntry(fs->filePath, copyId);
    if (idx >= 0) {
        return gLastViews.at(idx)->bmp;
    }
    RenderedBitmap* bmp = nullptr;
    TempStr path = GetLastViewPathTemp(fs->filePath, copyId);
    if (path && file::Exists(path)) {
        bmp = LoadRenderedBitmap(path);
        if (bmp && bmp->GetSize().IsEmpty()) {
            delete bmp;
            bmp = nullptr;
        }
    }
    SetEntry(fs->filePath, copyId, bmp);
    return bmp;
}

bool HasLastViewPicture(FileState* fs) {
    int n = DocCopyCount(fs);
    for (int i = 0; i < n; i++) {
        if (GetLastViewPicture(fs, DocCopyIdAt(fs, i))) {
            return true;
        }
    }
    return false;
}

void DeleteLastViewPicture(const char* path, int copyId) {
    DropEntries(path, copyId, false);
    TempStr picPath = GetLastViewPathTemp(path, copyId);
    if (picPath && file::Exists(picPath)) {
        file::Delete(picPath);
    }
}

void DeleteLastViewPictures(const char* path) {
    DropEntries(path, 0, true);
    TempStr first = GetLastViewPathTemp(path, 0);
    if (!first) {
        return;
    }
    // every <fingerprint>-v<id>.png of the document
    TempStr name = path::GetBaseNameTemp(first);
    TempStr prefix = str::DupTemp(name, str::Len(name) - str::Len("0.png"));
    TempStr dir = path::GetDirTemp(first);
    StrVec toDelete;
    DirIter di{dir};
    for (DirIterEntry* de : di) {
        TempStr fileName = path::GetBaseNameTemp(de->filePath);
        if (str::StartsWithI(fileName, prefix) && str::EndsWithI(fileName, ".png")) {
            toDelete.Append(de->filePath);
        }
    }
    for (char* p : toDelete) {
        file::Delete(p);
    }
}

// --- making pictures

RenderedBitmap* SnapshotCanvasView(MainWindow* win, DocController* ctrl) {
    if (!win || !ctrl || win->bufferCtrl != ctrl || !win->bufferComplete) {
        return nullptr;
    }
    DoubleBuffer* buf = win->buffer;
    if (!buf || !buf->hdcBuffer || buf->rect.IsEmpty()) {
        return nullptr;
    }
    Size src = buf->rect.Size();
    float scale = std::min((float)kLastViewMaxDx / (float)src.dx, (float)kLastViewMaxDy / (float)src.dy);
    scale = std::min(scale, 1.0f);
    Size dst((int)(src.dx * scale + 0.5f), (int)(src.dy * scale + 0.5f));
    if (dst.dx < 1 || dst.dy < 1) {
        return nullptr;
    }
    HBITMAP hbmp = CreateMemoryBitmap(dst);
    if (!hbmp) {
        return nullptr;
    }
    HDC dc = CreateCompatibleDC(buf->hdcBuffer);
    bool ok = false;
    if (dc) {
        HGDIOBJ prev = SelectObject(dc, hbmp);
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, nullptr);
        ok = StretchBlt(dc, 0, 0, dst.dx, dst.dy, buf->hdcBuffer, buf->rect.x, buf->rect.y, src.dx, src.dy, SRCCOPY);
        SelectObject(dc, prev);
        DeleteDC(dc);
    }
    if (!ok) {
        DeleteObject(hbmp);
        return nullptr;
    }
    return new RenderedBitmap(hbmp, dst);
}

void RememberTabLastView(WindowTab* tab) {
    if (!tab || tab->IsAboutTab() || !tab->ctrl || !tab->win || tab != tab->win->CurrentTab()) {
        return;
    }
    delete tab->lastView;
    tab->lastView = nullptr;
    if (CanSaveLastViews()) {
        tab->lastView = SnapshotCanvasView(tab->win, tab->ctrl);
    }
}

// a password-protected document gets pictures only if its password is remembered
static bool MayShowDocument(WindowTab* tab) {
    DisplayModel* dm = tab->AsFixed();
    EngineBase* engine = dm ? dm->GetEngine() : nullptr;
    if (!engine || !engine->IsPasswordProtected()) {
        return true;
    }
    AutoFreeStr key = engine->GetDecryptionKey();
    return key.Get() != nullptr;
}

void SaveTabLastView(WindowTab* tab) {
    if (!tab || tab->IsAboutTab() || !tab->ctrl || !tab->filePath) {
        return;
    }
    auto timeStart = TimeGet();
    RenderedBitmap* pic = tab->lastView;
    tab->lastView = nullptr;
    if (!pic) {
        return;
    }
    FileState* fs = gFileHistory.FindByPath(tab->filePath);
    if (!CanSaveLastViews() || !fs) {
        delete pic;
        return;
    }
    int copyId = tab->copyId;
    if (!HasDocCopy(fs, copyId)) {
        if (fs->copies && fs->copies->Size() > 0) {
            delete pic;
            return;
        }
        copyId = 0;
    }
    if (!MayShowDocument(tab)) {
        DeleteLastViewPicture(fs->filePath, copyId);
        delete pic;
        return;
    }
    TempStr path = GetLastViewPathTemp(fs->filePath, copyId);
    if (!path || !dir::CreateForFile(path)) {
        delete pic;
        return;
    }
    bool ok = false;
    {
        Gdiplus::Bitmap bmp(pic->GetBitmap(), nullptr);
        CLSID pngClsid = GetEncoderClsid(L"image/png");
        ok = bmp.Save(ToWStrTemp(path), &pngClsid, nullptr) == Gdiplus::Ok;
    }
    if (!ok) {
        delete pic;
        DeleteLastViewPicture(fs->filePath, copyId);
        return;
    }
    SetEntry(fs->filePath, copyId, pic);
    logf("SaveTabLastView: copy %d, %dx%d, %.2f ms\n", copyId, pic->GetSize().dx, pic->GetSize().dy,
         TimeSinceInMs(timeStart));
}

// --- copies

static void RecordViewPlace(WindowTab* tab, DocCopy* c) {
    FileState* place = NewFileState(tab->filePath);
    tab->ctrl->GetDisplayState(place);
    CopyPlaceToDocCopy(place, c);
    DeleteFileState(place);
}

static bool IsDocTabOf(WindowTab* tab, const char* path) {
    return tab && !tab->IsAboutTab() && tab->filePath && str::EqI(tab->filePath, path);
}

// the copies linked to open views of the document other than `except`
static void LinkedCopyIds(const char* path, WindowTab* except, Vec<int>& ids) {
    for (MainWindow* win : gWindows) {
        for (WindowTab* tab : win->Tabs()) {
            if (tab != except && IsDocTabOf(tab, path) && tab->copyId >= 0) {
                ids.Append(tab->copyId);
            }
        }
    }
}

static bool IsOpenInOtherTab(const char* path, WindowTab* except) {
    for (MainWindow* win : gWindows) {
        for (WindowTab* tab : win->Tabs()) {
            if (tab != except && IsDocTabOf(tab, path)) {
                return true;
            }
        }
    }
    return false;
}

static void UnlinkViews(const char* path, int copyId) {
    for (MainWindow* win : gWindows) {
        for (WindowTab* tab : win->Tabs()) {
            if (IsDocTabOf(tab, path) && tab->copyId == copyId) {
                tab->copyId = kDocCopyNone;
            }
        }
    }
}

WindowTab* FindTabForDocCopy(const char* path, int copyId) {
    for (MainWindow* win : gWindows) {
        for (WindowTab* tab : win->Tabs()) {
            if (IsDocTabOf(tab, path) && tab->copyId == copyId) {
                return tab;
            }
        }
    }
    return nullptr;
}

void LinkTabToDocCopy(WindowTab* tab, FileState* fs, int wanted) {
    if (!tab || !fs) {
        return;
    }
    Vec<int> taken;
    LinkedCopyIds(fs->filePath, tab, taken);
    tab->copyId = ChooseDocCopyLink(fs, wanted, taken);
}

void RecordTabInDocCopies(WindowTab* tab, FileState* fs, bool writesFileState) {
    if (!tab || !tab->ctrl || !fs || !gGlobalPrefs->rememberStatePerDocument || !gGlobalPrefs->rememberOpenedFiles) {
        return;
    }
    const char* path = fs->filePath;
    bool hasEntries = fs->copies->Size() > 0;
    if (!hasEntries) {
        if (tab->copyId == 0) {
            // the document's one copy, whose place is the FileState's own
            return;
        }
        if (tab->copyId != kDocCopyNone && !IsOpenInOtherTab(path, tab)) {
            // a copy that no longer exists, in the only view of the document
            tab->copyId = 0;
            return;
        }
    }
    DocCopy* c = FindDocCopy(fs, tab->copyId);
    if (!c) {
        // this view has no copy of its own: the document is or was open in
        // another view at the same time
        if (!hasEntries) {
            // copy 0 takes the place of its open view, else the FileState's
            DocCopy* first = NewDocCopy(0);
            WindowTab* firstTab = FindTabForDocCopy(path, 0);
            if (firstTab && firstTab->ctrl) {
                RecordViewPlace(firstTab, first);
                first->lastUse = firstTab->useStamp;
            } else {
                CopyPlaceToDocCopy(fs, first);
            }
            // the document's tile becomes copy 0's
            first->isPinned = fs->isPinned;
            first->tileOrder = fs->tileOrder;
            fs->copies->Append(first);
        }
        int dropIdx = DocCopyToDrop(fs, tab->useStamp);
        if (dropIdx == kNoDocCopyToDrop) {
            // every copy was read more recently than this view
            return;
        }
        if (dropIdx >= 0) {
            DocCopy* dropped = fs->copies->at(dropIdx);
            fs->copies->RemoveAt(dropIdx);
            UnlinkViews(path, dropped->id);
            DeleteLastViewPicture(path, dropped->id);
            DeleteDocCopy(dropped);
            SyncDocPinFromCopies(fs);
        }
        c = NewDocCopy(NewDocCopyId(fs));
        // a copy of a pinned document starts pinned, next to the document's other tiles
        c->isPinned = fs->isPinned;
        fs->copies->Append(c);
        // a picture left by an earlier copy with the same id
        DeleteLastViewPicture(path, c->id);
        tab->copyId = c->id;
    }
    RecordViewPlace(tab, c);
    c->lastUse = std::max(c->lastUse, tab->useStamp);
    OrderDocCopyByUse(fs, c->id, writesFileState);
}

void SaveClosingView(WindowTab* tab) {
    // the place first: it decides which copy the picture belongs to
    UpdateTabFileDisplayStateForTab(tab);
    SaveTabLastView(tab);
}

bool DocCopyHasPlace(FileState* fs, int copyId) {
    if (!fs) {
        return false;
    }
    if (fs->copies->Size() > 0) {
        return HasDocCopy(fs, copyId);
    }
    return !fs->useDefaultState || fs->placeRecorded;
}

void RemoveDocCopy(FileState* fs, int copyId) {
    int idx = FindDocCopyIdx(fs, copyId);
    if (idx < 0 || fs->copies->Size() < 2) {
        return;
    }
    DocCopy* c = fs->copies->at(idx);
    fs->copies->RemoveAt(idx);
    if (idx == 0) {
        // the document now opens at the copy read most recently after it
        CopyPlaceFromDocCopy(fs->copies->at(0), fs);
    }
    UnlinkViews(fs->filePath, copyId);
    DeleteLastViewPicture(fs->filePath, copyId);
    DeleteDocCopy(c);
    SyncDocPinFromCopies(fs);
}

int DocCopyTileCount(FileState* fs) {
    if (!gGlobalPrefs->rememberStatePerDocument || !gGlobalPrefs->rememberOpenedFiles) {
        return 1;
    }
    return DocCopyCount(fs);
}

void SanitizeDocCopies(Vec<FileState*>* fileStates) {
    if (!fileStates) {
        return;
    }
    for (FileState* fs : *fileStates) {
        int idx;
        while ((idx = InvalidDocCopyIdx(fs)) >= 0) {
            DocCopy* c = fs->copies->at(idx);
            fs->copies->RemoveAt(idx);
            DeleteDocCopy(c);
        }
        ReconcileDocCopyPins(fs);
    }
}

void OpenDocumentTile(MainWindow* win, const char* path, int copyId, bool atRememberedPlace, bool newView, bool async) {
    FileState* fs = gFileHistory.FindByPath(path);
    bool hasCopies = fs && DocCopyTileCount(fs) > 1;
    LoadArgs args(path, win);
    if (!hasCopies && !atRememberedPlace) {
        args.activateExisting = !newView;
    } else {
        if (!newView) {
            WindowTab* tab = FindTabForDocCopy(path, copyId);
            if (tab && tab->win) {
                SelectTabInWindow(tab);
                tab->win->Focus();
                return;
            }
        }
        args.copyId = copyId;
        args.openAtCopy = true;
        args.atRememberedPlace = atRememberedPlace;
    }
    if (async) {
        StartLoadDocument(&args);
    } else {
        LoadDocument(&args);
    }
}

void AppendDocCopyTiles(FileState* fs, Vec<FileState*>& tileStates, Vec<int>& tileCopies) {
    int n = DocCopyTileCount(fs);
    int first = tileCopies.Size();
    for (int i = 0; i < n; i++) {
        int id = DocCopyIdAt(fs, i);
        // keep the ids in increasing order, so that tiles do not move when another copy is read
        int pos = tileCopies.Size();
        while (pos > first && tileCopies.at(pos - 1) > id) {
            pos--;
        }
        tileStates.InsertAt(pos, fs);
        tileCopies.InsertAt(pos, id);
    }
}
