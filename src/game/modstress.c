#include <ultra64.h>
#include "constants.h"
#include "prcompat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "game/modcoop.h"
#include "game/atan2f.h"
#include "game/cheats.h"
#include "game/lv.h"
#include "game/chr.h"
#include "game/chraction.h"
#include "lib/rng.h"
#include "lib/ailist.h"
#include "game/hudmsg.h"
#include "game/menu.h"
#include "game/pad.h"
#include "game/pdmode.h"
#include "game/player.h"
#include "game/playermgr.h"
#include "game/propobj.h"
#include "game/title.h"
#include "lib/main.h"
#include "game/modalarm.h"
#include "game/modoptions.h"
#include "game/modrandom.h"
#include "game/modrun.h"
#include "game/modstress.h"
#include "game/wallhit.h"
#include "bss.h"
#include "lib/memp.h"
#include "lib/vars.h"
#include "data.h"
#include "types.h"
#include "system.h"
#include "video.h"
#include "input.h"

/* ---------------------------------------------------------------------
 * Guard-cap stress test, run with:
 *
 *   pd.x86_64.exe --selftest-stress N [--stress-seconds S] [--stress-stage 0x32]
 *
 * Boots, sets Perfect Random's Max Reinforcements to N and waves of 100 a second, then starts the
 * stage as a Perfect Random mission (the same path as the menu's Random
 * Mission) with the player invincible and lets the reinforcements come for S
 * seconds of real time (default 60). Every five seconds it logs how many
 * guards are up, the free chr slots, the free stage memory and the frame rate.
 *
 * The frame limiter is lifted for the run, so ms/frame is the real cost.
 *
 * It fails if the guards never get near N, if more than N + 12 are up, if the
 * game's prop list holds a prop whose chr or object has gone, or if the stage
 * pool runs dry. The frame rate is only reported: it depends on the machine,
 * and the numbers are what decide where the cap should sit.
 * --------------------------------------------------------------------- */

s32 g_StressGuards = 0;      // --selftest-stress N; 0 is off
s32 g_StressSeconds = 60;    // --stress-seconds
s32 g_StressStage = 0x32;    // --stress-stage

#define STRESS_LOADMAX   4000       // ticks to wait for the mission to load
#define STRESS_SAMPLE_US 5000000    // a log line every five seconds
#define STRESS_MINFREE   (64 * 1024) // the stage pool must never be down to this

static struct {
	s32 phase;
	s32 waited;
	s32 prevframe;
	bool reloaded;
	u64 measurestart;
	u64 last;
	u64 samplestart;
	s32 sampleframes;
	u64 samplesum;
	u64 samplemax;
	s32 totalframes;
	u64 totalsum;
	u64 halfsum; // the second half of the run only, when the guards are all up
	s32 halfframes;
	s32 peakalive;
	u32 minfree;
	s32 minfreeslots;
	bool staleseen;
	s32 passed;
	s32 failed;
} g_St;

static void modStressCheck(bool ok, const char *name, const char *detail)
{
	if (ok) {
		g_St.passed++;
		sysLogPrintf(LOG_NOTE, "SELFTEST PASS %s", name);
	} else {
		g_St.failed++;
		sysLogPrintf(LOG_NOTE, "SELFTEST FAIL %s: %s", name, detail ? detail : "");
	}
}

/** Props in the active list whose chr or object has gone. */
static s32 modStressStaleProps(void)
{
	struct prop *prop;
	s32 bad = 0;
	s32 n = 0;

	for (prop = g_Vars.activeprops; prop && prop != g_Vars.pausedprops && n < 200000; prop = prop->next, n++) {
		if (prop->type == PROPTYPE_CHR) {
			if (prop->chr == NULL) {
				bad++;
			}
		} else if (prop->type == PROPTYPE_OBJ || prop->type == PROPTYPE_WEAPON || prop->type == PROPTYPE_DOOR) {
			if (prop->obj == NULL) {
				bad++;
			}
		}
	}

	return bad;
}

static void modStressFinish(void)
{
	char detail[160];
	f32 avgms = g_St.halfframes ? (f32)g_St.halfsum / g_St.halfframes / 1000.0f : 0.0f;
	f32 allms = g_St.totalframes ? (f32)g_St.totalsum / g_St.totalframes / 1000.0f : 0.0f;

	sysLogPrintf(LOG_NOTE, "SELFTEST INFO guards %d: peak up %d, fewest free chr slots %d, least stage memory free %u KB",
			g_StressGuards, g_St.peakalive, g_St.minfreeslots, g_St.minfree / 1024);
	sysLogPrintf(LOG_NOTE, "SELFTEST INFO guards %d: second half of the run %.1f ms/frame (%.1f fps), whole run %.1f ms/frame (%.1f fps)",
			g_StressGuards, avgms, avgms > 0 ? 1000.0f / avgms : 0.0f, allms, allms > 0 ? 1000.0f / allms : 0.0f);

	snprintf(detail, sizeof(detail), "peak %d of %d", g_St.peakalive, g_StressGuards);
	modStressCheck(g_St.peakalive * 10 >= g_StressGuards * 8, "the guards come close to the cap", detail);
	snprintf(detail, sizeof(detail), "peak %d, cap %d + 12", g_St.peakalive, g_StressGuards);
	modStressCheck(g_St.peakalive <= g_StressGuards + 12, "no more than the cap are up at once", detail);
	modStressCheck(!g_St.staleseen, "prop list sound throughout", "a prop in the active list lost its chr/object");
	snprintf(detail, sizeof(detail), "down to %u KB", g_St.minfree / 1024);
	modStressCheck(g_St.minfree >= STRESS_MINFREE, "the stage pool never runs dry", detail);

	sysLogPrintf(LOG_NOTE, "SELFTEST RESULT stress %d passed %d failed %d", g_StressGuards, g_St.passed, g_St.failed);
	exit(g_St.failed ? 1 : 0);
}

