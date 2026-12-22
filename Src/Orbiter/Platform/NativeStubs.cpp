// Copyright (c) Orbiter contributors
// Licensed under the MIT License

// ======================================================================
// Native counterparts of core components that are implemented with Win32
// dialogs on Windows and have no portable implementation yet.
//
// The Launchpad (scenario browser, module and video configuration) is the
// main one: here it is an empty shell, and a session is started from the
// command line (-S/--scenario). When the session ends, the application
// exits instead of returning to the Launchpad.
// ======================================================================

#include "Orbiter.h"
#include "Launchpad.h"
#include "TabVideo.h"
#include "console_ng.h"
#include "Memstat.h"
#include "htmlctrl.h"
#include "CustomControls.h"
#include "DlgCtrl.h"
#include "Log.h"
#include <cstdio>
#include <fstream>

// ----------------------------------------------------------------------
// Launchpad
// ----------------------------------------------------------------------
namespace orbiter {

LaunchpadDialog::LaunchpadDialog (Orbiter *app)
{
}

LaunchpadDialog::~LaunchpadDialog ()
{
}

bool LaunchpadDialog::Create (bool startvideotab) { return true; }
void LaunchpadDialog::Hide () {}

// Called when a simulation session has ended and control would return to the
// Launchpad: without one, that is the end of the application.
void LaunchpadDialog::Show () { PostQuitMessage (0); }

bool LaunchpadDialog::ConsumeMessage (LPMSG msg) { return false; }
LaunchpadTab *LaunchpadDialog::GetTab (UINT i) const { return nullptr; }
HTREEITEM LaunchpadDialog::RegisterExtraParam (LaunchpadItem *item, HTREEITEM parent) { return nullptr; }
bool LaunchpadDialog::UnregisterExtraParam (LaunchpadItem *item) { return false; }
HTREEITEM LaunchpadDialog::FindExtraParam (const char *name, const HTREEITEM parent) { return nullptr; }
void LaunchpadDialog::WriteExtraParams () {}
void LaunchpadDialog::ShowWaitPage (bool show, long mem_committed) {}
void LaunchpadDialog::UpdateWaitProgress () {}

void DefVideoTab::OnGraphicsClientLoaded (oapi::GraphicsClient *gc, const PSTR moduleName) {}

// ----------------------------------------------------------------------
// Console of the no-graphics server
// ----------------------------------------------------------------------
ConsoleNG::ConsoleNG (Orbiter *pOrbiter)
	: m_pOrbiter (pOrbiter), m_hWnd (NULL), m_hStatWnd (NULL), m_hThread (NULL)
{
}

ConsoleNG::~ConsoleNG () {}
bool ConsoleNG::ParseCmd () { return false; }
void ConsoleNG::Echo (const char *str) const { if (str) puts (str); }
void ConsoleNG::EchoIntro () const { puts ("Orbiter server console (commands are not available in this build)"); }
bool ConsoleNG::DestroyStatDlg () { return false; }

} // namespace orbiter

// ----------------------------------------------------------------------
// Memory statistics: resident set size of the process, in bytes
// ----------------------------------------------------------------------
HMODULE MemStat::hLib = NULL;
bool MemStat::bLib = false;

MemStat::MemStat () : hProc (NULL), pGetProcessMemoryInfo (NULL), active (true) {}
MemStat::~MemStat () {}

long MemStat::HeapUsage ()
{
	std::ifstream statm ("/proc/self/statm");
	long total = 0, resident = 0;
	if (!(statm >> total >> resident)) return 0;
	return resident * sysconf (_SC_PAGESIZE);
}

// ----------------------------------------------------------------------
// Win32 custom controls and the embedded HTML viewer: not available
// ----------------------------------------------------------------------
void RegisterHtmlCtrl (HINSTANCE hInstance, BOOL active) {}
void CustomCtrl::RegisterClass (HINSTANCE hInstance) {}
void oapiRegisterCustomControls (HINSTANCE hInst) {}
void oapiUnregisterCustomControls (HINSTANCE hInst) {}

// ----------------------------------------------------------------------
// class LaunchpadItem: add-on defined entries of the Launchpad "Extra" tab
// (interface in OrbiterAPI.h). Add-ons can still create and register them;
// there is no dialog to open them from.
// ----------------------------------------------------------------------
LaunchpadItem::LaunchpadItem () { hItem = 0; }
LaunchpadItem::~LaunchpadItem () {}
char *LaunchpadItem::Name () { return 0; }
char *LaunchpadItem::Description () { return 0; }
bool LaunchpadItem::OpenDialog (HINSTANCE hInst, HWND hLaunchpad, int resId, DLGPROC pDlg) { return false; }
bool LaunchpadItem::clbkOpen (HWND hLaunchpad) { return false; }
int LaunchpadItem::clbkWriteConfig () { return 0; }
