/* SiporaPDF start page thumbnail controls. License: GPLv3. */
#pragma once

struct MainWindow;
struct RenderedBitmap;

constexpr const char* kLinkSaveThumbnails = "<Thumbnails,Save>";
constexpr const char* kLinkClearThumbnails = "<Thumbnails,Clear>";

// the "Save thumbnails" tick box and the "Clear thumbnails" button above the
// start page's document grid
struct ThumbnailControls {
    Rect box;
    Rect boxLabel;
    Rect button;
};

Size MeasureThumbnailControls(HDC hdc, HFONT font);
// Lays out the controls from x (their left edge), centred on the line from y to
// y + dy, and adds their click areas to win->staticLinks.
ThumbnailControls LayoutThumbnailControls(MainWindow* win, HDC hdc, HFONT font, int x, int y, int dy, bool isRtl);
void DrawThumbnailControls(HDC hdc, const ThumbnailControls& c, HFONT font, bool isRtl);

// a plain tile with the document type's icon (system image list index iconIdx),
// drawn in place of a thumbnail
void DrawFileTypeTile(HDC hdc, const Rect& tile, int iconIdx);

// where a last-view picture of size `pic` goes in a tile: as large as fits,
// centred across and resting on the bottom edge like thumbnails
Rect FitLastViewInTile(const Rect& tile, Size pic);
// draws a last-view picture into `rc` with rounded corners
void DrawLastViewTile(HDC hdc, const Rect& rc, RenderedBitmap* pic);

void ToggleSaveThumbnails();
// deletes the stored thumbnails and the ones held in memory
void ClearThumbnails();
