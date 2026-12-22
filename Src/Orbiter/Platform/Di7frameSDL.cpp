// Copyright (c) Orbiter contributors
// Licensed under the MIT License

// ======================================================================
// SDL implementation of the input framework declared in Di7frame.h
// (the Windows build implements it with DirectInput 8 in Di7frame.cpp).
// The keyboard and joystick are exposed through the same device interface
// the core already polls, so Input.cpp and Orbiter.cpp are shared.
// ======================================================================

#include "Di7frame.h"
#include "Win32OnSDL.h"
#include <vector>
#include <map>

using namespace orbiter::platform;

namespace {

struct ScanMap { SDL_Scancode sc; BYTE dik; };
const ScanMap g_scanmap[] = {
	{SDL_SCANCODE_ESCAPE, 0x01}, {SDL_SCANCODE_1, 0x02}, {SDL_SCANCODE_2, 0x03}, {SDL_SCANCODE_3, 0x04},
	{SDL_SCANCODE_4, 0x05}, {SDL_SCANCODE_5, 0x06}, {SDL_SCANCODE_6, 0x07}, {SDL_SCANCODE_7, 0x08},
	{SDL_SCANCODE_8, 0x09}, {SDL_SCANCODE_9, 0x0A}, {SDL_SCANCODE_0, 0x0B}, {SDL_SCANCODE_MINUS, 0x0C},
	{SDL_SCANCODE_EQUALS, 0x0D}, {SDL_SCANCODE_BACKSPACE, 0x0E}, {SDL_SCANCODE_TAB, 0x0F},
	{SDL_SCANCODE_Q, 0x10}, {SDL_SCANCODE_W, 0x11}, {SDL_SCANCODE_E, 0x12}, {SDL_SCANCODE_R, 0x13},
	{SDL_SCANCODE_T, 0x14}, {SDL_SCANCODE_Y, 0x15}, {SDL_SCANCODE_U, 0x16}, {SDL_SCANCODE_I, 0x17},
	{SDL_SCANCODE_O, 0x18}, {SDL_SCANCODE_P, 0x19}, {SDL_SCANCODE_LEFTBRACKET, 0x1A},
	{SDL_SCANCODE_RIGHTBRACKET, 0x1B}, {SDL_SCANCODE_RETURN, 0x1C}, {SDL_SCANCODE_LCTRL, 0x1D},
	{SDL_SCANCODE_A, 0x1E}, {SDL_SCANCODE_S, 0x1F}, {SDL_SCANCODE_D, 0x20}, {SDL_SCANCODE_F, 0x21},
	{SDL_SCANCODE_G, 0x22}, {SDL_SCANCODE_H, 0x23}, {SDL_SCANCODE_J, 0x24}, {SDL_SCANCODE_K, 0x25},
	{SDL_SCANCODE_L, 0x26}, {SDL_SCANCODE_SEMICOLON, 0x27}, {SDL_SCANCODE_APOSTROPHE, 0x28},
	{SDL_SCANCODE_GRAVE, 0x29}, {SDL_SCANCODE_LSHIFT, 0x2A}, {SDL_SCANCODE_BACKSLASH, 0x2B},
	{SDL_SCANCODE_Z, 0x2C}, {SDL_SCANCODE_X, 0x2D}, {SDL_SCANCODE_C, 0x2E}, {SDL_SCANCODE_V, 0x2F},
	{SDL_SCANCODE_B, 0x30}, {SDL_SCANCODE_N, 0x31}, {SDL_SCANCODE_M, 0x32}, {SDL_SCANCODE_COMMA, 0x33},
	{SDL_SCANCODE_PERIOD, 0x34}, {SDL_SCANCODE_SLASH, 0x35}, {SDL_SCANCODE_RSHIFT, 0x36},
	{SDL_SCANCODE_KP_MULTIPLY, 0x37}, {SDL_SCANCODE_LALT, 0x38}, {SDL_SCANCODE_SPACE, 0x39},
	{SDL_SCANCODE_CAPSLOCK, 0x3A}, {SDL_SCANCODE_F1, 0x3B}, {SDL_SCANCODE_F2, 0x3C}, {SDL_SCANCODE_F3, 0x3D},
	{SDL_SCANCODE_F4, 0x3E}, {SDL_SCANCODE_F5, 0x3F}, {SDL_SCANCODE_F6, 0x40}, {SDL_SCANCODE_F7, 0x41},
	{SDL_SCANCODE_F8, 0x42}, {SDL_SCANCODE_F9, 0x43}, {SDL_SCANCODE_F10, 0x44},
	{SDL_SCANCODE_NUMLOCKCLEAR, 0x45}, {SDL_SCANCODE_SCROLLLOCK, 0x46}, {SDL_SCANCODE_KP_7, 0x47},
	{SDL_SCANCODE_KP_8, 0x48}, {SDL_SCANCODE_KP_9, 0x49}, {SDL_SCANCODE_KP_MINUS, 0x4A},
	{SDL_SCANCODE_KP_4, 0x4B}, {SDL_SCANCODE_KP_5, 0x4C}, {SDL_SCANCODE_KP_6, 0x4D},
	{SDL_SCANCODE_KP_PLUS, 0x4E}, {SDL_SCANCODE_KP_1, 0x4F}, {SDL_SCANCODE_KP_2, 0x50},
	{SDL_SCANCODE_KP_3, 0x51}, {SDL_SCANCODE_KP_0, 0x52}, {SDL_SCANCODE_KP_PERIOD, 0x53},
	{SDL_SCANCODE_NONUSBACKSLASH, 0x56}, {SDL_SCANCODE_F11, 0x57}, {SDL_SCANCODE_F12, 0x58},
	{SDL_SCANCODE_KP_ENTER, 0x9C}, {SDL_SCANCODE_RCTRL, 0x9D}, {SDL_SCANCODE_KP_DIVIDE, 0xB5},
	{SDL_SCANCODE_PRINTSCREEN, 0xB7}, {SDL_SCANCODE_RALT, 0xB8}, {SDL_SCANCODE_PAUSE, 0xC5},
	{SDL_SCANCODE_HOME, 0xC7}, {SDL_SCANCODE_UP, 0xC8}, {SDL_SCANCODE_PAGEUP, 0xC9},
	{SDL_SCANCODE_LEFT, 0xCB}, {SDL_SCANCODE_RIGHT, 0xCD}, {SDL_SCANCODE_END, 0xCF},
	{SDL_SCANCODE_DOWN, 0xD0}, {SDL_SCANCODE_PAGEDOWN, 0xD1}, {SDL_SCANCODE_INSERT, 0xD2},
	{SDL_SCANCODE_DELETE, 0xD3},
};

// ----------------------------------------------------------------------
// Keyboard
// ----------------------------------------------------------------------
class KeyboardDevice : public IDirectInputDevice8 {
public:
	HRESULT Acquire() override { ClearKeyEvents(); return DI_OK; }
	HRESULT Unacquire() override { return DI_OK; }
	HRESULT Poll() override { return DI_OK; }

