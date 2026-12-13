/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

void UpdateDeltaPerLine();

LRESULT CALLBACK WndProcCanvas(HWND, UINT, WPARAM, LPARAM);
LRESULT WndProcCanvasAbout(MainWindow*, HWND, UINT, WPARAM, LPARAM);
bool IsDragDistance(int x1, int x2, int y1, int y2);
void CancelDrag(MainWindow*);
// the files of a drop (or of files on the clipboard), with .lnk shortcuts resolved
void GetDropFilesResolved(HDROP, bool dragFinish, StrVec& files);
// opens files the way files dropped on the window are opened
void OpenDroppedFiles(MainWindow*, const StrVec& files);

extern Kind kNotifAnnotation;

// Timer for mouse wheel smooth scrolling
constexpr UINT_PTR kSmoothScrollTimerID = 6;

constexpr UINT_PTR kUltraProofTimer = 0x554c;