/** Called every tick from modRunTick(). */
void modStressTestTick(void)
{
	struct player *player = g_Vars.currentplayer;
	u64 now;
	u64 dt;
	s32 alive;
	s32 freeslots;
	u32 freemem;

	if (g_StressGuards <= 0 || player == NULL || player != g_Vars.bond) {
		return;
	}

	// boot level up: set the options and start the mission
	if (g_St.phase == 0) {
		if (g_Vars.lvframenum > 60) {
			sysLogPrintf(LOG_NOTE, "SELFTEST START stress %d guards, stage 0x%02x, %d seconds", g_StressGuards, g_StressStage, g_StressSeconds);
			// pd.ini caps the frame rate (FramerateLimit=240 -> 4.2 ms/frame whatever the
			// load), which hides the cost; lift it so ms/frame is what the frame takes
			videoSetFramerateLimit(5000);
			g_ModOptions.randommaxguards = g_StressGuards;
			g_ModOptions.randomspawncount = MODRANDOM_MAX_WAVE;
			g_ModOptions.randomspawnseconds = 1;
			g_St.prevframe = g_Vars.lvframenum;
			modRunStartArenaMission(g_StressStage);
			g_St.phase = 1;
		}

		return;
	}

	// the mission loading: the frame counter starts again, and Perfect Random is on
	if (g_St.phase == 1) {
		if (g_Vars.lvframenum < g_St.prevframe) {
			g_St.reloaded = true;
		}

		g_St.prevframe = g_Vars.lvframenum;

		if (g_St.reloaded && g_Vars.lvframenum > 120 && g_Vars.stagenum == g_StressStage && modRandomIsOn()) {
			cheatActivate(CHEAT_INVINCIBLE);
			g_St.phase = 2;
			g_St.minfree = 0xffffffffu;
			g_St.minfreeslots = 0x7fffffff;
			g_St.last = 0;
			sysLogPrintf(LOG_NOTE, "SELFTEST INFO mission up: %d chr slots, %d props, reserve %d, stage memory free %u KB",
					chrsGetNumSlots(), g_Vars.maxprops, modAlarmGetReserve(), mempGetStageFreeTotal() / 1024);
		} else if (++g_St.waited > STRESS_LOADMAX) {
			modStressCheck(false, "the mission starts", "Perfect Random did not come up in time");
			modStressFinish();
		}

		return;
	}

	if (lvIsPaused()) {
		g_St.last = 0;
		return;
	}

	// measuring
	player->invincible = 1;
	now = sysGetMicroseconds();

	if (g_St.measurestart == 0) {
		g_St.measurestart = now;
		g_St.samplestart = now;
	}

	if (g_St.last != 0) {
		dt = now - g_St.last;
		g_St.sampleframes++;
		g_St.samplesum += dt;

		if (dt > g_St.samplemax) {
			g_St.samplemax = dt;
		}

		g_St.totalframes++;
		g_St.totalsum += dt;

		if (now - g_St.measurestart > (u64)g_StressSeconds * 500000u) {
			g_St.halfframes++;
			g_St.halfsum += dt;
		}
	}

	g_St.last = now;

	alive = modAlarmGetAliveCount();
	freeslots = chrsGetNumFree();
	freemem = mempGetStageFreeTotal();

	if (alive > g_St.peakalive) {
		g_St.peakalive = alive;
	}

	if (freeslots < g_St.minfreeslots) {
		g_St.minfreeslots = freeslots;
	}

	if (freemem < g_St.minfree) {
		g_St.minfree = freemem;
	}

	if (modStressStaleProps() > 0) {
		g_St.staleseen = true;
	}

	if (now - g_St.samplestart >= STRESS_SAMPLE_US && g_St.sampleframes > 0) {
		f32 avgms = (f32)g_St.samplesum / g_St.sampleframes / 1000.0f;

		sysLogPrintf(LOG_NOTE, "SELFTEST INFO t=%ds up %d, free chr slots %d, stage memory free %u KB, %.1f ms/frame avg (%.1f fps), worst %.1f ms",
				(s32)((now - g_St.measurestart) / 1000000u), alive, freeslots, freemem / 1024,
				avgms, 1000.0f / avgms, (f32)g_St.samplemax / 1000.0f);
		g_St.samplestart = now;
		g_St.sampleframes = 0;
		g_St.samplesum = 0;
		g_St.samplemax = 0;
	}

	if (now - g_St.measurestart >= (u64)g_StressSeconds * 1000000u) {
		modStressFinish();
	}
}

/* ---------------------------------------------------------------------
 * Decal and corpse benchmark, run with:
 *
 *   pd.x86_64.exe --selftest-bench [TOTAL] [--bench-seconds S] [--bench-stage 0x32] [--bench-decals 0|1]
 *
 * (or double-click "Run Decal Benchmark.cmd", which runs it both ways and
 * prints the two results side by side).
 *
 * Starts the stage as a Perfect Random mission, makes the player invincible and
 * holds Warzone at TOTAL / 2 partners against TOTAL / 2 enemies (default 80 in
 * all, at most 100): they spawn round the player, fight each other, and every
 * one that dies is dealt again, so blood and bodies pile up for the whole run.
 * The view follows the middle of the fight. The frame limiter is lifted.
 *
 * --bench-decals picks the decal limits for the run, so one build tests them all:
 *   1  unlimited decals and blood, the game as shipped
 *   0  blood unlimited only (Video.UnlimitedDecals off: no generic pool, no extra display list memory)
 *   2  fully stock: 360 decals, no gore pool
 * (Without it pd.ini decides.)
 *
 * Every five seconds it logs the frame rate, who is up, how many bodies and
 * decals there are. At the end it logs one "BENCH RESULT" line and appends it
 * to bench-results.txt. The run is split in thirds, because what the
 * limit costs shows when the blood has piled up.
 * --------------------------------------------------------------------- */

s32 g_BenchTotal = 0;     // --selftest-bench [TOTAL]; 0 is off
s32 g_BenchSeconds = 90;  // --bench-seconds
s32 g_BenchStage = 0x32;  // --bench-stage
s32 g_BenchDecals = -1;   // --bench-decals: -1 leaves pd.ini alone; 1 unlimited decals and blood (the game as shipped); 0 blood only; 2 fully stock limits
s32 g_BenchStockBlood = 0; // 1: wallhitreset.c leaves the stock blood limits (--bench-decals 2)

#define BENCH_MAXFRAMES 400000

static struct {
	s32 phase;
	s32 waited;
	s32 prevframe;
	bool reloaded;
	s32 perside;
	u64 start;
	u64 last;
	u64 samplestart;
	s32 sampleframes;
	u64 samplesum;
	u64 samplemax;
	s32 frames;
	u32 *dt; // every frame's time in microseconds
	s32 peakfighters;
	s32 peakcorpses;
	u32 peakdecals;
	u32 minfree;
	s32 unlimited;
	// what pd.ini had, put back before exiting (the game saves its settings on exit)
	s32 origdecals;
	s32 origfps;
	s32 origmaxguards;
	s32 origspawncount;
	bool saved; // the settings above are held (modBenchTestRestore puts them back if it is closed part way)
} g_Bn;

static void modBenchRestore(void)
{
	g_Bn.saved = false;
	g_DecalLimit = g_Bn.origdecals;
	g_BenchStockBlood = 0;
	videoSetFramerateLimit(g_Bn.origfps);
	g_ModOptions.randommaxguards = g_Bn.origmaxguards;
	g_ModOptions.randomspawncount = g_Bn.origspawncount;
}

/**
 * At exit (main.c's cleanup, before the settings are saved): a bench closed part
 * way through left its own "1 reinforcement at most" in pd.ini for good.
 */
void modBenchTestRestore(void)
{
	if (g_Bn.saved) {
		modBenchRestore();
	}
}

/** Decals the game is holding: settled ones on the walls plus the ones still fading or growing. */
static u32 modBenchDecals(void)
{
	return g_WallhitsNumSettled + g_WallhitsNumUsed;
}

static int modBenchCmpU32(const void *a, const void *b)
{
	u32 x = *(const u32 *)a;
	u32 y = *(const u32 *)b;

	return x < y ? -1 : (x > y ? 1 : 0);
}

static f32 modBenchAvgMs(const u32 *dt, s32 from, s32 to)
{
	u64 sum = 0;
	s32 i;

	if (to <= from) {
		return 0.0f;
	}

	for (i = from; i < to; i++) {
		sum += dt[i];
	}

	return (f32)sum / (to - from) / 1000.0f;
}

