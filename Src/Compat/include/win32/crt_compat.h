// Copyright (c) Orbiter contributors
// Licensed under the MIT License
// MSVC C runtime names mapped to their POSIX / ISO C equivalents.
#ifndef ORBITER_COMPAT_CRT_H
#define ORBITER_COMPAT_CRT_H

#include <cerrno>
#include <fcntl.h>

#define _stricmp   strcasecmp
#define stricmp    strcasecmp
#define _strcmpi   strcasecmp
#define strcmpi    strcasecmp
#define _strnicmp  strncasecmp
#define strnicmp   strncasecmp
#define _strdup    strdup
#define _snprintf  snprintf
#define _vsnprintf vsnprintf
#define _snwprintf swprintf
#define _fileno    fileno
#define _isnan     std::isnan
#define _finite    std::isfinite
#define _hypot     hypot
#define _copysign  copysign
#define _chdir     chdir
#define _getcwd    getcwd
#define _rmdir     rmdir
#define _unlink    unlink
#define _access    access
#define _alloca    alloca
#define _getpid    getpid
#define _fseeki64  fseeko
#define _ftelli64  ftello
#define _atoi64    atoll
#define _strtoui64 strtoull
#define _strtoi64  strtoll
#define _popen     popen
#define _pclose    pclose
#define _putenv    putenv
#define _execl     execl
#define _tzset     tzset
#define _open      open
#define _close     close
#define _read      read
#define _write     write
#define _lseek     lseek
#define _O_RDONLY  O_RDONLY
#define _O_BINARY  0
#define _O_TEXT    0
#define O_BINARY   0
#define _mkdir(p)  mkdir((p), 0777)
#define _TRUNCATE  ((size_t)-1)
#define _CRT_WARN  0
#define _ASSERT(x) ((void)0)
#define _ASSERTE(x) ((void)0)
#define _RPT0(...) ((void)0)
#define _RPT1(...) ((void)0)
#define _RPTF0(...) ((void)0)
#define _CrtSetDbgFlag(x) (0)
#define _CRTDBG_ALLOC_MEM_DF 0
#define _CRTDBG_LEAK_CHECK_DF 0
#define _CRTDBG_REPORT_FLAG 0
#define _CrtDumpMemoryLeaks() (0)
#define __debugbreak() __builtin_trap()
typedef int errno_t;

inline char *_strupr(char *s) { for (char *p = s; *p; ++p) *p = (char)toupper((unsigned char)*p); return s; }
inline char *_strlwr(char *s) { for (char *p = s; *p; ++p) *p = (char)tolower((unsigned char)*p); return s; }
#define strupr _strupr
#define strlwr _strlwr

