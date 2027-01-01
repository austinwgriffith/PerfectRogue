#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <PR/ultratypes.h>
#include <PR/ultrasched.h>
#include <PR/os_message.h>

#include "lib/main.h"
#include "bss.h"
#include "data.h"

#include "video.h"
#include "audio.h"
#include "input.h"
#include "fs.h"
#include "romdata.h"
#include "modlang.h"
#include "config.h"
#include "mod.h"
#include "patch.h" // MOD: light patches - by joshuarwood (perfect_dark PR #722)
#include "system.h"
#include "game/modcareer.h"
#include "game/modoptions.h"
#include "game/modheads.h"
#include "game/modrandom.h"
#include "game/modrun.h"
#include "game/modcoop.h"
#include "game/modspawnedit.h"
#include "game/modlevelgen.h"
#include "game/modlevelgenfile.h"
#include "game/modlevelgenmap.h"
#include "game/stagetable.h"
#include "utils.h"
#ifdef PD_PHYSICS
#include "ragdoll.h" // MOD: ragdoll physics
#include "guardvoice.h"
#include "gelevels.h"
#include "levelgenstage.h"
#endif
#ifdef PD_MODS
#include "modloader.h" // MOD: mods
#endif

u32 g_OsMemSize = 0;
// MOD: was 16, the stock game's; a long Gauntlet mission filled that and crashed. It is the
// least Game.MemorySize takes too, so a pd.ini that still says 16 is raised when it is read
#define MEMORYSIZE_MIN 128
s32 g_OsMemSizeMb = MEMORYSIZE_MIN;
u8 g_Is4Mb = 0;
s8 g_Resetting = false;
OSSched g_Sched;

OSMesgQueue g_MainMesgQueue;
OSMesg g_MainMesgBuf[32];

u8 *g_MempHeap = NULL;
u32 g_MempHeapSize = 0;

u32 g_VmNumTlbMisses = 0;
u32 g_VmNumPageMisses = 0;
u32 g_VmNumPageReplaces = 0;
u8 g_VmShowStats = 0;

s32 g_TickRateDiv = 0; // MOD: video menu - Uncap Tickrate on by default
s32 g_TickExtraSleep = true;

s32 g_SkipIntro = false;

s32 g_FileAutoSelect = -1;

extern s32 g_StageNum;

s32 bootGetMemSize(void)
{
	return (s32)g_OsMemSize;
}

void *bootAllocateStack(s32 threadid, s32 size)
{
	static u8 bruh[0x1000];
	return bruh;
}

void bootCreateSched(void)
{
	osCreateMesgQueue(&g_MainMesgQueue, g_MainMesgBuf, ARRAYCOUNT(g_MainMesgBuf));
	if (osTvType == OS_TV_MPAL) {
		osCreateScheduler(&g_Sched, NULL, OS_VI_MPAL_LAN1, 1);
	} else {
		osCreateScheduler(&g_Sched, NULL, OS_VI_NTSC_LAN1, 1);
	}
}

static void gameInit(void)
{
	// MOD: headroom for unlimited decals and ragdoll corpses (EXTRA_MEMP_MB,
	// video.h) and the 4x audio heap (snd.c)
	// --test-memory MB: less than the setting allows, to test a full stage pool (memp.c)
	osMemSize = (sysArgGetInt("--test-memory", g_OsMemSizeMb) + EXTRA_MEMP_MB + 4) * 1024 * 1024;

	for (s32 i = 0; i < MAX_PLAYERS; ++i) {
		struct extplayerconfig *cfg = g_PlayerExtCfg + i;
		cfg->fovzoommult = cfg->fovzoom ? cfg->fovy / 60.0f : 1.0f;
	}

	if (g_HudCenter == HUDCENTER_NORMAL) {
		g_HudAlignModeL = G_ASPECT_CENTER_EXT;
		g_HudAlignModeR = G_ASPECT_CENTER_EXT;
	} else if (g_HudCenter == HUDCENTER_WIDE) {
		g_HudAlignModeL = G_ASPECT_LEFT_EXT | G_ASPECT_WIDE_EXT;
		g_HudAlignModeR = G_ASPECT_RIGHT_EXT | G_ASPECT_WIDE_EXT;
	}
}

static void cleanup(void)
{
	sysLogPrintf(LOG_NOTE, "shutdown");
	{
		extern void modDecalTestRestore(void);
		extern void modBenchTestRestore(void);
		modBenchTestRestore();
		modDecalTestRestore(); // MOD: --decals-play puts back the settings it changed, before they are saved
	}
	inputSaveBinds();
	configSave(CONFIG_PATH);
	// MOD: render thread - stopped (done with the frame it was drawing) before anything that
	// frame uses is freed: the ragdolls' memory (their caps' display lists) went from under it
	videoShutdown();
#ifdef PD_PHYSICS
	ragdollSysShutdown(); // MOD: ragdoll physics
#endif
	crashShutdown();
	// TODO: actually shut down all subsystems
}