static void modBenchFinish(void)
{
	char line[512];
	s32 n = g_Bn.frames;
	f32 avg = modBenchAvgMs(g_Bn.dt, 0, n);
	f32 t1 = modBenchAvgMs(g_Bn.dt, 0, n / 3);
	f32 t2 = modBenchAvgMs(g_Bn.dt, n / 3, 2 * n / 3);
	f32 t3 = modBenchAvgMs(g_Bn.dt, 2 * n / 3, n);
	f32 p50 = 0, p95 = 0, p99 = 0, worst = 0;
	s32 allies = 0, enemies = 0, corpses = 0;
	struct coord centre = {0, 0, 0};
	FILE *fp;

	if (n > 0) {
		// the thirds above are in time order; sort for the percentiles
		u32 *sorted = malloc(sizeof(u32) * n);

		if (sorted) {
			memcpy(sorted, g_Bn.dt, sizeof(u32) * n);
			qsort(sorted, n, sizeof(u32), modBenchCmpU32);
			p50 = sorted[n / 2] / 1000.0f;
			p95 = sorted[(s32)(n * 0.95f)] / 1000.0f;
			p99 = sorted[(s32)(n * 0.99f)] / 1000.0f;
			worst = sorted[n - 1] / 1000.0f;
			free(sorted);
		}
	}

	modRandomBenchCounts(&allies, &enemies, &corpses, &centre);

	snprintf(line, sizeof(line),
			"BENCH RESULT decals %s | %d fighters, %d s, %d frames | avg %.2f ms (%.0f fps), median %.2f, p95 %.2f, p99 %.2f, worst %.1f ms | "
			"fps by third of the run: %.0f / %.0f / %.0f | end: %d bodies, %u decals stored (peak %u of %d slots), least stage memory free %u KB",
			g_Bn.unlimited == 2 ? "STOCK (all limits)" : (g_Bn.unlimited ? "UNLIMITED (as shipped)" : "blood only"), g_Bn.perside * 2, g_BenchSeconds, n, avg, avg > 0 ? 1000.0f / avg : 0.0f, p50, p95, p99, worst,
			t1 > 0 ? 1000.0f / t1 : 0.0f, t2 > 0 ? 1000.0f / t2 : 0.0f, t3 > 0 ? 1000.0f / t3 : 0.0f,
			corpses, modBenchDecals(), g_Bn.peakdecals, (s32)g_WallhitsMax, g_Bn.minfree / 1024);
	sysLogPrintf(LOG_NOTE, "%s", line);

	fp = fopen("bench-results.txt", "a");

	if (fp) {
		fprintf(fp, "stage 0x%02x: %s\n", g_BenchStage, line);
		fclose(fp);
	}

	modStressCheck(g_Bn.peakfighters * 10 >= g_Bn.perside * 2 * 8, "most of the fighters came up",
			"fewer than 80% of the fighters were ever up");
	modStressCheck(g_Bn.peakcorpses >= g_Bn.perside / 2, "the fighters killed each other", "hardly any bodies");
	modStressCheck(n > 100, "enough frames were measured", "fewer than 100 frames");

	sysLogPrintf(LOG_NOTE, "SELFTEST RESULT bench passed %d failed %d", g_St.passed, g_St.failed);
	free(g_Bn.dt);
	modBenchRestore();
	exit(g_St.failed ? 1 : 0);
}

/** Called every tick from modRunTick(). */
void modBenchTick(void)
{
	struct player *player = g_Vars.currentplayer;
	u64 now;
	s32 allies = 0, enemies = 0, corpses = 0;
	struct coord centre;
	u32 freemem;

	if (g_BenchTotal <= 0 || player == NULL || player != g_Vars.bond) {
		return;
	}

	if (g_Bn.phase == 0) {
		if (g_Vars.lvframenum > 60) {
			g_Bn.perside = g_BenchTotal / 2;

			if (g_Bn.perside < 1) {
				g_Bn.perside = 1;
			}

			if (g_Bn.perside > 50) {
				g_Bn.perside = 50;
			}

			g_Bn.dt = malloc(sizeof(u32) * BENCH_MAXFRAMES);
			g_Bn.origdecals = g_DecalLimit;
			g_Bn.origfps = videoGetFramerateLimit();
			g_Bn.origmaxguards = g_ModOptions.randommaxguards;
			g_Bn.origspawncount = g_ModOptions.randomspawncount;
			g_Bn.saved = true;

			if (g_BenchDecals >= 0) {
				g_DecalLimit = g_BenchDecals == 1 ? DECALS_MAX : DECALS_VANILLA; // takes hold when the mission loads (CE v3: the top is unlimited)
				g_BenchStockBlood = g_BenchDecals == 2 ? 1 : 0;
			}

			g_Bn.unlimited = g_BenchDecals == 2 ? 2 : (g_BenchDecals >= 0 ? g_BenchDecals : g_DecalLimit == DECALS_MAX);
			sysLogPrintf(LOG_NOTE, "SELFTEST START bench %d fighters (%d a side), stage 0x%02x, %d seconds, decals mode %d",
					g_Bn.perside * 2, g_Bn.perside, g_BenchStage, g_BenchSeconds, g_Bn.unlimited);
			videoSetFramerateLimit(5000);
			g_ModOptions.randommaxguards = 0; // as few reinforcements as allowed: the fight is the partners' and the enemies' own
			g_ModOptions.randomspawncount = 1;
			g_Bn.prevframe = g_Vars.lvframenum;
			modRunStartArenaMission(g_BenchStage);
			g_Bn.phase = 1;
		}

		return;
	}

	if (g_Bn.phase == 1) {
		if (g_Vars.lvframenum < g_Bn.prevframe) {
			g_Bn.reloaded = true;
		}

		g_Bn.prevframe = g_Vars.lvframenum;

		if (g_Bn.reloaded && g_Vars.lvframenum > 120 && g_Vars.stagenum == g_BenchStage && modRandomIsOn()) {
			cheatActivate(CHEAT_INVINCIBLE);
			modRandomBenchStart(g_Bn.perside);
			g_Bn.phase = 2;
			g_Bn.minfree = 0xffffffffu;
			sysLogPrintf(LOG_NOTE, "SELFTEST INFO bench up: %d chr slots, decal pool %d slots, stage memory free %u KB",
					chrsGetNumSlots(), (s32)g_WallhitsMax, mempGetStageFreeTotal() / 1024);
		} else if (++g_Bn.waited > STRESS_LOADMAX) {
			modStressCheck(false, "the mission starts", "Perfect Random did not come up in time");
			free(g_Bn.dt);
			modBenchRestore();
			sysLogPrintf(LOG_NOTE, "SELFTEST RESULT bench passed %d failed %d", g_St.passed, g_St.failed);
			exit(1);
		}

		return;
	}

	if (lvIsPaused()) {
		g_Bn.last = 0;
		return;
	}

	player->invincible = 1;
	now = sysGetMicroseconds();

	if (g_Bn.start == 0) {
		g_Bn.start = now;
		g_Bn.samplestart = now;
	}

	if (g_Bn.last != 0 && g_Bn.frames < BENCH_MAXFRAMES) {
		u64 dt = now - g_Bn.last;

		g_Bn.dt[g_Bn.frames++] = (u32)dt;
		g_Bn.sampleframes++;
		g_Bn.samplesum += dt;

		if (dt > g_Bn.samplemax) {
			g_Bn.samplemax = dt;
		}
	}

	g_Bn.last = now;

	centre = player->prop->pos;
	modRandomBenchCounts(&allies, &enemies, &corpses, &centre);

	// keep the fight in view, as a player would
	if (allies + enemies > 0) {
		f32 dx = centre.x - player->prop->pos.x;
		f32 dz = centre.z - player->prop->pos.z;

		if (dx * dx + dz * dz > 100.0f) {
			player->vv_theta = atan2f(-dx, dz) * 180.0f / 3.14159265f;
		}
	}

	if (allies + enemies > g_Bn.peakfighters) {
		g_Bn.peakfighters = allies + enemies;
	}

	if (corpses > g_Bn.peakcorpses) {
		g_Bn.peakcorpses = corpses;
	}

	if (modBenchDecals() > g_Bn.peakdecals) {
		g_Bn.peakdecals = modBenchDecals();
	}

	freemem = mempGetStageFreeTotal();

	if (freemem < g_Bn.minfree) {
		g_Bn.minfree = freemem;
	}

	if (now - g_Bn.samplestart >= STRESS_SAMPLE_US && g_Bn.sampleframes > 0) {
		f32 avgms = (f32)g_Bn.samplesum / g_Bn.sampleframes / 1000.0f;

		sysLogPrintf(LOG_NOTE, "SELFTEST INFO bench t=%ds: %d partners + %d enemies up, %d bodies, %u decals stored (%u blood), free chr slots %d, stage memory free %u KB, %.1f ms/frame avg (%.1f fps), worst %.1f ms",
				(s32)((now - g_Bn.start) / 1000000u), allies, enemies, corpses, modBenchDecals(), g_WallhitsNumBloodSettled, chrsGetNumFree(), freemem / 1024,
				avgms, 1000.0f / avgms, (f32)g_Bn.samplemax / 1000.0f);
		g_Bn.samplestart = now;
		g_Bn.sampleframes = 0;
		g_Bn.samplesum = 0;
		g_Bn.samplemax = 0;
	}

	if (now - g_Bn.start >= (u64)g_BenchSeconds * 1000000u) {
		modBenchFinish();
	}
}

