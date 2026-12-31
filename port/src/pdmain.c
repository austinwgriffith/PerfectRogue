#include <stdlib.h>
#include "perflog.h" // MOD: frame-time log

#include <ultra64.h>
#include "game/modcareer.h"
#include "game/modrun.h"
#include "game/modspawnedit.h"
#include "game/modrandom.h"
#include "game/modoptions.h"
#include <PR/ultrasched.h>
#include "lib/sched.h"
#include "lib/vars.h"
#include "constants.h"
#include "prcompat.h"
#include "game/camdraw.h"
#include "game/cheats.h"
#include "game/debug.h"
#include "game/file.h"
#include "game/lang.h"
#include "game/race.h"
#include "game/body.h"
#include "game/atan2f.h"
#include "game/chraction.h"
#include "game/pad.h"
#include "game/stubs/game_000840.h"
#include "game/stubs/game_000850.h"
#include "game/stubs/game_000860.h"
#include "game/stubs/game_000870.h"
#include "game/smoke.h"
#include "game/stubs/game_0008e0.h"
#include "game/stubs/game_0008f0.h"
#include "game/stubs/game_000900.h"
#include "game/stubs/game_000910.h"
#include "game/tex.h"
#include "game/stubs/game_00b180.h"
#include "game/stubs/game_00b200.h"
#include "game/challenge.h"
#include "game/title.h"
#include "game/pdmode.h"
#include "game/objectives.h"
#include "game/endscreen.h"
#include "game/playermgr.h"
#include "game/game_1531a0.h"
#include "game/gfxmemory.h"
#include "game/lang.h"
#include "game/lv.h"
#include "game/modcoop.h"
#include "game/timing.h"
#include "game/music.h"
#include "game/stubs/game_175f50.h"
#include "game/game_175f90.h"
#include "game/zbuf.h"
#include "game/game_1a78b0.h"
#include "game/mplayer/mplayer.h"
#include "game/pak.h"
#include "game/splat.h"
#include "game/utils.h"
#include "bss.h"
#include "lib/audiomgr.h"
#include "lib/args.h"
#include "lib/boot.h"
#include "lib/collision.h"
#include "lib/vm.h"
#include "lib/rzip.h"
#include "lib/vi.h"
#include "lib/fault.h"
#include "lib/crash.h"
#include "lib/dma.h"
#include "lib/joy.h"
#include "lib/main.h"
#include "lib/snd.h"
#include "lib/memp.h"
#include "lib/mema.h"
#ifdef PD_PHYSICS
#include "ragdoll.h" // MOD: ragdoll physics
#endif
#include "lib/model.h"
#include "lib/profile.h"
#include "lib/videbug.h"
#include "lib/debughud.h"
#include "lib/anim.h"
#include "lib/rdp.h"
#include "lib/lib_34d0.h"
#include "lib/lib_2f490.h"
#include "lib/rmon.h"
#include "lib/rng.h"
#include "lib/str.h"
#include "data.h"
#include "types.h"
#include "system.h"
#include "gelevels.h"
#include "game/modspawnedit.h"
#include "levelgenstage.h"

static bool spawnFacingAuditClear(struct coord *pos, RoomNum *rooms, f32 angle)
{
	if (angle >= M_BADTAU) {
		angle -= M_BADTAU;
	}
	struct coord end = { pos->x + sinf(angle) * 120.0f, pos->y, pos->z + cosf(angle) * 120.0f };
	return cdTestLos03(pos, rooms, &end, CDTYPE_BG, GEOFLAG_WALL | GEOFLAG_BLOCK_SIGHT);
}