	// 256 bytes indexed by key code; bit 7 set while the key is down
	HRESULT GetDeviceState(DWORD size, void *data) override
	{
		if (!data || size < 256) return DIERR_INVALIDPARAM;
		memset(data, 0, size);
		int n = 0;
		const bool *state = SDL_GetKeyboardState(&n);
		if (!state) return DI_OK;
		BYTE *out = (BYTE *)data;
		for (const ScanMap &m : g_scanmap)
			if ((int)m.sc < n && state[m.sc]) out[m.dik] = 0x80;
		return DI_OK;
	}

	// Buffered key transitions since the last call
	HRESULT GetDeviceData(DWORD, DIDEVICEOBJECTDATA *data, DWORD *inout, DWORD) override
	{
		if (!inout) return DIERR_INVALIDPARAM;
		DWORD cap = *inout, n = 0;
		KeyEvent ev;
		while (n < cap && PollKeyEvent(ev)) {
			if (data) {
				data[n].dwOfs = ev.dik;
				data[n].dwData = ev.down ? 0x80 : 0;
				data[n].dwTimeStamp = (DWORD)SDL_GetTicks();
				data[n].dwSequence = ++seq;
				data[n].uAppData = 0;
			}
			n++;
		}
		*inout = n;
		return DI_OK;
	}
	HRESULT SetProperty(DIPropertyId, const DIPROPHEADER *) override { return DI_OK; }
	HRESULT GetCapabilities(DIDEVCAPS *caps) override { if (caps) memset(caps, 0, sizeof(*caps)); return DI_OK; }
private:
	DWORD seq = 0;
};

// ----------------------------------------------------------------------
// Joystick
// ----------------------------------------------------------------------
class JoystickDevice : public IDirectInputDevice8 {
public:
	explicit JoystickDevice(SDL_Joystick *j) : joy(j) {}
	~JoystickDevice() override { if (joy) SDL_CloseJoystick(joy); }
	HRESULT Acquire() override { return joy ? DI_OK : DIERR_UNPLUGGED; }
	HRESULT Unacquire() override { return DI_OK; }
	HRESULT Poll() override { SDL_UpdateJoysticks(); return DI_OK; }

