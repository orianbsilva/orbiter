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
inline BOOL    IsWindow(HWND h) { return h != nullptr; }
inline BOOL    ShowWindow(HWND, int) { return FALSE; }
inline BOOL    UpdateWindow(HWND) { return TRUE; }
inline BOOL    DestroyWindow(HWND) { return TRUE; }
inline BOOL    EnableWindow(HWND, BOOL) { return FALSE; }
inline BOOL    IsWindowVisible(HWND) { return FALSE; }
inline BOOL    IsIconic(HWND) { return FALSE; }
inline HWND    GetParent(HWND) { return nullptr; }
inline HWND    SetFocus(HWND) { return nullptr; }
inline HWND    GetFocus() { return nullptr; }
inline HWND    GetActiveWindow() { return nullptr; }
inline HWND    GetForegroundWindow() { return nullptr; }
inline BOOL    SetForegroundWindow(HWND) { return TRUE; }
inline HWND    GetDesktopWindow() { return nullptr; }
inline HWND    GetDlgItem(HWND, int) { return nullptr; }
inline BOOL    SetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
inline BOOL    MoveWindow(HWND, int, int, int, int, BOOL) { return TRUE; }
inline BOOL    InvalidateRect(HWND, const RECT *, BOOL) { return TRUE; }
inline BOOL    SetWindowTextA(HWND, const char *) { return TRUE; }
inline int     GetWindowTextA(HWND, char *buf, int n) { if (buf && n > 0) buf[0] = 0; return 0; }
inline BOOL    SetDlgItemTextA(HWND, int, const char *) { return TRUE; }
inline UINT    GetDlgItemTextA(HWND, int, char *buf, int n) { if (buf && n > 0) buf[0] = 0; return 0; }
inline LRESULT SendMessageA(HWND, UINT, WPARAM, LPARAM) { return 0; }
inline BOOL    PostMessageA(HWND, UINT, WPARAM, LPARAM) { return TRUE; }
inline LRESULT SendDlgItemMessageA(HWND, int, UINT, WPARAM, LPARAM) { return 0; }
inline LRESULT DefWindowProcA(HWND, UINT, WPARAM, LPARAM) { return 0; }
inline void    PostQuitMessage(int) {}
inline BOOL    EndDialog(HWND, INT_PTR) { return TRUE; }
inline LONG_PTR GetWindowLongPtrA(HWND, int) { return 0; }
inline LONG_PTR SetWindowLongPtrA(HWND, int, LONG_PTR) { return 0; }
inline LONG    GetWindowLongA(HWND, int) { return 0; }
inline LONG    SetWindowLongA(HWND, int, LONG) { return 0; }
inline HWND    SetCapture(HWND) { return nullptr; }
inline BOOL    ReleaseCapture() { return TRUE; }
inline HWND    GetCapture() { return nullptr; }
inline HCURSOR SetCursor(HCURSOR) { return nullptr; }
inline HCURSOR LoadCursorA(HINSTANCE, LPCSTR) { return nullptr; }
inline HICON   LoadIconA(HINSTANCE, LPCSTR) { return nullptr; }
inline int     ShowCursor(BOOL) { return 0; }
inline BOOL    ClipCursor(const RECT *) { return TRUE; }
inline UINT_PTR SetTimer(HWND, UINT_PTR id, UINT, TIMERPROC) { return id; }
inline BOOL    KillTimer(HWND, UINT_PTR) { return TRUE; }
inline int     GetSystemMetrics(int) { return 0; }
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