static void mainLevelGenPrint(const char *line)
{
	sysLogPrintf(LOG_NOTE, "%s", line);
}

int main(int argc, const char **argv)
{
#ifdef PD_DEATH_LAB
	// Double-clicking the standalone build should match the quick launcher.
	static const char *labArgs[] = { NULL, "--portable", "--savedir", "$E/DeathLabSaves",
		"--death-lab", "4", "--boot-stage", "0x30", "--random-mission", NULL };
	if (argc == 1) {
		labArgs[0] = argv[0];
		argv = labArgs;
		argc = ARRAYCOUNT(labArgs) - 1;
	}
#endif
	sysInitArgs(argc, argv);

	if (!sysArgCheck("--no-crash-handler")) {
		crashInit();
	}

	sysInit();
	fsInit();
	configInit();
#ifdef PD_PHYSICS
	guardVoiceInit();
#endif
	if (g_LevelGenLayoutSetting >= LG_LAYOUT_ALL || LG_LAYOUT_DESIGNED(g_LevelGenLayoutSetting)
			|| (g_LevelGenLayoutSetting >= 0 && LG_LAYOUT_REMOVED(g_LevelGenLayoutSetting))) {   // (a layout taken out of play: back to Random)
		g_LevelGenLayoutSetting = -1;
	}
	videoInit();
	crashReinstall(); // MOD: crash logs (the graphics driver can replace the handler)
	inputInit();
	audioInit();
	romdataInit();
#ifdef MODLANG
	modlangInit(); // MOD: languages - the PAL ROM's, if it's there
#endif
	patchInit(); // MOD: light patches - by joshuarwood (perfect_dark PR #722)
	gelevelsInit(); // MOD: GoldenEye levels (mods/goldeneye, tools/geconvert)
	customLevelsInit();
	levelgenStageInit(); // MOD: level generator stage (LEVELGEN_STAGENUM, levelgenstage.c)

	bool auditspawnfacing = sysArgCheck("--audit-spawn-facing");
	if (auditspawnfacing && !sysArgGetString("--boot-stage")) {
		for (s32 i = 0; i < ARRAYCOUNT(g_Stages); i++) {
			s32 stage = g_Stages[i].id;
			if (stage > 0 && STAGE_IS_LEVEL(stage) && g_Stages[i].padsfileid > 0) {
				sysLogPrintf(LOG_NOTE, "SPAWN FACING MAP 0x%02x", stage);
			}
		}
		return 0;
	}

	g_ValidGbcRomFound = romdataCheckGbcRom();

	gameInit();

#ifdef PD_PHYSICS
	ragdollSysInit(); // MOD: ragdoll physics
#endif
	crashReinstall(); // MOD: crash logs

	if (fsGetModDir()) {
		modConfigLoad(MOD_CONFIG_FNAME);
	}

#ifdef PD_MODS
	modloaderInit(); // MOD: mods
#endif

	atexit(cleanup);

	bootCreateSched();

	g_OsMemSize = osGetMemSize();

	g_MempHeapSize = g_OsMemSize;
	g_MempHeap = sysMemZeroAlloc(g_MempHeapSize);
	if (!g_MempHeap) {
		sysFatalError("Could not alloc %u bytes for memp heap.", g_MempHeapSize);
	}

	sysLogPrintf(LOG_NOTE, "memp heap at %p - %p", g_MempHeap, g_MempHeap + g_MempHeapSize);
	sysLogPrintf(LOG_NOTE, "rom  file at %p - %p", g_RomFile, g_RomFile + g_RomFileSize);

	g_SndDisabled = sysArgCheck("--no-sound") || sysArgCheck("--custommodel-preview");

	g_StageNum = sysArgGetInt("--boot-stage", STAGE_TITLE);

	if (g_StageNum == STAGE_TITLE && (sysArgCheck("--skip-intro") || g_SkipIntro)) {
		// shorthand for --boot-stage 0x26
		g_StageNum = STAGE_CITRAINING;
	} else if (g_StageNum < 0x01 || (g_StageNum > STAGE_4MBMENU
			&& (!customLevelsName(g_StageNum) && (!auditspawnfacing || !STAGE_IS_LEVEL(g_StageNum) || stageGetIndex(g_StageNum) < 0)))) {
		// stage num out of range
		g_StageNum = STAGE_TITLE;
	}

	if (g_StageNum != STAGE_TITLE) {
		sysLogPrintf(LOG_NOTE, "boot stage set to 0x%02x", g_StageNum);
	}

	g_FileAutoSelect = sysArgGetInt("--profile", -1);

	// Perfect Random's command line (headless testing)
	// --random-run: start a Randomizer run from the first level loaded
	g_ModRunAutoStart = sysArgCheck("--random-run");
	// --random-mission: deal the booted mission again, as the page's Random
	// Mission item arms one
	if (sysArgCheck("--random-mission")) {
		modRandomArmMission();
	}
	const char *objectiveTestConfig = sysArgGetString("--selftest-objective");
	if (objectiveTestConfig) {
		g_ModRandomObjectiveTest = true;
		g_ModRandomObjectiveTestCrowded = sysArgCheck("--selftest-objective-crowded");
		modRandomArmMission();
		modSpawnConfigUse(g_StageNum, objectiveTestConfig);
	}
	if (auditspawnfacing && sysArgGetString("--audit-spawn-config")) {
		modSpawnConfigUse(g_StageNum, sysArgGetString("--audit-spawn-config"));
	}
	// --selftest-spawnedit [--selftest-stage N]: the Spawn Customizer's regression test
	{
		extern s32 g_SpawnEditTestStage;
		extern bool g_SpawnConfigTest;
		g_SpawnConfigTest = sysArgCheck("--selftest-spawnconfig");
		g_SpawnEditTestStage = (sysArgCheck("--selftest-spawnedit") || g_SpawnConfigTest) ? sysArgGetInt("--selftest-stage", 0x32) : -1;
	}
	// --selftest-stress N [--stress-seconds S] [--stress-stage 0x32]: the guard-cap stress test (modstress.c)
	{
		extern s32 g_StressGuards;
		extern s32 g_StressSeconds;
		extern s32 g_StressStage;
		g_StressGuards = sysArgGetInt("--selftest-stress", 0);
		g_StressSeconds = sysArgGetInt("--stress-seconds", 60);
		g_StressStage = sysArgGetInt("--stress-stage", 0x32);
	}
	// --coop-test N: a Gauntlet for N players with nobody at the controls, checked (modcoop.c)
	g_ModCoopTestPlayers = sysArgGetInt("--coop-test", 0);
	// --coop-events-test N: every special event, the pause menu and Abort, with N players (modcoop.c)
	g_ModCoopEventsTest = sysArgGetInt("--coop-events-test", 0);
	g_ModCoopEventsFrom = sysArgGetInt("--coop-events-from", 0);
	// --coop-bench N [--bench-seconds S] [--bench-stage 0x32]: the frame rate with N players and N * 32 hunters (modstress.c)
	g_CoopBench = sysArgGetInt("--coop-bench", 0);
	g_CoopBenchWave = sysArgGetInt("--bench-wave", 0);
	g_CoopBenchKills = sysArgGetInt("--bench-kills", 1);
	// --guide-test N [--guide-stage S]: Guide Arrows (modcoop.c)
	g_ModGuideTest = sysArgGetInt("--guide-test", 0);
	g_ModGuideTestStage = sysArgGetInt("--guide-stage", 0);
	// --wheel-test N: the weapon menu's pages (modcoop.c)
	g_ModWheelTest = sysArgGetInt("--wheel-test", 0);
	// --helpers-test N: Gameplay Helpers and the next-weapon button (modcoop.c)
	g_ModHelpersTest = sysArgGetInt("--helpers-test", 0);
	// --coop-lobby-test MASK: the lobby, its buttons pressed by the test; a bit per player joining (3, 5, 15)
	g_ModCoopLobbyTest = sysArgGetInt("--coop-lobby-test", 0);
	// --mercy-test: the mercy rule, played: the Duel's room, a guard with a Farsight, a full shield (modstress.c)
	if (sysArgCheck("--mercy-test")) {
		extern void modMercyTestBoot(void);
		g_StageNum = STAGE_DUEL;
		modMercyTestBoot();
	}
	// --selftest-bench [TOTAL] [--bench-seconds S] [--bench-stage 0x32] [--bench-decals 0|1]: the decal/corpse benchmark (modstress.c)
	{
		extern s32 g_BenchTotal;
		extern s32 g_BenchSeconds;
		extern s32 g_BenchStage;
		extern s32 g_BenchDecals;
		g_BenchTotal = sysArgCheck("--selftest-bench") ? sysArgGetInt("--selftest-bench", 80) : 0;
		if (g_BenchTotal <= 0 && sysArgCheck("--selftest-bench")) {
			g_BenchTotal = 80;
		}
		g_BenchSeconds = sysArgGetInt("--bench-seconds", 90);
		g_BenchStage = sysArgGetInt("--bench-stage", 0x32);
		g_BenchDecals = sysArgGetInt("--bench-decals", -1);
	}
	// --selftest-decals [COUNT] [--decals-stage 0x32] [--decals-maxms 40]: the million-decal regression test (modstress.c)
	{
		extern s32 g_DecalTestCount;
		extern s32 g_DecalTestStage;
		extern s32 g_DecalTestMaxMs;
		g_DecalTestCount = sysArgCheck("--selftest-decals") ? sysArgGetInt("--selftest-decals", 1000000) : 0;
		if (g_DecalTestCount <= 0 && sysArgCheck("--selftest-decals")) {
			g_DecalTestCount = 1000000;
		}
		// --decals-stage takes a number (0x45, 69) or a level's name: villa, dam, grid, aztec, generated ...
		{
			extern s32 modDecalStageCount(void);
			extern const char *modDecalStageName(s32 index);
			extern s32 modDecalStageFromName(const char *name);
			const char *arg = sysArgGetString("--decals-stage");

			g_DecalTestStage = 0x32;

			if (arg != NULL && arg[0] >= '0' && arg[0] <= '9') {
				g_DecalTestStage = (s32)strtol(arg, NULL, 0);
			} else if (arg != NULL) {
				const s32 named = modDecalStageFromName(arg);

				if (named >= 0) {
					g_DecalTestStage = named;
				} else {
					s32 i;

					fprintf(stderr, "--decals-stage: no level called \"%s\" (use its number, or one of:", arg);
					for (i = 0; i < modDecalStageCount(); i++) {
						fprintf(stderr, " %s", modDecalStageName(i));
					}
					fprintf(stderr, ")\n");
					exit(1);
				}
			}
		}
		g_DecalTestMaxMs = sysArgGetInt("--decals-maxms", 40);
		// --decals-limit N: the decal limit the play mode runs with (0 none, 360 vanilla, 8192 unlimited), to compare
		{
			extern s32 g_DecalPlayLimit;
			g_DecalPlayLimit = sysArgGetInt("--decals-limit", g_DecalPlayLimit);
		}
		// --decals-play [RATE]: the same, but you play it - the decals go up RATE a frame (2000) in view, no checks, no exit
		if (sysArgCheck("--decals-play")) {
			extern bool g_DecalPlay;
			extern s32 g_DecalPlayRate;
			g_DecalPlay = true;
			g_DecalPlayRate = sysArgGetInt("--decals-play", 2000);
			if (g_DecalPlayRate <= 0) {
				g_DecalPlayRate = 2000;
			}
			if (g_DecalTestCount <= 0) {
				g_DecalTestCount = 1000000;
			}
		}
	}
	// --selftest-bounds: the bounds-fix regression test (modbounds.c); --boot-stage picks the level
	{
		extern bool g_BoundsTest;
		g_BoundsTest = sysArgCheck("--selftest-bounds");
	}
	// --levelgen-layout N: every generated level gets layout N (0 hub, 1 underground
	// lab, 2 street), whatever its seed says; for the tests, the tours and the map pictures
	if (sysArgGetString("--levelgen-layout")) {
		modLevelGenForceTheme(sysArgGetInt("--levelgen-layout", -1), -1);
	}
	// --levelgen-sky N: every generated level gets sky N (levelgenstage.c), whatever its seed says
	if (sysArgGetString("--levelgen-sky")) {
		levelgenForceSky(sysArgGetInt("--levelgen-sky", -1));
	}
	// --selftest-levelgen [--levelgen-seeds N]: the level generator's layout stage
	// regression test (modlevelgen.c). It needs no stage, so it runs here and exits.
	if (sysArgCheck("--selftest-levelgen")) {
		const s32 failed = modLevelGenSelfTest(sysArgGetInt("--levelgen-seeds", 200), mainLevelGenPrint);
		exit(failed ? 1 : 0);
	}
	// --levelgen-map SEED [--levelgen-size 0|1|2] [--levelgen-count N]: pictures of
	// generated levels from above in levelgen-maps/ (levelgenstage.c), then exit
	if (sysArgGetString("--levelgen-map")) {
		const u32 seed = (u32)strtoul(sysArgGetString("--levelgen-map"), NULL, 10);
		exit(levelgenMapCommand(seed, sysArgGetInt("--levelgen-size", 1), sysArgGetInt("--levelgen-count", 1)) ? 1 : 0);
	}
	// --selftest-levelgen-map: the map pictures (modlevelgenmap.c), no stage needed
	if (sysArgCheck("--selftest-levelgen-map")) {
		exit(modLevelGenMapSelfTest(sysArgGetInt("--levelgen-seeds", 30), mainLevelGenPrint) ? 1 : 0);
	}
	g_LevelGenTour = sysArgGetString("--levelgen-tour") != NULL; // levelgenloadtest.c: a picture of every room
	g_StageShotsFile = sysArgGetString("--stage-shots"); // levelgenloadtest.c: pictures of any stage
	if (sysArgGetString("--levelgen-lifttest")) { g_LiftTest = true; g_LiftTestSeed = (u32)strtoul(sysArgGetString("--levelgen-lifttest"), NULL, 10); } // levelgenloadtest.c: the lift played
	g_LevelGenLoadTest = sysArgCheck("--selftest-levelgen-load") || g_LevelGenTour || g_StageShotsFile || g_LiftTest; // levelgenloadtest.c
	// --selftest-levelgen-files: the generator's file writers (modlevelgenfile.c), no stage needed
	if (sysArgCheck("--selftest-levelgen-files")) {
		const s32 failed = modLevelGenFileSelfTest(mainLevelGenPrint) + levelgenLoadersSelfTest(mainLevelGenPrint)
				+ modLevelGenLayoutSelfTest(sysArgGetInt("--levelgen-seeds", 100), mainLevelGenPrint);
		exit(failed ? 1 : 0);
	}
	g_ModRunAutoHop = sysArgGetInt("--run-autohop", 0);
	g_ModRunFirstStage = sysArgGetInt("--run-stage", -1);
	g_ModRunFirstRoom = sysArgGetInt("--run-room", -1);
	if (g_FileAutoSelect >= 0) {
		sysLogPrintf(LOG_NOTE, "player profile set to %d", g_FileAutoSelect);
	}

	mainProc();

	return 0;
}

