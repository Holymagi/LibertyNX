// A line only gets copied to a ring in memory, so the game never waits for the SD card. A thread of low
// priority writes the ring to the file. A crash writes on the thread that crashed. The design is CarlNX's.
//
// ringLock is never held during I/O. ioLock is, and it is taken first when both are needed.

#include "nx_log.h"

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/iosupport.h>
#include <unistd.h>
#include <switch.h>

#define RING_SIZE (64 * 1024)
#define CHUNK_SIZE (8 * 1024)
#define LINE_SIZE 1024
#define WRITER_STACK_SIZE (32 * 1024)
#define DEFAULT_PRIORITY 0x3B // what pthreads get
#define LOWEST_PRIORITY 0x3F
#define APPLICATION_CORES 3

static Mutex ringLock;
static CondVar ringWake;
static char ring[RING_SIZE];
static u32 ringHead; // bytes ever put in and taken out
static u32 ringTail;
static u32 linesDropped;
static bool stopWriter;

static Mutex ioLock;
static int logFile = -1;
static char chunk[CHUNK_SIZE];
static Thread writer;
static bool writerRunning;

static Mutex lineLock;
static char line[LINE_SIZE];
static u32 lineLength;
static u64 startTick;

static bool
WriteAll(const char *data, size_t size)
{
	while (size > 0) {
		ssize_t written = write(logFile, data, size);
		if (written <= 0)
			return false;
		data += written;
		size -= (size_t)written;
	}
	return true;
}

static u32
CopyFromRing(void)
{
	u32 waiting = ringHead - ringTail;
	u32 count = waiting < CHUNK_SIZE ? waiting : CHUNK_SIZE;
	u32 at = ringTail % RING_SIZE;
	u32 first = RING_SIZE - at < count ? RING_SIZE - at : count;
	memcpy(chunk, ring + at, first);
	memcpy(chunk + first, ring, count - first);
	return count;
}

// ioLock must be held
static void
Drain(void)
{
	if (logFile < 0)
		return;

	u32 count = 0, dropped;
	do {
		mutexLock(&ringLock);
		ringTail += count; // what the last round wrote
		count = CopyFromRing();
		dropped = count == 0 ? linesDropped : 0;
		if (count == 0)
			linesDropped = 0;
		mutexUnlock(&ringLock);
		if (!WriteAll(chunk, count)) {
			// the card is full or gone, and there is nowhere to say so. The writer waits for the next line.
			mutexLock(&ringLock);
			ringTail = ringHead;
			mutexUnlock(&ringLock);
			return;
		}
	} while (count != 0);

	if (dropped != 0) {
		char text[64];
		WriteAll(text, (size_t)snprintf(text, sizeof(text), "[log] %u lines dropped, the buffer was full\n", (unsigned)dropped));
	}
	fsync(logFile); // or the text is lost when the console crashes or is switched off
}

static void
WriterMain(void *unused)
{
	(void)unused;
	bool stop = false;
	while (!stop) {
		// no timeout: Eden lets those run on for as long as sound plays
		mutexLock(&ringLock);
		while (!stopWriter && ringHead == ringTail)
			condvarWait(&ringWake, &ringLock);
		stop = stopWriter;
		mutexUnlock(&ringLock);

		mutexLock(&ioLock);
		Drain();
		mutexUnlock(&ioLock);
	}
}

// lineLock must be held
static void
PushLine(void)
{
	char stamp[24];
	unsigned long long ms = armTicksToNs(armGetSystemTick() - startTick) / 1000000ull;
	u32 stampLength = (u32)snprintf(stamp, sizeof(stamp), "[%6llu.%03llu] ", ms / 1000, ms % 1000);
	u32 size = stampLength + lineLength + 1;

	mutexLock(&ringLock);
	if (ringHead - ringTail + size > RING_SIZE)
		linesDropped++;
	else {
		for (u32 i = 0; i < stampLength; i++)
			ring[ringHead++ % RING_SIZE] = stamp[i];
		for (u32 i = 0; i < lineLength; i++)
			ring[ringHead++ % RING_SIZE] = line[i];
		ring[ringHead++ % RING_SIZE] = '\n';
	}
	condvarWakeOne(&ringWake);
	mutexUnlock(&ringLock);
	lineLength = 0;
}

