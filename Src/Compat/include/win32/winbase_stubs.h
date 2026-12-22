// Copyright (c) Orbiter contributors
// Licensed under the MIT License
// Win32 functions still referenced by portable Orbiter code.
// Those with a sensible portable meaning are implemented in
// Src/Compat/win32compat.cpp; window/GDI/dialog calls are inert.
#ifndef ORBITER_COMPAT_WINBASE_STUBS_H
#define ORBITER_COMPAT_WINBASE_STUBS_H

// --- implemented (win32compat.cpp) -------------------------------------
void   Sleep(DWORD ms);
DWORD  GetTickCount();
DWORD  timeGetTime();
BOOL   QueryPerformanceCounter(LARGE_INTEGER *count);
BOOL   QueryPerformanceFrequency(LARGE_INTEGER *freq);
void   OutputDebugStringA(const char *msg);
int    MessageBoxA(HWND hWnd, const char *text, const char *caption, UINT type);
DWORD  GetModuleFileNameA(HMODULE hModule, char *buf, DWORD size);
DWORD  GetCurrentDirectoryA(DWORD size, char *buf);
BOOL   SetCurrentDirectoryA(const char *dir);
BOOL   CreateDirectoryA(const char *dir, void *security);
BOOL   DeleteFileA(const char *path);
BOOL   CopyFileA(const char *from, const char *to, BOOL failIfExists);
BOOL   MoveFileA(const char *from, const char *to);
DWORD  GetFileAttributesA(const char *path);
DWORD  GetLastError();
void   SetLastError(DWORD err);
void   GetLocalTime(SYSTEMTIME *st);
void   GetSystemTime(SYSTEMTIME *st);
DWORD  GetCurrentThreadId();
DWORD  GetCurrentProcessId();
HMODULE LoadLibraryA(const char *path);
BOOL   FreeLibrary(HMODULE hModule);
FARPROC GetProcAddress(HMODULE hModule, const char *name);
HMODULE GetModuleHandleA(const char *name);


// Extensions of the stand-in layer (not Win32)
#ifdef __cplusplus
#include <string>
// Maps a Windows-style file name (backslashes, any letter case) onto an existing file if there is one.
std::string Win32Compat_NativePath(const char *winpath);
#endif
typedef void (*LibraryHook)(HMODULE);
// Called once after a module has been loaded / before it is unloaded (the role DllMain has on Windows).
void Win32Compat_SetLibraryHooks(LibraryHook onLoad, LibraryHook onUnload);

#define OutputDebugString    OutputDebugStringA
#define MessageBox           MessageBoxA
#define GetModuleFileName    GetModuleFileNameA
#define GetCurrentDirectory  GetCurrentDirectoryA
#define SetCurrentDirectory  SetCurrentDirectoryA
#define CreateDirectory      CreateDirectoryA
#define DeleteFile           DeleteFileA
#define CopyFile             CopyFileA
#define MoveFile             MoveFileA
#define GetFileAttributes    GetFileAttributesA
#define LoadLibrary          LoadLibraryA
#define GetModuleHandle      GetModuleHandleA
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define FILE_ATTRIBUTE_READONLY  0x01
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL    0x80

inline void MessageBeep(UINT) {}
inline LONG InterlockedIncrement(LONG volatile *v) { return __sync_add_and_fetch(v, 1); }
inline LONG InterlockedDecrement(LONG volatile *v) { return __sync_sub_and_fetch(v, 1); }

