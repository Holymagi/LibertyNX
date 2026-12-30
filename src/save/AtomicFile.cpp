#define WITHWINDOWS
#include "common.h"
#include "crossplatform.h"

#ifdef ATOMIC_SAVES
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "AtomicFile.h"

// not .bak, that one may be the player's own
#define BACKUP_EXTENSION ".libertynx.bak"
#define TEMP_EXTENSION ".tmp"

static void
MakePath(char *out, const char *path, const char *extension)
{
	snprintf(out, MAX_PATH, "%s%s", path, extension);
	for (char *c = out; *c != '\0'; c++)
		if (*c == '\\')
			*c = '/';
}

static bool
Exists(const char *path)
{
	struct stat info;
	return stat(path, &info) == 0;
}

static bool
Rename(const char *from, const char *to)
{
	if (rename(from, to) == 0)
		return true;
	printf("Couldn't rename %s to %s: %s\n", from, to, strerror(errno));
	return false;
}

static bool
Sync(const char *path)
{
	int file = open(path, O_RDWR);
	if (file < 0)
		return false;
	bool isSynced = fsync(file) == 0;
	return close(file) == 0 && isSynced;
}

void
AtomicFile::GetTempPath(char *out, const char *path)
{
	MakePath(out, path, TEMP_EXTENSION);
}

bool
AtomicFile::IsNotEmpty(const char *path)
{
	struct stat info;
	return stat(path, &info) == 0 && info.st_size > 0;
}

bool
AtomicFile::HasFreeSpace(const char *path, size_t size)
{
	char folder[MAX_PATH];
	MakePath(folder, path, "");
	char *slash = strrchr(folder, '/');
	strcpy(slash ? slash : folder, slash ? "" : ".");

	struct statvfs info;
	if (statvfs(folder, &info) != 0)
		return true; // not known, the check of the .tmp finds out
	return (uint64)info.f_bavail * info.f_frsize >= size;
}

bool
AtomicFile::Commit(const char *path, FileValidator isValid)
{
	char target[MAX_PATH], temp[MAX_PATH], backup[MAX_PATH];
	MakePath(target, path, "");
	MakePath(temp, path, TEMP_EXTENSION);
	MakePath(backup, path, BACKUP_EXTENSION);

	if (!Sync(temp) || !isValid(temp)) {
		printf("%s wasn't written right, %s stays as it was\n", temp, target);
		unlink(temp);
		return false;
	}

	// the file system doesn't rename over an existing file
	bool hasBackup = false;
	if (isValid(target)) {
		unlink(backup);
		hasBackup = Rename(target, backup);
		if (!hasBackup) {
			unlink(temp);
			return false;
		}
	} else
		unlink(target); // a broken file must not push out a good backup

	if (!Rename(temp, target)) {
		if (hasBackup)
			Rename(backup, target);
		return false;
	}

	return true;
}

void
AtomicFile::Recover(const char *path, FileValidator isValid)
{
	char target[MAX_PATH], temp[MAX_PATH], backup[MAX_PATH];
	MakePath(target, path, "");
	MakePath(temp, path, TEMP_EXTENSION);
	MakePath(backup, path, BACKUP_EXTENSION);

	if (IsNotEmpty(target)) {
		if (Exists(temp))
			unlink(temp);
		return;
	}

	const char *source = isValid(temp) ? temp : isValid(backup) ? backup : nil;
	if (source == nil)
		return;

	unlink(target);
	if (Rename(source, target))
		printf("Recovered %s from %s\n", target, source);
}

void
AtomicFile::Delete(const char *path)
{
	char target[MAX_PATH], temp[MAX_PATH], backup[MAX_PATH];
	MakePath(target, path, "");
	MakePath(temp, path, TEMP_EXTENSION);
	MakePath(backup, path, BACKUP_EXTENSION);

	// the file itself goes last, or a crash in between would bring the deleted save back
	unlink(temp);
	unlink(backup);
	unlink(target);
}
#endif
