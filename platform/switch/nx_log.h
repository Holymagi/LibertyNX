#ifndef NX_LOG_H
#define NX_LOG_H

// The log file and the crash report. stdout and stderr both end up in it.

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Starts a new log at path and keeps the last one as previousPath
bool NxLog_Open(const char *path, const char *previousPath);

// Writes what is waiting on the calling thread, and returns once it is on the card
void NxLog_Flush(void);

void NxLog_Close(void);

#ifdef __cplusplus
}
#endif

#endif
