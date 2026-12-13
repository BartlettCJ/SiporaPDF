/* SiporaPDF start page controls and tile drawing. License: GPLv3. */
#pragma once

struct MainWindow;
struct RenderedBitmap;

constexpr const char* kLinkSaveThumbnails = "<Thumbnails,Save>";
constexpr const char* kLinkClearThumbnails = "<Thumbnails,Clear>";
constexpr const char* kLinkSaveHistory = "<History,Save>";
constexpr const char* kLinkClearHistory = "<History,Clear>";

// the "Save history" and "Save thumbnails" tick boxes and the "Clear history"
// and "Clear thumbnails" buttons above the start page's document grid
struct ThumbnailControls {
    Rect historyBox;
    Rect historyBoxLabel;
    Rect historyButton;
    Rect box;
    Rect boxLabel;
    Rect button;
};

Size MeasureThumbnailControls(HDC hdc, HFONT font, bool stacked = false);
// Lays out the controls from x (their left edge), centred on the line from y to
// y + dy, and adds their click areas to win->staticLinks.
ThumbnailControls LayoutThumbnailControls(MainWindow* win, HDC hdc, HFONT font, int x, int y, int dy, bool isRtl,
                                          bool stacked = false);
void DrawThumbnailControls(HDC hdc, const ThumbnailControls& c, HFONT font, bool isRtl);

// the diameter of the rounded corners of tiles
int TileCornerDiameter(HDC hdc);
// a plain tile with the document type's icon (system image list index iconIdx),
// drawn in place of a thumbnail
void DrawFileTypeTile(HDC hdc, const Rect& tile, int iconIdx);
// the soft shadow of an unpinned tile (`lifted`: a tile being dragged)
void DrawTileShadow(HDC hdc, const Rect& tile, bool lifted);
// the pin mark in the top corner of a pinned tile
void DrawTilePinMark(HDC hdc, const Rect& tile, bool isRtl);
// the outline marking where a dragged tile would be dropped
void DrawTilePlaceholder(HDC hdc, const Rect& tile);

// where a last-view picture of size `pic` goes in a tile: as large as fits,
// centred across and resting on the bottom edge like thumbnails
Rect FitLastViewInTile(const Rect& tile, Size pic);
// draws a last-view picture into `rc` with rounded corners
void DrawLastViewTile(HDC hdc, const Rect& rc, RenderedBitmap* pic);

void ToggleSaveThumbnails();
// deletes the stored thumbnails and the ones held in memory
void ClearThumbnails();
// "Clear thumbnails": asks first whether to clear those of pinned documents too,
// if they have any
void OnClearThumbnails(MainWindow* win);
// "Clear history": asks first (whether to clear pinned documents too, if any)
void OnClearHistory(MainWindow* win);
// "Save history" (RememberOpenedFiles): turning it off clears the history, after
// the same question as Clear history
void OnToggleSaveHistory(MainWindow* win);

// Adds a file to the taskbar's Recent list, unless history is not being saved.
void AddToShellRecentDocs(const char* path);
