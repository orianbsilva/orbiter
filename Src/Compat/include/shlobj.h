// Copyright (c) Orbiter contributors
// Licensed under the MIT License
#ifndef ORBITER_COMPAT_SHLOBJ_H
#define ORBITER_COMPAT_SHLOBJ_H
#include "windows.h"
// Creates the directory and any missing parents. Returns ERROR_SUCCESS on success.
int SHCreateDirectoryExA(HWND hWnd, const char *path, const SECURITY_ATTRIBUTES *sa);
#define SHCreateDirectoryEx SHCreateDirectoryExA
#endif