static void auditSpawnFacing(void)
{
	s32 pads = g_PadsFile ? g_PadsFile->numpads : 0;
	s32 floorpads = 0, turns = 0, improved = 0, confined = 0, failures = 0;
	const f32 step = M_BADTAU / 16.0f;

	for (s32 i = 0; i < pads; i++) {
		struct pad pad;
		u16 flags = 0;
		padUnpack(i, PADFIELD_POS | PADFIELD_LOOK | PADFIELD_ROOM, &pad);
		if (pad.room <= 0 || pad.room >= g_Vars.roomcount) {
			continue;
		}

		RoomNum rooms[2] = { pad.room, -1 };
		struct coord probe = { pad.pos.x, pad.pos.y + 100.0f, pad.pos.z };
		f32 ground = cdFindGroundInfoAtCyl(&probe, 20.0f, rooms, NULL, NULL, &flags, NULL, NULL, NULL);
		if (ground <= -100000.0f || flags & GEOFLAG_DIE) {
			continue;
		}

		floorpads++;
		probe.y = ground + 100.0f;
		f32 angle = atan2f(pad.look.x, pad.look.z);
		for (s32 j = 0; j < 4; j++, angle += M_BADTAU / 4.0f) {
			if (angle >= M_BADTAU) {
				angle -= M_BADTAU;
			}

			bool before = spawnFacingAuditClear(&probe, rooms, angle);
			f32 facing = chrSpawnFacingAwayFromWall(&probe, rooms, angle);
			bool after = spawnFacingAuditClear(&probe, rooms, facing);
			turns += facing != angle;
			improved += !before && after;
			failures += before && !after;

			if (!before && !after) {
				bool anyclear = false;
				for (s32 direction = 1; direction < 16 && !anyclear; direction++) {
					anyclear = spawnFacingAuditClear(&probe, rooms, angle + direction * step);
				}
				failures += anyclear;
				confined += !anyclear;
			}
		}
	}

	sysLogPrintf(LOG_NOTE, "SPAWN FACING RESULT 0x%02x pads %d floor %d turns %d improved %d confined %d failures %d",
			g_Vars.stagenum, pads, floorpads, turns, improved, confined, failures);
	exit(pads == 0 || failures != 0);
}

/** How far it is to the first thing in the way, up to 3000, looking from [pos] along [angle]. */
static f32 spawnLaptopClearance(struct coord *pos, RoomNum *rooms, f32 angle, u32 types)
{
	struct coord end = { pos->x + sinf(angle) * 3000.0f, pos->y, pos->z + cosf(angle) * 3000.0f };
	struct coord hit;
	f32 dx;
	f32 dz;

	if (cdExamLos08(pos, rooms, &end, types, GEOFLAG_WALL | GEOFLAG_BLOCK_SIGHT) != CDRESULT_COLLISION) {
		return 3000.0f;
	}

	cdGetPos(&hit, __LINE__, __FILE__);
	dx = hit.x - pos->x;
	dz = hit.z - pos->z;

	return sqrtf(dx * dx + dz * dz);
}

/**
 * --audit-laptops (with --boot-stage S --random-mission): what a player starting
 * on each of the Spawn Customizer's Escape/Spawn laptops has before them. A line
 * for each: the room to the walls every 15 degrees from the way they look, by the
 * map alone and with its doors and furniture. Fails if one looks into a wall, or
 * if the player isn't looking the way the laptop they were dealt does.
 */