/* ---------------------------------------------------------------------
 * Million-decal regression test, run with:
 *
 *   pd.x86_64.exe --selftest-decals [COUNT] [--decals-stage 0x32] [--decals-maxms 40]
 *
 * (COUNT is 1000000 if left out.) Starts the stage as a Perfect Random mission with the decal limit
 * off, finds surfaces all over the level (wallhit.c, wallhitTestScout()) and makes COUNT decals on
 * them with the game's own decal code, 25 000 a frame. Then:
 *   - the game holds (nearly) all of them, and the room lists hold exactly the decals in use, each
 *     one linked back to the one before it (the doubly linked room lists);
 *   - the frame time with all of them is under --decals-maxms (the frames are timed with them on
 *     the walls and floors, not while they are made);
 *   - the decals that grew in (a tenth were made with a timer) have all settled and come off the
 *     list the tick walks (the animating list is empty);
 *   - recolouring two rooms for new light is quick, and does not walk every decal;
 *   - freeing every decal works, in a minute at most, and leaves the pool as it was: nothing used,
 *     every slot free (taking one off the room lists and the free list is O(1)).
 * Logs a SELFTEST line for each, then "SELFTEST RESULT decals passed N failed M".
 * --------------------------------------------------------------------- */

s32 g_DecalTestCount = 0;     // --selftest-decals [COUNT]; 0 is off
s32 g_DecalTestStage = 0x32;  // --decals-stage
s32 g_DecalTestMaxMs = 40;
bool g_DecalPlay = false;      // --decals-play: Warzone held on, all guns, the decal counters; no decals of its own, the game is the player's
s32 g_DecalPlayLimit = DECALS_MAX; // --decals-limit / the Stress Test's Decals setting: the decal limit for the play mode
s32 g_DecalPlayRate = 5000;    // decals made a second in play mode
#define DT_PLAYROOMMAX 20000    // the most made in one room in play mode (the draw budget is a frame's, a million in a room is not seen)    // --decals-maxms: the most ms/frame, on average, with all the decals up

#define DT_BATCH         25000  // decals made a frame
#define DT_SCOUTFRAMES   300
#define DT_SAMPLES       4000   // surface samples to find before starting
#define DT_BASEFRAMES    120    // frames timed before the decals
#define DT_MEASUREFRAMES 300    // frames timed with all of them
#define DT_FREESLICE     20000  // decals freed a frame
#define DT_FREEMAXUS     60000000ull
#define DT_MAXFRAMES     400000

static struct {
	s32 phase;
	s32 waited;
	s32 prevframe;
	bool reloaded;
	u64 last;
	s32 frames;       // in the current timing phase
	u64 sum;
	u32 worst;
	u32 *dt;
	s32 settleframes;
	s32 stuck;
	s32 made;
	s32 lastlog;
	u64 freestart;
	f32 baseline;
	s32 origdecals;
	s32 origfps;
	s32 origmaxguards;
	s32 origspawncount;
	s32 origallguns;
	bool frommenu;    // started from the debug menu: the level is loaded fresh, whatever the frame count did
	bool saved;       // the settings above are held (--decals-play puts them back at exit: modDecalTestRestore)
	s32 passed;
	s32 failed;
	s32 playroom;
	s32 playmade;      // decals made in the current room (play mode)
	f32 playcarry;    // the fraction of a decal owed (play mode)
	u64 playlast;
	s32 playlogn;
	u64 drawnsum;     // decals drawn / left out a frame, summed over the timed frames (modDecalTestTick, phase 5)
	u64 skipsum;
	s32 drawnmin;
	s32 drawnmax;
	s32 drawnn;
	f32 playcx;
	f32 playcz;
} g_Dt;

// The levels the stress test can be run on: --decals-stage NAME and the debug menu's Stress Test dialog
static const struct { const char *name; s32 stage; } g_DecalStages[] = {
	{"skedar", 0x32}, {"temple", 0x25}, {"complex", 0x1f}, {"g5", 0x20}, {"ravine", 0x17},
	{"pipes", 0x29}, {"base", 0x39}, {"area52", 0x3b}, {"warehouse", 0x3c}, {"carpark", 0x3d},
	{"ruins", 0x41}, {"sewers", 0x42}, {"felicity", 0x43}, {"fortress", 0x44}, {"villa", 0x45},
	{"grid", 0x47},
	{"dam", 0x51}, {"facility", 0x52}, {"surface", 0x53}, {"bunker1", 0x54}, {"silo", 0x55},
	{"frigate", 0x56}, {"surface2", 0x57}, {"bunker2", 0x58}, {"statue", 0x59}, {"archives", 0x5a},
	{"streets", 0x5b}, {"depot", 0x5c}, {"train", 0x5d}, {"jungle", 0x5e}, {"control", 0x5f},
	{"caverns", 0x60}, {"cradle", 0x61}, {"aztec", 0x62}, {"egyptian", 0x63},
	{"library", 0x02}, {"basement", 0x03}, {"stack", 0x04},
	{"generated", 0x9f},
	{"grid2", 0xe1}, {"grid3", 0xe2}, {"grid4", 0xe3}, {"grid5", 0xe4}, {"pipes2", 0xe5},
	{"pipes3", 0xe6}, {"pipes4", 0xe7}, {"grid6", 0xe8}, {"meridian", 0xe9}, {"abyss", 0xea},
	{"atomic", 0xf5}, {"bobomb", 0xf6},
};

s32 modDecalStageCount(void)
{
	return (s32)(sizeof(g_DecalStages) / sizeof(g_DecalStages[0]));
}

const char *modDecalStageName(s32 index)
{
	return index >= 0 && index < modDecalStageCount() ? g_DecalStages[index].name : "";
}

s32 modDecalStageNumber(s32 index)
{
	return index >= 0 && index < modDecalStageCount() ? g_DecalStages[index].stage : 0x32;
}

/** A level's number from its name, or -1. */
s32 modDecalStageFromName(const char *name)
{
	s32 i;

	for (i = 0; i < modDecalStageCount(); i++) {
		if (!strcasecmp(name, g_DecalStages[i].name)) {
			return g_DecalStages[i].stage;
		}
	}

	return -1;
}

static void modDecalCheck(bool ok, const char *name, const char *detail)
{
	if (ok) {
		g_Dt.passed++;
		sysLogPrintf(LOG_NOTE, "SELFTEST PASS %s", name);
	} else {
		g_Dt.failed++;
		sysLogPrintf(LOG_NOTE, "SELFTEST FAIL %s: %s", name, detail ? detail : "");
	}
}

static void modDecalFinish(void)
{
	sysLogPrintf(LOG_NOTE, "SELFTEST RESULT decals passed %d failed %d", g_Dt.passed, g_Dt.failed);
	free(g_Dt.dt);
	g_DecalLimit = g_Dt.origdecals;
	videoSetFramerateLimit(g_Dt.origfps);
	g_ModOptions.randommaxguards = g_Dt.origmaxguards;
	g_ModOptions.randomspawncount = g_Dt.origspawncount;
	exit(g_Dt.failed ? 1 : 0);
}

extern s32 decalClipDrawnLastFrame(void);
extern s32 decalClipSkippedLastFrame(void);

static int modDecalCmpU32(const void *a, const void *b)
{
	const u32 x = *(const u32 *)a;
	const u32 y = *(const u32 *)b;

	return x < y ? -1 : x > y ? 1 : 0;
}

