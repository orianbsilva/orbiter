// Copyright (c) Orbiter contributors
// Licensed under the MIT License
//
// Subset of the DirectInput 8 declarations used by the Orbiter core.
// IDirectInputDevice8 is declared here as a small abstract interface; the
// SDL-backed keyboard and joystick implementations live in
// Src/Orbiter/Platform/Di7frameSDL.cpp. Key codes (DIK_*) are identical to
// the OAPI_KEY_* values of the Orbiter SDK.
#ifndef ORBITER_COMPAT_DINPUT_H
#define ORBITER_COMPAT_DINPUT_H

#include "windows.h"

#define DI_OK                  S_OK
#define DI_NOEFFECT            S_FALSE
#define DI_BUFFEROVERFLOW      S_FALSE
#define DIERR_INPUTLOST        ((HRESULT)0x8007001E)
#define DIERR_NOTACQUIRED      ((HRESULT)0x8007000C)
#define DIERR_OTHERAPPHASPRIO  ((HRESULT)0x80070005)
#define DIERR_INVALIDPARAM     E_INVALIDARG
#define DIERR_NOTINITIALIZED   ((HRESULT)0x80070015)
#define DIERR_OBJECTNOTFOUND   ((HRESULT)0x80070002)
#define DIERR_REPORTFULL       ((HRESULT)0x80040205)
#define DIERR_UNPLUGGED        ((HRESULT)0x80040209)
#define DIERR_UNSUPPORTED      E_NOTIMPL
#define DIERR_ACQUIRED         ((HRESULT)0x800700AA)
#define DIERR_DEVICENOTREG     ((HRESULT)0x80040154)
#define DIERR_GENERIC          E_FAIL
#define DIERR_NOINTERFACE      E_NOINTERFACE
#define DIERR_OUTOFMEMORY      E_OUTOFMEMORY
#define DIERR_BADDRIVERVER     ((HRESULT)0x80070077)
#define DIERR_BETADIRECTINPUTVERSION ((HRESULT)0x80070481)
#define DIERR_OLDDIRECTINPUTVERSION  ((HRESULT)0x8007047E)
#define DIERR_HANDLEEXISTS     ((HRESULT)0x80070005)
#define DIERR_NOAGGREGATION    ((HRESULT)0x80040110)
#define DIERR_NOTFOUND         ((HRESULT)0x80070002)
#define DIERR_READONLY         ((HRESULT)0x80070005)
#define DIERR_ALREADYINITIALIZED ((HRESULT)0x800704DF)
#define DIERR_DEVICEFULL       ((HRESULT)0x80040201)
#define DIERR_MOREDATA         ((HRESULT)0x80040202)
#define DIERR_NOTDOWNLOADED    ((HRESULT)0x80040203)
#define DIERR_HASEFFECTS       ((HRESULT)0x80040204)
#define DIERR_NOTEXCLUSIVEACQUIRED ((HRESULT)0x80040205)
#define DIERR_INCOMPLETEEFFECT ((HRESULT)0x80040206)
#define DIERR_NOTBUFFERED      ((HRESULT)0x80040207)
#define DIERR_EFFECTPLAYING    ((HRESULT)0x80040208)
#define DIERR_INSUFFICIENTPRIVS ((HRESULT)0x80040200)
#define DIERR_MAPFILEFAIL      ((HRESULT)0x8004020B)

typedef struct DIJOYSTATE2 {
	LONG  lX, lY, lZ, lRx, lRy, lRz;
	LONG  rglSlider[2];
	DWORD rgdwPOV[4];
	BYTE  rgbButtons[128];
	LONG  lVX, lVY, lVZ, lVRx, lVRy, lVRz, rglVSlider[2];
	LONG  lAX, lAY, lAZ, lARx, lARy, lARz, rglASlider[2];
	LONG  lFX, lFY, lFZ, lFRx, lFRy, lFRz, rglFSlider[2];
} DIJOYSTATE2, *LPDIJOYSTATE2;

typedef struct DIDEVICEOBJECTDATA {
	DWORD dwOfs, dwData, dwTimeStamp, dwSequence;
	UINT_PTR uAppData;
} DIDEVICEOBJECTDATA, *LPDIDEVICEOBJECTDATA;

typedef struct DIDEVICEINSTANCEA {
	DWORD dwSize;
	GUID  guidInstance, guidProduct;
	DWORD dwDevType;
	CHAR  tszInstanceName[MAX_PATH];
	CHAR  tszProductName[MAX_PATH];
	GUID  guidFFDriver;
	WORD  wUsagePage, wUsage;
} DIDEVICEINSTANCE, DIDEVICEINSTANCEA, *LPDIDEVICEINSTANCE;
typedef const DIDEVICEINSTANCE *LPCDIDEVICEINSTANCE;

