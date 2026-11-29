#include "extractor.h"

#include <DXArchive.h>
#include <DXArchiveVer5.h>
#include <DXArchiveVer6.h>
#include <port.h>

#include "../crypto/chacha20.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <vector>

namespace fs = std::filesystem;

namespace
{
using DecryptFunction = int (*)(TCHAR *, const TCHAR *, const char *);

struct DecryptMode
{
	const char *name;
	DecryptFunction decrypt;
	std::vector<unsigned char> key; // zero terminated
};

std::vector<unsigned char> textKey(const char *text)
{
	return std::vector<unsigned char>(text, text + strlen(text) + 1);
}

// Newer archives name their encryption in the upper half of the header flags.
const unsigned CRYPT_CHACHA2_V1 = 0x64;

// Returns that value, or 0 if the file is not a current (version 8) DxLib archive.
unsigned headerCryptVersion(const char *archive)
{
	DARC_HEAD head;
	FILE *file = fopen(archive, "rb");
	if (file == nullptr) return 0;
	const bool complete = fread(&head, sizeof(head), 1, file) == 1;
	fclose(file);

	if (!complete || memcmp(&head.Head, "DX", 2) != 0 || head.Version != DXA_VER) return 0;
	return head.Flags >> 16;
}

// Wolf RPG 3.5 and newer put this text in front of some data files to stop
// unpacked games from loading. Removes it, as UberWolf does.
void removeUnpackNotice(const fs::path &directory)
{
	static const char notice[] = "Extracting data from encrypted files violates the guidelines.";
	static_assert(sizeof(notice) == 62, "the terminating zero is part of the notice");

	std::error_code code;
	for (fs::recursive_directory_iterator it(directory, code), end; !code && it != end; it.increment(code))
	{
		std::string name = it->path().filename().string();
		std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });

		bool candidate = false;
		// "database.dat" also covers "cdatabase.dat".
		for (const std::string suffix : { "game.dat", "database.dat", "commonevent.dat" })
			candidate = candidate || (name.size() >= suffix.size() &&
									  name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0);

		std::error_code entryError;
		if (!candidate || !it->is_regular_file(entryError)) continue;

		FILE *file = fopen(it->path().c_str(), "r+b");
		if (file == nullptr) continue;

		char start[sizeof(notice)];
		if (fread(start, sizeof(start), 1, file) == 1 && memcmp(start, notice, sizeof(notice)) == 0)
		{
			// Move the rest of the file to the front, then cut off the end.
			std::vector<char> buffer(1 << 20);
			off_t written = 0;
			for (;;)
			{
				fseeko(file, written + (off_t)sizeof(notice), SEEK_SET);
				const size_t count = fread(buffer.data(), 1, buffer.size(), file);
				if (count == 0) break;
				fseeko(file, written, SEEK_SET);
				fwrite(buffer.data(), 1, count, file);
				written += (off_t)count;
			}
			if (fflush(file) == 0 && !ferror(file) && ftruncate(fileno(file), written) != 0)
				perror("Could not shorten a data file");
		}
		fclose(file);
	}
}

// "ChaCha2 v1": the usual version 8 layout with ChaCha20 in place of the XOR key.
// `key` holds the 32 byte cipher key followed by the 12 byte nonce.
int decodeChaCha2(TCHAR *archive, const TCHAR *outputPath, const char *key)
{
	if (headerCryptVersion(archive) != CRYPT_CHACHA2_V1) return -1;

	const unsigned char *bytes = reinterpret_cast<const unsigned char *>(key);
	wolfdecUseChaCha20(bytes, bytes + wolfdec::chacha20::KEY_BYTES);

	const int result = DXArchive::DecodeArchive(archive, outputPath, key);
	if (result >= 0) removeUnpackNotice(".");
	return result;
}

// The first entries match DECRYPT_MODES in src/WolfDec/main.cpp (the Windows
// build). The ChaCha2 key comes from UberWolf v0.6.4, UberWolfLib/WolfDec.cpp.
const std::vector<DecryptMode> &decryptModes()
{
	static const std::vector<DecryptMode> modes = {
		{ "Wolf RPG v2.01", &DXArchive_VER5::DecodeArchive,
		  { 0x0f, 0x53, 0xe1, 0x3e, 0x04, 0x37, 0x12, 0x17, 0x60, 0x0f, 0x53, 0xe1, 0x00 } },
		{ "Wolf RPG v2.10", &DXArchive_VER5::DecodeArchive,
		  { 0x4c, 0xd9, 0x2a, 0xb7, 0x28, 0x9b, 0xac, 0x07, 0x3e, 0x77, 0xec, 0x4c, 0x00 } },
		{ "Wolf RPG v2.20", &DXArchive_VER6::DecodeArchive,
		  { 0x38, 0x50, 0x40, 0x28, 0x72, 0x4f, 0x21, 0x70, 0x3b, 0x73, 0x35, 0x38, 0x00 } },
		{ "Wolf RPG v2.281", &DXArchive::DecodeArchive, textKey("WLFRPrO!p(;s5((8P@((UFWlu$#5(=") },
		{ "Wolf RPG v3.10", &DXArchive::DecodeArchive,
		  { 0x0F, 0x53, 0xE1, 0x3E, 0x8E, 0xB5, 0x41, 0x91, 0x52, 0x16, 0x55, 0xAE, 0x34, 0xC9, 0x8F,
			0x79, 0x59, 0x2F, 0x59, 0x6B, 0x95, 0x19, 0x9B, 0x1B, 0x35, 0x9A, 0x2F, 0xDE, 0xC9, 0x7C,
			0x12, 0x96, 0xC3, 0x14, 0xB5, 0x0F, 0x53, 0xE1, 0x3E, 0x8E, 0x00 } },
		{ "Wolf RPG v3.173", &DXArchive::DecodeArchive,
		  { 0x31, 0xF9, 0x01, 0x36, 0xA3, 0xE3, 0x8D, 0x3C, 0x7B, 0xC3, 0x7D, 0x25, 0xAD, 0x63, 0x28,
			0x19, 0x1B, 0xF7, 0x8E, 0x6C, 0xC4, 0xE5, 0xE2, 0x76, 0x82, 0xEA, 0x4F, 0xED, 0x61, 0xDA,
			0xE0, 0x44, 0x5B, 0xB6, 0x46, 0x3B, 0x06, 0xD5, 0xCE, 0xB6, 0x78, 0x58, 0xD0, 0x7C, 0x82,
			0x00 } },
		{ "Wolf RPG ChaCha2 v1", &decodeChaCha2,
		  { 0xC9, 0x82, 0xF8, 0xB4, 0x2C, 0x93, 0x9E, 0x83, 0x0E, 0xBC, 0xBC, 0x92, 0x68, 0x8D, 0x59,
			0xA1, 0x4A, 0x9E, 0x7F, 0xB0, 0xAC, 0xAF, 0x1D, 0x8F, 0x8E, 0xB8, 0x3B, 0x9E, 0xE8, 0x89,
			0xD9, 0xAD, 0xFF, 0xBC, 0x2D, 0xAB, 0x9D, 0x8B, 0x0F, 0xB4, 0xBB, 0x9A, 0x69, 0x85, 0x00 } },
		{ "One Way Heroics", &DXArchive::DecodeArchive, textKey("nGui9('&1=@3#a") },
		{ "One Way Heroics Plus", &DXArchive::DecodeArchive, textKey("Ph=X3^]o2A(,1=@3#a") },
	};
	return modes;
}