static ssize_t
CaptureOutput(struct _reent *r, void *fd, const char *text, size_t size)
{
	(void)r;
	(void)fd;
	mutexLock(&lineLock);
	for (size_t i = 0; i < size; i++) {
		if (text[i] != '\n')
			line[lineLength++] = text[i];
		if (lineLength == LINE_SIZE || (text[i] == '\n' && lineLength != 0))
			PushLine();
	}
	mutexUnlock(&lineLock);
	return (ssize_t)size;
}

static const devoptab_t outputDevice = {
	.name = "nxlog",
	.write_r = CaptureOutput,
};

static void
StartWriter(void)
{
	u64 coreMask = 0, priorityMask = 0;
	int core = -2; // the default one of the process
	int priority = DEFAULT_PRIORITY;
	int here = (int)svcGetCurrentProcessorNumber();
	if (R_SUCCEEDED(svcGetInfo(&coreMask, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0)))
		for (int i = 0; i < APPLICATION_CORES; i++)
			if ((coreMask & BIT(i)) && i != here)
				core = i;
	if (R_SUCCEEDED(svcGetInfo(&priorityMask, InfoType_PriorityMask, CUR_PROCESS_HANDLE, 0)))
		for (int i = DEFAULT_PRIORITY + 1; i <= LOWEST_PRIORITY; i++)
			if (priorityMask & BITL(i))
				priority = i;

	Result rc = threadCreate(&writer, WriterMain, NULL, NULL, WRITER_STACK_SIZE, priority, core);
	if (R_SUCCEEDED(rc)) {
		rc = threadStart(&writer);
		if (R_FAILED(rc))
			threadClose(&writer);
	}
	writerRunning = R_SUCCEEDED(rc);
	if (!writerRunning)
		printf("[log] no writer thread (0x%x), the log is only written at the end\n", (unsigned)rc);
}

bool
NxLog_Open(const char *path, const char *previousPath)
{
	startTick = armGetSystemTick();

	// the file system doesn't rename over an existing file
	unlink(previousPath);
	rename(path, previousPath);

	logFile = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
	if (logFile < 0)
		return false;

	devoptab_list[STD_OUT] = &outputDevice;
	devoptab_list[STD_ERR] = &outputDevice;
	setvbuf(stdout, NULL, _IOLBF, LINE_SIZE);
	setvbuf(stderr, NULL, _IONBF, 0);
	StartWriter();
	return true;
}

void
NxLog_Flush(void)
{
	fflush(stdout);
	mutexLock(&ioLock);
	Drain();
	mutexUnlock(&ioLock);
}

void
NxLog_Close(void)
{
	if (logFile < 0)
		return;

	if (writerRunning) {
		mutexLock(&ringLock);
		stopWriter = true;
		condvarWakeOne(&ringWake);
		mutexUnlock(&ringLock);
		threadWaitForExit(&writer);
		threadClose(&writer);
		writerRunning = false;
	}
	NxLog_Flush();
	mutexLock(&ioLock);
	close(logFile);
	logFile = -1;
	mutexUnlock(&ioLock);
}

// The crash report. No malloc and no FILE from here on, either may be what broke.

#define REPORT_SIZE (8 * 1024)
#define BACKTRACE_SIZE 24
#define NUM_REGISTERS 29
#define LOCK_ATTEMPTS 500
#define LOCK_RETRY_NS 1000000ll

// libnx runs the handler on this stack, its own has 1 KB
u8 __nx_exception_stack[0x8000] __attribute__((aligned(16)));
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);

extern char __code_start[] __attribute__((visibility("hidden"))); // address 0 of the ELF

static char report[REPORT_SIZE];
static u32 reportLength;
static u32 crashing;

__attribute__((format(printf, 1, 2))) static void
Report(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	int length = vsnprintf(report + reportLength, sizeof(report) - reportLength, format, args);
	va_end(args);
	if (length > 0)
		reportLength += (u32)length;
	if (reportLength >= sizeof(report))
		reportLength = sizeof(report) - 1;
}