static u32 modDecalStored(void)
{
	return g_WallhitsNumSettled + g_WallhitsNumUsed;
}

/** At exit (main.c's cleanup, before the settings are saved): what --decals-play changed is put back. */
void modDecalTestRestore(void)
{
	if (!g_Dt.saved) {
		return;
	}

	g_Dt.saved = false;
	g_DecalLimit = g_Dt.origdecals;
	g_ModOptions.randommaxguards = g_Dt.origmaxguards;
	g_ModOptions.randomspawncount = g_Dt.origspawncount;
	g_ModRandomDebugAllGuns = g_Dt.origallguns;
	videoSetFramerateLimit(g_Dt.origfps);
}

/** Takes the settings the test changes, and starts the level (phase 1 waits for it to come up). */
static void modDecalBegin(void)
{
	g_Dt.dt = malloc(sizeof(u32) * DT_MAXFRAMES);
	g_Dt.origdecals = g_DecalLimit;
	g_Dt.origfps = videoGetFramerateLimit();
	g_Dt.origmaxguards = g_ModOptions.randommaxguards;
	g_Dt.origspawncount = g_ModOptions.randomspawncount;
	g_Dt.origallguns = g_ModRandomDebugAllGuns;
	g_Dt.saved = true;
	g_DecalLimit = g_DecalPlay ? g_DecalPlayLimit : DECALS_MAX; // unlimited decals, as shipped (takes hold when the mission loads)
	if (!g_DecalPlay) {
		videoSetFramerateLimit(5000);
	}
	g_ModOptions.randommaxguards = 0; // as few guards as allowed: this is about the decals
	g_ModOptions.randomspawncount = 1;
	sysLogPrintf(LOG_NOTE, "SELFTEST START decals %d on stage 0x%02x, at most %d ms/frame", g_DecalTestCount, g_DecalTestStage, g_DecalTestMaxMs);
	g_Dt.prevframe = g_Vars.lvframenum;
	modRunStartArenaMission(g_DecalTestStage);
	g_Dt.phase = 1;
}

/**
 * The debug menu's Stress Test: the --decals-play mode on the level picked (a number from modDecalStageNumber()),
 * started from the menu. Whatever a run before changed is put back first.
 */
void modDecalPlayStart(s32 stage, s32 decallimit)
{
	modDecalTestRestore();
	free(g_Dt.dt);
	memset(&g_Dt, 0, sizeof(g_Dt));
	g_DecalPlay = true;
	g_DecalTestCount = 1000000;
	g_DecalTestStage = stage;
	g_DecalPlayLimit = decallimit;
	g_Dt.frommenu = true;
	modDecalBegin();
}