bool mergeInto(const fs::path &source, const fs::path &destination, std::string &error)
{
	std::error_code code;

	// Collect first: renaming entries while iterating a directory is unspecified.
	std::vector<fs::path> entries;
	for (fs::directory_iterator it(source, code), end; !code && it != end; it.increment(code))
		entries.push_back(it->path());

	if (code)
	{
		error = "Cannot read " + source.string() + ": " + code.message();
		return false;
	}

	for (const fs::path &entry : entries)
	{
		const fs::path target = destination / entry.filename();
		const bool entryIsDirectory = fs::is_directory(fs::symlink_status(entry, code));

		if (entryIsDirectory && fs::is_directory(target, code))
		{
			if (!mergeInto(entry, target, error)) return false;
			continue;
		}

		fs::rename(entry, target, code);
		if (code)
		{
			error = "Cannot write " + target.string() + ": " + code.message();
			return false;
		}
	}

	return true;
}
} // namespace

namespace wolfdec
{
int modeCount()
{
	return (int)decryptModes().size();
}

const char *modeName(int mode)
{
	if (mode < 0 || mode >= modeCount()) return "Unknown";
	return decryptModes()[mode].name;
}

int suggestedMode(const std::string &archive)
{
	if (headerCryptVersion(archive.c_str()) != CRYPT_CHACHA2_V1) return -1;

	for (int mode = 0; mode < modeCount(); mode++)
		if (decryptModes()[mode].decrypt == &decodeChaCha2) return mode;
	return -1;
}

int runWorker(int mode, const std::string &archive, const std::string &outputDirectory)
{
	// Crashing on a wrong key is expected, so don't fill the system with core dumps.
	prctl(PR_SET_DUMPABLE, 0);

	if (mode < 0 || mode >= modeCount())
	{
		fprintf(stderr, "Mode %d is out of range\n", mode);
		return 2;
	}

	if (chdir(outputDirectory.c_str()) != 0)
	{
		perror("Cannot enter the output directory");
		return 2;
	}

	const DecryptMode &current = decryptModes()[mode];
	std::vector<char> path(archive.c_str(), archive.c_str() + archive.size() + 1);

	const int result = current.decrypt(path.data(), "", reinterpret_cast<const char *>(current.key.data()));
	return result < 0 ? 1 : 0;
}

fs::path outputFolderName(const fs::path &archive)
{
	if (archive.has_extension() && !archive.stem().empty()) return archive.stem();
	return fs::path(archive.filename().string() + "_extracted");
}

fs::path createStagingDirectory(const fs::path &destination, std::string &error)
{
	std::error_code code;
	if (fs::exists(destination, code) && !fs::is_directory(destination, code))
	{
		error = destination.string() + " exists and is not a folder";
		return fs::path();
	}

	const fs::path parent = destination.parent_path();
	fs::create_directories(parent, code);
	if (code)
	{
		error = "Cannot create " + parent.string() + ": " + code.message();
		return fs::path();
	}

	std::string pattern = (parent / ".wolfdec-XXXXXX").string();
	if (mkdtemp(&pattern[0]) == nullptr)
	{
		error = "Cannot write to " + parent.string() + ": " + strerror(errno);
		return fs::path();
	}

	// mkdtemp creates a private directory; give it the usual permissions.
	const mode_t mask = umask(0);
	umask(mask);
	chmod(pattern.c_str(), 0777 & ~mask);

	return fs::path(pattern);
}

bool commitStagingDirectory(const fs::path &staging, const fs::path &destination, std::string &error)
{
	std::error_code code;

	if (!fs::exists(destination, code))
	{
		fs::rename(staging, destination, code);
		if (!code) return true;
		error = "Cannot create " + destination.string() + ": " + code.message();
		return false;
	}

	if (!mergeInto(staging, destination, error)) return false;
	fs::remove_all(staging, code);
	return true;
}
} // namespace wolfdec
