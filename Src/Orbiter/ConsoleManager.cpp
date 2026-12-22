#include "ConsoleManager.h"

#include <windows.h>

bool ConsoleManager::IsConsoleExclusive(void) {
#ifdef _WIN32
    DWORD pids[2];
    DWORD num_pids = GetConsoleProcessList(pids, 2);
    return num_pids <= 1;
#else
    return false; // the terminal, if any, belongs to whoever started us
#endif
}

void ConsoleManager::ShowConsole(bool show)
{
#ifdef _WIN32
    HWND wnd = GetConsoleWindow();
    if (wnd)
        ShowWindow(wnd, show ? SW_SHOW : SW_HIDE);
#endif
}