	HRESULT GetDeviceState(DWORD size, void *data) override
	{
		if (!data || size < sizeof(DIJOYSTATE2)) return DIERR_INVALIDPARAM;
		if (!joy || !SDL_JoystickConnected(joy)) return DIERR_INPUTLOST;
		DIJOYSTATE2 *js = (DIJOYSTATE2 *)data;
		memset(js, 0, sizeof(*js));
		static const size_t axisOfs[8] = {DIJOFS_X, DIJOFS_Y, DIJOFS_Z, DIJOFS_RX, DIJOFS_RY, DIJOFS_RZ,
		                                  DIJOFS_SLIDER(0), DIJOFS_SLIDER(1)};
		int naxes = SDL_GetNumJoystickAxes(joy);
		for (int i = 0; i < 8; i++) {
			LONG lo = -1000, hi = 1000;
			auto r = range.find(axisOfs[i]);
			if (r != range.end()) { lo = r->second.first; hi = r->second.second; }
			double v = i < naxes ? (SDL_GetJoystickAxis(joy, i) + 32768.0) / 65535.0 : 0.5;
			*(LONG *)((BYTE *)js + axisOfs[i]) = lo + (LONG)(v * (hi - lo));
		}
		int nhats = SDL_GetNumJoystickHats(joy);
		for (int i = 0; i < 4; i++) {
			DWORD pov = 0xFFFFFFFF;
			if (i < nhats) {
				switch (SDL_GetJoystickHat(joy, i)) {
				case SDL_HAT_UP: pov = 0; break;        case SDL_HAT_RIGHTUP: pov = 4500; break;
				case SDL_HAT_RIGHT: pov = 9000; break;  case SDL_HAT_RIGHTDOWN: pov = 13500; break;
				case SDL_HAT_DOWN: pov = 18000; break;  case SDL_HAT_LEFTDOWN: pov = 22500; break;
				case SDL_HAT_LEFT: pov = 27000; break;  case SDL_HAT_LEFTUP: pov = 31500; break;
				default: break;
				}
			}
			js->rgdwPOV[i] = pov;
		}
		int nbtn = SDL_GetNumJoystickButtons(joy);
		for (int i = 0; i < 128 && i < nbtn; i++)
			js->rgbButtons[i] = SDL_GetJoystickButton(joy, i) ? 0x80 : 0;
		return DI_OK;
	}
	HRESULT GetDeviceData(DWORD, DIDEVICEOBJECTDATA *, DWORD *inout, DWORD) override { if (inout) *inout = 0; return DI_OK; }

	HRESULT SetProperty(DIPropertyId prop, const DIPROPHEADER *hdr) override
	{
		if (!hdr) return DIERR_INVALIDPARAM;
		if (prop == DIPROP_RANGE_ID) {
			// only axes the device has can be configured
			static const size_t axisOfs[8] = {DIJOFS_X, DIJOFS_Y, DIJOFS_Z, DIJOFS_RX, DIJOFS_RY, DIJOFS_RZ,
			                                  DIJOFS_SLIDER(0), DIJOFS_SLIDER(1)};
			int naxes = joy ? SDL_GetNumJoystickAxes(joy) : 0;
			int idx = -1;
			for (int i = 0; i < 8; i++) if (axisOfs[i] == hdr->dwObj) idx = i;
			if (idx < 0 || idx >= naxes) return DIERR_OBJECTNOTFOUND;
			const DIPROPRANGE *r = (const DIPROPRANGE *)hdr;
			range[hdr->dwObj] = {r->lMin, r->lMax};
		}
		return DI_OK; // dead zone and saturation are applied by the core's own mapping
	}
	HRESULT GetCapabilities(DIDEVCAPS *caps) override
	{
		if (!caps) return DIERR_INVALIDPARAM;
		memset(caps, 0, sizeof(*caps));
		caps->dwFlags = DIDC_ATTACHED;
		if (joy) {
			caps->dwAxes = (DWORD)SDL_GetNumJoystickAxes(joy);
			caps->dwButtons = (DWORD)SDL_GetNumJoystickButtons(joy);
			caps->dwPOVs = (DWORD)SDL_GetNumJoystickHats(joy);
		}
		return DI_OK;
	}
private:
	SDL_Joystick *joy;
	std::map<size_t, std::pair<LONG, LONG>> range;
};

std::vector<SDL_JoystickID> g_joyIds;

} // namespace