/** Called every tick from modRunTick(). */
void modDecalTestTick(void)
{
	struct player *player = g_Vars.currentplayer;
	u64 now;

	if (g_DecalTestCount <= 0 || player == NULL || player != g_Vars.bond) {
		return;
	}

	if (g_Dt.phase == 0) {
		if (g_Vars.lvframenum > 60) {
			modDecalBegin();
		}

		return;
	}

	if (g_Dt.phase == 1) {
		if (g_Vars.lvframenum < g_Dt.prevframe || g_Dt.frommenu) {
			g_Dt.reloaded = true;
		}

		g_Dt.prevframe = g_Vars.lvframenum;

		if (g_Dt.reloaded && g_Vars.lvframenum > 120 && g_Vars.stagenum == g_DecalTestStage && modRandomIsOn()) {
			cheatActivate(CHEAT_INVINCIBLE);
			if (g_DecalPlay) {
				// play mode: all guns with infinite ammo (the debug option), as the Warzone is held on
				g_ModRandomDebugAllGuns = 1;
				// the Warzone event held on, 50 partners against 50 enemies, dealt again as they die
				modRandomBenchStart(50);
			}
			g_Dt.phase = g_DecalPlay ? 9 : 2; // play mode: no decals of its own, the game's are counted
			sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals up: decal pool %d slots, %d rooms, struct wallhit %d bytes, stage memory free %u KB",
					(s32)g_WallhitsMax, (s32)g_Vars.roomcount, (s32)sizeof(struct wallhit), mempGetStageFreeTotal() / 1024);
		} else if (++g_Dt.waited > STRESS_LOADMAX) {
			modDecalCheck(false, "the mission starts", "Perfect Random did not come up in time");
			modDecalFinish();
		}

		return;
	}

	if (lvIsPaused()) {
		g_Dt.last = 0;
		return;
	}

	player->invincible = 1;
	now = sysGetMicroseconds();

	// the frame time of this tick (while a timing phase is on)
	if (g_Dt.last != 0 && g_Dt.frames < DT_MAXFRAMES && (g_Dt.phase == 2 || g_Dt.phase == 5)) {
		u32 dt = (u32)(now - g_Dt.last);

		g_Dt.dt[g_Dt.frames++] = dt;
		g_Dt.sum += dt;

		if (dt > g_Dt.worst) {
			g_Dt.worst = dt;
		}
	}

	g_Dt.last = now;

	switch (g_Dt.phase) {
	case 2: // the frame time with no decals, and surfaces found meanwhile
		if (g_Dt.frames == 0 || g_Dt.frames < DT_BASEFRAMES) {
			wallhitTestScout(500);
			break;
		}

		g_Dt.baseline = (f32)g_Dt.sum / g_Dt.frames / 1000.0f;
		sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals baseline %.2f ms/frame with %u decals", g_Dt.baseline, modDecalStored());
		g_Dt.frames = 0;
		g_Dt.sum = 0;
		g_Dt.worst = 0;
		g_Dt.phase = 3;
		g_Dt.waited = 0;
		break;

	case 3: { // find the surfaces, then make the decals
		s32 samples = wallhitTestScout(2000);

		if (samples < DT_SAMPLES && ++g_Dt.waited < DT_SCOUTFRAMES) {
			break;
		}

		modDecalCheck(samples >= 200, "surfaces were found over the level", "fewer than 200 surface samples");

		if (samples < 200) {
			modDecalFinish();
		}

		sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals %d surface samples; making %d decals", samples, g_DecalTestCount);
		g_Dt.phase = 4;
		g_Dt.made = 0;
		g_Dt.stuck = 0;
		g_Dt.lastlog = 0;
		g_Dt.freestart = sysGetMicroseconds();
		break;
	}
	case 4: { // making them
		s32 want = g_DecalTestCount - (s32)modDecalStored();
		s32 made;

		if (want > DT_BATCH) {
			want = DT_BATCH;
		}

		made = want > 0 ? wallhitTestSpawn(want, 10) : 0;
		g_Dt.made += made;

		if (made == 0 && want > 0) {
			g_Dt.stuck++;
		} else {
			g_Dt.stuck = 0;
		}

		if (modDecalStored() >= (u32)g_Dt.lastlog + 100000u) {
			g_Dt.lastlog = (s32)modDecalStored();
			sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals %u made, pool %d slots, stage memory free %u KB, %.1f s",
					modDecalStored(), (s32)g_WallhitsMax, mempGetStageFreeTotal() / 1024, (sysGetMicroseconds() - g_Dt.freestart) / 1000000.0f);
		}

		if (modDecalStored() >= (u32)g_DecalTestCount || g_Dt.stuck > 30) {
			u32 stored = modDecalStored();

			modDecalCheck(stored >= (u32)g_DecalTestCount / 100 * 99, "the decals were made",
					"fewer than 99% of the decals went up (the pool stopped growing?)");
			sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals %u stored (%u asked) in %.1f s, pool %d slots, stage memory free %u KB",
					stored, (u32)g_DecalTestCount, (sysGetMicroseconds() - g_Dt.freestart) / 1000000.0f,
					(s32)g_WallhitsMax, mempGetStageFreeTotal() / 1024);
			g_Dt.settleframes = 0;
			g_Dt.phase = 5;
			g_Dt.frames = 0;
			g_Dt.sum = 0;
			g_Dt.worst = 0;
			g_Dt.last = 0;
		}

		break;
	}
	case 9: // play mode: all up, nothing more to do (still invincible)
		if (g_Vars.stagenum != g_DecalTestStage) {
			// the level was left: the mode is over, the settings and the Warzone are the game's again
			modDecalTestRestore();
			modRandomBenchStop();
			free(g_Dt.dt);
			memset(&g_Dt, 0, sizeof(g_Dt));
			g_DecalPlay = false;
			g_DecalTestCount = 0;
			break;
		}

		if (++g_Dt.playlogn % 600 == 1 && player->prop) {
			wallhitTestDescribe(player->prop->rooms[0], &player->cam_pos);
		}

		break;

	case 5: { // the frame time with all of them up
		// (the first frames, while the ones with a timer grow in and the cut-to-the-wall cache fills, are let go)
		if (g_Dt.settleframes < 240) {
			g_Dt.settleframes++;
			g_Dt.frames = 0;
			g_Dt.sum = 0;
			g_Dt.worst = 0;
			g_Dt.drawnsum = g_Dt.skipsum = 0;
			g_Dt.drawnmin = 0x7fffffff;
			g_Dt.drawnmax = 0;
			g_Dt.drawnn = 0;
			break;
		}

		if (g_Dt.frames < DT_MEASUREFRAMES) {
			// the decals drawn and left out the last frame, over the timed ones
			const s32 drawn = decalClipDrawnLastFrame();

			g_Dt.drawnsum += drawn;
			g_Dt.skipsum += decalClipSkippedLastFrame();
			g_Dt.drawnn++;

			if (drawn < g_Dt.drawnmin) {
				g_Dt.drawnmin = drawn;
			}

			if (drawn > g_Dt.drawnmax) {
				g_Dt.drawnmax = drawn;
			}

			break;
		}

		{
			f32 avg = (f32)g_Dt.sum / g_Dt.frames / 1000.0f;
			char detail[160];

			sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals %u up: %.2f ms/frame avg (%.0f fps), worst %.1f ms, baseline was %.2f ms",
					modDecalStored(), avg, avg > 0 ? 1000.0f / avg : 0.0f, g_Dt.worst / 1000.0f, g_Dt.baseline);
			snprintf(detail, sizeof(detail), "%.1f ms/frame with the decals up, more than %d", avg, g_DecalTestMaxMs);
			modDecalCheck(avg <= (f32)g_DecalTestMaxMs, "the frame time holds with all the decals up", detail);

			// the spread of the frame times, and what was drawn
			{
				u32 *sorted = (u32 *)malloc(sizeof(u32) * g_Dt.frames);
				const s32 n = g_Dt.drawnn > 0 ? g_Dt.drawnn : 1;

				if (sorted != NULL) {
					memcpy(sorted, g_Dt.dt, sizeof(u32) * g_Dt.frames);
					qsort(sorted, g_Dt.frames, sizeof(u32), modDecalCmpU32);
					sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals frame time: median %.2f ms, 95th %.2f ms, 99th %.2f ms, worst %.1f ms (%d frames)",
							sorted[g_Dt.frames / 2] / 1000.0f, sorted[g_Dt.frames * 95 / 100] / 1000.0f,
							sorted[g_Dt.frames * 99 / 100] / 1000.0f, g_Dt.worst / 1000.0f, g_Dt.frames);
					free(sorted);
				}

				sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals drawn a frame: %.0f avg (%d fewest, %d most), %.0f left out a frame, %u decals in all",
						(f32)g_Dt.drawnsum / n, g_Dt.drawnmin == 0x7fffffff ? 0 : g_Dt.drawnmin, g_Dt.drawnmax, (f32)g_Dt.skipsum / n, modDecalStored());
				modDecalCheck(g_Dt.drawnmax > 0, "decals are drawn with the million up", "no decal was drawn in any timed frame");
			}
		}

		g_Dt.phase = 6;
		break;
	}
	case 6: { // integrity: the lists, the animating list, a recolour
		s32 faults = 0;
		s32 slots = 0;
		s32 inlists = wallhitTestCheckLists(&faults, &slots);
		s32 animating = wallhitTestAnimating();
		char detail[200];
		u64 t0;
		u64 recolourus;
		s32 flagged = 0;
		s32 room;

		snprintf(detail, sizeof(detail), "%d in the room lists, %d slots in use, %u counted, %d list faults", inlists, slots, modDecalStored(), faults);
		modDecalCheck(faults == 0 && inlists == slots && (u32)slots == modDecalStored(), "the room lists hold exactly the decals in use, linked both ways", detail);

		snprintf(detail, sizeof(detail), "%d decals are still on the list of the ones changing", animating);
		modDecalCheck(animating == 0, "every decal that grew in has settled and is off the animating list", detail);

		// recolour two rooms for new light
		for (room = 1; room < g_Vars.roomcount && flagged < 2; room += 3) {
			g_Rooms[room].flags |= ROOMFLAG_NEEDRESHADE;
			flagged++;
		}

		t0 = sysGetMicroseconds();
		wallhitsRecolour();
		recolourus = sysGetMicroseconds() - t0;

		for (room = 1; room < g_Vars.roomcount; room++) {
			g_Rooms[room].flags &= ~ROOMFLAG_NEEDRESHADE;
		}

		snprintf(detail, sizeof(detail), "recolouring %d rooms took %.1f ms", flagged, recolourus / 1000.0f);
		sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals recolour of %d rooms: %.2f ms", flagged, recolourus / 1000.0f);
		modDecalCheck(recolourus < 250000, "recolouring a few rooms is quick with all the decals up", detail);

		g_Dt.freestart = sysGetMicroseconds();
		g_Dt.phase = 7;
		break;
	}
	case 7: { // freeing them all
		s32 left = wallhitTestFreeSome(DT_FREESLICE);
		u64 elapsed = sysGetMicroseconds() - g_Dt.freestart;

		if (left > 0 && elapsed < DT_FREEMAXUS) {
			break;
		}

		{
			char detail[200];

			snprintf(detail, sizeof(detail), "%d decals were left after %.1f s", left, elapsed / 1000000.0f);
			modDecalCheck(left == 0, "every decal could be freed in a minute", detail);
			sysLogPrintf(LOG_NOTE, "SELFTEST INFO decals freed in %.2f s", elapsed / 1000000.0f);

			snprintf(detail, sizeof(detail), "settled %u, used %u, free %u of %d slots, %d in the room lists",
					g_WallhitsNumSettled, g_WallhitsNumUsed, g_WallhitsNumFree, (s32)g_WallhitsMax, wallhitTestCheckLists(NULL, NULL));
			modDecalCheck(left != 0 || (g_WallhitsNumSettled == 0 && g_WallhitsNumUsed == 0
					&& g_WallhitsNumFree == (u32)g_WallhitsMax && wallhitTestCheckLists(NULL, NULL) == 0
					&& wallhitTestAnimating() == 0),
					"the pool is empty again, every slot free", detail);
		}

		modDecalFinish();
		break;
	}
	}
}

/* ---------------------------------------------------------------------
 * Mercy rule test, played. Debug menu > Mercy Rule Test, or:
 *
 *   pd.x86_64.exe --mercy-test
 *
 * The Duel's room, without its walk-in: the player with a full shield, and the
 * Duel's guard across from them with a Farsight and perfect aim. He can't be
 * hurt, so he goes on shooting.
 *
 * The rule under test (chrDamageInner()): a Farsight may hurt the player once
 * an attack, and every further hit of that attack costs nothing. One hit takes
 * a full shield, whatever is left of it does not reach the health, and a second
 * one would kill. So shield and health are filled again when he starts a new
 * attack, and every attack is a test of its own: dying means that two hits of
 * one attack got through.
 *
 * Every hit is on the screen and in pd.log ("MERCYTEST:", next to the "MERCY:"
 * lines). The time since the last hit that hurt is there too: a very short one
 * on the first hit of an attack means that he began a new attack straight away,
 * which the rule allows.
 * --------------------------------------------------------------------- */

