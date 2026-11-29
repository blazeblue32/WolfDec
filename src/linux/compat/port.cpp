#include "port.h"

#include "../crypto/chacha20.h"

#include <iconv.h>
#include <string.h>
#include <sys/stat.h>

#include <string>

namespace
{
const int CODEPAGE_UTF8 = 65001;
int g_nameCodePage = 932;

bool g_useChaCha20 = false;
unsigned char g_chaChaKey[wolfdec::chacha20::KEY_BYTES];
unsigned char g_chaChaNonce[wolfdec::chacha20::NONCE_BYTES];

bool isValidUtf8(const std::string &text)
{
	size_t i = 0;
	while (i < text.size())
	{
		const unsigned char lead = (unsigned char)text[i];
		size_t extra;
		if (lead < 0x80) extra = 0;
		else if (lead >= 0xC2 && lead <= 0xDF) extra = 1;
		else if (lead >= 0xE0 && lead <= 0xEF) extra = 2;
		else if (lead >= 0xF0 && lead <= 0xF4) extra = 3;
		else return false;

		if (i + extra >= text.size()) return false;
		for (size_t k = 1; k <= extra; k++)
			if (((unsigned char)text[i + k] & 0xC0) != 0x80) return false;
		i += extra + 1;
	}
	return true;
}

// Bytes that are not valid Shift-JIS become '_'.
std::string shiftJisToUtf8(const std::string &input)
{
	iconv_t converter = iconv_open("UTF-8", "CP932");
	if (converter == (iconv_t)-1) return std::string();

	std::string output;
	char *source = const_cast<char *>(input.data());
	size_t sourceLeft = input.size();

	while (sourceLeft > 0)
	{
		char chunk[256];
		char *destination = chunk;
		size_t destinationLeft = sizeof(chunk);

		const size_t result = iconv(converter, &source, &sourceLeft, &destination, &destinationLeft);
		const int error = errno;
		output.append(chunk, sizeof(chunk) - destinationLeft);

		if (result == (size_t)-1 && error != E2BIG)
		{
			output += '_';
			source++;
			sourceLeft--;
		}
	}

	iconv_close(converter);
	return output;
}

char *duplicate(const std::string &text)
{
	char *copy = new char[text.size() + 1];
	memcpy(copy, text.c_str(), text.size() + 1);
	return copy;
}
} // namespace

void wolfdecSetNameCodePage(int codePage)
{
	g_nameCodePage = codePage;
}

char *wolfdecEntryName(const char *stored)
{
	const std::string raw(stored);
	const std::string name = (g_nameCodePage == CODEPAGE_UTF8 && isValidUtf8(raw)) ? raw : shiftJisToUtf8(raw);

	if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\") != std::string::npos)
	{
		fprintf(stderr, "Refusing unsafe or unreadable file name in archive\n");
		return duplicate(std::string());
	}

	return duplicate(name);
}

void wolfdecUseChaCha20(const unsigned char *key, const unsigned char *nonce)
{
	memcpy(g_chaChaKey, key, sizeof(g_chaChaKey));
	memcpy(g_chaChaNonce, nonce, sizeof(g_chaChaNonce));
	g_useChaCha20 = true;
}

bool wolfdecStreamCipher(void *data, long long size, long long position)
{
	if (!g_useChaCha20) return false;
	wolfdec::chacha20::crypt(g_chaChaKey, g_chaChaNonce, (uint32_t)position, (uint8_t *)data, (uint64_t)size);
	return true;
}

unsigned long long wolfdecStreamSize(FILE *stream)
{
	struct stat info;
	if (fstat(fileno(stream), &info) != 0) return 0;
	return (unsigned long long)info.st_size;
}

bool wolfdecCloseOutput(FILE *stream)
{
	const bool writeFailed = ferror(stream) != 0;
	const bool closeFailed = fclose(stream) != 0;
	if (writeFailed || closeFailed) perror("Writing an extracted file failed");
	return !writeFailed && !closeFailed;
}
