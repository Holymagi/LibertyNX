#pragma once

// Replaces a file without a moment in which a crash or a power cut leaves no good copy of it:
// the new one is written as .tmp, the old one becomes .libertynx.bak, and .tmp takes its place.

typedef bool (*FileValidator)(const char *path);

namespace AtomicFile {
	void GetTempPath(char *out, const char *path);

	// Puts the finished .tmp in place of path. False when path is still the old file
	bool Commit(const char *path, FileValidator isValid);

	// Brings back a file that is missing or empty from its .tmp or .libertynx.bak
	void Recover(const char *path, FileValidator isValid);

	// Removes a file together with its .tmp and .libertynx.bak, so Recover doesn't bring it back
	void Delete(const char *path);

	bool HasFreeSpace(const char *path, size_t size);

	bool IsNotEmpty(const char *path);
}