static void auditLaptops(void)
{
	const s32 count = modSpawnConfigCount(MODSPAWN_ESCAPE);
	const struct player *player = g_Vars.players[0];
	const f32 look = atan2f(player->bond2.unk00.x, player->bond2.unk00.z);
	s32 failures = 0;

	for (s32 i = 0; i < count; i++) {
		struct pad pad;
		char text[400];
		RoomNum rooms[2];
		struct coord probe;
		f32 angle;
		f32 ground;
		s32 len;

		padUnpack(modSpawnConfigPad(MODSPAWN_ESCAPE, i), PADFIELD_POS | PADFIELD_LOOK | PADFIELD_ROOM, &pad);
		rooms[0] = pad.room;
		rooms[1] = -1;
		probe.x = pad.pos.x;
		probe.y = pad.pos.y + 100.0f;
		probe.z = pad.pos.z;
		ground = cdFindGroundInfoAtCyl(&probe, 20.0f, rooms, NULL, NULL, NULL, NULL, NULL, NULL);
		probe.y = (ground > -100000.0f ? ground : pad.pos.y) + 150.0f;
		angle = atan2f(pad.look.x, pad.look.z);

		if (spawnLaptopClearance(&probe, rooms, angle, CDTYPE_BG) < 200.0f) {
			failures++;
			sysLogPrintf(LOG_ERROR, "LAPTOP FAIL 0x%02x %d looks into a wall", g_Vars.stagenum, i);
		}

		if (fabsf(pad.pos.x - player->prop->pos.x) < 2.0f && fabsf(pad.pos.z - player->prop->pos.z) < 2.0f && cosf(look - angle) < 0.99f) {
			failures++;
			sysLogPrintf(LOG_ERROR, "LAPTOP FAIL 0x%02x %d: the player looks %.4f, the laptop %.4f", g_Vars.stagenum, i, look, angle);
		}

		for (s32 pass = 0; pass < 2; pass++) {
			len = 0;

			for (s32 j = 0; j < 24; j++) {
				len += snprintf(text + len, sizeof(text) - len, " %.0f", spawnLaptopClearance(&probe, rooms, angle + j * M_BADTAU / 24.0f,
						pass ? CDTYPE_BG | CDTYPE_DOORS | CDTYPE_OBJS : CDTYPE_BG));
			}

			sysLogPrintf(LOG_NOTE, "LAPTOP 0x%02x %d %s pos %.1f %.1f %.1f ground %.0f angle %.4f :%s", g_Vars.stagenum, i, pass ? "all" : "map",
					pad.pos.x, pad.pos.y, pad.pos.z, ground, angle, text);
		}
	}

	sysLogPrintf(LOG_NOTE, "LAPTOP VIEW 0x%02x at %.0f %.0f looks %.4f", g_Vars.stagenum, player->prop->pos.x, player->prop->pos.z, look);
	sysLogPrintf(LOG_NOTE, "LAPTOP RESULT 0x%02x %d laptops, %d failures", g_Vars.stagenum, count, failures);
	exit(count == 0 || failures != 0);
}
#include "video.h" // MOD: render thread
#ifdef PD_MODS
#include "modloader.h"
#include "modaio.h" // MOD: All in One
#endif

extern u8 *g_MempHeap;
extern u32 g_MempHeapSize;

void rngSetSeed(u32 seed);

bool var8005d9b0 = false;
s32 g_StageNum = STAGE_TITLE;
u32 g_MainMemaHeapSize = 1024 * 300;
bool var8005d9bc = false;
s32 var8005d9c0 = 0;
s32 var8005d9c4 = 0;
bool g_MainGameLogicEnabled = true;
u32 g_MainNumGfxTasks = 0;
bool g_MainIsEndscreen = false;
s32 g_DoBootPakMenu = 0;

u32 var8005dd3c = 0x00000000;
u32 var8005dd40 = 0x00000000;
u32 var8005dd44 = 0x00000000;
u32 var8005dd48 = 0x00000000;
u32 var8005dd4c = 0x00000000;
u32 var8005dd50 = 0x00000000;
s32 g_MainChangeToStageNum = -1;
bool g_MainIsDebugMenuOpen = false;