#define MERCYTEST_GUARD      0      // the Duel's first opponent (setupate.c)
#define MERCYTEST_COMBAT     0x0402 // his fighting list
#define MERCYTEST_GUARDPAD   0x0274

extern struct prop *chrGiveWeaponWithAutoModel(struct chrdata *chr, s32 weaponnum, u32 flags);

static struct {
	bool on;
	bool entered;    // the level has come up
	bool ready;      // everyone is in place
	s32 prevframe;
	bool placed;     // the guard stands where he should, the guard's own gun is on its way out
	u32 serial;      // the guard's attack, as last seen
	s32 attacks;     // attacks that hit the player
	s32 hurt;        // hits that hurt in this attack
	s32 lasthurt60;  // when the last one did, -1 never
	s32 hits;        // hits of this attack
	s32 blocked;     // hits blocked, in all
	s32 failed;      // hits that should have been blocked, in all
} g_Mt;

bool modMercyTestIsOn(void)
{
	return g_Mt.on && g_Vars.stagenum == STAGE_DUEL;
}

static void modMercyTestArm(void)
{
	memset(&g_Mt, 0, sizeof(g_Mt));

	modRunStop();
	modRandomDisarmMission();

	g_MissionConfig.iscoop = false;
	g_MissionConfig.isanti = false;
	g_MissionConfig.stagenum = STAGE_DUEL;
	g_MissionConfig.difficulty = DIFF_PA;

	g_Mt.on = true;
	g_Mt.lasthurt60 = -1;
	sysLogPrintf(LOG_NOTE, "MERCYTEST: start");
}

void modMercyTestBoot(void)
{
	modMercyTestArm();
}

void modMercyTestStart(void)
{
	modMercyTestArm();

	g_Vars.bondplayernum = 0;
	g_Vars.coopplayernum = -1;
	g_Vars.antiplayernum = -1;
	setNumPlayers(1);

	menuStop();
	titleSetNextStage(STAGE_DUEL);
	lvSetDifficulty(DIFF_PA);
	titleSetNextMode(TITLEMODE_SKIP);
	mainChangeToStage(STAGE_DUEL);
}

static void modMercyTestRefill(void)
{
	g_Vars.currentplayer->bondhealth = 1.0f;
	playerSetShieldFrac(1.0f);
}

static bool modMercyTestPlace(struct chrdata *chr, s32 padnum, s32 facepadnum)
{
	struct pad pad;
	struct pad face;
	RoomNum rooms[2];
	f32 angle;

	padUnpack(padnum, PADFIELD_POS | PADFIELD_ROOM, &pad);
	padUnpack(facepadnum, PADFIELD_POS, &face);
	rooms[0] = pad.room;
	rooms[1] = -1;
	angle = atan2f(face.pos.x - pad.pos.x, face.pos.z - pad.pos.z);

	if (angle < 0.0f) {
		angle += M_BADTAU;
	}

	return chrMoveToPos(chr, &pad.pos, rooms, angle, true);
}

/** A guard's hit on the player (chrDamageInner()), after the rule has had its say. shield: before the hit, 8 is full. */
void modMercyTestNoteHit(struct chrdata *attacker, bool blocked, f32 shield)
{
	char text[96];
	char since[32];

	if (!modMercyTestIsOn() || !g_Mt.ready) {
		return;
	}

	if (g_Mt.hits++ == 0) {
		g_Mt.attacks++;
	}

	since[0] = '\0';

	if (g_Mt.lasthurt60 >= 0) {
		snprintf(since, sizeof(since), ", %.1fs since hurt", (g_Vars.lvframe60 - g_Mt.lasthurt60) / 60.0f);
	}

	if (blocked) {
		g_Mt.blocked++;
	} else {
		g_Mt.hurt++;
		g_Mt.lasthurt60 = g_Vars.lvframe60;

		if (g_Mt.hurt > 1) {
			g_Mt.failed++;
		}
	}

	snprintf(text, sizeof(text), "Attack %d, hit %d: %s%s\n", g_Mt.attacks, g_Mt.hits,
			blocked ? "BLOCKED" : g_Mt.hurt > 1 ? "HURT AGAIN - RULE FAILED" : "HURT", since);
	hudmsgCreateWithFlags(text, HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);

	sysLogPrintf(LOG_NOTE, "MERCYTEST: attack %d (serial %u) hit %d: %s, shield before %.0f%%%s; in all %d blocked, %d wrongly let through",
			g_Mt.attacks, attacker->mercyBurstSerial, g_Mt.hits, blocked ? "blocked" : "hurt", shield * 12.5f, since,
			g_Mt.blocked, g_Mt.failed);
}

/** Called every tick from modRunTick(). */
void modMercyTestTick(void)
{
	struct player *player = g_Vars.currentplayer;
	struct chrdata *guard;

	if (!g_Mt.on || player == NULL || player != g_Vars.bond) {
		return;
	}

	if (g_Vars.stagenum != STAGE_DUEL) {
		if (g_Mt.entered) {
			// the room was left: the Duel is the Duel again
			sysLogPrintf(LOG_NOTE, "MERCYTEST: end, %d attacks hit, %d hits blocked, %d wrongly let through",
					g_Mt.attacks, g_Mt.blocked, g_Mt.failed);
			memset(&g_Mt, 0, sizeof(g_Mt));
		}

		return;
	}

	if (g_Vars.lvframenum < g_Mt.prevframe) {
		g_Mt.ready = g_Mt.placed = false; // started again from the end screen
	}

	g_Mt.entered = true;
	g_Mt.prevframe = g_Vars.lvframenum;

	if (player->prop == NULL || player->prop->chr == NULL || player->isdead || lvIsPaused()) {
		return;
	}

	guard = chrFindByLiteralId(MERCYTEST_GUARD);

	if (guard == NULL || guard->prop == NULL || guard->model == NULL) {
		return;
	}

	if (!g_Mt.ready) {
		// once the fade is over and the guard's own setup list has run
		if (g_Vars.lvframe60 < TICKS(60) || g_Vars.tickmode != TICKMODE_NORMAL) {
			return;
		}

		if (g_Mt.placed) {
			if (chrGetHeldProp(guard, HAND_LEFT) || chrGetHeldProp(guard, HAND_RIGHT)) {
				return; // a deleted gun goes on the next prop tick
			}
		} else if (!modMercyTestPlace(guard, MERCYTEST_GUARDPAD, MERCYTEST_PLAYERPAD)) {
			return;
		} else {
			weaponDeleteFromChr(guard, HAND_LEFT);
			weaponDeleteFromChr(guard, HAND_RIGHT);
			g_Mt.placed = true;
			player->vv_theta = atan2f(-(guard->prop->pos.x - player->prop->pos.x), guard->prop->pos.z - player->prop->pos.z) * 360.0f / M_BADTAU;
			player->vv_verta = 0;
			return;
		}

		if (chrGiveWeaponWithAutoModel(guard, WEAPON_FARSIGHT, 0) == NULL) {
			sysLogPrintf(LOG_WARNING, "MERCYTEST: the guard could not be given a Farsight");
		}

		guard->chrflags |= CHRCFLAG_INVINCIBLE;
		guard->ailist = ailistFindById(MERCYTEST_COMBAT);
		guard->aioffset = 0;

		g_Mt.serial = guard->mercyBurstSerial;
		g_Mt.hurt = 0;
		g_Mt.hits = 0;
		g_Mt.lasthurt60 = -1;
		g_Mt.ready = true;
		inputAutoLockMouse(true); // booted straight here, no menu has closed to do it
		modMercyTestRefill();
		playerDisplayShield();
		hudmsgCreateWithFlags("Mercy rule test: Farsight, 1 hit an attack\n", HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE);
		sysLogPrintf(LOG_NOTE, "MERCYTEST: ready, shield %.0f%%", chrGetShield(player->prop->chr) * 12.5f);
		return;
	}

	if (guard->mercyBurstSerial != g_Mt.serial) {
		// a new attack: a new test
		g_Mt.serial = guard->mercyBurstSerial;
		g_Mt.hurt = 0;

		if (g_Mt.hits > 0) {
			g_Mt.hits = 0;
			modMercyTestRefill();
			playerDisplayShield();
		}
	}
}

