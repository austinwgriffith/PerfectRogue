#ifndef IN_GAME_MODAIPERF_H
#define IN_GAME_MODAIPERF_H
#include <ultra64.h>
#include "data.h"
#include "types.h"

/**
 * MOD: AI cost log (the "perf6" and "perf7" lines in pd.log, modrandom.c).
 *
 * Counts every call of the AI's main workers and times them in nanoseconds.
 * A category's time is only taken at its outermost call, so a function that
 * calls itself (or another of the same category) isn't counted twice. The
 * categories do overlap each other: a line-of-sight test contains ray tests,
 * and every chr tick contains the scripts, route searches and tests it runs.
 *
 * Turn it off with Mod.AiPerf=0 in pd.ini (a check per call is all that is left).
 */
enum {
	AIP_CHRTICK,   // a whole chr tick (prop.c)
	AIP_SCRIPT,    // a chr's AI script (chraiExecute)
	AIP_GOTO,      // go-to-position orders (chrGoToPos, chrGoToRoomPos)
	AIP_ROUTE,     // route searches over the waypoint graph (navFindRoute)
	AIP_CLOSEWP,   // closest-waypoint lookups (waypointFindClosestToPos)
	AIP_LOS,       // line-of-sight tests (cdTestLos*, cdExamLos*: rooms trace plus ray)
	AIP_RAY,       // ray tests (cdTestAToB, cdExamAToB)
	AIP_MOVE,      // movement and volume collision (cdTestVolume, cdExamCylMove01/02)
	AIP_GROUND,    // floor lookups (cdFindGround*, cdFindFloor*)
	AIP_TACTICS,   // Perfect Random tactics (modRandomTickTactics)
	AIP_EVENTS,    // special events incl. Warzone and Mr Blonde (modRandomTickNewEvents)
	AIP_ARMGUARDS, // Perfect Random arming guards
	AIP_ALIENWAR,  // Alien War
	AIP_MODOTHER,  // doors, blasts, surrenders, purge, swarm ticks
	AIP_ALARM,     // reinforcements and hunters (modAlarmTick)
	AIP_COUNT
};

#ifndef PLATFORM_N64
extern s32 g_AiPerfOn;
extern u64 g_AiPerfNs[AIP_COUNT];
extern u32 g_AiPerfCalls[AIP_COUNT];
extern u8 g_AiPerfDepth[AIP_COUNT];
extern u64 g_AiActNs[40];  // chr ticks by the action the chr was in afterwards
extern u32 g_AiActCalls[40];
u64 sysGetNanoseconds(void);

#define AIP_ENTER(c) \
	u64 aipt_ = 0; \
	s32 aipon_ = g_AiPerfOn; \
	if (aipon_) { \
		g_AiPerfCalls[c]++; \
		if (g_AiPerfDepth[c]++ == 0) { \
			aipt_ = sysGetNanoseconds(); \
		} \
	}
#define AIP_LEAVE(c) \
	if (aipon_ && --g_AiPerfDepth[c] == 0) { \
		g_AiPerfNs[c] += sysGetNanoseconds() - aipt_; \
	}
#define AIP_TIME(c, stmt) do { AIP_ENTER(c); stmt; AIP_LEAVE(c); } while (0)
#else
#define AIP_ENTER(c)
#define AIP_LEAVE(c)
#define AIP_TIME(c, stmt) stmt
#endif

#endif
