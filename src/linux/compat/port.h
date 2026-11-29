// Helpers the third-party archive code needs on Linux.

#ifndef WOLFDEC_COMPAT_PORT_H
#define WOLFDEC_COMPAT_PORT_H

#include <stdio.h>

// Code page recorded in the archive header (65001 = UTF-8, anything else is
// treated as Shift-JIS, which is what the Windows build always assumes).
void wolfdecSetNameCodePage(int codePage);

// Converts a name stored in an archive to a new[]-allocated UTF-8 string.
// Returns an empty string, which makes extraction fail, for any name that could
// reach outside the output directory ("..", names containing separators, ...).
char *wolfdecEntryName(const char *stored);

// Switches DXArchive::KeyConv to ChaCha20 for the rest of this process. `key` is
// 32 bytes and `nonce` 12 bytes.
void wolfdecUseChaCha20(const unsigned char *key, const unsigned char *nonce);

// Decrypts `data` if ChaCha20 is switched on and returns true, otherwise does
// nothing and returns false.
bool wolfdecStreamCipher(void *data, long long size, long long position);

// Size of an open file. The stream position is preserved.
unsigned long long wolfdecStreamSize(FILE *stream);

// Closes an extracted file, returning false if any write to it failed.
bool wolfdecCloseOutput(FILE *stream);

#endif