// --- inert window / GDI layer ------------------------------------------
// Kept only so that legacy code paths compile; nothing here draws or
// creates windows. Portable code must not rely on their results.
inline BOOL    UpdateWindow(HWND) { return TRUE; }
inline BOOL    EnableWindow(HWND, BOOL) { return FALSE; }
inline BOOL    IsWindowVisible(HWND) { return FALSE; }
inline BOOL    IsIconic(HWND) { return FALSE; }
inline HWND    GetParent(HWND) { return nullptr; }
inline BOOL    SetForegroundWindow(HWND) { return TRUE; }
inline HWND    GetDesktopWindow() { return nullptr; }
inline HWND    GetDlgItem(HWND, int) { return nullptr; }
inline int     GetDlgCtrlID(HWND) { return 0; }
inline BOOL    MoveWindow(HWND, int, int, int, int, BOOL) { return TRUE; }
inline BOOL    InvalidateRect(HWND, const RECT *, BOOL) { return TRUE; }
inline BOOL    SetDlgItemTextA(HWND, int, const char *) { return TRUE; }
inline UINT    GetDlgItemTextA(HWND, int, char *buf, int n) { if (buf && n > 0) buf[0] = 0; return 0; }
inline LRESULT SendDlgItemMessageA(HWND, int, UINT, WPARAM, LPARAM) { return 0; }
inline BOOL    EndDialog(HWND, INT_PTR) { return TRUE; }
inline LONG    GetWindowLongA(HWND, int) { return 0; }
inline LONG    SetWindowLongA(HWND, int, LONG) { return 0; }
inline HCURSOR SetCursor(HCURSOR) { return nullptr; }
inline HCURSOR LoadCursorA(HINSTANCE, LPCSTR) { return nullptr; }
inline HICON   LoadIconA(HINSTANCE, LPCSTR) { return nullptr; }
inline BOOL    ClipCursor(const RECT *) { return TRUE; }
inline UINT_PTR SetTimer(HWND, UINT_PTR id, UINT, TIMERPROC) { return id; }
inline BOOL    KillTimer(HWND, UINT_PTR) { return TRUE; }
inline HDC     GetDC(HWND) { return nullptr; }
inline int     ReleaseDC(HWND, HDC) { return 1; }
inline BOOL    DeleteObject(HGDIOBJ) { return TRUE; }
inline BOOL    DeleteDC(HDC) { return TRUE; }
inline HGDIOBJ SelectObject(HDC, HGDIOBJ) { return nullptr; }
inline HGDIOBJ GetStockObject(int) { return nullptr; }
inline HINSTANCE GetModuleInstanceStub() { return nullptr; }

#define SetWindowText       SetWindowTextA
#define GetWindowText       GetWindowTextA
#define SetDlgItemText      SetDlgItemTextA
#define GetDlgItemText      GetDlgItemTextA
#define SendMessage         SendMessageA
#define PostMessage         PostMessageA
#define SendDlgItemMessage  SendDlgItemMessageA
#define DefWindowProc       DefWindowProcA
#define GetWindowLongPtr    GetWindowLongPtrA
#define SetWindowLongPtr    SetWindowLongPtrA
#define GetWindowLong       GetWindowLongA
#define SetWindowLong       SetWindowLongA
#define LoadCursor          LoadCursorA
#define LoadIcon            LoadIconA

