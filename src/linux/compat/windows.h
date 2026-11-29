// Linux stand-in for the small part of <windows.h> used by the DxLib archive code.
//
// Only what extraction needs is really implemented. The archive *creation*
// functions in the third-party sources are never called by WolfDec, so the
// directory search API they use is stubbed to report "nothing found".

#ifndef WOLFDEC_COMPAT_WINDOWS_H
#define WOLFDEC_COMPAT_WINDOWS_H

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "tchar.h"


typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef int BOOL;
typedef long long LONGLONG;
typedef void *HANDLE;

#ifndef TRUE
#define TRUE (1)
#endif
#ifndef FALSE
#define FALSE (0)
#endif

// Linux allows far longer paths than the 260 characters Windows assumes.
#define MAX_PATH 4096

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)

#define FILE_ATTRIBUTE_READONLY  0x00000001
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010
#define FILE_ATTRIBUTE_NORMAL    0x00000080

#define GENERIC_WRITE 0x40000000
#define OPEN_EXISTING 3

#define _fseeki64(fp, offset, origin) fseeko((fp), (off_t)(offset), (origin))
#define _ftelli64(fp) ((long long)ftello(fp))

// ---- directories ----------------------------------------------------------

static inline BOOL CreateDirectory(const char *path, void *)
{
	return mkdir(path, 0777) == 0;
}

static inline BOOL SetCurrentDirectory(const char *path)
{
	// DecodeArchive is handed "" to mean "stay in the current directory".
	if (path == nullptr || path[0] == '\0') return FALSE;
	return chdir(path) == 0;
}

static inline DWORD GetCurrentDirectory(DWORD size, char *buffer)
{
	if (getcwd(buffer, size) == nullptr)
	{
		if (size != 0) buffer[0] = '\0';
		return 0;
	}
	return (DWORD)strlen(buffer);
}

// ---- file times and attributes --------------------------------------------

typedef struct _FILETIME
{
	DWORD dwLowDateTime;
	DWORD dwHighDateTime;
} FILETIME;

static inline HANDLE CreateFile(const char *path, DWORD, DWORD, void *, DWORD, DWORD, HANDLE)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);
	return fd < 0 ? INVALID_HANDLE_VALUE : (HANDLE)(intptr_t)fd;
}

static inline BOOL CloseHandle(HANDLE handle)
{
	if (handle == INVALID_HANDLE_VALUE) return FALSE;
	return close((int)(intptr_t)handle) == 0;
}

// A FILETIME counts 100 ns ticks since 1601-01-01.
static inline struct timespec wolfdecFileTimeToTimespec(const FILETIME *time)
{
	const long long ticksPerSecond = 10000000LL;
	const long long unixEpochInTicks = 116444736000000000LL;

	struct timespec result = { 0, UTIME_OMIT };
	if (time == nullptr) return result;

	long long ticks = (long long)(((uint64_t)time->dwHighDateTime << 32) | time->dwLowDateTime);
	if (ticks < unixEpochInTicks) return result; // unset or nonsense: keep "now"

	ticks -= unixEpochInTicks;
	result.tv_sec = ticks / ticksPerSecond;
	result.tv_nsec = (ticks % ticksPerSecond) * 100;
	return result;
}

// Linux has no settable creation time, so only access and write times carry over.
static inline BOOL SetFileTime(HANDLE handle, const FILETIME *, const FILETIME *lastAccess, const FILETIME *lastWrite)
{
	if (handle == INVALID_HANDLE_VALUE) return FALSE;
	struct timespec times[2] = { wolfdecFileTimeToTimespec(lastAccess), wolfdecFileTimeToTimespec(lastWrite) };
	return futimens((int)(intptr_t)handle, times) == 0;
}

// Windows attributes (hidden, system, read-only...) are deliberately not applied:
// extracted files are meant to be edited, and a read-only copy would block re-extraction.
static inline BOOL SetFileAttributes(const char *, DWORD)
{
	return TRUE;
}

// ---- directory search (archive creation only, never called) ---------------

typedef struct _WIN32_FIND_DATA
{
	DWORD dwFileAttributes;
	FILETIME ftCreationTime;
	FILETIME ftLastAccessTime;
	FILETIME ftLastWriteTime;
	DWORD nFileSizeHigh;
	DWORD nFileSizeLow;
	char cFileName[MAX_PATH];
} WIN32_FIND_DATA;

static inline HANDLE FindFirstFile(const char *, WIN32_FIND_DATA *) { return INVALID_HANDLE_VALUE; }
static inline BOOL FindNextFile(HANDLE, WIN32_FIND_DATA *) { return FALSE; }
static inline BOOL FindClose(HANDLE) { return TRUE; }

// ---- archive creation only, never called -----------------------------------

static inline DWORD GetFileAttributes(const char *) { return (DWORD)-1; }
static inline DWORD GetACP() { return 932; }
static inline void SetFileApisToANSI() {}
static inline DWORD GetTickCount() { return 0; }

#define wsprintf sprintf

#endif