/* ---------------------------------------------------------------------
 * Co-op benchmark: --coop-bench N [--bench-seconds S] [--bench-stage 0x32]
 * (or double-click "Run Co-op Benchmark.cmd", which does 1 to 4 players).
 *
 * N invincible players in N windows, and the shipped limit of 32 hunters for
 * each of them up all the time. Everyone turns slowly on the spot, and every
 * player kills one hunter a second, so there are bodies and blood too. The first
 * ten seconds, while the hunters arrive, are not counted. Nothing in pd.ini is
 * changed; the frame limiter is lifted for the run.
 * --------------------------------------------------------------------- */

s32 g_CoopBench = 0;
s32 g_CoopBenchWave = 0;  // --bench-wave: waves of this many, 5 seconds apart, not as many as fit
s32 g_CoopBenchKills = 1; // --bench-kills: a second, by each player

static struct {
	s32 phase;
	s32 waited;
	s32 origfps;
	u64 start;
	u64 last;
	u64 nextkill;
	u64 nextinfo;
	u32 *dt;
	s32 frames;
	s32 peak;
	u64 upsum;
	u32 minfree;
	s32 kills;
} g_Cb;

static void modCoopBenchKill(s32 playernum)
{
	const s32 num = chrsGetNumSlots();
	const s32 from = rngRandom() % num;
	s32 i;

	for (i = 0; i < num; i++) {
		struct chrdata *chr = &g_ChrSlots[(from + i) % num];

		if (chr->chrnum >= 0 && chr->prop && chr->model && chr->prop->type == PROPTYPE_CHR && chr->team == TEAM_ENEMY
				&& !chrIsDead(chr) && (!modCoopIsOn() || modCoopHasSeek(chr))) {
			struct coord dir = {0, 0, 1};
			struct gset gset = {0};

			gset.weaponnum = WEAPON_FALCON2;
			chrBeginDeath(chr, &dir, 0, HITPART_TORSO, &gset, false, playernum);
			g_Cb.kills++;
			return;
		}
	}
}

static void modCoopBenchFinish(void)
{
	char line[320];
	const s32 n = g_Cb.frames;
	const f32 avg = modBenchAvgMs(g_Cb.dt, 0, n);
	f32 p95 = 0;
	f32 p99 = 0;
	FILE *fp;

	if (n > 0) {
		qsort(g_Cb.dt, n, sizeof(u32), modBenchCmpU32);
		p95 = g_Cb.dt[(s32)(n * 0.95f)] / 1000.0f;
		p99 = g_Cb.dt[(s32)(n * 0.99f)] / 1000.0f;
	}

	snprintf(line, sizeof(line),
			"%d player%s: %.0f fps on average (%.2f ms), slowest 5%% under %.0f fps, slowest 1%% under %.0f fps | "
			"hunters up %.0f on average, %d at most of %d, %d killed | stage 0x%02x, %d frames, least memory free %u KB",
			g_CoopBench, g_CoopBench > 1 ? "s" : "", avg > 0 ? 1000.0f / avg : 0.0f, avg, p95 > 0 ? 1000.0f / p95 : 0.0f,
			p99 > 0 ? 1000.0f / p99 : 0.0f, n ? (f32)g_Cb.upsum / n : 0.0f, g_Cb.peak, g_CoopBench * 32, g_Cb.kills,
			g_BenchStage, n, g_Cb.minfree / 1024);
	sysLogPrintf(LOG_NOTE, "COOP BENCH %s", line);

	fp = fopen("coop-bench-results.txt", "a");

	if (fp) {
		fprintf(fp, "%s\n", line);
		fclose(fp);
	}

	videoSetFramerateLimit(g_Cb.origfps);
	exit(0);
}

void modCoopBenchTick(void)
{
	u64 now;
	s32 up;
	s32 i;

	if (g_CoopBench <= 0 || g_ModGuideTest > 0 || g_ModWheelTest > 0 || g_ModHelpersTest > 0 || !g_Vars.currentplayer || g_Vars.currentplayernum != 0) {
		return;
	}

	if (g_Cb.phase == 0) {
		if (g_Vars.lvframenum > 60) {
			g_CoopBench = MIN(g_CoopBench, MAX_PLAYERS);
			g_Cb.dt = malloc(sizeof(u32) * BENCH_MAXFRAMES);
			g_Cb.origfps = videoGetFramerateLimit();
			g_Cb.minfree = 0xffffffffu;
			sysLogPrintf(LOG_NOTE, "SELFTEST START coop bench, %d players, stage 0x%02x, %d seconds", g_CoopBench, g_BenchStage, g_BenchSeconds);
			modRunStartArenaMission(g_BenchStage);
			g_Cb.phase = 1;
		}

		return;
	}

	if (g_Cb.phase == 1) {
		if (g_Vars.stagenum == g_BenchStage && g_Vars.lvframenum > 60 && modRandomIsOn() && PLAYERCOUNT() == g_CoopBench) {
			videoSetFramerateLimit(5000);
			g_Cb.start = g_Cb.last = g_Cb.nextkill = sysGetMicroseconds();
			g_Cb.phase = 2;
		} else if (++g_Cb.waited > 4000) {
			sysLogPrintf(LOG_ERROR, "SELFTEST FAIL coop bench: the mission did not start");
			videoSetFramerateLimit(g_Cb.origfps);
			exit(1);
		}

		return;
	}

	now = sysGetMicroseconds();
	up = modAlarmGetAliveCount();

	for (i = 0; i < PLAYERCOUNT(); i++) {
		g_Vars.players[i]->invincible = true;
		g_Vars.players[i]->vv_theta += 0.3f * g_Vars.lvupdate60f;

		if (g_Vars.players[i]->vv_theta >= 360.0f) {
			g_Vars.players[i]->vv_theta -= 360.0f;
		}
	}

	if (now - g_Cb.start > 10000000u) {
		if (g_Cb.dt && g_Cb.frames < BENCH_MAXFRAMES) {
			g_Cb.dt[g_Cb.frames++] = now - g_Cb.last;
			g_Cb.upsum += up;
		}

		g_Cb.peak = MAX(g_Cb.peak, up);
		g_Cb.minfree = MIN(g_Cb.minfree, mempGetStageFreeTotal());

		if (now >= g_Cb.nextkill) {
			g_Cb.nextkill = now + 1000000u;

			for (i = 0; i < PLAYERCOUNT() * g_CoopBenchKills; i++) {
				modCoopBenchKill(i % PLAYERCOUNT());
			}
		}
	}

	g_Cb.last = now;

	if (now >= g_Cb.nextinfo) {
		g_Cb.nextinfo = now + 5000000u;
		sysLogPrintf(LOG_NOTE, "SELFTEST INFO coop bench t=%d s (%d s of the game's): %d hunters up", (s32)((now - g_Cb.start) / 1000000u),
				g_Vars.lvframe60 / 60, up);
	}

	if (now - g_Cb.start > (u64)(g_BenchSeconds + 10) * 1000000u) {
		modCoopBenchFinish();
	}
}
