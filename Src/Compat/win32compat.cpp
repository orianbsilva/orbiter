// Copyright (c) Orbiter contributors
// Licensed under the MIT License
// Portable implementations of the few Win32 calls with a platform-neutral meaning.

#include <windows.h>
#include <shlobj.h>
#include <chrono>
#include <thread>
#include <filesystem>
#include <system_error>
#include <dlfcn.h>
#include <dirent.h>
#include <fcntl.h>
#include <mutex>
#include <unordered_map>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <link.h>
#include <map>
#include <algorithm>
#include <limits.h>
#include <string>

namespace fs = std::filesystem;
static thread_local DWORD g_lastError = 0;
static const auto g_start = std::chrono::steady_clock::now();

void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

DWORD GetTickCount()
{
	using namespace std::chrono;
	return (DWORD)duration_cast<milliseconds>(steady_clock::now() - g_start).count();
}
DWORD timeGetTime() { return GetTickCount(); }

BOOL QueryPerformanceCounter(LARGE_INTEGER *count)
{
	using namespace std::chrono;
	count->QuadPart = duration_cast<nanoseconds>(steady_clock::now() - g_start).count();
	return TRUE;
}
BOOL QueryPerformanceFrequency(LARGE_INTEGER *freq) { freq->QuadPart = 1000000000LL; return TRUE; }

void OutputDebugStringA(const char *msg) { if (msg) fputs(msg, stderr); }

int MessageBoxA(HWND, const char *text, const char *caption, UINT type)
{
	fprintf(stderr, "[%s] %s\n", caption ? caption : "Orbiter", text ? text : "");
	switch (type & 0xF) {
	case MB_YESNO: case MB_YESNOCANCEL: return IDYES;
	default: return IDOK;
	}
}

DWORD GetModuleFileNameA(HMODULE hModule, char *buf, DWORD size)
{
	if (!buf || !size) return 0;
	buf[0] = 0;
	if (hModule) {
		struct link_map *lm = nullptr;
		if (dlinfo((void *)hModule, RTLD_DI_LINKMAP, &lm) != 0 || !lm || !lm->l_name) return 0;
		strncpy(buf, lm->l_name, size - 1);
		buf[size - 1] = 0;
		return (DWORD)strlen(buf);
	}
	ssize_t n = readlink("/proc/self/exe", buf, size - 1);
	if (n < 0) n = 0;
	buf[n] = 0;
	return (DWORD)n;
}

DWORD GetCurrentDirectoryA(DWORD size, char *buf)
{
	if (!getcwd(buf, size)) { if (size) buf[0] = 0; return 0; }
	return (DWORD)strlen(buf);
}
BOOL SetCurrentDirectoryA(const char *dir) { return chdir(dir) == 0; }

BOOL CreateDirectoryA(const char *dir, void *)
{
	std::error_code ec;
	return fs::create_directory(dir, ec) ? TRUE : FALSE;
}
BOOL DeleteFileA(const char *path) { std::error_code ec; return fs::remove(path, ec) ? TRUE : FALSE; }
BOOL CopyFileA(const char *from, const char *to, BOOL failIfExists)
{
	std::error_code ec;
	fs::copy_file(from, to, failIfExists ? fs::copy_options::none : fs::copy_options::overwrite_existing, ec);
	return ec ? FALSE : TRUE;
}
BOOL MoveFileA(const char *from, const char *to) { std::error_code ec; fs::rename(from, to, ec); return ec ? FALSE : TRUE; }

