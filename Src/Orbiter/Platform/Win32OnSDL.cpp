// Copyright (c) Orbiter contributors
// Licensed under the MIT License

// ======================================================================
// Window, message queue and pointer functions for the native build.
//
// The Orbiter core is written against a small part of the Win32 window API:
// it registers a window class, creates one render window, runs a
// PeekMessage/DispatchMessage loop and handles WM_* messages in a window
// procedure. This file implements exactly that part on top of SDL3, so the
// core runs unchanged:
//
//   HWND               <-> SDL_Window*
//   PeekMessage et al. <-> SDL event queue, translated to WM_* messages
//   DispatchMessage    <-> call of the registered window procedure
//
// Screen coordinates are defined to coincide with the client coordinates of
// the window (Wayland does not expose global window positions).
// ======================================================================

#include <cmath>
#include <windows.h>
#include <SDL3/SDL.h>
#include <deque>
#include <map>
#include <string>
#include <unordered_map>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "Win32OnSDL.h"

namespace {

struct WindowData {
	WNDPROC proc = nullptr;
	std::unordered_map<int, LONG_PTR> longs;
	std::string title;
	bool destroying = false;
};

std::map<std::string, WNDPROC> g_classes;
std::unordered_map<SDL_Window *, WindowData> g_windows;
std::deque<MSG> g_queue;
SDL_Window *g_focus = nullptr;
SDL_Window *g_main = nullptr;
bool g_sdlReady = false;
static SDL_Window *g_dragLock = nullptr; // window whose cursor is locked for a drag
static float g_dragX = 0, g_dragY = 0;    // virtual cursor position while locked
bool g_imguiReady = false;
std::deque<orbiter::platform::KeyEvent> g_keyEvents;

inline SDL_Window *W(HWND h) { return reinterpret_cast<SDL_Window *>(h); }
inline HWND H(SDL_Window *w) { return reinterpret_cast<HWND>(w); }

WindowData *Data(HWND h)
{
	auto it = g_windows.find(W(h));
	return it == g_windows.end() ? nullptr : &it->second;
}

void EnsureSDL()
{
	if (g_sdlReady) return;
	// Orbiter draws its own cursor-independent UI; keep the compositor in charge of the window.
	SDL_SetHint(SDL_HINT_APP_NAME, "Orbiter");
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_JOYSTICK)) {
		fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
		return;
	}
	g_sdlReady = true;
}

WPARAM MouseKeyFlags()
{
	WPARAM f = 0;
	SDL_MouseButtonFlags b = SDL_GetMouseState(nullptr, nullptr);
	if (b & SDL_BUTTON_LMASK) f |= MK_LBUTTON;
	if (b & SDL_BUTTON_RMASK) f |= MK_RBUTTON;
	if (b & SDL_BUTTON_MMASK) f |= MK_MBUTTON;
	SDL_Keymod m = SDL_GetModState();
	if (m & SDL_KMOD_SHIFT) f |= MK_SHIFT;
	if (m & SDL_KMOD_CTRL) f |= MK_CONTROL;
	return f;
}

// SDL key code -> Win32 virtual key (only what message handlers inspect)
WPARAM VirtualKey(const SDL_KeyboardEvent &k)
{
	SDL_Keycode c = k.key;
	if (c >= SDLK_A && c <= SDLK_Z) return 'A' + (c - SDLK_A);
	if (c >= SDLK_0 && c <= SDLK_9) return '0' + (c - SDLK_0);
	if (c >= SDLK_F1 && c <= SDLK_F12) return VK_F1 + (c - SDLK_F1);
	switch (c) {
	case SDLK_ESCAPE: return VK_ESCAPE;
	case SDLK_RETURN: return VK_RETURN;
	case SDLK_TAB: return VK_TAB;
	case SDLK_BACKSPACE: return VK_BACK;
	case SDLK_SPACE: return VK_SPACE;
	case SDLK_LEFT: return VK_LEFT;
	case SDLK_RIGHT: return VK_RIGHT;
	case SDLK_UP: return VK_UP;
	case SDLK_DOWN: return VK_DOWN;
	case SDLK_HOME: return VK_HOME;
	case SDLK_END: return VK_END;
	case SDLK_PAGEUP: return VK_PRIOR;
	case SDLK_PAGEDOWN: return VK_NEXT;
	case SDLK_INSERT: return VK_INSERT;
	case SDLK_DELETE: return VK_DELETE;
	case SDLK_LSHIFT: case SDLK_RSHIFT: return VK_SHIFT;
	case SDLK_LCTRL: case SDLK_RCTRL: return VK_CONTROL;
	case SDLK_LALT: case SDLK_RALT: return VK_MENU;
	default: return 0;
	}
}

