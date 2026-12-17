#ifndef _IN_SYSTEM_H
#define _IN_SYSTEM_H

#ifdef __cplusplus
extern "C" {
#endif

#include <PR/ultratypes.h>

enum LogLevel {
  LOG_NOTE,
  LOG_WARNING,
  LOG_ERROR,
};

void sysInitArgs(s32 argc, const char **argv);
void sysInit(void);

s32 sysArgCheck(const char *arg);
const char *sysArgGetString(const char *arg);
s32 sysArgGetInt(const char *arg, s32 defval);
u64 sysGetNanoseconds(void); // MOD: AI cost log

u64 sysGetMicroseconds(void);

void sysFatalError(const char *fmt, ...) __attribute__((noreturn));

s32 sysLogIsOpen(void);
void sysLogPrintf(s32 level, const char *fmt, ...);
void sysLogFlush(void); // MOD: logging - write out what's buffered

void sysGetExecutablePath(char *outPath, const u32 outLen);
void sysGetHomePath(char *outPath, const u32 outLen);

void *sysMemAlloc(const u32 size);
void *sysMemZeroAlloc(const u32 size);
void *sysMemRealloc(void *ptr, const u32 newSize);
void sysMemFree(void *ptr);

// hns is specified in 100ns units
void sysSleep(const s64 hns);

// yield CPU if supported (e.g. during a busy loop)
void sysCpuRelax(void);

void crashInit(void);
void crashShutdown(void);
// MOD: crash logs: puts the crash handler back if something loaded later
// (a graphics driver) replaced it
void crashReinstall(void);
// MOD: hang logs: called once per frame; a watchdog writes a crash log with
// the main thread's stack if frames stop for 10 s (Windows)
void crashHeartbeat(void);
void crashSetRenderThread(u32 id); // MOD: render thread - its backtrace too in a hang log

// MOD: crash recovery (Windows x64). A fault on the main thread while armed
// (the game logic and render of one frame, pdmain.c mainTick()) is logged and
// the frame abandoned with a __builtin_longjmp to crashRecoverBuf(), instead
// of ending the game. Stack overflows and faults anywhere else stay fatal, and
// so do too many in a short time.
#if defined(_WIN32) && defined(__x86_64__)
#define CRASH_RECOVERY 1
void **crashRecoverBuf(void);
void crashRecoverArm(void);
void crashRecoverDisarm(void);
#endif

// MOD: crash logs
// Writes pd.crash.log (latest) and pd.crash-<date>-<time>.log next to pd.log:
// the given text, the extra info from the registered callback and the last
// lines of the log (kept in memory even with --no-log)
void sysWriteCrashLog(const char *text);
// Writes a short pd.crash.log straight away, before the crash handler does
// anything that could fail (stack walk, extra info); the full log replaces it
void sysWriteCrashLogEarly(const char *text);
// Extra info for crash logs (e.g. what a module was doing)
void sysSetCrashInfoCallback(void (*fn)(char *buf, s32 len));

#ifdef __cplusplus
}
#endif

#endif
