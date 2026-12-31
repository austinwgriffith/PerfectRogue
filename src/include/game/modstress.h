#ifndef IN_GAME_MODSTRESS_H
#define IN_GAME_MODSTRESS_H
#include <ultra64.h>
#include "data.h"
#include "types.h"

// Guard-cap stress test (modstress.c), run with --selftest-stress N
extern s32 g_StressGuards;
extern s32 g_StressSeconds;
extern s32 g_StressStage;
void modStressTestTick(void);

// Decal/corpse benchmark (modstress.c), run with --selftest-bench [TOTAL]
extern s32 g_BenchTotal;
extern s32 g_BenchSeconds;
extern s32 g_BenchStage;
extern s32 g_BenchDecals;
void modBenchTick(void);


// Million-decal regression test (modstress.c), run with --selftest-decals [COUNT]
extern s32 g_DecalTestCount;
extern s32 g_DecalTestStage;
extern s32 g_DecalTestMaxMs;
extern bool g_DecalPlay;
extern s32 g_DecalPlayLimit;
extern s32 g_DecalPlayRate;
void modDecalTestTick(void);
s32 modDecalStageCount(void);
const char *modDecalStageName(s32 index);
s32 modDecalStageNumber(s32 index);
s32 modDecalStageFromName(const char *name); // -1 if there is none
void modDecalPlayStart(s32 stage, s32 decallimit); // decallimit: a decal count (0 none ... DECALS_MAX) // the debug menu's Stress Test: --decals-play on a level

// Mercy rule test (modstress.c), run with --mercy-test or from the Debug menu
#define MERCYTEST_PLAYERPAD 0x0275 // where the player starts (playerreset.c)
bool modMercyTestIsOn(void); // on, and this level is its room
void modMercyTestStart(void); // from the menu
void modMercyTestBoot(void);  // --mercy-test: the game is about to boot into the room
void modMercyTestTick(void);
void modMercyTestNoteHit(struct chrdata *attacker, bool blocked, f32 shield);
void modBenchTestRestore(void); // the same for --selftest-bench
void modDecalTestRestore(void); // at exit: --decals-play's changes to the settings put back

#endif