struct stageallocation g_StageAllocations8Mb[] = {
	{ STAGE_CITRAINING,    "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_DEFECTION,     "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_INVESTIGATION, "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_EXTRACTION,    "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_CHICAGO,       "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_G5BUILDING,    "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_VILLA,         "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma600" },
	{ STAGE_INFILTRATION,  "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma500" },
	{ STAGE_RESCUE,        "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma500" },
	{ STAGE_ESCAPE,        "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma500" },
	{ STAGE_AIRBASE,       "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_AIRFORCEONE,   "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_CRASHSITE,     "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_PELAGIC,       "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_DEEPSEA,       "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_DEFENSE,       "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_ATTACKSHIP,    "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_SKEDARRUINS,   "-ml0 -me0 -mgfx110 -mgfxtra80 -mvtx100 -ma700" },
	{ STAGE_MP_SKEDAR,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_RAVINE,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_PIPES,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_G5BUILDING, "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_SEWERS,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_WAREHOUSE,  "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_BASE,       "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_COMPLEX,    "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_TEMPLE,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_FELICITY,   "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_AREA52,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_GRID,       "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_CARPARK,    "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_RUINS,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_FORTRESS,   "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_MP_VILLA,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_RUN,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP2,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP6,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP7,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP8,      "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP14,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP16,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP17,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP18,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP19,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_MP20,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_ASH,      "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_28,            "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_MBR,           "-ml0 -me0 -mgfx120 -mvtx100 -ma700"            },
	{ STAGE_TEST_SILO,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_24,            "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_MAIANSOS,      "-ml0 -me0 -mgfx120 -mvtx100 -ma500"            },
	{ STAGE_RETAKING,      "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_TEST_DEST,     "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_2B,            "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_WAR,           "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_TEST_UFF,      "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_TEST_OLD,      "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_DUEL,          "-ml0 -me0 -mgfx120 -mvtx100 -ma700"            },
	{ STAGE_TEST_LAM,      "-ml0 -me0 -mgfx120 -mvtx98 -ma400"             },
	{ STAGE_TEST_ARCH,     "-ml0 -me0 -mgfx200 -mvtx200 -ma400"            },
	{ STAGE_TEST_LEN,      "-ml0 -me0 -mgfx120 -mvtx98 -ma300"             },
	{ STAGE_TITLE,         "-ml0 -me0 -mgfx80 -mvtx20 -ma001"              },
	{ 0,                   "-ml0 -me0 -mgfx120 -mvtx98 -ma300"             },
};

struct stageallocation g_StageAllocations4Mb[] = {
	{ STAGE_MP_SKEDAR,     "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_PIPES,      "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_AREA52,     "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_RAVINE,     "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_G5BUILDING, "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_SEWERS,     "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_WAREHOUSE,  "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_BASE,       "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_COMPLEX,    "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_TEMPLE,     "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_FELICITY,   "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_GRID,       "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_TEST_RUN,      "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_CARPARK,    "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_RUINS,      "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_MP_FORTRESS,   "-ml0 -me0 -mgfx96 -mvtx96 -ma130"              },
	{ STAGE_MP_VILLA,      "-ml0 -me0 -mgfx96 -mvtx96 -ma140"              },
	{ STAGE_TEST_MP2,      "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP6,      "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP7,      "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP8,      "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP14,     "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP16,     "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP17,     "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP18,     "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP19,     "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_MP20,     "-ml0 -me0 -mgfx96 -mvtx96 -ma115"              },
	{ STAGE_TEST_LEN,      "-ml0 -me0 -mgfx100 -mvtx96 -ma120"             },
	{ STAGE_4MBMENU,       "-mgfx100 -mvtx50 -ma50"                        },
	{ STAGE_TITLE,         "-ml0 -me0 -mgfx80 -mvtx20 -ma001"              },
	{ 0,                   "-ml0 -me0 -mgfx100 -mvtx96 -ma300"             },
};

Gfx var8005dcc8[] = {
	gsSPSegment(0x00, 0x00000000),
	gsSPDisplayList(&var800613a0),
	gsSPDisplayList(&var80061380),
	gsDPFullSync(),
	gsSPEndDisplayList(),
};

s32 g_MainIsBooting = 1;

void mainInit(void)
{
	s32 x;
	s32 i;
	s32 j;
	u32 addr;

	faultInit();
	dmaInit();
	amgrInit();
	varsInit();
	mempInit();
	memaInit();
	joyInit();
	joyReset();

	var8005d9b0 = rmonIsDisabled();

	g_Is4Mb = (osGetMemSize() <= 0x400000);
	g_VmShowStats = 0;

	// no copyright screen
	viSetMode(VIMODE_HI);
	viConfigureForLegal();
	viBlack(true);
	viUpdateMode();

	filesInit();

	if (var8005d9b0) {
		argSetString("          -ml0 -me0 -mgfx100 -mvtx50 -mt700 -ma400");
	}

	mempSetHeap(g_MempHeap, g_MempHeapSize);

	mempResetPool(MEMPOOL_8);
	mempResetPool(MEMPOOL_PERMANENT);
	crashReset();
	challengesInit();
	utilsInit();
	texInit();
	langInit();
	lvInit();
	cheatsInit();
	textInit();
	dhudInit();
	playermgrInit();
	frametimeInit();
	profileInit();
	smokesInit();
	mpInit(true);
	pheadInit();
	paksInit();
	pheadInit2();
	animsInit();
	racesInit();
	bodiesInit();
	titleInit();

	modelSetDistanceChecksDisabled(true); // don't use LODs

	g_MainIsBooting = 0;
}

void mainProc(void)
{
	mainInit();
	rdpInit();
	sndInit();

	while (true) {
		mainLoop();
	}
}

/**
 * It's suspected that this function would have allowed developers to override
 * the value of variables while the game is running in order to view their
 * effects immediately rather than having to recompile the game each time.
 *
 * The developers would have used rmon to create a table of name/value pairs,
 * then this function would have looked up the given variable name in the table
 * and written the new value to the variable's address.
 */
void mainOverrideVariable(char *name, void *value)
{
	// empty
}

/**
 * This function enters an infinite loop which iterates once per stage load.
 * Within this loop is an inner loop which runs very frequently and decides
 * whether to run mainTick on each iteration.
 *
 * NTSC beta checks two shorts at an offset 64MB into the development board
 * and refuses to continue if they are not any of the allowed values.
 * Decomp patches these reads in its build system so it can be played
 * without the development board.
 */
void mainLoop(void)
{
	s32 ending = false;
	s32 index;
	s32 numplayers;
	u32 stack;

	func0f175f98();

	var8005d9c4 = 0;
	argGetLevel(&g_StageNum);

	if (g_DoBootPakMenu) {
		g_Vars.pakstocheck = 0xfd;
		g_StageNum = STAGE_BOOTPAKMENU;
	}

	if (customLevelsName(g_StageNum)) {
		modRunStartArenaMission(g_StageNum);
		g_MainChangeToStageNum = -1;
	}

	if (g_StageNum != STAGE_TITLE) {
		titleSetNextStage(g_StageNum);

		if (STAGE_IS_LEVEL(g_StageNum)) {
			func0f01b148(0);

			if (argFindByPrefix(1, "-hard")) {
				lvSetDifficulty(argFindByPrefix(1, "-hard")[0] - '0');
			}
		}
	}

	if (g_StageNum == STAGE_CITRAINING && IS4MB()) {
		g_StageNum = STAGE_4MBMENU;
	}

	rngSetSeed(osGetCount());

	// Outer loop - this is infinite because ending is never changed
	while (!ending) {
#ifdef PD_MODS
		g_StageNum = modloaderEnterStage(g_StageNum); // MOD: mods - a custom level runs on its base stage
#endif
		g_MainNumGfxTasks = 0;
		g_MainGameLogicEnabled = true;
		g_MainIsEndscreen = false;

		if (var8005d9b0 && var8005d9c4 == 0) {
			index = -1;

			if (IS4MB()) {
				if (STAGE_IS_LEVEL(g_StageNum) && getNumPlayers() >= 2) {
					index = 0; \
					while (g_StageAllocations4Mb[index].stagenum) { \
						if (g_StageAllocations4Mb[index].stagenum == g_StageNum + 400) { \
							break; \
						} \
						index++;
					}

					if (g_StageAllocations4Mb[index].stagenum == 0) {
						index = -1;
					}
				}

				if (index);

				if (index < 0) {
					index = 0;
					while (g_StageAllocations4Mb[index].stagenum) {
						if (g_StageNum == g_StageAllocations4Mb[index].stagenum) {
							break;
						}

						index++;
					}
				}

				argSetString(g_StageAllocations4Mb[index].string);
			} else {
				// 8MB
				if (STAGE_IS_LEVEL(g_StageNum) && getNumPlayers() >= 2) {
					index = 0; \
					while (g_StageAllocations8Mb[index].stagenum) { \
						if (g_StageNum + 400 == g_StageAllocations8Mb[index].stagenum) { \
							break; \
						} \
						index++;
					}

					if (g_StageAllocations8Mb[index].stagenum == 0) {
						index = -1;
					}
				}

				if (index < 0) {
					index = 0;

					while (g_StageAllocations8Mb[index].stagenum) {
						if (g_StageNum == g_StageAllocations8Mb[index].stagenum) {
							break;
						}

						index++;
					}
				}

				// MOD: GoldenEye levels are not in the table (gelevels.c)
				if (g_StageAllocations8Mb[index].stagenum == 0 && gelevelsAllocation(g_StageNum)) {
					argSetString((char *)gelevelsAllocation(g_StageNum));
				} else if (g_StageAllocations8Mb[index].stagenum == 0 && levelgenAllocation(g_StageNum)) {
					argSetString((char *)levelgenAllocation(g_StageNum)); // MOD: level generator
				} else
#ifdef PD_MODS
				// MOD: All in One - the memory of the All in One Mod's stages
				argSetString((char *)modaioGetAllocation(g_StageNum, g_StageAllocations8Mb[index].string));
#else
				argSetString(g_StageAllocations8Mb[index].string);
#endif
			}
		}

		var8005d9c4 = 0;

		mempResetPool(MEMPOOL_7);
		mempResetPool(MEMPOOL_STAGE);
		filesStop(4);

		if (argFindByPrefix(1, "-ma")) {
			g_MainMemaHeapSize = strtol(argFindByPrefix(1, "-ma"), NULL, 0) * 1024;
		}

#ifdef PD_PHYSICS
		{
			// MOD: ragdoll physics - room for the bigger chr vertex store (vtxstorereset.c)
			u32 memasize = g_MainMemaHeapSize + (g_RagdollsEnabled ? RD_MAINMEMA_EXTRA : 0);
			memaReset(mempAlloc(memasize, MEMPOOL_STAGE), memasize);
		}
#else
		memaReset(mempAlloc(g_MainMemaHeapSize, MEMPOOL_STAGE), g_MainMemaHeapSize);
#endif
		langReset(g_StageNum);
		playermgrReset();

		if (!STAGE_IS_LEVEL(g_StageNum)) {
			numplayers = 0;
		} else {
			if (argFindByPrefix(1, "-play")) {
				numplayers = strtol(argFindByPrefix(1, "-play"), NULL, 0);
			} else {
				numplayers = 1;
			}

			if (getNumPlayers() >= 2) {
				numplayers = getNumPlayers();
			}
		}

		if (numplayers < 2) {
			g_Vars.bondplayernum = 0;
			g_Vars.coopplayernum = -1;
			g_Vars.antiplayernum = -1;
		} else if (argFindByPrefix(1, "-coop")) {
			g_Vars.bondplayernum = 0;
			g_Vars.coopplayernum = 1;
			g_Vars.antiplayernum = -1;
		} else if (argFindByPrefix(1, "-anti")) {
			g_Vars.bondplayernum = 0;
			g_Vars.coopplayernum = -1;
			g_Vars.antiplayernum = 1;
		}

		modCoopStageStarting();
		playermgrAllocatePlayers(numplayers);

		if (argFindByPrefix(1, "-mpbots")) {
			g_Vars.lvmpbotlevel = 1;
		}

		if (g_Vars.coopplayernum >= 0 || g_Vars.antiplayernum >= 0) {
			if (g_MpSetup.chrslots & MPCHRSLOTS_BOTS) {
				g_MpSetup.storedbotbits = g_MpSetup.chrslots & MPCHRSLOTS_BOTS;
			}
			g_MpSetup.chrslots = modCoopIsOn() ? modCoopSlots() : 0x03;
			mpReset();
		} else if (g_Vars.perfectbuddynum) {
			mpReset();
		} else if (g_Vars.mplayerisrunning == false
				&& (numplayers >= 2 || g_Vars.lvmpbotlevel || argFindByPrefix(1, "-play"))) {
			g_MpSetup.chrslots = 1;

			if (numplayers >= 2) {
				g_MpSetup.chrslots |= 1 << 1;
			}

			if (numplayers >= 3) {
				g_MpSetup.chrslots |= 1 << 2;
			}

			if (numplayers >= 4) {
				g_MpSetup.chrslots |= 1 << 3;
			}

			g_MpSetup.stagenum = g_StageNum;
			mpReset();
		}

		gfxReset();
		joyReset();
		dhudReset();
		zbufReset(g_StageNum);
#ifdef PD_MODS
		{
			extern void modweaponsApplyClassicAll(void);
			modweaponsApplyClassicAll(); // MOD: mods - Classic Reloads: all weapons, in Combat Simulator matches
		}
#endif
		lvReset(g_StageNum);
		if (sysArgCheck("--audit-laptops")) {
			auditLaptops();
		}

		if (sysArgCheck("--audit-spawn-facing")) {
			auditSpawnFacing();
		}
		viReset(g_StageNum);
		frametimeCalculate();
		profileReset();

		while (g_MainChangeToStageNum < 0) {
			const s32 cycles = osGetCount() - g_Vars.thisframestartt;
			if (!g_Vars.mininc60 || (cycles >= g_Vars.mininc60 * CYCLES_PER_FRAME - CYCLES_PER_FRAME / 2)) {
				schedStartFrame(&g_Sched);
				mainTick();
				{ u64 perf0 = sysGetMicroseconds();
				schedEndFrame(&g_Sched);
				g_ModPerfUs[11] += sysGetMicroseconds() - perf0; }
			}
			if (g_TickExtraSleep) {
				sysSleep(EXTRA_SLEEP_TIME);
			}
		}

		videoRenderSync(); // MOD: render thread - done drawing before the stage's memory goes
		lvStop();
		mempDisablePool(MEMPOOL_STAGE);
		mempDisablePool(MEMPOOL_7);
		filesStop(4);
		viBlack(true);
		pak0f116994();

		g_StageNum = g_MainChangeToStageNum;
		g_MainChangeToStageNum = -1;
	}
}

void mainTick(void)
{
	Gfx *gdl = NULL;
	Gfx * volatile gdlstart = NULL; // volatile: read again after a recovered fault
	OSScMsg msg = {OS_SC_DONE_MSG};
	s32 i;

	if (g_MainChangeToStageNum < 0) {
		frametimeCalculate();
		profileReset();
		profileSetMarker(PROFILE_MAINTICK_START);
		joyDebugJoy();
		schedSetCrashEnable2(false);

		if (g_MainGameLogicEnabled) {
			gdl = gdlstart = gfxGetMasterDisplayList();

			gDPSetTile(gdl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0x0000, G_TX_LOADTILE, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);
			gDPSetTile(gdl++, G_IM_FMT_RGBA, G_IM_SIZ_4b, 0, 0x0100, 6, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);

#ifdef CRASH_RECOVERY
			// MOD: a fault in the game logic or the render abandons this frame
			// (a blank one goes out) and the game carries on (crash.c)
			if (__builtin_setjmp(crashRecoverBuf()) != 0) {
				gdl = gdlstart;
			} else {
			crashRecoverArm();
#endif
			{ u64 perf0 = sysGetMicroseconds();
			PERF_BEGIN(PERF_TICK); // MOD: frame-time log
			lvTick();
			PERF_END(PERF_TICK);
			g_ModPerfUs[0] += sysGetMicroseconds() - perf0; }
			playermgrShuffle();

			if (STAGE_IS_LEVEL(g_StageNum)) {
				for (i = 0; i < PLAYERCOUNT(); i++) {
					setCurrentPlayerNum(playermgrGetPlayerAtOrder(i));

					if (g_StageNum != STAGE_TEST_OLD || !titleIsKeepingMode()) {
						viSetViewPosition(g_Vars.currentplayer->viewleft, g_Vars.currentplayer->viewtop);
						viSetFovAspectAndSize(
								g_Vars.currentplayer->fovy, g_Vars.currentplayer->aspect,
								g_Vars.currentplayer->viewwidth, g_Vars.currentplayer->viewheight);
					}

					{ u64 perf0 = sysGetMicroseconds();
					PERF_BEGIN(PERF_PLAYERS); // MOD: frame-time log
					lvTickPlayer();
					PERF_END(PERF_PLAYERS);
					g_ModPerfUs[2] += sysGetMicroseconds() - perf0; }
				}
			}

			{ u64 perf0 = sysGetMicroseconds();
			PERF_BEGIN(PERF_RENDER); // MOD: frame-time log
			gdl = lvRender(gdl);
			PERF_END(PERF_RENDER);
			g_ModPerfUs[3] += sysGetMicroseconds() - perf0; }

			if (debugGetProfileMode() >= 2) {
				gdl = profileRender(gdl);
			}

#ifdef CRASH_RECOVERY
			crashRecoverDisarm();
			}
#endif

			gDPFullSync(gdl++);
			gSPEndDisplayList(gdl++);

			gfxCheckOverflow(gdlstart, gdl); // MOD: display list memory - past its end, for the log
		}

		if (g_MainGameLogicEnabled) {
			u64 perf0 = sysGetMicroseconds();
			gfxSwapBuffers();
			viUpdateMode();
			g_ModPerfUs[4] += sysGetMicroseconds() - perf0;
		}

		{ u64 perf0 = sysGetMicroseconds();
		rdpCreateTask(gdlstart, gdl, 0, (uintptr_t) &msg);
		g_ModPerfUs[10] += sysGetMicroseconds() - perf0; }
		memaPrint();
		profileSetMarker(PROFILE_MAINTICK_END);
	}
}

void mainEndStage(void)
{
	sndStopNosedive();

	// A Play from the Spawn Customizer goes back to the editor, not to the end screen
	if (modSpawnEditPlayEnded()) {
		g_MainIsEndscreen = true;
		return;
	}

	// The endscreen is the end of a Randomizer run too (Abort Mission is the
	// way here; a death and the map's own ending never are, see playerTick()
	// and aiEndLevel()), so whatever the player picks from it - Retry, Next
	// Mission - is an ordinary mission and not another of the run's rooms.
	if (modRunIsOn() && !g_Vars.normmplayerisrunning) {
		sysLogPrintf(0, "run: the stage ended under the run; ending the run");
		modRunStop();
	}

	bool gauntletwon = false;

	// Death, Abort Mission, anything but a completed gauntlet mission: the
	// Perfect Random Gauntlet is over (modcareer.c).
	modCareerOnStageEnded();

	if (!g_MainIsEndscreen) {
		pak0f11c6d0();
		joyDisableTemporarily();

		if (modCoopIsOn() && modCareerSummaryTake(&gauntletwon)) {
			// A co-op Gauntlet ended: its closing screen
			randomMenuSummaryPush();
			musicStartMenu();
		} else if (g_Vars.coopplayernum >= 0) {
			s32 prevplayernum = g_Vars.currentplayernum;
			s32 i;

			for (i = 0; i < PLAYERCOUNT(); i++) {
				setCurrentPlayerNum(i);
				endscreenPushCoop();
			}

			setCurrentPlayerNum(prevplayernum);
			musicStartMenu();
		} else if (g_Vars.antiplayernum >= 0) {
			s32 prevplayernum = g_Vars.currentplayernum;
			s32 i;

			for (i = 0; i < PLAYERCOUNT(); i++) {
				setCurrentPlayerNum(i);
				endscreenPushAnti();
			}

			setCurrentPlayerNum(prevplayernum);
			musicStartMenu();
		} else if (g_Vars.normmplayerisrunning) {
			mpEndMatch();
			if (g_NetMode != NETMODE_NONE) netHostMatchEnded();
		} else if (modCareerSummaryTake(&gauntletwon)) {
			// A Perfect Random Gauntlet ended (won, lost or abandoned): its
			// own closing screen, in place of the mission's
			randomMenuSummaryPush();
			musicStartMenu();
		} else if (gexFrontMissionReport()) {
			// A mission GE Plus's folder started ends as GoldenEye's do: no
			// endscreen over the level, but out of it to the folder's own
			// report and statistics pages (gexfront.c)
		} else {
			endscreenPrepare();
			musicStartMenu();
		}
	}

	g_MainIsEndscreen = true;
}

/**
 * Change to the given stage at the end of the current frame.
 */
void mainChangeToStage(s32 stagenum)
{
	// The editor arms the Randomizer and may use its arena setup. A retry
	// or another mission can come straight from the end screen, bypassing
	// the mission pickers that normally reset both modes.
	if (modSpawnEditIsOn()) {
		modRunStop();
		modRandomDisarmMission();
	}

	pak0f11c6d0();

	g_MainChangeToStageNum = stagenum;
}

s32 mainGetStageNum(void)
{
	return g_StageNum;
}

void func0000e990(void)
{
	objectivesCheckAll();
	objectivesDisableChecking();
	mainEndStage();
}
