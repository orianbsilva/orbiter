// Copyright (c) Orbiter contributors
// Licensed under the MIT License
//
// Minimal stand-in for <windows.h> on non-Windows platforms.
// It provides the Win32 type names, constants and a handful of inline
// helpers that the Orbiter sources still reference, so that the code base
// compiles natively. It is NOT an implementation of the Win32 API: window,
// GDI and dialog functions are inert stubs. Real windowing and input go
// through SDL (see Src/Orbiter/Platform).

#ifndef ORBITER_COMPAT_WINDOWS_H
#define ORBITER_COMPAT_WINDOWS_H

#ifdef _WIN32
#error "The compatibility windows.h must not be on the include path on Windows"
#endif

#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cwchar>
#include <cctype>
#include <cmath>
#include <ctime>
#include <strings.h>
#include <unistd.h>
#include <alloca.h>
#include <sys/stat.h>
#include <algorithm>

// ---------------------------------------------------------------------
// Calling conventions and storage attributes
// ---------------------------------------------------------------------
// Non-empty so that "friend INT_PTR CALLBACK ::Proc(...)" still parses.
#define CALLBACK __attribute__(())
#define WINAPI
#define APIENTRY
#define WINAPIV
#define PASCAL
#define __stdcall
#define __cdecl
#define _cdecl
#define __fastcall
#define _fastcall
#define __forceinline inline __attribute__((always_inline))
#define __declspec(x) __attribute__((visibility("default")))
#define FAR
#define NEAR
#define CONST const
#define IN
#define OUT
#define OPTIONAL
#define VOID void

// ---------------------------------------------------------------------
// Scalar types (LONG and DWORD are 32 bit on Windows, also on Win64)
// ---------------------------------------------------------------------
typedef int                BOOL;
typedef unsigned char      BYTE;
typedef unsigned char      UCHAR;
typedef unsigned char      BOOLEAN;
typedef uint16_t           WORD;
typedef uint16_t           USHORT;
typedef int16_t            SHORT;
typedef uint32_t           DWORD;
typedef uint32_t           ULONG;
typedef int32_t            LONG;
typedef int                INT;
typedef unsigned int       UINT;
typedef float              FLOAT;
typedef double             DOUBLE;
typedef char               CHAR;
typedef wchar_t            WCHAR;
typedef char               TCHAR;
typedef int8_t             INT8;
typedef uint8_t            UINT8;
typedef int16_t            INT16;
typedef uint16_t           UINT16;
typedef int32_t            INT32;
typedef uint32_t           UINT32;
typedef int64_t            INT64;
typedef uint64_t           UINT64;
typedef int64_t            LONGLONG;
typedef uint64_t           ULONGLONG;
typedef int32_t            LONG32;
typedef uint32_t           ULONG32;
typedef uint32_t           DWORD32;
typedef uint64_t           DWORD64;
typedef uint64_t           DWORDLONG;
typedef int64_t            __int64;
typedef int32_t            __int32;
typedef int16_t            __int16;
typedef int8_t             __int8;
typedef intptr_t           INT_PTR;
typedef uintptr_t          UINT_PTR;
typedef intptr_t           LONG_PTR;
typedef uintptr_t          ULONG_PTR;
typedef uintptr_t          DWORD_PTR;
typedef size_t             SIZE_T;
typedef intptr_t           SSIZE_T;
typedef UINT_PTR           WPARAM;
typedef LONG_PTR           LPARAM;
typedef LONG_PTR           LRESULT;
typedef int32_t            HRESULT;
typedef WORD               ATOM;
typedef DWORD              COLORREF;
typedef DWORD              LCID;
typedef WORD               LANGID;

typedef char              *LPSTR, *PSTR, *LPTSTR, *PTSTR, *LPCH, *PCHAR;
typedef const char        *LPCSTR, *PCSTR, *LPCTSTR, *PCTSTR;
typedef wchar_t           *LPWSTR, *PWSTR;
typedef const wchar_t     *LPCWSTR, *PCWSTR;
typedef void              *LPVOID, *PVOID;
typedef const void        *LPCVOID;
typedef BYTE              *LPBYTE, *PBYTE;
typedef WORD              *LPWORD, *PWORD;
typedef DWORD             *LPDWORD, *PDWORD;
typedef LONG              *LPLONG, *PLONG;
typedef int               *LPINT, *PINT;
typedef BOOL              *LPBOOL, *PBOOL;
typedef UINT              *PUINT;
typedef FLOAT             *PFLOAT;
typedef COLORREF          *LPCOLORREF;

#define TEXT(x)  x
#define _T(x)    x
#define __TEXT(x) x