void Push(SDL_Window *w, UINT msg, WPARAM wp, LPARAM lp)
{
	MSG m{};
	m.hwnd = H(w); m.message = msg; m.wParam = wp; m.lParam = lp;
	m.time = (DWORD)SDL_GetTicks();
	g_queue.push_back(m);
}

// Translate one SDL event into zero or more window messages.
void Translate(const SDL_Event &e)
{
	if (g_imguiReady) ImGui_ImplSDL3_ProcessEvent(&e);

	switch (e.type) {
	case SDL_EVENT_QUIT:
		if (g_main) Push(g_main, WM_CLOSE, 0, 0);
		else { MSG m{}; m.message = WM_QUIT; g_queue.push_back(m); }
		break;
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		if (SDL_Window *w = SDL_GetWindowFromID(e.window.windowID); w && g_windows.count(w)) Push(w, WM_CLOSE, 0, 0);
		break;
	case SDL_EVENT_WINDOW_FOCUS_GAINED:
		if (SDL_Window *w = SDL_GetWindowFromID(e.window.windowID); w && g_windows.count(w)) {
			g_focus = w;
			Push(w, WM_ACTIVATE, WA_ACTIVE, 0);
			Push(w, WM_SETFOCUS, 0, 0);
		}
		break;
	case SDL_EVENT_WINDOW_FOCUS_LOST:
		if (SDL_Window *w = SDL_GetWindowFromID(e.window.windowID); w && g_windows.count(w)) {
			if (g_focus == w) g_focus = nullptr;
			Push(w, WM_KILLFOCUS, 0, 0);
			Push(w, WM_ACTIVATE, WA_INACTIVE, 0);
		}
		break;
	case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
		if (SDL_Window *w = SDL_GetWindowFromID(e.window.windowID); w && g_windows.count(w))
			Push(w, WM_SIZE, SIZE_RESTORED, MAKELPARAM(e.window.data1, e.window.data2));
		break;
	case SDL_EVENT_WINDOW_MINIMIZED:
		if (SDL_Window *w = SDL_GetWindowFromID(e.window.windowID); w && g_windows.count(w))
			Push(w, WM_SIZE, SIZE_MINIMIZED, 0);
		break;
	case SDL_EVENT_MOUSE_MOTION:
		if (g_dragLock) {
			// Cursor is locked for a camera drag: only the motion counts, and the window
			// procedure must keep seeing the point where the drag started
			g_dragX += e.motion.xrel;
			g_dragY += e.motion.yrel;
			break;
		}
		if (SDL_Window *w = SDL_GetWindowFromID(e.motion.windowID); w && g_windows.count(w))
			Push(w, WM_MOUSEMOVE, MouseKeyFlags(), MAKELPARAM((int)e.motion.x, (int)e.motion.y));
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (SDL_Window *w = SDL_GetWindowFromID(e.button.windowID); w && g_windows.count(w)) {
			bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
			UINT msg = 0;
			switch (e.button.button) {
			case SDL_BUTTON_LEFT:   msg = down ? WM_LBUTTONDOWN : WM_LBUTTONUP; break;
			case SDL_BUTTON_RIGHT:  msg = down ? WM_RBUTTONDOWN : WM_RBUTTONUP; break;
			case SDL_BUTTON_MIDDLE: msg = down ? WM_MBUTTONDOWN : WM_MBUTTONUP; break;
			}
			if (msg) Push(w, msg, MouseKeyFlags(), MAKELPARAM((int)e.button.x, (int)e.button.y));
		}
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		if (SDL_Window *w = SDL_GetWindowFromID(e.wheel.windowID); w && g_windows.count(w)) {
			int delta = (int)(e.wheel.y * WHEEL_DELTA);
			Push(w, WM_MOUSEWHEEL, MAKEWPARAM(MouseKeyFlags(), (short)delta),
			     MAKELPARAM((int)e.wheel.mouse_x, (int)e.wheel.mouse_y));
		}
		break;
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP: {
		bool down = e.type == SDL_EVENT_KEY_DOWN;
		if (!e.key.repeat) {
			BYTE dik = orbiter::platform::ScancodeToDIK(e.key.scancode);
			if (dik) g_keyEvents.push_back({dik, down});
			if (g_keyEvents.size() > 256) g_keyEvents.pop_front();
		}
		if (SDL_Window *w = SDL_GetWindowFromID(e.key.windowID); w && g_windows.count(w))
			Push(w, down ? WM_KEYDOWN : WM_KEYUP, VirtualKey(e.key), 0);
		break; }
	case SDL_EVENT_TEXT_INPUT:
		if (SDL_Window *w = SDL_GetWindowFromID(e.text.windowID); w && g_windows.count(w))
			for (const char *c = e.text.text; c && *c; ++c)
				if ((unsigned char)*c < 0x80) Push(w, WM_CHAR, (WPARAM)*c, 0);
		break;
	default:
		break;
	}
}

