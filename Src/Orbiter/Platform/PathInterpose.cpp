// Copyright (c) Orbiter contributors
// Licensed under the MIT License

// ======================================================================
// File name translation for the native build.
//
// Orbiter's core, its add-on modules and — most importantly — its data files
// (configuration, meshes, scenarios, and thousands of third-party add-ons)
// name files the Windows way: backslash separators and letter case that does
// not have to match the file system. Rather than patching every call site and
// leaving add-ons broken, the executable overrides the C library's file entry
// points and passes each name through Win32Compat_NativePath, which leaves
// names that already resolve untouched and otherwise maps them onto an
// existing file. Being defined in the executable, these definitions take
// precedence for every module in the process, including the C++ runtime's
// file streams.
// ======================================================================

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <windows.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string>

namespace {

// Only relative names and names with backslashes can come from Orbiter data;
// leave everything else (system files, /proc, fonts, driver files) alone.
inline bool Candidate(const char *path)
{
	if (!path || !*path) return false;
	for (const char *c = path; *c; ++c)
		if (*c == '\\') return true;
	return path[0] != '/';
}

template <typename F>
F Next(const char *name)
{
	return reinterpret_cast<F>(dlsym(RTLD_NEXT, name));
}

struct Mapped {
	std::string store;
	const char *path;
	explicit Mapped(const char *p) : path(p)
	{
		if (Candidate(p)) {
			store = Win32Compat_NativePath(p);
			path = store.c_str();
		}
	}
};

} // namespace

extern "C" {

FILE *fopen(const char *path, const char *mode)
{
	static auto next = Next<FILE *(*)(const char *, const char *)>("fopen");
	return next(Mapped(path).path, mode);
}

FILE *fopen64(const char *path, const char *mode)
{
	static auto next = Next<FILE *(*)(const char *, const char *)>("fopen64");
	return next(Mapped(path).path, mode);
}

int open(const char *path, int flags, ...)
{
	static auto next = Next<int (*)(const char *, int, ...)>("open");
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap); }
	return next(Mapped(path).path, flags, mode);
}

int open64(const char *path, int flags, ...)
{
	static auto next = Next<int (*)(const char *, int, ...)>("open64");
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap); }
	return next(Mapped(path).path, flags, mode);
}

// The C++ runtime's directory iteration and status queries use the *at forms
int openat(int dirfd, const char *path, int flags, ...)
{
	static auto next = Next<int (*)(int, const char *, int, ...)>("openat");
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap); }
	if (dirfd != AT_FDCWD) return next(dirfd, path, flags, mode);
	return next(dirfd, Mapped(path).path, flags, mode);
}

int openat64(int dirfd, const char *path, int flags, ...)
{
	static auto next = Next<int (*)(int, const char *, int, ...)>("openat64");
	mode_t mode = 0;
	if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap); }
	if (dirfd != AT_FDCWD) return next(dirfd, path, flags, mode);
	return next(dirfd, Mapped(path).path, flags, mode);
}

int fstatat(int dirfd, const char *path, struct stat *st, int flags)
{
	static auto next = Next<int (*)(int, const char *, struct stat *, int)>("fstatat");
	if (dirfd != AT_FDCWD) return next(dirfd, path, st, flags);
	return next(dirfd, Mapped(path).path, st, flags);
}

int stat(const char *path, struct stat *st)
{
	static auto next = Next<int (*)(const char *, struct stat *)>("stat");
	return next(Mapped(path).path, st);
}

int lstat(const char *path, struct stat *st)
{
	static auto next = Next<int (*)(const char *, struct stat *)>("lstat");
	return next(Mapped(path).path, st);
}

int access(const char *path, int mode)
{
	static auto next = Next<int (*)(const char *, int)>("access");
	return next(Mapped(path).path, mode);
}

DIR *opendir(const char *path)
{
	static auto next = Next<DIR *(*)(const char *)>("opendir");
	return next(Mapped(path).path);
}

int mkdir(const char *path, mode_t mode)
{
	static auto next = Next<int (*)(const char *, mode_t)>("mkdir");
	return next(Mapped(path).path, mode);
}

int remove(const char *path)
{
	static auto next = Next<int (*)(const char *)>("remove");
	return next(Mapped(path).path);
}

int unlink(const char *path)
{
	static auto next = Next<int (*)(const char *)>("unlink");
	return next(Mapped(path).path);
}

int rename(const char *from, const char *to)
{
	static auto next = Next<int (*)(const char *, const char *)>("rename");
	return next(Mapped(from).path, Mapped(to).path);
}

} // extern "C"