DWORD GetFileAttributesA(const char *path)
{
	std::error_code ec;
	auto st = fs::status(path, ec);
	if (ec || !fs::exists(st)) return INVALID_FILE_ATTRIBUTES;
	return fs::is_directory(st) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

DWORD GetLastError() { return g_lastError; }
void SetLastError(DWORD err) { g_lastError = err; }

static void FillSystemTime(SYSTEMTIME *st, bool local)
{
	using namespace std::chrono;
	auto now = system_clock::now();
	time_t t = system_clock::to_time_t(now);
	struct tm tmv;
	if (local) localtime_r(&t, &tmv); else gmtime_r(&t, &tmv);
	st->wYear = (WORD)(tmv.tm_year + 1900); st->wMonth = (WORD)(tmv.tm_mon + 1);
	st->wDayOfWeek = (WORD)tmv.tm_wday; st->wDay = (WORD)tmv.tm_mday;
	st->wHour = (WORD)tmv.tm_hour; st->wMinute = (WORD)tmv.tm_min; st->wSecond = (WORD)tmv.tm_sec;
	st->wMilliseconds = (WORD)(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
}
void GetLocalTime(SYSTEMTIME *st) { FillSystemTime(st, true); }
void GetSystemTime(SYSTEMTIME *st) { FillSystemTime(st, false); }

DWORD GetCurrentThreadId() { return (DWORD)std::hash<std::thread::id>()(std::this_thread::get_id()); }
DWORD GetCurrentProcessId() { return (DWORD)getpid(); }

// ----------------------------------------------------------------------
// Paths: Orbiter data and add-ons name files the Windows way (backslashes,
// arbitrary letter case, ".dll"). NativePath maps such a name onto an existing
// file where one can be found.
// ----------------------------------------------------------------------

// Directory listings keyed by lower-cased name, refreshed when the directory changes
namespace {
struct DirListing { struct timespec mtime{}; std::unordered_map<std::string, std::string> names; };
std::mutex g_dirMutex;
std::unordered_map<std::string, DirListing> g_dirCache;

std::string Lower(std::string s)
{
	for (char &c : s) c = (char)tolower((unsigned char)c);
	return s;
}

// Finds the entry of 'dir' that equals 'name' ignoring case. Caller holds g_dirMutex.
bool FindIgnoringCase(const std::string &dir, const std::string &name, std::string &actual)
{
	struct stat st;
	if (syscall(SYS_newfstatat, AT_FDCWD, dir.c_str(), &st, 0) != 0 || !S_ISDIR(st.st_mode)) return false;
	DirListing &l = g_dirCache[dir];
	if (l.names.empty() || l.mtime.tv_sec != st.st_mtim.tv_sec || l.mtime.tv_nsec != st.st_mtim.tv_nsec) {
		l.names.clear();
		l.mtime = st.st_mtim;
		int fd = (int)syscall(SYS_openat, AT_FDCWD, dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (fd < 0) return false;
		if (DIR *d = fdopendir(fd)) {
			while (struct dirent *e = readdir(d)) l.names.emplace(Lower(e->d_name), e->d_name);
			closedir(d);
		} else close(fd);
	}
	auto it = l.names.find(Lower(name));
	if (it == l.names.end()) return false;
	actual = it->second;
	return true;
}

inline bool Exists(const std::string &p)
{
	struct stat st;
	return syscall(SYS_newfstatat, AT_FDCWD, p.c_str(), &st, 0) == 0;
}
} // namespace

std::string Win32Compat_NativePath(const char *winpath)
{
	std::string p(winpath ? winpath : "");
	std::replace(p.begin(), p.end(), '\\', '/');
	if (p.size() >= 2 && p[1] == ':' && isalpha((unsigned char)p[0])) p.erase(0, 2); // drive letter
	if (p.empty() || Exists(p)) return p;

	// Resolve component by component, ignoring case
	std::lock_guard<std::mutex> lock(g_dirMutex);
	std::string out = p[0] == '/' ? "/" : "";
	size_t pos = 0;
	bool lost = false; // no existing prefix any more: keep the remainder as given
	while (pos < p.size()) {
		size_t end = p.find('/', pos);
		if (end == std::string::npos) end = p.size();
		std::string comp = p.substr(pos, end - pos);
		pos = end + 1;
		if (comp.empty()) continue;
		std::string cand = out.empty() ? comp : (out.back() == '/' ? out + comp : out + "/" + comp);
		if (!lost && comp != "." && comp != ".." && !Exists(cand)) {
			std::string actual;
			if (FindIgnoringCase(out.empty() ? "." : out, comp, actual))
				cand = out.empty() ? actual : (out.back() == '/' ? out + actual : out + "/" + actual);
			else
				lost = true;
		}
		out = cand;
	}
	if (p.back() == '/' && !out.empty() && out.back() != '/') out += '/';
	return out;
}

static LibraryHook g_onLoad = nullptr, g_onUnload = nullptr;
static std::map<void *, int> g_libRefs;

void Win32Compat_SetLibraryHooks(LibraryHook onLoad, LibraryHook onUnload)
{
	g_onLoad = onLoad;
	g_onUnload = onUnload;
}

// Loads a module. A ".dll" name is tried as ".so". The load hook runs once per
// module, standing in for DllMain(DLL_PROCESS_ATTACH).
HMODULE LoadLibraryA(const char *path)
{
	std::string p = Win32Compat_NativePath(path);
	std::error_code ec;
	if (p.size() > 4 && !strcasecmp(p.c_str() + p.size() - 4, ".dll")) {
		std::string so = Win32Compat_NativePath((p.substr(0, p.size() - 4) + ".so").c_str());
		if (fs::exists(so, ec)) p = so;
	}
	if (p.find('/') == std::string::npos && fs::exists(p, ec)) p = "./" + p; // never search system paths for local files
	void *h = dlopen(p.c_str(), RTLD_NOW | RTLD_LOCAL);
	if (!h) {
		fprintf(stderr, "LoadLibrary(%s): %s\n", p.c_str(), dlerror());
		SetLastError(126); // ERROR_MOD_NOT_FOUND
		return nullptr;
	}
	if (g_libRefs[h]++ == 0 && g_onLoad) g_onLoad((HMODULE)h);
	return (HMODULE)h;
}

BOOL FreeLibrary(HMODULE hModule)
{
	if (!hModule) return FALSE;
	auto it = g_libRefs.find((void *)hModule);
	if (it != g_libRefs.end() && --it->second == 0) {
		if (g_onUnload) g_onUnload(hModule);
		g_libRefs.erase(it);
	}
	return dlclose((void *)hModule) == 0;
}

FARPROC GetProcAddress(HMODULE hModule, const char *name)
{
	return (FARPROC)dlsym(hModule ? (void *)hModule : RTLD_DEFAULT, name);
}
HMODULE GetModuleHandleA(const char *name)
{
	if (!name) return (HMODULE)dlopen(nullptr, RTLD_NOW);
	return (HMODULE)dlopen(name, RTLD_NOW | RTLD_NOLOAD);
}

// UTF-8 <-> wchar_t. Only CP_UTF8/CP_ACP with UTF-8 data are meaningful here.
int MultiByteToWideChar(UINT, DWORD, const char *src, int nsrc, wchar_t *dst, int ndst)
{
	if (!src) return 0;
	std::string in = nsrc < 0 ? std::string(src) : std::string(src, (size_t)nsrc);
	std::wstring out;
	for (size_t i = 0; i < in.size();) {
		unsigned char c = (unsigned char)in[i];
		uint32_t cp; int n;
		if (c < 0x80) { cp = c; n = 1; }
		else if ((c >> 5) == 0x6) { cp = c & 0x1F; n = 2; }
		else if ((c >> 4) == 0xE) { cp = c & 0x0F; n = 3; }
		else if ((c >> 3) == 0x1E) { cp = c & 0x07; n = 4; }
		else { cp = c; n = 1; } // not UTF-8: pass the byte through (Latin-1)
		if (i + n > in.size()) { cp = c; n = 1; }
		for (int k = 1; k < n; k++) cp = (cp << 6) | ((unsigned char)in[i + k] & 0x3F);
		out.push_back((wchar_t)cp);
		i += n;
	}
	int need = (int)out.size() + (nsrc < 0 ? 1 : 0);
	if (!dst || !ndst) return need;
	int n = std::min(need, ndst);
	for (int i = 0; i < n; i++) dst[i] = i < (int)out.size() ? out[i] : L'\0';
	return n;
}

int WideCharToMultiByte(UINT, DWORD, const wchar_t *src, int nsrc, char *dst, int ndst, const char *, BOOL *usedDef)
{
	if (usedDef) *usedDef = FALSE;
	if (!src) return 0;
	size_t len = nsrc < 0 ? wcslen(src) : (size_t)nsrc;
	std::string out;
	for (size_t i = 0; i < len; i++) {
		uint32_t cp = (uint32_t)src[i];
		if (cp < 0x80) out.push_back((char)cp);
		else if (cp < 0x800) { out.push_back((char)(0xC0 | (cp >> 6))); out.push_back((char)(0x80 | (cp & 0x3F))); }
		else if (cp < 0x10000) { out.push_back((char)(0xE0 | (cp >> 12))); out.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); out.push_back((char)(0x80 | (cp & 0x3F))); }
		else { out.push_back((char)(0xF0 | (cp >> 18))); out.push_back((char)(0x80 | ((cp >> 12) & 0x3F))); out.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); out.push_back((char)(0x80 | (cp & 0x3F))); }
	}
	int need = (int)out.size() + (nsrc < 0 ? 1 : 0);
	if (!dst || !ndst) return need;
	int n = std::min(need, ndst);
	for (int i = 0; i < n; i++) dst[i] = i < (int)out.size() ? out[i] : '\0';
	return n;
}

int SHCreateDirectoryExA(HWND, const char *path, const SECURITY_ATTRIBUTES *)
{
	std::string p(path ? path : "");
	std::replace(p.begin(), p.end(), '\\', '/');
	std::error_code ec;
	fs::create_directories(p, ec);
	return ec ? 1 : ERROR_SUCCESS;
}
