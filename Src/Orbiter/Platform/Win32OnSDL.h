// Copyright (c) Orbiter contributors
// Licensed under the MIT License
// Internal interface of the native platform layer.
#ifndef ORBITER_PLATFORM_WIN32ONSDL_H
#define ORBITER_PLATFORM_WIN32ONSDL_H

#include <windows.h>
#include <SDL3/SDL.h>

namespace orbiter { namespace platform {

struct KeyEvent { BYTE dik; bool down; };

SDL_Window *MainWindow();

// Keyboard transitions recorded by the message pump, in DirectInput key codes
// (identical to OAPI_KEY_*). Consumed by the buffered keyboard device.
bool PollKeyEvent(KeyEvent &ev);
void ClearKeyEvents();

// SDL scancode <-> DirectInput key code
BYTE ScancodeToDIK(SDL_Scancode sc);
SDL_Scancode DIKToScancode(BYTE dik);

}} // namespace orbiter::platform

#endif