// --- window, message queue and pointer: implemented by the host application ---
// (Src/Orbiter/Platform/Win32OnSDL.cpp). A HWND is an SDL_Window there, and
// the message functions drive a small queue fed from SDL events, so that the
// existing message loop and window procedures run unchanged. Screen and client
// coordinates coincide (the window origin is the screen origin).
BOOL     IsWindow(HWND hWnd);
BOOL     ShowWindow(HWND hWnd, int cmd);
BOOL     DestroyWindow(HWND hWnd);
HWND     SetFocus(HWND hWnd);
HWND     GetFocus();
HWND     GetActiveWindow();
HWND     GetForegroundWindow();
BOOL     SetWindowPos(HWND hWnd, HWND after, int x, int y, int cx, int cy, UINT flags);
BOOL     SetWindowTextA(HWND hWnd, const char *text);
int      GetWindowTextA(HWND hWnd, char *buf, int n);
LRESULT  SendMessageA(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
BOOL     PostMessageA(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT  DefWindowProcA(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void     PostQuitMessage(int code);
LONG_PTR GetWindowLongPtrA(HWND hWnd, int index);
LONG_PTR SetWindowLongPtrA(HWND hWnd, int index, LONG_PTR value);
BOOL     PeekMessageA(MSG *msg, HWND hWnd, UINT first, UINT last, UINT remove);
BOOL     GetMessageA(MSG *msg, HWND hWnd, UINT first, UINT last);
BOOL     TranslateMessage(const MSG *msg);
LRESULT  DispatchMessageA(const MSG *msg);
ATOM     RegisterClassA(const WNDCLASS *wc);
HWND     CreateWindowExA(DWORD exStyle, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                         HWND parent, HMENU menu, HINSTANCE inst, LPVOID param);
int      ShowCursor(BOOL show);
HWND     SetCapture(HWND hWnd);
BOOL     ReleaseCapture();
HWND     GetCapture();
int      GetSystemMetrics(int index);
SHORT    GetKeyState(int vk);
SHORT    GetAsyncKeyState(int vk);
BOOL     GetCursorPos(POINT *pt);
BOOL     SetCursorPos(int x, int y);
BOOL     ScreenToClient(HWND hWnd, POINT *pt);
BOOL     ClientToScreen(HWND hWnd, POINT *pt);
BOOL     GetWindowRect(HWND hWnd, RECT *r);
BOOL     GetClientRect(HWND hWnd, RECT *r);

// --- more inert stubs ---------------------------------------------------
inline BOOL    CloseHandle(HANDLE) { return TRUE; }
inline HANDLE  CreateThread(void *, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, DWORD *) { return nullptr; }
inline HANDLE  CreateEventA(void *, BOOL, BOOL, LPCSTR) { return nullptr; }
#define CreateEvent CreateEventA
inline BOOL    SetEvent(HANDLE) { return FALSE; }
inline DWORD   WaitForSingleObject(HANDLE, DWORD) { return 0; }
inline HANDLE  GetCurrentProcess() { return nullptr; }
inline DWORD   GetVersion() { return 0; }
inline BOOL    IsChild(HWND, HWND) { return FALSE; }
inline void    InitCommonControls() {}
inline UINT    timeBeginPeriod(UINT) { return 0; }
inline UINT    timeEndPeriod(UINT) { return 0; }
inline int     lstrlenA(const char *s) { return s ? (int)strlen(s) : 0; }
#define lstrlen lstrlenA
#define lstrcpy strcpy
#define lstrcat strcat
#define lstrcmp strcmp
#define lstrcmpi strcasecmp
inline BOOL    PostThreadMessageA(DWORD, UINT, WPARAM, LPARAM) { return FALSE; }
inline DWORD   GetWindowThreadProcessId(HWND, DWORD *pid) { if (pid) *pid = 0; return 0; }
inline BOOL    GetClassInfoA(HINSTANCE, LPCSTR, WNDCLASS *wc) { if (wc) *wc = WNDCLASS{}; return FALSE; }
inline BOOL    UnregisterClassA(LPCSTR, HINSTANCE) { return TRUE; }
#define CreateWindowA(cls, name, style, x, y, w, h, parent, menu, inst, param) CreateWindowExA(0, cls, name, style, x, y, w, h, parent, menu, inst, param)
#define CreateWindow CreateWindowA
#define CreateWindowEx CreateWindowExA
inline HWND    CreateDialogParamA(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM) { return nullptr; }
#define CreateDialogParam CreateDialogParamA
#define CreateDialogA(inst, tmpl, parent, proc) CreateDialogParamA(inst, tmpl, parent, proc, 0)
#define CreateDialog CreateDialogA
inline INT_PTR DialogBoxParamA(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM) { return -1; }
#define DialogBoxParam DialogBoxParamA
#define DialogBoxA(inst, tmpl, parent, proc) DialogBoxParamA(inst, tmpl, parent, proc, 0)
#define DialogBox DialogBoxA
inline BOOL    SystemParametersInfoA(UINT, UINT, PVOID, UINT) { return FALSE; }
#define SystemParametersInfo SystemParametersInfoA
#define PeekMessage       PeekMessageA
#define GetMessage        GetMessageA
#define DispatchMessage   DispatchMessageA
#define PostThreadMessage PostThreadMessageA
#define RegisterClass     RegisterClassA
#define GetClassInfo      GetClassInfoA
#define UnregisterClass   UnregisterClassA
#define SPI_GETFONTSMOOTHING 0x004A
#define SPI_SETFONTSMOOTHING 0x004B
#define SPIF_SENDCHANGE      0x0002
#define SM_CYMIN 29
#define WS_SIZEBOX WS_THICKFRAME
#define SM_CXSIZEFRAME SM_CXFRAME
#define SM_CYSIZEFRAME SM_CYFRAME
#define WM_POWERBROADCAST    0x0218
#define PBT_APMQUERYSUSPEND  0x0000
#define PBT_APMRESUMESUSPEND 0x0007
#define E_PENDING ((HRESULT)0x8000000A)
#define E_HANDLE  ((HRESULT)0x80070006)
#define ERROR_BAD_EXE_FORMAT 193
#define ERROR_MOD_NOT_FOUND  126
#define CP_ACP  0
#define CP_UTF8 65001
int MultiByteToWideChar(UINT cp, DWORD flags, const char *src, int nsrc, wchar_t *dst, int ndst);
int WideCharToMultiByte(UINT cp, DWORD flags, const wchar_t *src, int nsrc, char *dst, int ndst, const char *def, BOOL *usedDef);

// --- GDI: inert -----------------------------------------------------------
#define TRANSPARENT 1
#define OPAQUE      2
#define TA_LEFT     0
#define TA_RIGHT    2
#define TA_CENTER   6
#define TA_TOP      0
#define TA_BOTTOM   8
#define TA_BASELINE 24
#define PS_SOLID    0
#define PS_DASH     1
#define PS_DOT      2
#define PS_NULL     5
#define WHITE_BRUSH 0
#define BLACK_BRUSH 4
#define NULL_BRUSH  5
#define HOLLOW_BRUSH NULL_BRUSH
#define WHITE_PEN   6
#define BLACK_PEN   7
#define NULL_PEN    8
#define ANSI_FIXED_FONT 11
#define DEFAULT_GUI_FONT 17
#define SRCCOPY     0x00CC0020
#define FW_NORMAL   400
#define FW_BOLD     700
#define DEFAULT_CHARSET 1
#define ANSI_CHARSET 0
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define DEFAULT_QUALITY 0
#define PROOF_QUALITY 2
#define NONANTIALIASED_QUALITY 3
#define ANTIALIASED_QUALITY 4
#define CLEARTYPE_QUALITY 5
#define DEFAULT_PITCH 0
#define FIXED_PITCH 1
#define VARIABLE_PITCH 2
#define FF_DONTCARE 0
#define FF_MODERN (3 << 4)
#define FF_SWISS  (2 << 4)
inline HDC      GetWindowDC(HWND) { return nullptr; }
inline BOOL     MoveToEx(HDC, int, int, POINT *) { return TRUE; }
inline BOOL     LineTo(HDC, int, int) { return TRUE; }
inline BOOL     TextOutA(HDC, int, int, const char *, int) { return TRUE; }
inline COLORREF SetTextColor(HDC, COLORREF) { return 0; }
inline COLORREF SetBkColor(HDC, COLORREF) { return 0; }
inline int      SetBkMode(HDC, int) { return 0; }
inline UINT     SetTextAlign(HDC, UINT) { return 0; }
inline BOOL     Rectangle(HDC, int, int, int, int) { return TRUE; }
inline BOOL     Ellipse(HDC, int, int, int, int) { return TRUE; }
inline BOOL     Polygon(HDC, const POINT *, int) { return TRUE; }
inline BOOL     Polyline(HDC, const POINT *, int) { return TRUE; }
inline COLORREF SetPixel(HDC, int, int, COLORREF) { return 0; }
inline int      FillRect(HDC, const RECT *, HBRUSH) { return 1; }
inline BOOL     BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD) { return TRUE; }
inline BOOL     StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD) { return TRUE; }
inline HDC      CreateCompatibleDC(HDC) { return nullptr; }
inline HBITMAP  CreateDIBSection(HDC, const BITMAPINFO *, UINT, void **bits, HANDLE, DWORD) { if (bits) *bits = nullptr; return nullptr; }
inline BOOL     GdiFlush() { return TRUE; }
inline BOOL     ValidateRect(HWND, const RECT *) { return TRUE; }
inline HRSRC    FindResourceA(HMODULE, LPCSTR, LPCSTR) { return nullptr; }
inline HGLOBAL  LoadResource(HMODULE, HRSRC) { return nullptr; }
inline LPVOID   LockResource(HGLOBAL) { return nullptr; }
inline DWORD    SizeofResource(HMODULE, HRSRC) { return 0; }
inline BOOL     OpenClipboard(HWND) { return FALSE; }
inline BOOL     EmptyClipboard() { return FALSE; }
inline BOOL     CloseClipboard() { return FALSE; }
inline HANDLE   SetClipboardData(UINT, HANDLE) { return nullptr; }
inline int      SetStretchBltMode(HDC, int) { return 0; }
#define HALFTONE 4
#define CF_BITMAP 2
#define CLIP_STROKE_PRECIS 2
#define MB_ERR_INVALID_CHARS 8
#define SPI_GETWORKAREA 0x0030
#define SM_XVIRTUALSCREEN 76
#define SM_YVIRTUALSCREEN 77
inline HBITMAP  CreateCompatibleBitmap(HDC, int, int) { return nullptr; }
inline HPEN     CreatePen(int, int, COLORREF) { return nullptr; }
inline HBRUSH   CreateSolidBrush(COLORREF) { return nullptr; }
inline HFONT    CreateFontA(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCSTR) { return nullptr; }
inline HFONT    CreateFontIndirectA(const LOGFONT *) { return nullptr; }
inline int      GetObjectA(HANDLE, int, LPVOID) { return 0; }
inline HANDLE   LoadImageA(HINSTANCE, LPCSTR, UINT, int, int, UINT) { return nullptr; }
inline HBITMAP  LoadBitmapA(HINSTANCE, LPCSTR) { return nullptr; }
inline BOOL     GetTextMetricsA(HDC, TEXTMETRIC *tm) { if (tm) memset(tm, 0, sizeof(*tm)); return FALSE; }
inline BOOL     GetTextExtentPoint32A(HDC, const char *, int, SIZE *sz) { if (sz) sz->cx = sz->cy = 0; return FALSE; }
#define TextOut              TextOutA
#define CreateFont           CreateFontA
#define CreateFontIndirect   CreateFontIndirectA
#define GetObject            GetObjectA
#define LoadImage            LoadImageA
#define LoadBitmap           LoadBitmapA
#define GetTextMetrics       GetTextMetricsA
#define GetTextExtentPoint32 GetTextExtentPoint32A

// Geometry helpers (real implementations; these are pure arithmetic)
inline BOOL SetRect(RECT *r, int l, int t, int rr, int b) { r->left = l; r->top = t; r->right = rr; r->bottom = b; return TRUE; }
inline BOOL SetRectEmpty(RECT *r) { r->left = r->top = r->right = r->bottom = 0; return TRUE; }
inline BOOL IsRectEmpty(const RECT *r) { return r->right <= r->left || r->bottom <= r->top; }
inline BOOL PtInRect(const RECT *r, POINT p) { return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
inline BOOL OffsetRect(RECT *r, int dx, int dy) { r->left += dx; r->right += dx; r->top += dy; r->bottom += dy; return TRUE; }
inline BOOL InflateRect(RECT *r, int dx, int dy) { r->left -= dx; r->right += dx; r->top -= dy; r->bottom += dy; return TRUE; }
inline BOOL CopyRect(RECT *d, const RECT *s) { *d = *s; return TRUE; }
inline BOOL EqualRect(const RECT *a, const RECT *b) { return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom; }
inline BOOL IntersectRect(RECT *d, const RECT *a, const RECT *b)
{
	d->left = std::max(a->left, b->left); d->top = std::max(a->top, b->top);
	d->right = std::min(a->right, b->right); d->bottom = std::min(a->bottom, b->bottom);
	if (IsRectEmpty(d)) { SetRectEmpty(d); return FALSE; }
	return TRUE;
}
inline BOOL UnionRect(RECT *d, const RECT *a, const RECT *b)
{
	d->left = std::min(a->left, b->left); d->top = std::min(a->top, b->top);
	d->right = std::max(a->right, b->right); d->bottom = std::max(a->bottom, b->bottom);
	return !IsRectEmpty(d);
}
inline int MulDiv(int a, int b, int c) { return c ? (int)(((int64_t)a * b + c / 2) / c) : -1; }

#endif // ORBITER_COMPAT_WINBASE_STUBS_H