static bool
IsReadable(u64 address, u64 size)
{
	MemoryInfo info;
	u32 page;
	return R_SUCCEEDED(svcQueryMemory(&info, &page, address)) && (info.perm & Perm_R) && address + size <= info.addr + info.size;
}

// Turns an address in the code into the one in the ELF
static bool
ToElfAddress(u64 address, u64 *elfAddress)
{
	MemoryInfo info;
	u32 page;
	u64 base = (u64)__code_start;
	if (R_FAILED(svcQueryMemory(&info, &page, base)) || address < base || address >= info.addr + info.size)
		return false;
	*elfAddress = address - base;
	return true;
}

static void
ReportAddress(const char *name, u64 address)
{
	u64 elfAddress;
	if (ToElfAddress(address, &elfAddress))
		Report("[CRASH] %s = LibertyNX+0x%llx\n", name, (unsigned long long)elfAddress);
	else
		Report("[CRASH] %s = 0x%llx, not in LibertyNX.nro\n", name, (unsigned long long)address);
}

// A return address less 4 is its call
static void
ReportBacktrace(u64 pc, u64 lr, u64 fp)
{
	u64 address;
	Report("[CRASH] aarch64-none-elf-addr2line -Cfipe LibertyNX.elf");
	if (ToElfAddress(pc, &address))
		Report(" 0x%llx", (unsigned long long)address);
	if (ToElfAddress(lr, &address))
		Report(" 0x%llx", (unsigned long long)address - 4);
	for (int i = 0; i < BACKTRACE_SIZE && fp != 0 && (fp & 7) == 0 && IsReadable(fp, 16); i++) {
		const u64 *record = (const u64 *)fp;
		if (ToElfAddress(record[1], &address))
			Report(" 0x%llx", (unsigned long long)address - 4);
		if (record[0] <= fp)
			break;
		fp = record[0];
	}
	Report("\n");
}

// The thread that crashed may hold the lock itself
static bool
TryLock(Mutex *lock)
{
	for (int i = 0; i < LOCK_ATTEMPTS; i++) {
		if (mutexTryLock(lock))
			return true;
		svcSleepThread(LOCK_RETRY_NS);
	}
	return false;
}

static void
WriteReport(void)
{
	svcOutputDebugString(report, reportLength);
	if (logFile < 0)
		return;

	bool ioLocked = TryLock(&ioLock);
	bool ringLocked = TryLock(&ringLock);
	u32 count;
	while ((count = CopyFromRing()) != 0) {
		WriteAll(chunk, count);
		ringTail += count;
	}
	if (ringLocked)
		mutexUnlock(&ringLock);
	WriteAll(report, reportLength);
	fsync(logFile);
	if (ioLocked)
		mutexUnlock(&ioLock);
}

void
__libnx_exception_handler(ThreadExceptionDump *context)
{
	if (__atomic_exchange_n(&crashing, 1, __ATOMIC_SEQ_CST))
		return;

	Report("[CRASH] exception 0x%x, esr 0x%08x, far 0x%llx\n", (unsigned)context->error_desc, (unsigned)context->esr,
		(unsigned long long)context->far.x);
	ReportAddress("PC", context->pc.x);
	ReportAddress("LR", context->lr.x);
	for (int i = 0; i < NUM_REGISTERS; i++)
		Report("%sx%d=%llx%s", i % 5 == 0 ? "[CRASH] " : " ", i, (unsigned long long)context->cpu_gprs[i].x,
			i % 5 == 4 || i == NUM_REGISTERS - 1 ? "\n" : "");
	ReportBacktrace(context->pc.x, context->lr.x, context->fp.x);
	WriteReport();
}

// abort raises no exception. The linker sends every call here (--wrap in src/CMakeLists.txt)
void NX_NORETURN __real_abort(void);

void NX_NORETURN
__wrap_abort(void)
{
	if (!__atomic_exchange_n(&crashing, 1, __ATOMIC_SEQ_CST)) {
		Report("[CRASH] abort\n");
		ReportBacktrace(0, (u64)__builtin_return_address(0), (u64)__builtin_frame_address(0));
		WriteReport();
	}
	__real_abort();
}
