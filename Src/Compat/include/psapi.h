// Copyright (c) Orbiter contributors
// Licensed under the MIT License
#ifndef ORBITER_COMPAT_PSAPI_H
#define ORBITER_COMPAT_PSAPI_H
#include "windows.h"
typedef struct _PROCESS_MEMORY_COUNTERS {
	DWORD cb, PageFaultCount;
	SIZE_T PeakWorkingSetSize, WorkingSetSize, QuotaPeakPagedPoolUsage, QuotaPagedPoolUsage,
	       QuotaPeakNonPagedPoolUsage, QuotaNonPagedPoolUsage, PagefileUsage, PeakPagefileUsage;
} PROCESS_MEMORY_COUNTERS, *PPROCESS_MEMORY_COUNTERS;
#endif