void PumpSDL()
{
	if (!g_sdlReady) return;
	SDL_Event e;
	while (SDL_PollEvent(&e)) Translate(e);
}

bool PopMessage(MSG *out, bool remove)
{
	if (g_queue.empty()) return false;
	*out = g_queue.front();
	if (remove) g_queue.pop_front();
	return true;
}

} // namespace

// ======================================================================
// Hooks used by the rest of the platform layer
// ======================================================================
namespace orbiter { namespace platform {

SDL_Window *MainWindow() { return g_main; }

bool PollKeyEvent(KeyEvent &ev)
{
	if (g_keyEvents.empty()) return false;
	ev = g_keyEvents.front();
	g_keyEvents.pop_front();
	return true;
}

void ClearKeyEvents() { g_keyEvents.clear(); }
void SetImGuiReady(bool ready) { g_imguiReady = ready; }

}} // namespace orbiter::platform

// ======================================================================
// Window classes and windows
// ======================================================================
ATOM RegisterClassA(const WNDCLASS *wc)
{
	if (!wc || !wc->lpszClassName || (uintptr_t)wc->lpszClassName < 0x10000) return 1; // atoms: nothing to record
	g_classes[wc->lpszClassName] = wc->lpfnWndProc;
	return 1;
}

HWND CreateWindowExA(DWORD, LPCSTR cls, LPCSTR title, DWORD style, int, int, int w, int h,
                     HWND, HMENU, HINSTANCE, LPVOID param)
{
	EnsureSDL();
	if (!g_sdlReady || !cls || (uintptr_t)cls < 0x10000) return nullptr;
	auto it = g_classes.find(cls);
	if (it == g_classes.end()) return nullptr;

	SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE; // resizable so tiling compositors can dock it
	bool fullscreen = (style & WS_POPUP) != 0; // Orbiter's "dummy" popup window is resized by the client
	if (w < 64) w = 1280;
	if (h < 64) h = 720;
	SDL_Window *win = SDL_CreateWindow(title ? title : "", w, h, flags);
	if (!win) {
		fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
		return nullptr;
	}
	if (fullscreen) SDL_SetWindowFullscreen(win, true);
	WindowData &d = g_windows[win];
	d.proc = it->second;
	d.title = title ? title : "";
	if (!g_main) g_main = win;

	CREATESTRUCT cs{};
	cs.lpCreateParams = param; cs.cx = w; cs.cy = h; cs.lpszName = title; cs.lpszClass = cls; cs.style = (LONG)style;
	if (d.proc) {
		d.proc(H(win), WM_NCCREATE, 0, (LPARAM)&cs);
		d.proc(H(win), WM_CREATE, 0, (LPARAM)&cs);
	}
	if (style & WS_VISIBLE) {
		SDL_ShowWindow(win);
		SDL_SyncWindow(win);
		g_focus = win;
	}
	return H(win);
}

