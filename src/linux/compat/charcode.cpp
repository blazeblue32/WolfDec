// The four string helpers from 3rdParty/CharCode.cpp that the archive code uses.
//
// CharCode.cpp itself only builds on Windows as shipped, and the rest of it is
// not needed for extraction. These behave the same as the originals.

#include "CharCode.h"

#include <string.h>

namespace
{
size_t unitCount(int unitSize, const char *text)
{
	static const char zero[4] = { 0, 0, 0, 0 };
	size_t count = 0;
	while (memcmp(text + count * unitSize, zero, unitSize) != 0) count++;
	return count;
}

// Copies at most maxUnits characters and always terminates the result.
void copyUnits(int unitSize, char *destination, const char *source, size_t maxUnits)
{
	size_t length = unitCount(unitSize, source);
	if (length > maxUnits) length = maxUnits;
	memmove(destination, source, length * unitSize);
	memset(destination + length * unitSize, 0, unitSize);
}
} // namespace

extern int GetCharCodeFormatUnitSize(int CharCodeFormat)
{
	switch (CharCodeFormat)
	{
	case CHARCODEFORMAT_UTF16LE:
	case CHARCODEFORMAT_UTF16BE:
		return 2;
	case CHARCODEFORMAT_UTF32LE:
	case CHARCODEFORMAT_UTF32BE:
		return 4;
	default:
		return 1;
	}
}

extern int CL_strlen(int CharCodeFormat, const char *Str)
{
	return (int)unitCount(GetCharCodeFormatUnitSize(CharCodeFormat), Str);
}

extern void CL_strcpy(int CharCodeFormat, char *Dest, const char *Src)
{
	copyUnits(GetCharCodeFormatUnitSize(CharCodeFormat), Dest, Src, (size_t)-1 / 4);
}

extern void CL_strcat_s(int CharCodeFormat, char *Dest, size_t BufferBytes, const char *Src)
{
	const int unitSize = GetCharCodeFormatUnitSize(CharCodeFormat);
	const size_t used = unitCount(unitSize, Dest) * unitSize;
	if (used >= BufferBytes - unitSize) return;

	copyUnits(unitSize, Dest + used, Src, (BufferBytes - used) / unitSize - 1);
}
