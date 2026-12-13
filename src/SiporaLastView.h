/* SiporaPDF last-view pictures and copies of documents on the start page. License: GPLv3. */
#pragma once

struct MainWindow;
struct WindowTab;
struct DocController;
struct FileState;
struct RenderedBitmap;

// --- last-view pictures

// A picture of what the canvas last showed, if that was all of `ctrl`'s view
// (no page in view still waiting for its first rendering); nullptr otherwise.
// Never renders or waits.
RenderedBitmap* SnapshotCanvasView(MainWindow* win, DocController* ctrl);
// Keeps in memory what the current tab shows (or nothing, if the canvas does not
// hold all of it): when the tab stops being the current one, and as it closes.
// Does nothing for a tab that is not the current one.
void RememberTabLastView(WindowTab* tab);
// Writes the picture kept by RememberTabLastView for a view that is closing (with
// "Save thumbnails" on); keeps the previous picture when there is none to write.
void SaveTabLastView(WindowTab* tab);
// Records the place of a view that is closing (in its own copy, if the document
// has copies), then writes its picture.
void SaveClosingView(WindowTab* tab);
// The last-view picture of a copy of a document, from memory or disk, or nullptr.
RenderedBitmap* GetLastViewPicture(FileState* fs, int copyId);
// true if any copy of the document has a last-view picture
bool HasLastViewPicture(FileState* fs);
void DeleteLastViewPicture(const char* path, int copyId);
// where the last-view picture of a copy of a document is stored
TempStr GetLastViewPicturePathTemp(const char* filePath, int copyId);
// deletes the pictures of every copy of a document
void DeleteLastViewPictures(const char* path);
// drops the pictures held in memory (after their files were deleted)
void ForgetLastViewPictures();

// --- copies (see SiporaDocCopies.h)

// Links a view that has just opened a document to one of its copies. `wanted`
// is a copy id or kDocCopyAuto.
void LinkTabToDocCopy(WindowTab* tab, FileState* fs, int wanted);
// Records the place of `tab` in its copy of the document; a view that has no
// copy of its own gets one. `writesFileState`: the view is also about to write
// the FileState's own place (it is the view used most recently).
void RecordTabInDocCopies(WindowTab* tab, FileState* fs, bool writesFileState);
// an open view of that copy of the document, or nullptr
WindowTab* FindTabForDocCopy(const char* path, int copyId);
// true if that tile of the start page has a remembered place to reopen
bool DocCopyHasPlace(FileState* fs, int copyId);
// the number of start page tiles of a document: one per copy, or one while
// places are not remembered per document
int DocCopyTileCount(FileState* fs);
// appends the start page tiles of a document (its copies, side by side in the
// order they were made)
void AppendDocCopyTiles(FileState* fs, Vec<FileState*>& tileStates, Vec<int>& tileCopies);
// Removes one copy of a document with more than one, with its picture.
void RemoveDocCopy(FileState* fs, int copyId);
// drops copies a settings file should not have held (see InvalidDocCopyIdx)
void SanitizeDocCopies(Vec<FileState*>* fileStates);

// Opens a document from a start page tile showing copy `copyId`. An open view
// of that copy is brought to the front unless `newView`. A document with one
// tile opens as before (at its place, if places are remembered);
// `atRememberedPlace` opens at the tile's place whatever the settings say.
void OpenDocumentTile(MainWindow* win, const char* path, int copyId, bool atRememberedPlace, bool newView, bool async);