BOOL IsWindow(HWND hWnd) { return hWnd && g_windows.count(W(hWnd)); }

BOOL ShowWindow(HWND hWnd, int cmd)
{
	if (!IsWindow(hWnd)) return FALSE;
	switch (cmd) {
	case SW_HIDE: SDL_HideWindow(W(hWnd)); break;
	case SW_MINIMIZE: case SW_SHOWMINIMIZED: SDL_MinimizeWindow(W(hWnd)); break;
	case SW_MAXIMIZE: SDL_ShowWindow(W(hWnd)); SDL_MaximizeWindow(W(hWnd)); break;
	default: SDL_ShowWindow(W(hWnd)); break;
	}
	return TRUE;
}

BOOL DestroyWindow(HWND hWnd)
{
	WindowData *d = Data(hWnd);
	if (!d || d->destroying) return FALSE;
	d->destroying = true;
	if (d->proc) {
		d->proc(hWnd, WM_DESTROY, 0, 0);
		d->proc(hWnd, WM_NCDESTROY, 0, 0);
	}
	SDL_Window *win = W(hWnd);
	// drop queued messages for the dead window
	for (auto it = g_queue.begin(); it != g_queue.end();)
		it = (it->hwnd == hWnd) ? g_queue.erase(it) : it + 1;
	g_windows.erase(win);
	if (g_focus == win) g_focus = nullptr;
	if (g_main == win) g_main = nullptr;
	SDL_DestroyWindow(win);
	return TRUE;
}

HWND SetFocus(HWND hWnd)
{
	HWND prev = H(g_focus);
	if (IsWindow(hWnd)) { SDL_RaiseWindow(W(hWnd)); g_focus = W(hWnd); }
	return prev;
}
HWND GetFocus() { return H(g_focus); }
HWND GetActiveWindow() { return H(g_focus); }
HWND GetForegroundWindow() { return H(g_focus); }

BOOL SetWindowPos(HWND hWnd, HWND, int x, int y, int cx, int cy, UINT flags)
{
	if (!IsWindow(hWnd)) return FALSE;
	if (!(flags & SWP_NOSIZE) && cx > 0 && cy > 0 && !(SDL_GetWindowFlags(W(hWnd)) & SDL_WINDOW_FULLSCREEN))
		SDL_SetWindowSize(W(hWnd), cx, cy);
	if (!(flags & SWP_NOMOVE)) SDL_SetWindowPosition(W(hWnd), x, y); // ignored by Wayland compositors
	if (flags & SWP_SHOWWINDOW) SDL_ShowWindow(W(hWnd));
	if (flags & SWP_HIDEWINDOW) SDL_HideWindow(W(hWnd));
	SDL_SyncWindow(W(hWnd));
	return TRUE;
}

BOOL SetWindowTextA(HWND hWnd, const char *text)
{
	WindowData *d = Data(hWnd);
	if (!d) return FALSE;
	d->title = text ? text : "";
	SDL_SetWindowTitle(W(hWnd), d->title.c_str());
	return TRUE;
}

int GetWindowTextA(HWND hWnd, char *buf, int n)
{
	if (!buf || n <= 0) return 0;
	buf[0] = 0;
	WindowData *d = Data(hWnd);
	if (!d) return 0;
	strncpy(buf, d->title.c_str(), (size_t)n - 1);
	buf[n - 1] = 0;
	return (int)strlen(buf);
}

LONG_PTR GetWindowLongPtrA(HWND hWnd, int index)
{
	WindowData *d = Data(hWnd);
	if (!d) return 0;
	if (index == GWLP_WNDPROC) return (LONG_PTR)d->proc;
	auto it = d->longs.find(index);
	return it == d->longs.end() ? 0 : it->second;
}

