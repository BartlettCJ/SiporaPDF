/* SiporaPDF: open files from the clipboard. License: GPLv3. */

struct MainWindow;

// Opens the files on the clipboard (copied in File Explorer), or else the files named by the clipboard's text (see
// ParsePastedFilePaths()), the way files dropped on win are opened. Shows a notification when there is neither.
void PasteOpenFromClipboard(MainWindow* win);