// ---------------------------------------------------------------------
// Handles. All opaque; distinct types keep overloads and typos honest.
// ---------------------------------------------------------------------
typedef void *HANDLE;
typedef HANDLE *PHANDLE, *LPHANDLE;
#define DECLARE_HANDLE(name) struct name##__ { int unused; }; typedef struct name##__ *name
DECLARE_HANDLE(HWND);
DECLARE_HANDLE(HINSTANCE);
DECLARE_HANDLE(HDC);
DECLARE_HANDLE(HBITMAP);
DECLARE_HANDLE(HFONT);
DECLARE_HANDLE(HPEN);
DECLARE_HANDLE(HBRUSH);
DECLARE_HANDLE(HICON);
DECLARE_HANDLE(HMENU);
DECLARE_HANDLE(HKEY);
DECLARE_HANDLE(HRGN);
DECLARE_HANDLE(HPALETTE);
DECLARE_HANDLE(HACCEL);
DECLARE_HANDLE(HRSRC);
DECLARE_HANDLE(HMONITOR);
DECLARE_HANDLE(HHOOK);
DECLARE_HANDLE(HIMAGELIST);
DECLARE_HANDLE(HTREEITEM);
DECLARE_HANDLE(HDROP);
typedef HINSTANCE HMODULE;
typedef HICON     HCURSOR;
typedef void     *HGDIOBJ;
typedef void     *HGLOBAL;
typedef void     *HLOCAL;
typedef HKEY     *PHKEY;

#ifndef TRUE
#define TRUE  1
#define FALSE 0
#endif
#ifndef NULL
#define NULL 0
#endif
#define MAX_PATH   260
#define _MAX_PATH  260
#define _MAX_FNAME 256
#define _MAX_DIR   256
#define _MAX_EXT   256
#define _MAX_DRIVE 3
#define INFINITE   0xFFFFFFFF
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)
#define HWND_DESKTOP   ((HWND)0)
#define HWND_TOP       ((HWND)0)
#define HWND_BOTTOM    ((HWND)1)
#define HWND_TOPMOST   ((HWND)-1)
#define HWND_NOTOPMOST ((HWND)-2)

// ---------------------------------------------------------------------
// HRESULT
// ---------------------------------------------------------------------
#define S_OK           ((HRESULT)0)
#define S_FALSE        ((HRESULT)1)
#define E_FAIL         ((HRESULT)0x80004005)
#define E_NOTIMPL      ((HRESULT)0x80004001)
#define E_OUTOFMEMORY  ((HRESULT)0x8007000E)
#define E_INVALIDARG   ((HRESULT)0x80070057)
#define E_NOINTERFACE  ((HRESULT)0x80004002)
#define E_POINTER      ((HRESULT)0x80004003)
#define E_ABORT        ((HRESULT)0x80004004)
#define E_UNEXPECTED   ((HRESULT)0x8000FFFF)
#define SUCCEEDED(hr)  (((HRESULT)(hr)) >= 0)
#define FAILED(hr)     (((HRESULT)(hr)) < 0)
#define NOERROR        0
#define ERROR_SUCCESS  0

// ---------------------------------------------------------------------
// Word/byte helpers
// ---------------------------------------------------------------------
#define LOWORD(l)        ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l)        ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define LOBYTE(w)        ((BYTE)(((DWORD_PTR)(w)) & 0xff))
#define HIBYTE(w)        ((BYTE)((((DWORD_PTR)(w)) >> 8) & 0xff))
#define MAKEWORD(a, b)   ((WORD)(((BYTE)(((DWORD_PTR)(a)) & 0xff)) | ((WORD)((BYTE)(((DWORD_PTR)(b)) & 0xff))) << 8))
#define MAKELONG(a, b)   ((LONG)(((WORD)(((DWORD_PTR)(a)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(b)) & 0xffff))) << 16))
#define MAKEWPARAM(l, h) ((WPARAM)(DWORD)MAKELONG(l, h))
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)MAKELONG(l, h))
#define MAKELRESULT(l, h) ((LRESULT)(DWORD)MAKELONG(l, h))
#define GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#define GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))
#define GET_WHEEL_DELTA_WPARAM(wParam) ((short)HIWORD(wParam))
#define GET_KEYSTATE_WPARAM(wParam)    (LOWORD(wParam))
#define WHEEL_DELTA 120
#define RGB(r,g,b)       ((COLORREF)(((BYTE)(r)|((WORD)((BYTE)(g))<<8))|(((DWORD)(BYTE)(b))<<16)))
#define GetRValue(rgb)   (LOBYTE(rgb))
#define GetGValue(rgb)   (LOBYTE(((WORD)(rgb)) >> 8))
#define GetBValue(rgb)   (LOBYTE((rgb)>>16))
#define MAKEINTRESOURCE(i)  ((LPSTR)((ULONG_PTR)((WORD)(i))))
#define MAKEINTRESOURCEA(i) MAKEINTRESOURCE(i)
#define MAKEFOURCC(ch0, ch1, ch2, ch3) \
	((DWORD)(BYTE)(ch0) | ((DWORD)(BYTE)(ch1) << 8) | ((DWORD)(BYTE)(ch2) << 16) | ((DWORD)(BYTE)(ch3) << 24))
