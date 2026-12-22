// Copyright (c) Orbiter contributors
// Licensed under the MIT License

// The DlgCtrl library provides Win32 custom dialog controls (gauges, switches,
// property lists) to add-on modules. There are no Win32 dialogs in the native
// build, so the control functions modules link against do nothing here. The
// registration functions are exported by the Orbiter core.

#include "DlgCtrl.h"

LRESULT FAR PASCAL MsgProc_Gauge (HWND, UINT, WPARAM, LPARAM) { return 0; }
LRESULT FAR PASCAL MsgProc_Switch (HWND, UINT, WPARAM, LPARAM) { return 0; }

void oapiSetGaugeParams (HWND, GAUGEPARAM *, bool) {}
void oapiSetGaugeRange (HWND, int, int, bool) {}
int  oapiSetGaugePos (HWND, int, bool) { return 0; }
int  oapiIncGaugePos (HWND, int, bool) { return 0; }
int  oapiGetGaugePos (HWND) { return 0; }

void oapiSetSwitchParams (HWND, SWITCHPARAM *, bool) {}
int  oapiSetSwitchState (HWND, int, bool) { return 0; }
int  oapiGetSwitchState (HWND) { return 0; }