LONG_PTR SetWindowLongPtrA(HWND hWnd, int index, LONG_PTR value)
{
	WindowData *d = Data(hWnd);
	if (!d) return 0;
	LONG_PTR prev;
	if (index == GWLP_WNDPROC) { prev = (LONG_PTR)d->proc; d->proc = (WNDPROC)value; return prev; }
	prev = d->longs[index];
	d->longs[index] = value;
	return prev;
}

// ======================================================================
// Messages
// ======================================================================
LRESULT SendMessageA(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	WindowData *d = Data(hWnd);
	return (d && d->proc) ? d->proc(hWnd, msg, wParam, lParam) : 0;
}

BOOL PostMessageA(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (hWnd && !IsWindow(hWnd)) return FALSE;
	Push(W(hWnd), msg, wParam, lParam);
	return TRUE;
}

void PostQuitMessage(int code)
{
	MSG m{};
	m.message = WM_QUIT; m.wParam = (WPARAM)code;
	g_queue.push_back(m);
}

LRESULT DefWindowProcA(HWND hWnd, UINT msg, WPARAM, LPARAM)
{
	if (msg == WM_CLOSE) DestroyWindow(hWnd);
	return 0;
}

BOOL PeekMessageA(MSG *msg, HWND, UINT, UINT, UINT remove)
{
	PumpSDL();
	MSG m{};
	if (!PopMessage(&m, (remove & PM_REMOVE) != 0)) { if (msg) msg->message = WM_NULL; return FALSE; }
	if (msg) *msg = m;
	return TRUE;
}

// Blocks until a message is available. Returns FALSE for WM_QUIT.
BOOL GetMessageA(MSG *msg, HWND, UINT, UINT)
{
	MSG m{};
	for (;;) {
		PumpSDL();
		if (PopMessage(&m, true)) break;
		if (!g_sdlReady) { m.message = WM_QUIT; break; } // nothing can ever arrive
		SDL_Event e;
		if (SDL_WaitEventTimeout(&e, 100)) Translate(e);
	}
	if (msg) *msg = m;
	return m.message != WM_QUIT;
}

BOOL TranslateMessage(const MSG *) { return FALSE; } // WM_CHAR is produced from SDL text input

LRESULT DispatchMessageA(const MSG *msg)
{
	if (!msg || !msg->hwnd) return 0;
	WindowData *d = Data(msg->hwnd);
	return (d && d->proc) ? d->proc(msg->hwnd, msg->message, msg->wParam, msg->lParam) : 0;
}

// ======================================================================
// Pointer, keyboard state and geometry
// ======================================================================
int ShowCursor(BOOL show)
{
	if (!g_sdlReady) return 0;
	if (show) SDL_ShowCursor(); else SDL_HideCursor();
	return show ? 0 : -1;
}

static HWND g_capture = nullptr;
HWND SetCapture(HWND hWnd) { HWND p = g_capture; g_capture = hWnd; if (g_sdlReady) SDL_CaptureMouse(true); return p; }
BOOL ReleaseCapture()
{
	g_capture = nullptr;
	if (g_sdlReady) SDL_CaptureMouse(false);
	if (g_dragLock) {
		SDL_SetWindowRelativeMouseMode(g_dragLock, false);
		g_dragLock = nullptr;
	}
	return TRUE;
}
HWND GetCapture() { return g_capture; }

BOOL GetCursorPos(POINT *pt)
{
	if (!pt) return FALSE;
	float x = 0, y = 0;
	if (g_dragLock) { x = g_dragX; y = g_dragY; }
	else if (g_sdlReady) SDL_GetMouseState(&x, &y);
	pt->x = (LONG)lroundf(x); pt->y = (LONG)lroundf(y);
	return TRUE;
}

BOOL SetCursorPos(int x, int y)
{
	SDL_Window *w = g_focus ? g_focus : g_main;
	if (!w) return FALSE;
	// Orbiter warps the cursor back every frame while the camera is dragged and reads how far
	// it got since. Wayland does not let clients move the cursor, so the cursor is locked
	// instead (relative mode) and a virtual position stands in for it until the capture ends.
	if (g_capture) {
		if (!g_dragLock && SDL_SetWindowRelativeMouseMode(w, true))
			g_dragLock = w;
		if (g_dragLock) {
			// Keep the fraction of a pixel that the integer interface could not report
			g_dragX = (float)x + (g_dragX - lroundf(g_dragX));
			g_dragY = (float)y + (g_dragY - lroundf(g_dragY));
			return TRUE;
		}
	}
	SDL_WarpMouseInWindow(w, (float)x, (float)y);
	return TRUE;
}

