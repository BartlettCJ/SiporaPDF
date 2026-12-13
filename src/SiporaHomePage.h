/* SiporaPDF start page: tile order, pins and dragging. License: GPLv3. */
#pragma once

struct MainWindow;
struct FileState;
struct HomeTile;

// A tile of the start page: a copy of a document (see SiporaDocCopies.h).
struct HomeTileRef {
    FileState* fs = nullptr;
    int copyId = 0;
    bool pinned = false;
};

// The start page's tiles in display order: pinned tiles, then frequently opened
// documents, then the rest, most recently opened first, unless rearranged by
// dragging (see SiporaHomeOrder.h). While Save history is off, only pinned tiles.
void GetHomeTilesInOrder(Vec<HomeTileRef>& out);
// true if no tile has a position given by dragging
bool IsHomeOrderAutomatic();
// "Sort automatically": forgets every position given by dragging
void SortHomeAutomatically();
// Pins or unpins one tile (the tile menu's Pin Document). A tile pinned while the
// pinned tiles are arranged by hand goes after them.
void SetHomeTilePinned(FileState* fs, int copyId, bool pinned);

// --- dragging tiles

// What the last paint of the start page showed, and a drag in progress.
struct HomeDragState {
    // the tiles shown, in display order: the area of each (picture and label) and
    // what it shows; a nullptr path is the drop placeholder
    Vec<Rect> areas;
    StrVec paths;
    Vec<int> copies;

    // the left button went down on a tile
    bool pressed = false;
    bool dragging = false;
    Point pressPt;
    AutoFreeStr dragPath;
    int dragCopy = 0;
    // the pointer's offset from the dragged tile's top left corner
    Point grab;
    // the pointer, in canvas coordinates
    Point pt;
    // where the tile would be dropped: its position among the other tiles
    int slot = 0;
    // set by the layout: the drop at `slot` pins the tile
    bool dropPins = false;
};

HomeDragState* GetHomeDragState(MainWindow* win);
void DeleteHomeDragState(MainWindow* win);
bool IsHomeTileDragging(MainWindow* win);

// Mouse handling on the start page; each returns true if it took the message.
// A button press on a tile at (x, y) showing copy `copyId` of `path`.
void HomeDragButtonDown(MainWindow* win, int x, int y, const char* path, int copyId);
// Starts a drag once the pointer has moved far enough with the button down, then
// moves the tile.
bool HomeDragMouseMove(MainWindow* win, int x, int y, bool buttonDown);
// Drops the tile (inside the canvas) or cancels the drag (outside it).
bool HomeDragButtonUp(MainWindow* win, int x, int y);
// Esc, or the mouse capture taken by another window.
void CancelHomeTileDrag(MainWindow* win);
