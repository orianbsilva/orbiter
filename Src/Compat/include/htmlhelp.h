// Copyright (c) Orbiter contributors
// Licensed under the MIT License
// HTML Help (.chm) is a Windows facility; on other platforms the call reports failure.
#ifndef ORBITER_COMPAT_HTMLHELP_H
#define ORBITER_COMPAT_HTMLHELP_H
#include "windows.h"
#define HH_DISPLAY_TOPIC 0x0000
#define HH_DISPLAY_TOC   0x0001
#define HH_CLOSE_ALL     0x0012
inline HWND HtmlHelpA(HWND, const char *, UINT, DWORD_PTR) { return nullptr; }
#define HtmlHelp HtmlHelpA
#endif
