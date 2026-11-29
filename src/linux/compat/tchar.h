// Linux stand-in for the MSVC <tchar.h>.
//
// The Linux build uses narrow (UTF-8) paths, so TCHAR is plain char and every
// _t* function maps onto its standard C equivalent.

#ifndef WOLFDEC_COMPAT_TCHAR_H
#define WOLFDEC_COMPAT_TCHAR_H

#include <stdio.h>
#include <string.h>
#include <strings.h>

typedef char TCHAR;

#define TEXT(x) x
#define _T(x) x

#define _tfopen  fopen
#define _tprintf printf
#define _tcslen  strlen
#define _tcscpy  strcpy
#define _tcsncpy strncpy
#define _tcscat  strcat
#define _tcscmp  strcmp
#define _tcsicmp strcasecmp
#define _tcschr  strchr
#define _tcsrchr strrchr

#endif