BOOL ScreenToClient(HWND, POINT *) { return TRUE; } // identical coordinate systems
BOOL ClientToScreen(HWND, POINT *) { return TRUE; }

BOOL GetClientRect(HWND hWnd, RECT *r)
{
	if (!r) return FALSE;
	r->left = r->top = r->right = r->bottom = 0;
	if (!IsWindow(hWnd)) return FALSE;
	int w = 0, h = 0;
	SDL_GetWindowSizeInPixels(W(hWnd), &w, &h);
	r->right = w; r->bottom = h;
	return TRUE;
}
BOOL GetWindowRect(HWND hWnd, RECT *r) { return GetClientRect(hWnd, r); }

int GetSystemMetrics(int index)
{
	EnsureSDL();
	if (!g_sdlReady) return 0;
	if (index == SM_CXSCREEN || index == SM_CYSCREEN || index == SM_CXVIRTUALSCREEN || index == SM_CYVIRTUALSCREEN) {
		SDL_DisplayID disp = g_main ? SDL_GetDisplayForWindow(g_main) : SDL_GetPrimaryDisplay();
		const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(disp);
		if (!mode) return 0;
		return (index == SM_CXSCREEN || index == SM_CXVIRTUALSCREEN) ? mode->w : mode->h;
	}
	return 0; // no window decorations to account for
}

static SHORT KeyStateFor(int vk)
{
	if (!g_sdlReady) return 0;
	SDL_Keymod m = SDL_GetModState();
	bool down = false;
	switch (vk) {
	case VK_SHIFT:    down = (m & SDL_KMOD_SHIFT) != 0; break;
	case VK_LSHIFT:   down = (m & SDL_KMOD_LSHIFT) != 0; break;
	case VK_RSHIFT:   down = (m & SDL_KMOD_RSHIFT) != 0; break;
	case VK_CONTROL:  down = (m & SDL_KMOD_CTRL) != 0; break;
	case VK_LCONTROL: down = (m & SDL_KMOD_LCTRL) != 0; break;
	case VK_RCONTROL: down = (m & SDL_KMOD_RCTRL) != 0; break;
	case VK_MENU:     down = (m & SDL_KMOD_ALT) != 0; break;
	case VK_LMENU:    down = (m & SDL_KMOD_LALT) != 0; break;
	case VK_RMENU:    down = (m & SDL_KMOD_RALT) != 0; break;
	case VK_LBUTTON:  down = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0; break;
	case VK_RBUTTON:  down = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_RMASK) != 0; break;
	case VK_MBUTTON:  down = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_MMASK) != 0; break;
	default: break;
	}
	return down ? (SHORT)0x8000 : 0;
}
SHORT GetKeyState(int vk) { return KeyStateFor(vk); }
SHORT GetAsyncKeyState(int vk) { return KeyStateFor(vk); }

// ======================================================================
// Dear ImGui platform backend
// The core calls the Win32 backend entry points; here they forward to the
// SDL3 backend. Events reach ImGui directly from the SDL queue (Translate).
// ======================================================================
IMGUI_IMPL_API bool ImGui_ImplWin32_Init(void *hwnd)
{
	bool ok = ImGui_ImplSDL3_InitForVulkan(reinterpret_cast<SDL_Window *>(hwnd));
	g_imguiReady = ok;
	return ok;
}
IMGUI_IMPL_API void ImGui_ImplWin32_Shutdown()
{
	g_imguiReady = false;
	ImGui_ImplSDL3_Shutdown();
}
IMGUI_IMPL_API void ImGui_ImplWin32_NewFrame() { ImGui_ImplSDL3_NewFrame(); }
IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM) { return 0; }