#define ZeroMemory(p, n)       memset((p), 0, (n))
#define CopyMemory(d, s, n)    memcpy((d), (s), (n))
#define MoveMemory(d, s, n)    memmove((d), (s), (n))
#define FillMemory(p, n, v)    memset((p), (v), (n))
#define UNREFERENCED_PARAMETER(P) (void)(P)
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#define ARRAYSIZE(a) _countof(a)
#define DUMMYUNIONNAME
#define DUMMYSTRUCTNAME

// ---------------------------------------------------------------------
// Structures
// ---------------------------------------------------------------------
typedef struct tagRECT  { LONG left, top, right, bottom; } RECT, *PRECT, *LPRECT;
typedef const RECT *LPCRECT;
typedef struct tagPOINT { LONG x, y; } POINT, *PPOINT, *LPPOINT;
typedef struct tagPOINTS { SHORT x, y; } POINTS;
typedef struct tagSIZE  { LONG cx, cy; } SIZE, *PSIZE, *LPSIZE;

typedef struct tagMSG {
	HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt;
} MSG, *PMSG, *LPMSG;

typedef union _LARGE_INTEGER {
	struct { DWORD LowPart; LONG HighPart; };
	struct { DWORD LowPart; LONG HighPart; } u;
	LONGLONG QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;

typedef union _ULARGE_INTEGER {
	struct { DWORD LowPart; DWORD HighPart; };
	struct { DWORD LowPart; DWORD HighPart; } u;
	ULONGLONG QuadPart;
} ULARGE_INTEGER, *PULARGE_INTEGER;

typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME, *PFILETIME, *LPFILETIME;
typedef struct _SYSTEMTIME {
	WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;

typedef struct _GUID {
	uint32_t Data1; uint16_t Data2; uint16_t Data3; uint8_t Data4[8];
} GUID, IID, CLSID, *LPGUID;
typedef const GUID &REFGUID;
typedef const GUID &REFIID;
typedef const GUID &REFCLSID;
inline bool operator==(const GUID &a, const GUID &b) { return !memcmp(&a, &b, sizeof(GUID)); }
inline bool operator!=(const GUID &a, const GUID &b) { return !(a == b); }

#pragma pack(push, 1)
typedef struct tagBITMAPFILEHEADER {
	WORD bfType; DWORD bfSize; WORD bfReserved1; WORD bfReserved2; DWORD bfOffBits;
} BITMAPFILEHEADER, *PBITMAPFILEHEADER, *LPBITMAPFILEHEADER;
#pragma pack(pop)

typedef struct tagBITMAPINFOHEADER {
	DWORD biSize; LONG biWidth; LONG biHeight; WORD biPlanes; WORD biBitCount;
	DWORD biCompression; DWORD biSizeImage; LONG biXPelsPerMeter; LONG biYPelsPerMeter;
	DWORD biClrUsed; DWORD biClrImportant;
} BITMAPINFOHEADER, *PBITMAPINFOHEADER, *LPBITMAPINFOHEADER;
typedef struct tagRGBQUAD { BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct tagBITMAPINFO { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; } BITMAPINFO, *PBITMAPINFO, *LPBITMAPINFO;
typedef struct tagBITMAP {
	LONG bmType, bmWidth, bmHeight, bmWidthBytes; WORD bmPlanes, bmBitsPixel; LPVOID bmBits;
} BITMAP, *PBITMAP, *LPBITMAP;
typedef struct tagPALETTEENTRY { BYTE peRed, peGreen, peBlue, peFlags; } PALETTEENTRY, *LPPALETTEENTRY;
#define BI_RGB       0
#define BI_BITFIELDS 3
#define DIB_RGB_COLORS 0

#define LF_FACESIZE 32
typedef struct tagLOGFONTA {
	LONG lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight;
	BYTE lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily;
	CHAR lfFaceName[LF_FACESIZE];
} LOGFONT, LOGFONTA, *PLOGFONT, *LPLOGFONT;
typedef struct tagTEXTMETRICA {
	LONG tmHeight, tmAscent, tmDescent, tmInternalLeading, tmExternalLeading, tmAveCharWidth, tmMaxCharWidth,
	     tmWeight, tmOverhang, tmDigitizedAspectX, tmDigitizedAspectY;
	BYTE tmFirstChar, tmLastChar, tmDefaultChar, tmBreakChar, tmItalic, tmUnderlined, tmStruckOut, tmPitchAndFamily, tmCharSet;
} TEXTMETRIC, TEXTMETRICA, *LPTEXTMETRIC;

typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;

typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef INT_PTR (CALLBACK *DLGPROC)(HWND, UINT, WPARAM, LPARAM);
typedef void    (CALLBACK *TIMERPROC)(HWND, UINT, UINT_PTR, DWORD);
typedef INT_PTR (*FARPROC)();
typedef DWORD   (WINAPI *LPTHREAD_START_ROUTINE)(LPVOID);

#include "win32/winuser_defs.h"
#include "win32/crt_compat.h"
#include "win32/winbase_stubs.h"

#endif // ORBITER_COMPAT_WINDOWS_H