inline char *_itoa(int value, char *buf, int radix)
{
	if (radix == 10)      sprintf(buf, "%d", value);
	else if (radix == 16) sprintf(buf, "%x", (unsigned)value);
	else if (radix == 8)  sprintf(buf, "%o", (unsigned)value);
	else {
		char tmp[40]; int i = 0; unsigned v = (unsigned)value;
		do { int d = v % radix; tmp[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= radix; } while (v);
		int j = 0; while (i) buf[j++] = tmp[--i];
		buf[j] = 0;
	}
	return buf;
}
#define itoa _itoa
inline char *_gcvt(double v, int digits, char *buf) { sprintf(buf, "%.*g", digits, v); return buf; }
inline char *_ltoa(long value, char *buf, int radix) { return _itoa((int)value, buf, radix); }

// --- "secure" CRT -----------------------------------------------------
inline errno_t strcpy_s(char *dst, size_t n, const char *src)
{
	if (!dst || !n) return EINVAL;
	if (!src) { dst[0] = 0; return EINVAL; }
	size_t len = strlen(src);
	if (len >= n) { dst[0] = 0; return ERANGE; }
	memcpy(dst, src, len + 1);
	return 0;
}
template <size_t N> inline errno_t strcpy_s(char (&dst)[N], const char *src) { return strcpy_s(dst, N, src); }

inline errno_t strncpy_s(char *dst, size_t n, const char *src, size_t count)
{
	if (!dst || !n) return EINVAL;
	if (!src) { dst[0] = 0; return EINVAL; }
	size_t len = strnlen(src, count == _TRUNCATE ? n - 1 : count);
	if (len >= n) {
		if (count == _TRUNCATE) len = n - 1;
		else { dst[0] = 0; return ERANGE; }
	}
	memcpy(dst, src, len);
	dst[len] = 0;
	return 0;
}
template <size_t N> inline errno_t strncpy_s(char (&dst)[N], const char *src, size_t count) { return strncpy_s(dst, N, src, count); }

inline errno_t strcat_s(char *dst, size_t n, const char *src)
{
	if (!dst || !n) return EINVAL;
	size_t l = strnlen(dst, n);
	if (l >= n) return EINVAL;
	return strcpy_s(dst + l, n - l, src ? src : "");
}
template <size_t N> inline errno_t strcat_s(char (&dst)[N], const char *src) { return strcat_s(dst, N, src); }

inline errno_t strncat_s(char *dst, size_t n, const char *src, size_t count)
{
	if (!dst || !n) return EINVAL;
	size_t l = strnlen(dst, n);
	if (l >= n) return EINVAL;
	return strncpy_s(dst + l, n - l, src ? src : "", count);
}
template <size_t N> inline errno_t strncat_s(char (&dst)[N], const char *src, size_t count) { return strncat_s(dst, N, src, count); }

inline int vsprintf_s(char *dst, size_t n, const char *fmt, va_list ap) { return vsnprintf(dst, n, fmt, ap); }
template <size_t N> inline int vsprintf_s(char (&dst)[N], const char *fmt, va_list ap) { return vsnprintf(dst, N, fmt, ap); }
inline int vsnprintf_s(char *dst, size_t n, size_t, const char *fmt, va_list ap) { return vsnprintf(dst, n, fmt, ap); }
inline int _vsnprintf_s(char *dst, size_t n, size_t, const char *fmt, va_list ap) { return vsnprintf(dst, n, fmt, ap); }

#if defined(__GNUC__)
#define ORBITER_PRINTF_FMT(a, b) __attribute__((format(printf, a, b)))
#else
#define ORBITER_PRINTF_FMT(a, b)
#endif
inline int sprintf_s(char *dst, size_t n, const char *fmt, ...) ORBITER_PRINTF_FMT(3, 4);
inline int sprintf_s(char *dst, size_t n, const char *fmt, ...)
{
	va_list ap; va_start(ap, fmt); int r = vsnprintf(dst, n, fmt, ap); va_end(ap); return r;
}
template <size_t N, typename... A> inline int sprintf_s(char (&dst)[N], const char *fmt, A... a) { return snprintf(dst, N, fmt, a...); }
inline int _snprintf_s(char *dst, size_t n, size_t, const char *fmt, ...) ORBITER_PRINTF_FMT(4, 5);
inline int _snprintf_s(char *dst, size_t n, size_t, const char *fmt, ...)
{
	va_list ap; va_start(ap, fmt); int r = vsnprintf(dst, n, fmt, ap); va_end(ap); return r;
}
template <size_t N, typename... A> inline int _snprintf_s(char (&dst)[N], size_t, const char *fmt, A... a) { return snprintf(dst, N, fmt, a...); }

// The *_s scanf family only differs for %s/%c/%[ (extra size argument); Orbiter
// uses them for numeric fields, so mapping to the plain versions is sufficient.
#define sscanf_s  sscanf
#define fscanf_s  fscanf
#define fprintf_s fprintf
#define printf_s  printf

inline errno_t fopen_s(FILE **f, const char *name, const char *mode) { *f = fopen(name, mode); return *f ? 0 : errno; }
inline errno_t localtime_s(struct tm *out, const time_t *t) { return localtime_r(t, out) ? 0 : errno; }
inline errno_t gmtime_s(struct tm *out, const time_t *t) { return gmtime_r(t, out) ? 0 : errno; }
inline errno_t _itoa_s(int v, char *buf, size_t, int radix) { _itoa(v, buf, radix); return 0; }
template <size_t N> inline errno_t _itoa_s(int v, char (&buf)[N], int radix) { _itoa(v, buf, radix); return 0; }
inline errno_t _strupr_s(char *s, size_t) { _strupr(s); return 0; }
inline errno_t _strlwr_s(char *s, size_t) { _strlwr(s); return 0; }
inline errno_t memcpy_s(void *d, size_t dn, const void *s, size_t n) { if (n > dn) return ERANGE; memcpy(d, s, n); return 0; }
inline char *strtok_s(char *s, const char *delim, char **ctx) { return strtok_r(s, delim, ctx); }

inline void _splitpath(const char *path, char *drive, char *dir, char *fname, char *ext)
{
	if (drive) drive[0] = 0;
	const char *slash = nullptr;
	for (const char *p = path; *p; ++p) if (*p == '/' || *p == '\\') slash = p;
	const char *base = slash ? slash + 1 : path;
	if (dir) { size_t n = (size_t)(base - path); memcpy(dir, path, n); dir[n] = 0; }
	const char *dot = strrchr(base, '.');
	if (fname) { size_t n = dot ? (size_t)(dot - base) : strlen(base); memcpy(fname, base, n); fname[n] = 0; }
	if (ext) strcpy(ext, dot ? dot : "");
}

// _fullpath: absolute form of a (Windows-style) relative path
static inline char *_fullpath(char *abs, const char *rel, size_t n)
{
	char tmp[4096], res[4096];
	size_t i = 0;
	for (; rel && rel[i] && i < sizeof(tmp) - 1; i++) tmp[i] = rel[i] == '\\' ? '/' : rel[i];
	tmp[i] = 0;
	if (!realpath(tmp, res)) return NULL;
	if (!abs) return strdup(res);
	if (strlen(res) + 1 > n) return NULL;
	return strcpy(abs, res);
}

#endif // ORBITER_COMPAT_CRT_H