namespace orbiter { namespace platform {
BYTE ScancodeToDIK(SDL_Scancode sc)
{
	for (const ScanMap &m : g_scanmap) if (m.sc == sc) return m.dik;
	return 0;
}
SDL_Scancode DIKToScancode(BYTE dik)
{
	for (const ScanMap &m : g_scanmap) if (m.dik == dik) return m.sc;
	return SDL_SCANCODE_UNKNOWN;
}
}}

// ======================================================================
// CDIFramework7
// ======================================================================
CDIFramework7::CDIFramework7()
{
	m_pDI = NULL;
	m_pdidKbdDevice = NULL;
	m_pdidMouseDevice = NULL;
	m_pdidJoyDevice = NULL;
	m_bUseKbd = TRUE;
	m_bUseJoy = FALSE;
	jList.descJoy = NULL;
	jList.nJoy = 0;
}

CDIFramework7::~CDIFramework7() { Destroy(); }

HRESULT CDIFramework7::Create(HINSTANCE)
{
	if (!SDL_WasInit(SDL_INIT_JOYSTICK)) SDL_InitSubSystem(SDL_INIT_JOYSTICK);
	// Enumerate attached joysticks
	g_joyIds.clear();
	delete[] jList.descJoy; jList.descJoy = NULL; jList.nJoy = 0;
	int n = 0;
	SDL_JoystickID *ids = SDL_GetJoysticks(&n);
	if (ids && n > 0) {
		jList.descJoy = new DIDEVICEINSTANCE[n];
		memset(jList.descJoy, 0, sizeof(DIDEVICEINSTANCE) * n);
		for (int i = 0; i < n; i++) {
			g_joyIds.push_back(ids[i]);
			const char *name = SDL_GetJoystickNameForID(ids[i]);
			DIDEVICEINSTANCE &d = jList.descJoy[i];
			d.dwSize = sizeof(d);
			strncpy(d.tszProductName, name ? name : "Joystick", MAX_PATH - 1);
			strncpy(d.tszInstanceName, name ? name : "Joystick", MAX_PATH - 1);
		}
		jList.nJoy = (DWORD)n;
	}
	SDL_free(ids);
	return S_OK;
}

VOID CDIFramework7::Destroy()
{
	DestroyDevices();
	delete[] jList.descJoy;
	jList.descJoy = NULL;
	jList.nJoy = 0;
}

VOID CDIFramework7::GetJoysticks(DIDEVICEINSTANCE **dev, DWORD *pdwCount)
{
	*dev = jList.descJoy;
	*pdwCount = jList.nJoy;
}

HRESULT CDIFramework7::CreateDevice(HWND, LPDIRECTINPUT8, LPDIRECTINPUTDEVICE8, GUID, const DIDATAFORMAT *, DWORD)
{
	return E_NOTIMPL; // devices are created by the typed functions below
}

HRESULT CDIFramework7::CreateKbdDevice(HWND)
{
	if (m_pdidKbdDevice) m_pdidKbdDevice->Release();
	m_pdidKbdDevice = new KeyboardDevice;
	return S_OK;
}

HRESULT CDIFramework7::CreateMouseDevice(HWND) { return S_OK; } // the mouse is handled through window messages

HRESULT CDIFramework7::CreateJoyDevice(HWND, DWORD idx)
{
	DestroyJoyDevice();
	if (idx >= g_joyIds.size()) return E_FAIL;
	SDL_Joystick *joy = SDL_OpenJoystick(g_joyIds[idx]);
	if (!joy) return E_FAIL;
	m_pdidJoyDevice = new JoystickDevice(joy);
	m_bUseJoy = TRUE;
	return S_OK;
}

void CDIFramework7::DestroyJoyDevice()
{
	if (m_pdidJoyDevice) { m_pdidJoyDevice->Release(); m_pdidJoyDevice = NULL; }
	m_bUseJoy = FALSE;
}

void CDIFramework7::DestroyDevices()
{
	if (m_pdidKbdDevice) { m_pdidKbdDevice->Release(); m_pdidKbdDevice = NULL; }
	m_pdidMouseDevice = NULL;
	DestroyJoyDevice();
}