#include "guardwardrobe.h"
int32_t g_AlternateFemaleGuards = 0;

PD_CONSTRUCTOR static void gameConfigInit(void)
{
	configRegisterInt("Game.MemorySize", &g_OsMemSizeMb, MEMORYSIZE_MIN, 2048);
	configRegisterInt("Game.CenterHUD", &g_HudCenter, 0, 2);
	configRegisterInt("Game.MenuMouseControl", &g_MenuMouseControl, 0, 1);
	configRegisterFloat("Game.ScreenShakeIntensity", &g_ViShakeIntensityMult, 0.f, 10.f);
	configRegisterInt("Game.TickRateDivisor", &g_TickRateDiv, 0, 10);
	configRegisterInt("Game.ExtraSleep", &g_TickExtraSleep, 0, 1);
	configRegisterInt("Game.SkipIntro", &g_SkipIntro, 0, 1);
#ifdef PD_PHYSICS
	{
		extern s32 g_WitnessFieldOfView; // MOD: witness field of view (chraction.c)
		configRegisterInt("Game.WitnessFieldOfView", &g_WitnessFieldOfView, 0, 1);
	}
#endif
	configRegisterInt("Game.DisableMpDeathMusic", &g_MusicDisableMpDeath, 0, 1);
	configRegisterInt("Game.MuzzleFlashFlicker", &g_BgunGeMuzzleFlashes, 0, 2); // MOD: muzzle flash flicker - 0 off, 1 GoldenEye's guns, 2 all
	{
		extern s32 g_CutsceneSubtitleBar; // (player.c)
		configRegisterInt("Game.CutsceneSubtitleBar", &g_CutsceneSubtitleBar, 0, 1);
	} // MOD: cutscene subtitles - the game's bar below the picture
	configRegisterInt("Game.SplitscreenGlares", &g_SplitscreenGlares, 0, 1); // MOD: split-screen glares - by joshuarwood (perfect_dark PR #760)
	configRegisterInt("Game.MaxExplosions", &g_MaxExplosionsWanted, 6, 96);
	configRegisterInt("Game.FixBotPlayer2Bias", &g_FixBotPlayer2Bias, 0, 1); // MOD: bot player 2 bias - by Gogglebrian (perfect_dark PR #768)
	configRegisterInt("Game.FixRemoteMineDetonation", &g_FixRemoteMineDetonation, 0, 1); // MOD: remote mine detonation - by Gogglebrian (perfect_dark PR #762)

	// Perfect Random, the Randomizer and the Gauntlet (src/game/modrandom.c,
	// modrun.c, modcareer.c, modalarm.c): the same keys as on the Dabs fork,
	// so a pd.ini carried over keeps its settings
	{
		extern s32 g_AiPerfOn;
		configRegisterInt("Mod.AiPerf", &g_AiPerfOn, 0, 1); // MOD: AI cost log (perf6/perf7 lines)
	}
	configRegisterInt("Mod.GuardsAlerted", &g_ModOptions.guardsalerted, MODALARM_OFF, MODALARM_ON);
	configRegisterInt("Mod.AlertedGuards", &g_ModOptions.alertedguards, MODALARM_GUARDS_MIN, MODALARM_GUARDS_MAX);
	configRegisterInt("Mod.GuardSpawnSpeed", &g_ModOptions.guardspawnspeed, MODALARM_SPEED_MIN, MODALARM_SPEED_MAX);
	configRegisterInt("Mod.GuardWeapons", &g_ModOptions.guardweapons, MODALARM_WEAPONS_STAGE, MODALARM_WEAPONS_RANDOM);
	configRegisterInt("Mod.AlarmSound", &g_ModOptions.alarmsound, 0, 1);
	configRegisterUInt("Mod.RandomizerSeed", &g_ModOptions.randomseed, 0, U32_MAX);
	configRegisterInt("Mod.RandomSpawnSeconds", &g_ModOptions.randomspawnseconds, 1, 60);
	configRegisterInt("Mod.RandomSpawnCount", &g_ModOptions.randomspawncount, 1, MODRANDOM_MAX_WAVE);
	configRegisterInt("Mod.RandomRespawnPercent", &g_ModOptions.randomrespawnpercent, 0, 100);
	configRegisterInt("Mod.RandomMaxGuards", &g_ModOptions.randommaxguards, MODALARM_GUARDS_MIN, MODALARM_GUARDS_MAX);
	configRegisterInt("Mod.FemaleGuardPercent", &g_FemaleGuardPercent, 0, 100);
	configRegisterInt("Mod.Use alternate female guards", &g_AlternateFemaleGuards, 0, 1);
	configRegisterInt("Mod.RandomGuardModel", &g_RandomGuardModels[0], 0, modRandomModelMax() - 1);
	configRegisterInt("Mod.RandomReinforcementModel", &g_RandomGuardModels[1], 0, modRandomModelMax() - 1);
	configRegisterInt("Mod.RandomPunishmentModel", &g_RandomGuardModels[2], 0, modRandomModelMax() - 1);
	configRegisterInt("Mod.RandomReturningGuardModel", &g_RandomGuardModels[3], 0, modRandomModelMax() - 1);
	configRegisterString("Mod.RandomGuardModels", g_RandomModelPools[0], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterString("Mod.RandomReinforcementModels", g_RandomModelPools[1], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterString("Mod.RandomPunishmentModels", g_RandomModelPools[2], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterString("Mod.RandomReturningGuardModels", g_RandomModelPools[3], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterString("Mod.RandomAllyModels", g_RandomModelPools[MOD_MODEL_PARTNER], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterString("Mod.RandomCivilianModels", g_RandomModelPools[MOD_MODEL_CIVILIAN], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterString("Mod.RandomKillTargetModels", g_RandomModelPools[MOD_MODEL_KILL_TARGET], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterString("Mod.RandomKOTargetModels", g_RandomModelPools[MOD_MODEL_KO_TARGET], MOD_RANDOM_MODEL_POOL_SIZE);
	configRegisterInt("Mod.RandomAllyModel", &g_RandomAllyModel, 0, modRandomModelMax());
	configRegisterInt("Mod.RandomCivilianModel", &g_RandomExtraModels[0], 0, modRandomModelMax());
	configRegisterInt("Mod.RandomKillTargetModel", &g_RandomExtraModels[1], 0, modRandomModelMax());
	configRegisterInt("Mod.RandomKOTargetModel", &g_RandomExtraModels[2], 0, modRandomModelMax());
	configRegisterInt("Mod.RandomizerVersion", &g_ModOptions.randomversion, 1, S32_MAX);
	configRegisterInt("Mod.RandomizerEndless", &g_ModOptions.randomendless, 0, 1);
	configRegisterInt("Mod.EndlessBest", &g_ModOptions.endlessbest, 0, S32_MAX);
	configRegisterInt("Mod.RunMapPool", &g_ModOptions.runpool, 0, MODRUN_POOL_MAX);
	configRegisterInt("Mod.RunDifficulty", &g_ModOptions.rundifficulty, DIFF_A, DIFF_PA);
	configRegisterInt("Mod.RunSealRooms", &g_ModOptions.runseal, 0, 1);
	configRegisterInt("Mod.RunRoomSize", &g_ModOptions.runroomsize, MODRUN_ROOMS_NORMAL, MODRUN_ROOMS_LARGE);
	configRegisterInt("Mod.RunTintOutside", &g_ModOptions.runtint, 0, 1);
	configRegisterInt("Mod.RunGuardsWalkIn", &g_ModOptions.runwalkin, 0, 1);
	configRegisterInt("Mod.RunBestScore", &g_ModOptions.runbestscore, 0, S32_MAX);
	configRegisterInt("Mod.RunBestRooms", &g_ModOptions.runbestrooms, 0, S32_MAX);
	configRegisterInt("Mod.LevelGenSize", &g_LevelGenSizeSetting, 0, 2);
	configRegisterInt("Mod.LevelGenLayout", &g_LevelGenLayoutSetting, -1, S32_MAX);
	configRegisterInt("Mod.GauntletLength", &g_ModCareerLength, MODCAREER_UNLIMITED, MODCAREER_MAXMISSIONS);
	configRegisterInt("Mod.CoopBody1", &g_ModCoopBody[0], 0, 255);
	configRegisterInt("Mod.CoopBody2", &g_ModCoopBody[1], 0, 255);
	configRegisterInt("Mod.CoopBody3", &g_ModCoopBody[2], 0, 255);
	configRegisterInt("Mod.CoopBody4", &g_ModCoopBody[3], 0, 255);
	for (s32 i = 0; i < MAX_PLAYERS; i++) {
		configRegisterInt(strFmt("Mod.PlayerModelPicked%d", i + 1), &g_ModCoopPicked[i], 0, 1); // 0: as the co-op partners
	}
	configRegisterInt("Mod.CoopHead1", &g_ModCoopHead[0], 0, 255);
	configRegisterInt("Mod.CoopHead2", &g_ModCoopHead[1], 0, 255);
	configRegisterInt("Mod.CoopHead3", &g_ModCoopHead[2], 0, 255);
	configRegisterInt("Mod.CoopHead4", &g_ModCoopHead[3], 0, 255);
	configRegisterInt("Mod.GauntletBestCoop", &g_ModCareerBestCoop, 0, S32_MAX);
	configRegisterInt("Mod.AchvCoopPacifist", &g_ModAchvLevelCoop[MODACHV_PACIFIST], 0, 3);
	configRegisterInt("Mod.AchvCoopPerfectAim", &g_ModAchvLevelCoop[MODACHV_PERFECTAIM], 0, 3);
	configRegisterInt("Mod.AchvCoopBandit", &g_ModAchvLevelCoop[MODACHV_BANDIT], 0, 3);
	configRegisterInt("Mod.AchvCoopAccidents", &g_ModAchvLevelCoop[MODACHV_ACCIDENTS], 0, 3);
	configRegisterInt("Mod.AchvCoopWorth", &g_ModAchvLevelCoop[MODACHV_WORTH], 0, 3);
	configRegisterInt("Mod.AchvCoopPerfectGauntlet", &g_ModAchvLevelCoop[MODACHV_PERFECTGAUNTLET], 0, 3);
	configRegisterInt("Mod.AchvCoopEnjoyer", &g_ModAchvLevelCoop[MODACHV_ENJOYER], 0, 3);
	configRegisterInt("Mod.AchvCoopMaster", &g_ModAchvLevelCoop[MODACHV_MASTER], 0, 3);
	configRegisterInt("Mod.GauntletBestPA", &g_ModCareerBest, 0, S32_MAX);
	configRegisterInt("Mod.AchvPacifist", &g_ModAchvLevel[MODACHV_PACIFIST], 0, 3);
	configRegisterInt("Mod.AchvPerfectAim", &g_ModAchvLevel[MODACHV_PERFECTAIM], 0, 3);
	configRegisterInt("Mod.AchvBandit", &g_ModAchvLevel[MODACHV_BANDIT], 0, 3);
	configRegisterInt("Mod.AchvAccidents", &g_ModAchvLevel[MODACHV_ACCIDENTS], 0, 3);
	configRegisterInt("Mod.AchvWorth", &g_ModAchvLevel[MODACHV_WORTH], 0, 3);
	configRegisterInt("Mod.AchvPerfectGauntlet", &g_ModAchvLevel[MODACHV_PERFECTGAUNTLET], 0, 3);
	configRegisterInt("Mod.AchvEnjoyer", &g_ModAchvLevel[MODACHV_ENJOYER], 0, 3);
	configRegisterInt("Mod.AchvMaster", &g_ModAchvLevel[MODACHV_MASTER], 0, 3);
	configRegisterInt("Mod.GauntletStartAt9", &g_ModCareerStartMission, 0, 3);
	configRegisterInt("Mod.HideUnfunMaps", &g_ModCareerHideUnfunMaps, 0, 1);
	configRegisterInt("Mod.GauntletEventsOff", &g_ModCareerEventsOff, 0, MODCAREER_EVENT_SETTINGS_MASK);
	configRegisterInt("Mod.GauntletAlienWarDebug", &g_ModCareerDebugAlienWar, 0, 1);
	configRegisterInt("Mod.GauntletAllGrenadesDebug", &g_ModCareerDebugAllGrenades, 0, 1);
	configRegisterInt("Mod.GauntletStartMission9", &g_ModCareerDebugStart9, 0, 1);
	configRegisterInt("Mod.GauntletStartMission20", &g_ModCareerDebugStart20, 0, 1);
	configRegisterString("Mod.MaleHeads", g_ModHeadChoices[0], sizeof(g_ModHeadChoices[0]));
	configRegisterString("Mod.FemaleHeads", g_ModHeadChoices[1], sizeof(g_ModHeadChoices[1]));
	configRegisterString("Mod.GauntletOff", g_ModCareerOff, sizeof(g_ModCareerOff));
	configRegisterInt("Mod.GauntletStepGuards", &g_ModCareerStepGuards, 0, 4);
	configRegisterInt("Mod.GauntletStepSpawn", &g_ModCareerStepSpawn, 0, 30);
	configRegisterInt("Mod.GauntletStepAccuracy", &g_ModCareerStepAccuracy, 0, 100);
	configRegisterInt("Mod.GauntletStepAkimbo", &g_ModCareerStepAkimbo, 0, 100);
	configRegisterInt("Mod.GauntletStepRespawn", &g_ModCareerStepRespawn, 0, 100);
	configRegisterInt("Mod.GauntletStartPreset", &g_ModCareerStartPreset, 0, 3);
	configRegisterInt("Mod.GauntletStartGuards", &g_ModCareerStartGuards, 0, 10);
	configRegisterInt("Mod.GauntletStartAccuracy", &g_ModCareerStartAccuracy, 0, 10);
	configRegisterInt("Mod.GauntletStartAkimbo", &g_ModCareerStartAkimbo, 0, 10);
	configRegisterInt("Mod.GauntletStartRespawn", &g_ModCareerStartRespawn, 0, 4);
	configRegisterInt("Mod.GauntletStepDamage", &g_ModCareerStepDamage, 0, 100);
	configRegisterInt("Mod.RandomDebug", &g_ModRandomDebug, 0, 1);
	configRegisterInt("Mod.RandomDebugTint", &g_ModRandomDebugTint, 0, 1);
	configRegisterInt("Mod.RandomDebugLodTint", &g_ModRandomDebugLodTint, 0, 1);
	configRegisterInt("Mod.RandomDebugRadar", &g_ModRandomDebugRadar, 0, 1);
	configRegisterInt("Mod.RandomDebugDefendersRadar", &g_ModRandomDebugDefendersRadar, 0, 1);
	configRegisterInt("Mod.RandomDebugStateCount", &g_ModRandomDebugStateCount, 0, 1);
	configRegisterInt("Mod.RandomDebugSeeHunters", &g_ModRandomDebugSeeHunters, 0, 1);
	configRegisterInt("Mod.RandomDebugCloak", &g_ModRandomDebugCloak, 0, 1);
	configRegisterInt("Mod.RandomDebugShotguns", &g_ModRandomDebugShotguns, 0, 1);
	configRegisterInt("Mod.RandomDebugMaxGrenades", &g_ModRandomDebugMaxGrenades, 0, 1);
	configRegisterInt("Mod.RandomDebugAllGuns", &g_ModRandomDebugAllGuns, 0, 1);
	configRegisterInt("Mod.ModdedFacesOnly", &g_ModHeadsOnly, 0, 1);
	for (s32 j = 0; j < MAX_PLAYERS; ++j) {
		const s32 i = j + 1;
		configRegisterFloat(strFmt("Game.Player%d.FovY", i), &g_PlayerExtCfg[j].fovy, 5.f, 175.f);
		configRegisterInt(strFmt("Game.Player%d.FovAffectsZoom", i), &g_PlayerExtCfg[j].fovzoom, 0, 1);
		configRegisterInt(strFmt("Game.Player%d.MouseAimMode", i), &g_PlayerExtCfg[j].mouseaimmode, 0, 1);
		configRegisterFloat(strFmt("Game.Player%d.MouseAimSpeedX", i), &g_PlayerExtCfg[j].mouseaimspeedx, 0.f, 10.f);
		configRegisterFloat(strFmt("Game.Player%d.MouseAimSpeedY", i), &g_PlayerExtCfg[j].mouseaimspeedy, 0.f, 10.f);
		configRegisterFloat(strFmt("Game.Player%d.RadialMenuSpeed", i), &g_PlayerExtCfg[j].radialmenuspeed, 0.f, 10.f);
		configRegisterFloat(strFmt("Game.Player%d.CrosshairSway", i), &g_PlayerExtCfg[j].crosshairsway, 0.f, 10.f);
		configRegisterFloat(strFmt("Game.Player%d.CrosshairEdgeBoundary", i), &g_PlayerExtCfg[j].crosshairedgeboundary, 0.0f, 1.0f);
		configRegisterInt(strFmt("Game.Player%d.CrouchMode", i), &g_PlayerExtCfg[j].crouchmode, 0, CROUCHMODE_TOGGLE_ANALOG);
		configRegisterInt(strFmt("Game.Player%d.ExtendedControls", i), &g_PlayerExtCfg[j].extcontrols, 0, 1);
		configRegisterUInt(strFmt("Game.Player%d.CrosshairColour", i), &g_PlayerExtCfg[j].crosshaircolour, 0, 0xFFFFFFFF);
		configRegisterUInt(strFmt("Game.Player%d.CrosshairSize", i), &g_PlayerExtCfg[j].crosshairsize, 0, 4);
		configRegisterInt(strFmt("Game.Player%d.CrosshairHealth", i), &g_PlayerExtCfg[j].crosshairhealth, 0, CROSSHAIR_HEALTH_ON_WHITE);
		configRegisterInt(strFmt("Game.Player%d.UseKeyReloads", i), &g_PlayerExtCfg[j].usereloads, 0, false);
		configRegisterInt(strFmt("Game.Player%d.HideThrowablesFromQuickSelect", i), &g_PlayerExtCfg[j].hidethrowables, 0, 1);
		configRegisterInt(strFmt("Game.Player%d.LeftHanded", i), &g_PlayerExtCfg[j].lefthanded, 0, 1); // MOD: left-handed
		configRegisterInt(strFmt("Game.Player%d.GuideArrows", i), &g_PlayerExtCfg[j].guidearrows, 0, 1);
		configRegisterInt(strFmt("Game.Player%d.GunsStartLoaded", i), &g_PlayerExtCfg[j].gunsloaded, 0, 1);
		configRegisterInt(strFmt("Game.Player%d.HighlightAllies", i), &g_PlayerExtCfg[j].highlightallies, 0, 1);
		configRegisterInt(strFmt("Game.Player%d.HighlightObjectives", i), &g_PlayerExtCfg[j].highlightobjectives, 0, 1);
		{
			extern s32 g_HudmsgFast[4];
			configRegisterInt(strFmt("Game.Player%d.FastMessages", i), &g_HudmsgFast[j], 0, 1); // MOD: fast messages
		}
	}
}