typedef struct DIDEVICEOBJECTINSTANCEA {
	DWORD dwSize; GUID guidType; DWORD dwOfs, dwType, dwFlags; CHAR tszName[MAX_PATH];
} DIDEVICEOBJECTINSTANCE, *LPDIDEVICEOBJECTINSTANCE;
typedef const DIDEVICEOBJECTINSTANCE *LPCDIDEVICEOBJECTINSTANCE;

typedef struct DIPROPHEADER { DWORD dwSize, dwHeaderSize, dwObj, dwHow; } DIPROPHEADER, *LPDIPROPHEADER;
typedef const DIPROPHEADER *LPCDIPROPHEADER;
typedef struct DIPROPDWORD { DIPROPHEADER diph; DWORD dwData; } DIPROPDWORD;
typedef struct DIPROPRANGE { DIPROPHEADER diph; LONG lMin, lMax; } DIPROPRANGE;
typedef struct DIDATAFORMAT { DWORD dwSize, dwObjSize, dwFlags, dwDataSize, dwNumObjs; void *rgodf; } DIDATAFORMAT;
typedef struct DIDEVCAPS { DWORD dwSize, dwFlags, dwDevType, dwAxes, dwButtons, dwPOVs; } DIDEVCAPS;

#define DIPH_DEVICE   0
#define DIPH_BYOFFSET 1
#define DIPH_BYID     2
enum DIPropertyId { DIPROP_BUFFERSIZE_ID = 1, DIPROP_RANGE_ID = 4, DIPROP_DEADZONE_ID = 5, DIPROP_SATURATION_ID = 6 };
#define DIPROP_BUFFERSIZE DIPROP_BUFFERSIZE_ID
#define DIPROP_RANGE      DIPROP_RANGE_ID
#define DIPROP_DEADZONE   DIPROP_DEADZONE_ID
#define DIPROP_SATURATION DIPROP_SATURATION_ID

#define DIJOFS_X            offsetof(DIJOYSTATE2, lX)
#define DIJOFS_Y            offsetof(DIJOYSTATE2, lY)
#define DIJOFS_Z            offsetof(DIJOYSTATE2, lZ)
#define DIJOFS_RX           offsetof(DIJOYSTATE2, lRx)
#define DIJOFS_RY           offsetof(DIJOYSTATE2, lRy)
#define DIJOFS_RZ           offsetof(DIJOYSTATE2, lRz)
#define DIJOFS_SLIDER(n)    (offsetof(DIJOYSTATE2, rglSlider) + (n) * sizeof(LONG))
#define DIJOFS_POV(n)       (offsetof(DIJOYSTATE2, rgdwPOV) + (n) * sizeof(DWORD))
#define DIJOFS_BUTTON(n)    (offsetof(DIJOYSTATE2, rgbButtons) + (n))

#define DISCL_EXCLUSIVE    0x01
#define DISCL_NONEXCLUSIVE 0x02
#define DISCL_FOREGROUND   0x04
#define DISCL_BACKGROUND   0x08
#define DISCL_NOWINKEY     0x10
#define DI8DEVCLASS_GAMECTRL 4
#define DIEDFL_ATTACHEDONLY  1
#define DIENUM_STOP     0
#define DIENUM_CONTINUE 1
#define DIDFT_AXIS      0x00000003
#define DIDFT_ALL       0x00000000
#define DIDC_ATTACHED   0x00000001

// Device interface. Methods mirror the DirectInput 8 ones the core calls.
struct IDirectInputDevice8 {
	virtual ~IDirectInputDevice8() {}
	virtual HRESULT Acquire() = 0;
	virtual HRESULT Unacquire() = 0;
	virtual HRESULT Poll() = 0;
	virtual HRESULT GetDeviceState(DWORD size, void *data) = 0;
	virtual HRESULT GetDeviceData(DWORD objsize, DIDEVICEOBJECTDATA *data, DWORD *inout, DWORD flags) = 0;
	virtual HRESULT SetProperty(DIPropertyId prop, const DIPROPHEADER *hdr) = 0;
	virtual HRESULT GetCapabilities(DIDEVCAPS *caps) = 0;
	virtual ULONG   Release() { delete this; return 0; }
};
typedef IDirectInputDevice8 *LPDIRECTINPUTDEVICE8;
struct IDirectInput8;
typedef IDirectInput8 *LPDIRECTINPUT8;

// Keyboard scan codes (identical to OAPI_KEY_*)
#define DIK_ESCAPE  0x01
#define DIK_LSHIFT  0x2A
#define DIK_RSHIFT  0x36
#define DIK_LCONTROL 0x1D
#define DIK_RCONTROL 0x9D
#define DIK_LMENU   0x38
#define DIK_RMENU   0xB8
#define DIK_F3      0x3D

#endif // ORBITER_COMPAT_DINPUT_H
