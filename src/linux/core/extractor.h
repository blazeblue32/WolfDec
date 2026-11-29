// Decryption modes and the filesystem side of extraction.

#ifndef WOLFDEC_EXTRACTOR_H
#define WOLFDEC_EXTRACTOR_H

#include <filesystem>
#include <string>

namespace wolfdec
{
// Number of supported Wolf RPG / DxLib key variants.
int modeCount();

// Human readable name of a mode, e.g. "Wolf RPG v3.10".
const char *modeName(int mode);

// The mode an archive's header asks for, or -1 if it does not say (older games).
int suggestedMode(const std::string &archive);

// Entry point of the worker process: decrypts one archive into an existing,
// empty directory. A wrong key can crash the decoder, which is why this never
// runs inside the UI process. Returns the process exit code (0 = success).
int runWorker(int mode, const std::string &archive, const std::string &outputDirectory);

// Creates a hidden scratch directory next to `destination` to extract into.
// Returns an empty path and sets `error` on failure.
std::filesystem::path createStagingDirectory(const std::filesystem::path &destination, std::string &error);

// Moves the staged files to `destination`. Existing files with the same name are
// replaced and all other existing files are kept, like the Windows version.
bool commitStagingDirectory(const std::filesystem::path &staging, const std::filesystem::path &destination,
							std::string &error);

// Name of the folder an archive extracts to ("Data.wolf" -> "Data").
std::filesystem::path outputFolderName(const std::filesystem::path &archive);
} // namespace wolfdec

#endif
