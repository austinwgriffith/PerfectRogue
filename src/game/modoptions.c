#include <ultra64.h>
#include <string.h>
#include "constants.h"
#include "prcompat.h"
#include "data.h"
#include "game/game_0b0fd0.h"
#include "game/modoptions.h"
#include "game/modheads.h"
#include "game/body.h"
#include "game/modcustommodel.h"
#include "game/mplayer/mplayer.h"
#ifndef PLATFORM_N64
#include "system.h"
#endif
#include "game/modrandom.h"
#include "game/modcareer.h"
#include "game/modcoop.h"
#include "game/modrun.h"
#include "lib/rng.h"

struct randomguardlook { const char *name; s32 body, head; };
static const struct randomguardlook g_RandomGuardLooks[] = {
	{"Jo: Full Dress", BODY_DARK_FROCK, HEAD_DARK_FROCK},
	{"Jo: Torn Dress", BODY_DARK_RIPPED, HEAD_DARK_FROCK},
	{"Jo: White Lab Coat", BODY_DARKLAB, HEAD_DARK_COMBAT},
	{"Jo: Combat", BODY_DARK_COMBAT, HEAD_DARK_COMBAT},
	{"Jo: Leather", BODY_DARK_LEATHER, HEAD_DARK_COMBAT},
	{"Jo: Trench Coat", BODY_DARK_TRENCH, HEAD_DARK_COMBAT},
	{"Jo: Negotiator", BODY_DARK_NEGOTIATOR, HEAD_DARK_COMBAT},
	{"Jo: Air Force One", BODY_DARK_AF1, HEAD_DARK_COMBAT},
	{"Jo: Snow", BODY_DARKSNOW, HEAD_DARK_SNOW},
	{"Jo: Wetsuit", BODY_DARKWET, HEAD_DARKAQUA},
	{"Maian Soldier", BODY_MAIAN_SOLDIER, HEAD_MAIAN_S},
	{"Elvis", BODY_ELVIS1, HEAD_ELVIS},
	{"Elvis: Waistcoat", BODY_ELVISWAISTCOAT, HEAD_ELVIS},
	{"Skedar", BODY_SKEDAR, HEAD_DARK_COMBAT},
	{"Mini Skedar", BODY_MINISKEDAR, HEAD_DARK_COMBAT},
	{"Skedar King", BODY_SKEDARKING, HEAD_DARK_COMBAT},
	{"dataDyne Guard", BODY_DD_GUARD, HEAD_ROSS},
	{"dataDyne Security", BODY_DD_SECGUARD, HEAD_ROSS},
	{"dataDyne Shock Trooper", BODY_DDSHOCK, HEAD_DDSHOCK},
	{"dataDyne Infantry", BODY_DD_SHOCK_INF, HEAD_DDSHOCK},
	{"Carrington", BODY_CARRINGTON, HEAD_CARRINGTON},
	{"CI Soldier", BODY_CISOLDIER, HEAD_JONATHAN},
	{"Jonathan", BODY_JONATHAN, HEAD_JONATHAN},
	{"Carrington: Suit", BODY_CARREVENINGSUIT, HEAD_CARRINGTON},
	{"Secretary", BODY_SECRETARY, HEAD_SECRETARY},
	{"Stewardess", BODY_STEWARDESS, HEAD_DARK_COMBAT},
	{"Female Guard", BODY_FEM_GUARD, HEAD_FEM_GUARD},
	{"Cassandra", BODY_CASSANDRA, HEAD_CASSANDRA},
};
// The looks above, then one "<name>: Full Dress" per head in Perfect Random's
// head bank (modheads.c), which is read from perfect-random-heads/heads.txt
#define NUM_FIXED_LOOKS ARRAYCOUNT(g_RandomGuardLooks)
#define RANDOM_LOOK_G5_GUARD (NUM_FIXED_LOOKS + MODHEADS_MAX + MPBODY_G5_GUARD)
static const s32 g_RandomGuardPresets[6][4] = {
	{0,1,2,1}, {10,11,12,10}, {13,14,15,13},
	{16,RANDOM_LOOK_G5_GUARD,4,19}, {21,22,20,23}, {24,25,26,27},
};
s32 g_RandomGuardModels[4] = {16,RANDOM_LOOK_G5_GUARD,4,19}; // dataDyne
// Guard pools use stable model IDs. Other roles reserve position 0 for their
// default look. An empty string uses the legacy single choice for that role.
char g_RandomModelPools[MOD_MODEL_ROLE_COUNT][MOD_RANDOM_MODEL_POOL_SIZE];
// The co-op partners' look: 0 is Velvet Dark, n is look n - 1 of the guard list
s32 g_RandomAllyModel = 0;
// Civilian, Kill target and KO target. Zero keeps the mission's default look.
s32 g_RandomExtraModels[3] = {0, 0, 0};
/* Keep saved IDs for presets and bank heads stable when the bank changes. */
#define FIRST_MP_LOOK ((s32)NUM_FIXED_LOOKS + MODHEADS_MAX)

/* Custom models (modcustommodel.c, data/models/models.txt "model" lines)
 * keep IDs of their own past the MP looks, by slot, so saved choices stay put
 * when models are added or removed. In the dropdown they come straight after
 * the fixed looks. */
#define FIRST_CUSTOM_LOOK (FIRST_MP_LOOK + 128)
_Static_assert(FIRST_CUSTOM_LOOK + CUSTOMMODEL_MAX + 1 < MOD_RANDOM_MODEL_POOL_SIZE, "NPC model pool storage");

static bool randomIsMpLook(s32 id)
{
	return id >= FIRST_MP_LOOK && id < FIRST_MP_LOOK + (s32)mpGetNumBodies();
}

static s32 randomCustomSlot(s32 id)
{
	if (id >= FIRST_CUSTOM_LOOK && id < FIRST_CUSTOM_LOOK + CUSTOMMODEL_MAX
			&& customModelSlotIndex(id - FIRST_CUSTOM_LOOK) >= 0) {
		return id - FIRST_CUSTOM_LOOK;
	}
	return -1;
}

s32 modRandomModelCount(void) { return NUM_FIXED_LOOKS + modHeadsCount() + customModelCount() + mpGetNumBodies(); }
s32 modRandomModelMax(void) { return FIRST_CUSTOM_LOOK + CUSTOMMODEL_MAX; }

s32 modRandomModelId(s32 index)
{
	const s32 custom = customModelCount();
	const s32 heads = modHeadsCount();

	if (index < (s32)NUM_FIXED_LOOKS) return index;
	index -= NUM_FIXED_LOOKS;
	if (index < custom) return FIRST_CUSTOM_LOOK + customModelSlotAt(index);
	index -= custom;
	if (index < heads) return NUM_FIXED_LOOKS + modHeadsSlotAt(index);
	index -= heads;
	return FIRST_MP_LOOK + index;
}

s32 modRandomModelIndex(s32 id)
{
	const s32 custom = customModelCount();
	const s32 heads = modHeadsCount();
	const s32 slot = randomCustomSlot(id);

	if (slot >= 0) return NUM_FIXED_LOOKS + customModelSlotIndex(slot);
	if (randomIsMpLook(id)) return NUM_FIXED_LOOKS + custom + heads + (id - FIRST_MP_LOOK);
	const s32 bank = modHeadsIndexOf(id - NUM_FIXED_LOOKS);
	if (bank >= 0) return NUM_FIXED_LOOKS + custom + bank;
	return id >= 0 && id < (s32)NUM_FIXED_LOOKS ? id : -1;
}

static s32 randomModelDefault(s32 role)
{
	s32 id;
	if (role < MOD_MODEL_PARTNER) {
		id = g_RandomGuardModels[role];
		return modRandomModelIndex(id) >= 0 ? id : 0;
	}
	id = (role == MOD_MODEL_PARTNER ? g_RandomAllyModel
			: g_RandomExtraModels[role - MOD_MODEL_CIVILIAN]) - 1;
	return modRandomModelIndex(id) >= 0 ? id : -1;
}

static s32 randomModelPool(s32 role, s32 *ids)
{
	const char *pool = g_RandomModelPools[role];
	const s32 offset = role >= MOD_MODEL_PARTNER;
	s32 count = 0;

	for (s32 i = 0; i < modRandomModelMax() + offset && pool[i]; i++) {
		const s32 id = i - offset;
		if (pool[i] == '1' && (id == -1 || modRandomModelIndex(id) >= 0)) {
			ids[count++] = id;
		}
	}

	if (count == 0) {
		ids[count++] = randomModelDefault(role);
	}
	return count;
}

bool modRandomModelPicked(s32 role, s32 id)
{
	const char *pool = g_RandomModelPools[role];
	const s32 index = id + (role >= MOD_MODEL_PARTNER);
	if (index >= 0 && (size_t)index < strlen(pool) && pool[index] == '1') return true;
	if (id != randomModelDefault(role)) return false;

	s32 ids[MOD_RANDOM_MODEL_POOL_SIZE];
	const s32 count = randomModelPool(role, ids);
	return count == 1 && ids[0] == id;
}

void modRandomToggleModel(s32 role, s32 id)
{
	s32 ids[MOD_RANDOM_MODEL_POOL_SIZE];
	const s32 count = randomModelPool(role, ids);
	const s32 offset = role >= MOD_MODEL_PARTNER;
	const s32 length = modRandomModelMax() + offset;
	char *pool = g_RandomModelPools[role];

	if ((modRandomModelIndex(id) < 0 && !(offset && id == -1))
			|| (count == 1 && ids[0] == id)) return;

	memset(pool, '0', length);
	pool[length] = '\0';
	for (s32 i = 0; i < count; i++) pool[ids[i] + offset] = '1';
	pool[id + offset] = pool[id + offset] == '1' ? '0' : '1';
}

static const char *randomModelName(s32 id)
{
	if (randomCustomSlot(id) >= 0) {
		return customModelName(randomCustomSlot(id));
	}
	if (randomIsMpLook(id)) {
		return mpGetBodyName(id - FIRST_MP_LOOK);
	}
	if (modHeadsSlotActive(id - NUM_FIXED_LOOKS)) {
		return modHeadsLabel(id - NUM_FIXED_LOOKS);
	}
	return g_RandomGuardLooks[id >= 0 && id < (s32)NUM_FIXED_LOOKS ? id : 0].name;
}

const char *modRandomModelName(s32 index) { return randomModelName(modRandomModelId(index)); }

static s32 randomModelBody(s32 id, s32 fallback)
{
	if (modRandomModelIndex(id) < 0) return fallback;
	if (randomCustomSlot(id) >= 0) return customModelBody(randomCustomSlot(id));
	if (id >= FIRST_MP_LOOK) return mpGetBodyId(id - FIRST_MP_LOOK);
	if (id >= (s32)NUM_FIXED_LOOKS) return BODY_DARK_FROCK;
	return g_RandomGuardLooks[id].body;
}

// A generic guard's random male face. It keeps its own small generator rather
// than rngRandom(), so dealing a face never shifts a seeded run's rolls.
static s32 randomGenericMaleHead(void)
{
	static u32 state = 0x2545f491u;
	state = state * 1664525u + 1013904223u;
	const s32 head = modHeadsChooseConfigured(false, state >> 8);
	return head >= 0 ? head : mpGetMaleHeadId(state >> 8);
}

static s32 randomModelHead(s32 id, s32 fallback)
{
	s32 body;
	if (modRandomModelIndex(id) < 0) return fallback;
	modHeadsEnsureRows();

	if (id >= (s32)NUM_FIXED_LOOKS && id < FIRST_MP_LOOK) {
		return modHeadsHeadnum(id - NUM_FIXED_LOOKS);
	}
	body = randomModelBody(id, -1);
	// Named characters keep their own face (Jo's costumes and the Secretary
	// do not count as named here: they take a random female face).
	if (body == BODY_CASSANDRA) {
		return HEAD_CASSANDRA;
	}
	// A custom body made with its own head wears it
	if (randomCustomSlot(id) >= 0 && customModelHead(randomCustomSlot(id)) >= 0) {
		return customModelHead(randomCustomSlot(id));
	}
	if (modRandomBodyTakesFemaleHead(body)) {
		return modRandomFemaleHead(rngRandom() % modRandomFemaleHeadCount());
	}
	// A custom model on a male body: a generic guard's face
	if (randomCustomSlot(id) >= 0) {
		return randomGenericMaleHead();
	}
	// These looks used to carry one fixed head each; they are generic guards.
	if (id < FIRST_MP_LOOK && (body == BODY_DD_GUARD || body == BODY_DD_SECGUARD
			|| body == BODY_DD_SHOCK_INF || body == BODY_CISOLDIER)) {
		return randomGenericMaleHead();
	}
	if (id >= FIRST_MP_LOOK) {
		return mpGetHeadId(mpGetMpheadnumByMpbodynum(id - FIRST_MP_LOOK));
	}
	return g_RandomGuardLooks[id].head;
}

static const char *randomResolveNpcLook(s32 id, s32 *body, s32 *head)
{
	if (id < 0) return NULL;
	*body = randomModelBody(id, *body);
	*head = randomModelHead(id, *head);
	return randomModelName(id);
}

const char *modRandomNpcLook(s32 role, s32 *body, s32 *head)
{
	s32 ids[MOD_RANDOM_MODEL_POOL_SIZE];
	const s32 count = randomModelPool(role, ids);
	return randomResolveNpcLook(ids[count > 1 ? rngRandom() % count : 0], body, head);
}

const char *modRandomNpcLookFromRoll(s32 role, u32 roll, s32 *body, s32 *head)
{
	s32 ids[MOD_RANDOM_MODEL_POOL_SIZE];
	const s32 count = randomModelPool(role, ids);
	return randomResolveNpcLook(ids[roll % count], body, head);
}

// The faces a Perfect Random female guard can wear: the stock female heads,
// then every head supplied by the mods folder (modheads.c)
static const s32 g_RandomFemaleHeads[] = {
	HEAD_ANKA, HEAD_EILEEN_T, HEAD_EILEEN_H,
	HEAD_ALEX, HEAD_JULIANNE, HEAD_LAURA, HEAD_SECRETARY,
	HEAD_DARK_COMBAT, HEAD_DARK_FROCK,
	HEAD_VD, HEAD_DARK_SNOW, HEAD_DARKAQUA,
};
bool modRandomBodyTakesFemaleHead(s32 bodynum) {
	return bodynum >= 0 && bodynum < NUM_HEADSANDBODIES
		&& !g_HeadsAndBodies[bodynum].ismale && !g_HeadsAndBodies[bodynum].unk00_01;
}
static s32 randomStockFemaleHeadCount(void)
{
	return g_ModHeadsOnly && modHeadsPoolCountFor(false) > 0 ? 0 : ARRAYCOUNT(g_RandomFemaleHeads);
}

s32 modRandomStockFemaleHeadCount(void)
{
	return ARRAYCOUNT(g_RandomFemaleHeads);
}

s32 modRandomStockFemaleHeadAt(s32 index)
{
	return g_RandomFemaleHeads[index];
}

s32 modRandomFemaleHeadCount(void)
{
	const s32 configured = modHeadsConfiguredCount(true);
	return configured > 0 ? configured : randomStockFemaleHeadCount() + modHeadsPoolCountFor(false);
}
s32 modRandomFemaleHead(s32 pick) {
	const s32 configured = modHeadsChooseConfigured(true, (u32)pick);
	if (configured >= 0) return configured;
	const s32 stock = randomStockFemaleHeadCount();
	if (pick < 0 || pick >= modRandomFemaleHeadCount()) pick = 0;
	{
		const s32 head = pick < stock ? g_RandomFemaleHeads[pick] : modHeadsPoolAtFor(false, pick - stock);
#ifndef PLATFORM_N64
		static s32 logged = 0;
		if (logged < 40) {
			logged++;
			sysLogPrintf(LOG_NOTE, "modheads: female face pick %d of %d -> head %d (%s)", pick, modRandomFemaleHeadCount(), head, pick < stock ? "stock" : "mod");
		}
#endif
		return head;
	}
}
s32 g_FemaleGuardPercent = 50;

// Mix the seed independently of the modulo used to pick the uniform.
s32 modGuardVariant(s32 body, u32 roll, s32 *head)
{
    s32 variant = guardFitVariant(body);
    if (variant < 0 || g_FemaleGuardPercent <= 0) return -1;
    roll ^= roll >> 16;
    roll *= 0x7feb352du;
    roll ^= roll >> 15;
    roll *= 0x846ca68bu;
    roll ^= roll >> 16;
    if (roll % 100 >= (u32)g_FemaleGuardPercent) return -1;
    modHeadsEnsureRows();
    *head = modRandomFemaleHead((roll / 100) % modRandomFemaleHeadCount());
    return variant;
}

static void randomGuardResolveLook(s32 id, u32 roll, s32 *body, s32 *head)
{
	*body = randomModelBody(id, BODY_DARK_FROCK);
	s32 variant = modGuardVariant(*body, roll, head);
    if (variant >= 0) *body = variant;
    else *head = randomModelHead(id, HEAD_DARK_FROCK);
}

void modRandomGuardLookFromRoll(s32 role, u32 roll, s32 *body, s32 *head)
{
	s32 ids[MOD_RANDOM_MODEL_POOL_SIZE];
	s32 count = randomModelPool(role, ids);
	randomGuardResolveLook(ids[roll % count], roll, body, head);
}

void modRandomGuardLook(s32 role, s32 *body, s32 *head)
{
	s32 ids[MOD_RANDOM_MODEL_POOL_SIZE];
	s32 count = randomModelPool(role, ids);
	u32 roll = rngRandom();
	randomGuardResolveLook(ids[roll % count], roll, body, head);
}
/**
 * Whether a chr gets the female voice: decided by its body (model), except that
 * a female face (any head flagged female) always has the female voice.
 */
bool modRandomVoiceIsFemale(s32 bodynum, s32 headnum)
{
	if (bodynum >= 0 && bodynum < NUM_HEADSANDBODIES && !g_HeadsAndBodies[bodynum].ismale) {
		return true;
	}

	// A female face has the female voice whatever body it stands on: a custom
	// outfit built on a male template body is still flagged male, and a head
	// of the other sex can land on a body. Human bodies only (not Skedar, Maians
	// or robots), and not the placeholder head 0.
	// (HEAD_WINNER is a man's face that the game's table flags female: it is one of the
	// mod's extra male heads)
	if (headnum > 0 && headnum < NUM_HEADSANDBODIES && headnum != HEAD_WINNER && !g_HeadsAndBodies[headnum].ismale
			&& bodynum >= 0 && bodynum < NUM_HEADSANDBODIES && bodyGetRace(bodynum) == RACE_HUMAN) {
		return true;
	}

	return false;
}
void modRandomApplyModelPreset(s32 preset) {
	if (preset < 0 || preset >= 6) return;
	for (s32 i = 0; i < 4; i++) {
		g_RandomGuardModels[i] = g_RandomGuardPresets[preset][i];
		g_RandomModelPools[i][0] = '\0';
	}
}
s32 modRandomModelPreset(void) {
	s32 looks[4];
	for (s32 role = 0; role < 4; role++) {
		s32 ids[MOD_RANDOM_MODEL_POOL_SIZE];
		if (randomModelPool(role, ids) != 1) return 6;
		looks[role] = ids[0];
	}
	for (s32 p = 0; p < 6; p++) {
		s32 i;
		for (i = 0; i < 4 && looks[i] == g_RandomGuardPresets[p][i]; i++);
		if (i == 4) return p;
	}
	return 6;
}
#ifndef PLATFORM_N64
#include "game/modghost.h"
#include "bss.h"
#include "geguns.h"
#include "geroom.h"
// (Dabs: net/net.h - no netplay here, see prcompat.h)
#endif
#include "types.h"

/**
 * The defaults are stock Perfect Dark's, with the fork's fixes on and its
 * additions off. They used to be the fork's own behaviour, on the theory that
 * a build with nothing in its config had never been to the options menu and
 * should have the additions there to find; what a tester found instead was a
 * game that jumped, rolled, tilted and looked more saturated than the one they
 * remembered, and a key (F, the Spectator) that flew them out of their body.
 * So a fresh install plays like the original, and the Settings Preset at the
 * top of Dab's Mod Options (optionsmenu.c, g_ModPresets) turns the additions
 * on as a set. Smooth Text and Thin Text Outlines were on too, as fixes
 * rather than looks, until 2026-09-13: they change how every line of text is
 * drawn, so they are off with the rest and the text is the ROM's. A pd.ini
 * written by an older build keeps its values; only a config with no line for
 * a setting sees these.
 */
struct modoptions g_ModOptions = {
	0,                        // jumpheight: off, so a fresh install plays like the game people remember
	MODWHO_EVERYONE,          // jumpwho
	MODROLL_OFF,              // roll
	false,                    // melee
	false,                    // flinch
	SPAWNWEAPON_OFF,          // spawnweapon
	MODWHO_EVERYONE,          // spawnweaponwho
	THIRDPERSON_CAMDIST,      // camdist
	THIRDPERSON_CAMCLEARANCE, // camclearance
	THIRDPERSON_CAMFADE,      // camfade
	THIRDPERSON_CAMSIDE,      // camside: centred, like the view the fork shipped
	THIRDPERSON_CAMFWD,       // camfwd: level with the eye, likewise
	THIRDPERSON_CAMHEIGHT,    // camheight: at the eye, likewise
	MODTETHER_OFF,            // camtether: the rigid camera the fork shipped
	MODTURN_DEFAULT,          // camturnspeed
	MODBODIES_OFF,            // bodies: stock's fade; the Settings Preset turns the pool on
	MODBODYTIME_OFF,          // bodytime
	64,                       // bodiesdrawn
	MODALARM_OFF,             // guardsalerted: like Start Armed, a choice, not a default
	MODALARM_GUARDS_DEFAULT,  // alertedguards
	MODALARM_SPEED_DEFAULT,   // guardspawnspeed
	MODALARM_WEAPONS_STAGE,   // guardweapons
	MODAKIMBO_OFF,            // akimbo
	false,                    // akimbotriggers
	false,                    // explosionshake: the Video page's slider scales it when on
	false,                    // codaiming
	true,                     // codaimlock: what COD Style Aiming means until it is turned off
	true,                     // alarmsound
	false,                    // cleantext: the ROM's bold outline cell, like the rest of the text
	MODTILT_OFF,              // cameratilt: the tilt is the first thing a returning player notices
	false,                    // tiltinvert: the lean the head makes going with the step, not against it
	false,                    // tiltforward: the tilt shipped as a roll and a bob, so this is a choice
	true,                     // gunsway
	0,                        // randomseed: a fresh mission every time until one is chosen
	MODRANDOM_VERSION_DEFAULT, // randomversion: whatever this build deals with
	false,                    // randomendless: a way of playing rather than a setting, so off
	0,                        // endlessbest: nothing survived yet
	MODRUN_POOL_ALL,          // runpool: every map the build can load, which is the point of a run
	DIFF_PA,                  // rundifficulty: Perfect Agent on a fresh config (Gauntlet's high score only counts on PA)
	true,                     // runseal: the rule of the mode, not a preference; off is the old free-roaming score
	MODRUN_ROOMS_LARGE,       // runroomsize: tester 2026-09-28, "bigger rooms"; Normal is the one-door zone
	true,                     // runtint: the same request - where the player may not go is shown
	true,                     // runwalkin: and the guards come in through the doors, not behind the player
	0,                        // runbestscore: nothing survived yet
	0,                        // runbestrooms
	false,                    // smoothtext: the ROM's glyphs, like the rest of the text
	MODENHANCE_OFF,           // enhancetextures
	MODVIVID_OFF,             // vividcolours
	MODBLACK_OFF,             // blacklevel
	false,                    // missionrespawn: like Start Armed, a choice, not a default
	MODLIVES_UNLIMITED,       // missionlives
	true,                     // tranqeffect: stock's, and the dart is meant to be felt
	true,                     // xblareflectcutoff: only does anything with the release's reflections on, where it is most of their cost
	false,                    // glareclip: stock draws the whole glare over whatever is in front of the light
	false,                    // skipdeathscreen: stock's fall, red wash and fade before Press START
	false,                    // quickweaponswap: stock's put-away and draw on every switch
	false,                    // nofog: every level's own fog
	0,                        // glassseethrough: stock's windows, opaque past their fade distance
	true,                     // decalclip: on for everyone (user, 2026-09-26); off is stock's whole marks
	MODFLASHLIGHT_ON,         // flashlighting: stock's flashes everywhere
	false,                    // sitinchairs: stock's chairs are furniture
	false,                    // muzzleflashlight: on GoldenEye's levels, off until it is lit per pixel (user, F3 20260929-045427)
	false,                    // geroomdim: GoldenEye darkens only the fixture shot, never the room (F3 20260930-225233)
	-1,                       // killfeed: KILLFEED_AUTO, on online and off offline (vanilla defaults, owner 2026-10-12)
	10,                       // randomspawnseconds
	2,                        // randomspawncount
	30,                       // randomrespawnpercent
	32,                       // randommaxguards: what Perfect Random always allowed before this was a setting
};

/** Perfect Random: how many reinforcements may be up at once. */
s32 modGetRandomMaxGuards(void)
{
	return g_ModOptions.randommaxguards < MODALARM_GUARDS_MIN ? MODALARM_GUARDS_MIN
		: (g_ModOptions.randommaxguards > MODALARM_GUARDS_MAX ? MODALARM_GUARDS_MAX : g_ModOptions.randommaxguards);
}

s32 modGetRandomSpawnSeconds(void)
{
	if (g_CoopBench > 0) return g_CoopBenchWave > 0 ? 5 : 1; // --coop-bench
	return g_ModOptions.randomspawnseconds < 1 ? 1 : (g_ModOptions.randomspawnseconds > 60 ? 60 : g_ModOptions.randomspawnseconds);
}

bool modAreMissionDoorsUnlocked(void)
{
	return STAGE_IS_LEVEL(g_Vars.stagenum) && g_Vars.stagenum != STAGE_CITRAINING
		&& (!g_Vars.mplayerisrunning || modCoopIsOn()) && !g_Vars.normmplayerisrunning;
}

s32 modGetRandomRespawnPercent(void)
{
	return g_ModOptions.randomrespawnpercent < 0 ? 0 : (g_ModOptions.randomrespawnpercent > 100 ? 100 : g_ModOptions.randomrespawnpercent);
}

s32 modGetRandomSpawnCount(void)
{
	if (g_CoopBench > 0) return g_CoopBenchWave > 0 ? g_CoopBenchWave : MODRANDOM_MAX_WAVE; // --coop-bench
	s32 count = g_ModOptions.randomspawncount < 1 ? 1 : (g_ModOptions.randomspawncount > MODRANDOM_MAX_WAVE ? MODRANDOM_MAX_WAVE : g_ModOptions.randomspawncount);
	if (modCareerIsOn()) {
		count = MODCAREER_BASE_WAVE_SIZE;
	}
	count += modCareerExtraWaveGuards();
	count *= modCoopPlayerCount(); // co-op: a wave for each player
	return count > MODRANDOM_MAX_WAVE ? MODRANDOM_MAX_WAVE : count;
}

/**
 * 0 for off, otherwise the height multiplier.
 */
s32 modGetJumpHeight(void)
{
	s32 mult = g_ModOptions.jumpheight;

	if (mult < 0) {
		mult = 0;
	} else if (mult > JUMPHEIGHT_MAX) {
		mult = JUMPHEIGHT_MAX;
	}

	return mult;
}

/**
 * Whether anybody may jump.
 *
 * Off inside a Ghost Trial, whoever asked for it in the options. A time trial
 * is runs measured against each other, and a jump is worth seconds on a route:
 * a board where some runs had one and some did not is a board that measures
 * settings rather than driving. Simulants and guards lose it too, through
 * modCanChrJump below, because a guard that vaults a railing is a different
 * obstacle than one that does not.
 */
bool modIsJumpEnabled(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return false;
	}
#endif

	return modGetJumpHeight() != 0;
}

/**
 * Whether a simulant may jump. Players Only leaves the move to the human, which
 * is the setting for anyone who wants the mobility without simulants using it.
 */
bool modCanChrJump(void)
{
	return modIsJumpEnabled() && g_ModOptions.jumpwho == MODWHO_EVERYONE;
}

/**
 * Upward velocity a jump starts with, scaled for the chosen height.
 *
 * The apex is v * v / (2 * gravity), so height goes with the square of the
 * impulse: a jump twice as high wants sqrt(2) times the velocity, not twice.
 * These are those roots, written out rather than computed because this runs on
 * every jump.
 */
f32 modGetJumpImpulse(void)
{
	static const f32 scale[JUMPHEIGHT_MAX] = { 1.0f, 1.4142135f, 1.7320508f, 2.0f, 2.2360680f };
	s32 mult = modGetJumpHeight();

	if (mult < JUMPHEIGHT_MIN) {
		mult = JUMPHEIGHT_MIN;
	}

	return JUMP_IMPULSE * scale[mult - JUMPHEIGHT_MIN];
}

/**
 * How high that impulse reaches. Bounds how far below an airborne simulant its
 * collision cylinder may extend, so it has to scale with the setting too.
 */
f32 modGetJumpApex(void)
{
	s32 mult = modGetJumpHeight();

	if (mult < JUMPHEIGHT_MIN) {
		mult = JUMPHEIGHT_MIN;
	}

	return JUMP_APEX * mult;
}

bool modCanPlayerRoll(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return false;
	}
#endif

	return g_ModOptions.roll != MODROLL_OFF;
}

bool modCanChrRoll(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return false;
	}
#endif

	return g_ModOptions.roll == MODROLL_EVERYONE;
}

/**
 * Whether the punch and kick combo is available.
 *
 * Off in a trial, with jump and the roll. It is a move this fork added and it
 * is worth time on a route: a guard taken down in one exchange rather than
 * three is seconds, and a board where some runs had it and some did not is a
 * board that ranks settings.
 */
bool modIsMeleeComboEnabled(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return false;
	}
#endif

	return g_ModOptions.melee != 0;
}

/**
 * Whether a body twitches where a shot landed.
 *
 * Off in a trial too, and this one is less obvious than the moves: it is not
 * something the player does, it is something a guard does, and a guard that
 * staggers where it was hit is a guard that shoots back later. That is the
 * same mission played against different opposition, which is the thing a time
 * trial is trying not to be.
 */
bool modIsFlinchEnabled(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return false;
	}
#endif

	return g_ModOptions.flinch != 0;
}

/**
 * SPAWNWEAPON_OFF, or which weapon everyone spawns an arena match holding.
 */
s32 modGetSpawnWeapon(void)
{
	if (g_ModOptions.spawnweapon < SPAWNWEAPON_OFF || g_ModOptions.spawnweapon > SPAWNWEAPON_RANDOM) {
		return SPAWNWEAPON_OFF;
	}

	return g_ModOptions.spawnweapon;
}

/**
 * Whether a simulant spawns holding the weapon too. Players Only leaves the
 * arena's pickups as the simulants' only source, which is the setting for
 * anyone who wants the head start without handing it to eighty opponents.
 */
bool modCanChrSpawnArmed(void)
{
	return modGetSpawnWeapon() != SPAWNWEAPON_OFF
		&& g_ModOptions.spawnweaponwho == MODWHO_EVERYONE;
}

/**
 * How many bodies are left lying around, or MODBODIES_OFF.
 */
s32 modGetBodiesKept(void)
{
	if (g_ModOptions.bodies < MODBODIES_OFF) {
		return MODBODIES_OFF;
	}

	if (g_ModOptions.bodies > MODBODIES_MAX) {
		return MODBODIES_MAX;
	}

	return g_ModOptions.bodies;
}

/**
 * Seconds a body lies there before it fades, or MODBODYTIME_OFF for as long as
 * the cap will hold it.
 */
s32 modGetBodyTime(void)
{
	if (g_ModOptions.bodytime < MODBODYTIME_OFF) {
		return MODBODYTIME_OFF;
	}

	if (g_ModOptions.bodytime > MODBODYTIME_MAX) {
		return MODBODYTIME_MAX;
	}

	return g_ModOptions.bodytime;
}

/**
 * How many kept bodies may be drawn in one frame, or MODBODIESDRAWN_ALL.
 */
s32 modGetBodiesDrawn(void)
{
	if (g_ModOptions.bodiesdrawn < MODBODIESDRAWN_ALL) {
		return MODBODIESDRAWN_ALL;
	}

	if (g_ModOptions.bodiesdrawn > MODBODIESDRAWN_MAX) {
		return MODBODIESDRAWN_MAX;
	}

	return g_ModOptions.bodiesdrawn;
}

bool modKeepsBodies(void)
{
	return modGetBodiesKept() != MODBODIES_OFF;
}

/**
 * Whether the alarm is a permanent condition.
 *
 * Off in a Ghost Trial, with the rest of the fork's moves: a run made against
 * an endless stream of guards is a different route from one made against the
 * stage's own, and the board should not be ranking which was chosen.
 */
bool modIsGuardsAlertedOn(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return false;
	}

	// The Institute is the hub the menus sit over, and the stock game never
	// raises an alarm there. With it on, troopers spawned all over the
	// building and shot at the player behind the Perfect Menu: the impacts
	// shook the view and rattled while the menu itself looked fine.
	if (g_Vars.stagenum == STAGE_CITRAINING) {
		return false;
	}
#endif

#ifndef PLATFORM_N64
	// A Randomizer run is a room held against whatever comes for you, so the
	// stream of guards is the mode rather than a setting it happens to run
	// under - see modrun.c. The stage's own sleeping guards are somewhere
	// else on a map entered one room at a time.
	if (modRunIsOn()) {
		return true;
	}
#endif

	return g_ModOptions.guardsalerted != MODALARM_OFF;
}

/**
 * How many alerted guards may be up at once. Meaningful only while the
 * setting is on; the pools are sized for it at stage load either way.
 */
s32 modGetAlertedGuards(void)
{
	if (g_CoopBench > 0) {
		return 32 * g_CoopBench; // --coop-bench: the shipped limit, whatever the setting
	}
	if (modRandomHasReinforcements()) {
		return MIN(MODALARM_GUARDS_MAX, modGetRandomMaxGuards() * modCoopPlayerCount()); // bound live reinforcements and reserve their pools at stage load (32 unless the setting is raised)
	}
#ifndef PLATFORM_N64
	if (modRunIsOn()) {
		return modRunGetGuardCount();
	}
#endif

	if (g_ModOptions.alertedguards < MODALARM_GUARDS_MIN) {
		return MODALARM_GUARDS_MIN;
	}

	if (g_ModOptions.alertedguards > MODALARM_GUARDS_MAX) {
		return MODALARM_GUARDS_MAX;
	}

	return g_ModOptions.alertedguards;
}

/**
 * How fast the reinforcements come, in guards per ten seconds.
 */
s32 modGetGuardSpawnSpeed(void)
{
#ifndef PLATFORM_N64
	if (modRunIsOn()) {
		return modRunGetGuardSpeed();
	}
#endif

	if (g_ModOptions.guardspawnspeed < MODALARM_SPEED_MIN) {
		return MODALARM_SPEED_MIN;
	}

	if (g_ModOptions.guardspawnspeed > MODALARM_SPEED_MAX) {
		return MODALARM_SPEED_MAX;
	}

	return g_ModOptions.guardspawnspeed;
}

/**
 * MODALARM_WEAPONS_STAGE or MODALARM_WEAPONS_RANDOM.
 */
s32 modGetGuardWeapons(void)
{
	return g_ModOptions.guardweapons == MODALARM_WEAPONS_RANDOM ? MODALARM_WEAPONS_RANDOM : MODALARM_WEAPONS_STAGE;
}

/**
 * Whether Start Armed hands a player or simulant two of the gun.
 */
bool modIsAkimboForPlayers(void)
{
	return g_ModOptions.akimbo == MODAKIMBO_EVERYONE || g_ModOptions.akimbo == MODAKIMBO_PLAYERSANDSIMS;
}

/**
 * Whether a Guards Alerted! guard is given two of its gun.
 */
bool modIsAkimboForGuards(void)
{
	return g_ModOptions.akimbo == MODAKIMBO_EVERYONE || g_ModOptions.akimbo == MODAKIMBO_GUARDS;
}

/**
 * A setting that is each player's own online (netrules.c's NETKEY_PLAYER),
 * for the player being ticked or drawn: on a host, a client's player's is
 * the client's (its SLOTCFG), whether or not the read is inside the
 * playerTick that has them swapped in (the weapon menu's buttons are read
 * in amTick, the death screen in playerRenderHud)
 */
static s32 modOwn(const s32 *field)
{
#ifndef PLATFORM_N64
	if (g_NetMode == NETMODE_SERVER) return netSlotOwnS32(g_Vars.currentplayernum, field, *field);
#endif
	return *field;
}

bool modIsAkimboTriggersOn(void)
{
	return modOwn(&g_ModOptions.akimbotriggers) != 0;
}

/**
 * Whether an explosion shakes the screen. Off by default: eighty guards
 * with grenades is a screen that never stops moving, and the Video page's
 * Explosion Shake slider still scales it for anyone who turns it on.
 */
bool modIsExplosionShakeOn(void)
{
	return g_ModOptions.explosionshake != 0;
}

/**
 * COD Style Aiming: aim mode as a modern shooter has it. The crosshair
 * stays in the centre and the gun comes up to it with a little zoom, and
 * the player keeps moving, slower. Two guns come in to either side.
 */
bool modIsCodAimingOn(void)
{
	return modOwn(&g_ModOptions.codaiming) != 0;
}

/**
 * Aim Lock, under COD Style Aiming: the crosshair is held in the centre
 * and the aim stick turns the view, as the mouse always does there. Off,
 * the stick moves the crosshair about the screen as it does in the
 * game's own aim mode, and the mouse follows Mouse Aim Lock. Nothing
 * without COD Style Aiming itself.
 */
bool modIsCodAimLockOn(void)
{
	return modOwn(&g_ModOptions.codaiming) != 0 && modOwn(&g_ModOptions.codaimlock) != 0;
}

/**
 * Camera Tilt, as a multiplier on the angles player.c leans the view by
 * and the height it bobs the eye. 0 is off; Normal is 1, the two degree
 * roll, with Light half of it and Heavy twice.
 */
f32 modGetCameraTiltScale(void)
{
	switch (g_ModOptions.cameratilt) {
	case MODTILT_LIGHT:
		return 0.5f;
	case MODTILT_NORMAL:
		return 1.0f;
	case MODTILT_HEAVY:
		return 2.0f;
	}

	return 0.0f;
}

/**
 * Invert Camera Tilt: whether the leans go the other way about - the roll
 * away from the sidestep, the lean away from the look, and the run tilt
 * back rather than forward. The bob is a straight lift and is left alone.
 * Nothing without Camera Tilt itself.
 */
bool modIsCameraTiltInverted(void)
{
	return g_ModOptions.cameratilt != MODTILT_OFF && g_ModOptions.tiltinvert != 0;
}

/**
 * Forward And Back Tilt: whether running pitches the view down into the run
 * and backing away pitches it up, on top of the lean the look gives.
 * Nothing without Camera Tilt itself.
 */
bool modIsForwardTiltOn(void)
{
	return g_ModOptions.cameratilt != MODTILT_OFF && g_ModOptions.tiltforward != 0;
}

/**
 * Gun Sway With Tilt, as a multiplier on the gun's step motion: stock's 1
 * when off or when Camera Tilt is, else one more than the tilt's own scale
 * - 1.5 at Light, 2 at Normal, 3 at Heavy.
 */
f32 modGetGunSwayScale(void)
{
	if (g_ModOptions.gunsway == 0) {
		return 1.0f;
	}

	return 1.0f + modGetCameraTiltScale();
}

/**
 * Disable Fog (Display page): no level's fog is drawn - Perfect Dark's own,
 * GoldenEye's in the N64 look, or the release's in the HD look - and the far
 * plane goes out past the level so that nothing is cut where the fog ended
 * (gebeanStageTickFar()). What the guards see by is the level's own fog
 * distance still.
 */
bool modIsFogDisabled(void)
{
	return g_ModOptions.nofog != 0;
}

/**
 * Reflection Cutoff (the XBLA page): the release's reflections fade out on models past
 * Mod.XblaReflectDistance (xblaMeshEnvironmentReach()), where they are a few
 * pixels for a per-vertex cost every frame.
 */
bool modIsXblaReflectCutoffOn(void)
{
	return g_ModOptions.xblareflectcutoff != 0;
}

/**
 * Glare Clipping (Video page): a light's glare stops at nearer walls and
 * models instead of spilling over them (artifact.c, G_SETRECTDEPTH_EXT).
 */
bool modIsGlareClipOn(void)
{
	return g_ModOptions.glareclip != 0;
}

/**
 * Glass See-Through (Dab's Display page), 0 to 100: how much of its
 * see-through a tinted window or a door's window keeps however far away it
 * is. The game fades each one from its clear look at its xludist to opaque at
 * its opadist - the Villa's at 300 and 600 units, so the house's windows are
 * black panes from a few metres off - and shuts the portal behind it once it
 * is opaque, so the rooms beyond it are not drawn. 0 is that; 20 keeps a
 * fifth of the clear look at any distance, and because the pane is then never
 * opaque its portal stays open and the rooms behind it are drawn through it
 * as they are up close. glassCalculateOpacity() applies it.
 *
 * The cap alone is not enough in the N64 look: the game's mode 9 combiner
 * (G_CC_CUSTOM_20/23) *adds* the pane's opacity to its texel alpha, so any
 * texel with alpha over a fifth still clamps to opaque at 80%. While this is
 * on, model.c lays the opacity over the texel instead (G_CC_CUSTOM_GLASS_LERP,
 * the way the XBLA meshes' fade span always has), which is the same picture
 * at nought opacity - a pane up close is unchanged - and leaves (1 - opacity)
 * of the pane's own see-through everywhere else. The cost is every room
 * behind every pane in view: 3-4x the draws looking at the Villa's windows
 * from across a room or at Defection's towers from outside.
 */
s32 modGetGlassSeeThrough(void)
{
	s32 value = g_ModOptions.glassseethrough;

	if (value < 0) {
		value = 0;
	} else if (value > 100) {
		value = 100;
	}

	return value;
}

/**
 * Clip Decals at Edges (Dab's Display page): a blood splat, bullet hole or
 * scorch mark on a room is cut down to the triangles lying in its plane, so
 * none of it hangs in the air past a ledge, a table's edge or a doorway
 * (port/src/wallhitclip.c). Stock draws each as a whole quad the size of the
 * mark. Live: a mark made while it was off is clipped once it is turned on.
 */
bool modIsDecalClipOn(void)
{
	return g_ModOptions.decalclip != 0;
}

/**
 * Whether a flash (gunfire, an explosion, a spark) may brighten the rooms
 * round it on this stage. The darkening an N-bomb or a light shot out gives
 * is not a flash and is not asked about.
 */
bool modIsFlashLightingOn(void)
{
	switch (g_ModOptions.flashlighting) {
	case MODFLASHLIGHT_OFF:
		return false;
#ifndef PLATFORM_N64
	case MODFLASHLIGHT_NOTGE:
		return !geRoomActive();
#endif
	}

	return true;
}

/**
 * Whether a muzzle flash - the player's or anyone else's - lights up the
 * rooms round it. Stock does, and on Perfect Dark's own levels it still
 * always does. On GoldenEye's remade levels (geRoomActive()) the light is
 * laid on few, large polygons' vertices and reads as whole walls blinking
 * with every shot (F3 20260929-045427), so there it is off unless
 * Mod.GeMuzzleFlashLight asks for it, until a per-pixel flash light
 * replaces it. Flash Lighting (above) still has the last word.
 */
bool modIsMuzzleFlashLightOn(void)
{
#ifndef PLATFORM_N64
	return !geRoomActive() || g_ModOptions.muzzleflashlight;
#else
	return true;
#endif
}

/**
 * Whether a light shot out takes its share of the room's brightness away.
 * Perfect Dark's rooms always do. GoldenEye's never did: a fixture shot out
 * goes to a quarter of its own colour and sheds glass, and the room round it
 * stays as lit as it was (lightfixture.c lightFixtureBreak()); the remade
 * levels did both, so a room whose lamps were shot went black round its
 * fixtures (F3 20260930-225233, Bunker). So on GoldenEye's remade levels
 * (geRoomActive()) only Mod.GeShotLightsDim turns it on. The fixture's own
 * darkening and its glass (gelights.c) happen either way, and so does a room
 * a script puts its lights out in.
 */
bool modIsShotLightDimmingOn(void)
{
#ifndef PLATFORM_N64
	return !geRoomActive() || g_ModOptions.geroomdim;
#else
	return true;
#endif
}

/**
 * Smooth Text, as the factor the font's glyphs are scaled up by: 1 for off.
 */
s32 modGetSmoothTextScale(void)
{
	return g_ModOptions.smoothtext ? 4 : 1;
}

/**
 * Enhance Textures, as the factor the game's textures are scaled up by: 1
 * for off, else 2, 4 or 8. The renderer keeps its own copy of this and of
 * Smooth Text (gfx_texture_enhance_scale, gfx_text_smooth_scale);
 * videoSetTextureEnhance() keeps them together.
 */
s32 modGetTextureEnhanceScale(void)
{
	switch (g_ModOptions.enhancetextures) {
	case MODENHANCE_2X:
		return 2;
	case MODENHANCE_4X:
		return 4;
	case MODENHANCE_8X:
		return 8;
	}

	return 1;
}

/**
 * Vivid Colours, as the frame's saturation and contrast: 1.0 for as drawn.
 * The renderer keeps its own copy (gfx_color_saturation, gfx_color_contrast);
 * videoSetVividColours() keeps them together.
 */
f32 modGetVividSaturation(void)
{
	switch (g_ModOptions.vividcolours) {
	case MODVIVID_LIGHT:
		return 1.2f;
	case MODVIVID_NORMAL:
		return 1.35f;
	case MODVIVID_HEAVY:
		return 1.5f;
	}

	return 1.0f;
}

f32 modGetVividContrast(void)
{
	switch (g_ModOptions.vividcolours) {
	case MODVIVID_LIGHT:
		return 1.08f;
	case MODVIVID_NORMAL:
		return 1.15f;
	case MODVIVID_HEAVY:
		return 1.25f;
	}

	return 1.0f;
}

/**
 * Black Level, as the fraction of full range taken off the bottom: 0 for
 * off. The renderer keeps its own copy (gfx_color_black_level);
 * videoSetBlackLevel() keeps them together.
 */
f32 modGetBlackLevelLift(void)
{
	switch (g_ModOptions.blacklevel) {
	case MODBLACK_LIGHT:
		return 0.02f;
	case MODBLACK_NORMAL:
		return 0.04f;
	case MODBLACK_HEAVY:
		return 0.07f;
	}

	return 0.0f;
}

/**
 * Whether a weapon number is something to fight with: not the empty hand,
 * and not the Combat Simulator's gadgets - the shield, the boost, the
 * cloak and the scanners - which the weapon table lists beside the guns
 * and which a player spawning "armed" with is unarmed.
 */
bool modIsWeaponAGun(s32 weaponnum)
{
	switch (weaponHost(weaponnum)) {
	case WEAPON_NONE:
	case WEAPON_UNARMED:
	case WEAPON_DISABLED:
	case WEAPON_MPSHIELD:
	case WEAPON_COMBATBOOST:
	case WEAPON_CLOAKINGDEVICE:
	case WEAPON_XRAYSCANNER:
	case WEAPON_NIGHTVISION:
	case WEAPON_IRSCANNER:
	case WEAPON_BRIEFCASE2:
		return false;
	default:
		return weaponnum > WEAPON_NONE && weaponFindById(weaponnum) != NULL;
	}
}

/**
 * Whether a weapon may be held in each hand under Akimbo: anything that is
 * a weapon, two-handed or not. The weapon table's own dual-wield flag is
 * the pistols and the small automatics; the stock cheat "dual wield all
 * guns" already ignores it for the player, and so does this, for everyone.
 * Not GoldenEye's watch's detonator (gegunsNeverPairs()); its grenade and
 * mines, which GoldenEye itself never pairs, are paired here.
 */
bool modCanAkimbo(s32 weaponnum)
{
#ifndef PLATFORM_N64
	if (gegunsNeverPairs(weaponnum)) {
		return false;
	}
#endif

	return modIsWeaponAGun(weaponnum);
}

/**
 * Whether the siren plays. Only meaningful while the alarm is on, and the
 * stock alarm - the one a guard raises - keeps its sound whatever this says:
 * that is thirty seconds, and the mission is telling the player something.
 */
bool modIsAlarmSoundEnabled(void)
{
	return g_ModOptions.alarmsound != 0;
}

/**
 * Thin Text Outlines: the border of outlined text drawn by the renderer as
 * a halo around the letter rather than the filled cell the font bakes in.
 * At the N64's resolution the cell reads as a bold outline; at a monitor's
 * it is a black square behind every glyph. The renderer holds its own copy
 * of this (gfx_clean_text_outlines); videoSetCleanTextOutlines() keeps them
 * together.
 *
 * The row was called "Clean Text Outlines" until 2026-09-12, and the pd.ini
 * key and everything named after it still are, so that a config written by
 * an older build keeps the setting. Off is not "no border": the XBLA
 * release's font draws a bold one of its own shape either way (xblafont.c).
 */
bool modIsCleanTextOn(void)
{
	return g_ModOptions.cleantext != 0;
}

/**
 * Mission Respawn: whether a death in a mission is a new life.
 */
/**
 * Which maps a Randomizer run may land in.
 *
 * Everything by default: a run is a tour of the game and narrowing it is a
 * thing to reach for when a particular map has spoiled a run, not the state
 * to start from.
 */
s32 modGetRunPool(void)
{
	if (g_ModOptions.runpool < 0) {
		return 0;
	}

	if (g_ModOptions.runpool > MODRUN_POOL_MAX) {
		return MODRUN_POOL_MAX;
	}

	return g_ModOptions.runpool;
}

/**
 * The difficulty every room of a run is played on. One setting for the whole
 * run rather than a choice per map, because a run is one continuous life and
 * the rooms are not missions.
 */
s32 modGetRunDifficulty(void)
{
	if (g_ModOptions.rundifficulty < DIFF_A) {
		return DIFF_A;
	}

	if (g_ModOptions.rundifficulty > DIFF_PA) {
		return DIFF_PA;
	}

	return g_ModOptions.rundifficulty;
}

/**
 * Sealed Rooms: whether a run's room is shut until its objective is done.
 *
 * On, because it is the rule of the mode rather than a preference about it -
 * every door being a portal makes leaving free, and free leaving is a run
 * that scores doors walked through. Off is the mode as it first shipped: the
 * objective is an offer and moving on is always there.
 */
bool modIsRunSealOn(void)
{
	return g_ModOptions.runseal != 0;
}

/**
 * How much of the level a sealed room is: the landing room and the rooms one
 * door away (Normal), or two doors (Large). See modRunBuildZone().
 */
s32 modGetRunRoomSize(void)
{
	if (g_ModOptions.runroomsize < MODRUN_ROOMS_NORMAL) {
		return MODRUN_ROOMS_NORMAL;
	}

	if (g_ModOptions.runroomsize > MODRUN_ROOMS_LARGE) {
		return MODRUN_ROOMS_LARGE;
	}

	return g_ModOptions.runroomsize;
}

/**
 * Tint Outside the Room: the rooms a sealed room shuts the player out of
 * are coloured the way King of the Hill colours its hill.
 */
extern bool g_LevelGenTour;   // levelgenloadtest.c: the room tour is taking its pictures

bool modIsRunTintOn(void)
{
	// never during a tour: the tint was back on by the time the level started (turning the
	// option off beforehand did not hold), and tinted rooms came out blue in the pictures
	if (g_LevelGenTour) {
		return false;
	}

	return g_ModOptions.runtint != 0;
}

/**
 * Guards Walk In: a sealed room's guards start in the rooms around it and
 * come in through its doors, rather than appearing inside it.
 */
bool modIsRunWalkInOn(void)
{
	return g_ModOptions.runwalkin != 0;
}

bool modIsMissionRespawnOn(void)
{
	return g_ModOptions.missionrespawn != 0;
}

/**
 * Skip Death Screen: a death in a Combat Sim match cuts the player's own view
 * straight to black and Press START, instead of the fall, the red wash and
 * the fade. Only Combat Sim - Co-Operative and Counter-Operative deaths keep
 * stock's, which are part of how those modes end. See the
 * isdead block in playerRenderHud() (player.c).
 */
/**
 * Third person online is the room's (Mod.NetThirdPerson, a Room Rule; stock
 * off, Perfect Dark's first person): it sees round corners and over cover.
 * Offline it is always the player's (V).
 */
s32 g_ModNetThirdPerson = 0;

bool modIsThirdPersonAllowed(void)
{
#ifndef PLATFORM_N64
	// (the clock test is offline, in netplay's loop)
	if (g_NetMode != NETMODE_NONE) {
		return g_ModNetThirdPerson != 0;
	}
#endif
	return true;
}

bool modIsSkipDeathScreenOn(void)
{
	return modOwn(&g_ModOptions.skipdeathscreen) != 0 && g_Vars.normmplayerisrunning;
}

/**
 * Quick Weapon Swap: a switch of weapons skips the gun's put-away and draw
 * (its unequip and equip animations, or the classic guns' dip off the
 * bottom of the screen and back) and the new gun is loaded at once rather
 * than over several ticks, so it is up and able to fire the frame after the
 * old one went. See bgunTickIncChangeGun() (bondgun.c). A thrown-down gun -
 * the Laptop Gun's sentry, the Dragon's self-destruct - is still thrown as
 * stock throws it. Off inside a Ghost Trial, like the jump, so a board does
 * not measure settings.
 */
bool modIsQuickWeaponSwapOn(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return false;
	}
#endif

	return modOwn(&g_ModOptions.quickweaponswap) != 0;
}

/**
 * How many lives a mission has in all, MODLIVES_UNLIMITED for no limit.
 * Anything else is held to a multiple of MODLIVES_STEP up to MODLIVES_MAX,
 * which is what the menu offers.
 */
s32 modGetMissionLives(void)
{
	s32 lives = g_ModOptions.missionlives;

	if (lives <= MODLIVES_UNLIMITED) {
		return MODLIVES_UNLIMITED;
	}

	lives = (lives + MODLIVES_STEP / 2) / MODLIVES_STEP * MODLIVES_STEP;

	if (lives < MODLIVES_STEP) {
		lives = MODLIVES_STEP;
	}

	if (lives > MODLIVES_MAX) {
		lives = MODLIVES_MAX;
	}

	return lives;
}

/**
 * Whether a dizzying hit - the tranquilizer's dart, the crossbow's bolt, an
 * N-bomb - drugs the player: the screen blurring and swimming until it wears
 * off, and the head rolling with it in third person.
 *
 * Off is for the player who cannot play through it, and it is the player's
 * own view only: a guard the player darts still sways and still goes down,
 * because the tranquilizer would otherwise stop being a weapon. The drugged
 * screen the poison rules give (g_ModPoisonMission) goes with it, being the
 * same effect from another cause.
 *
 * A trial is played by stock's rules, and stock has no way to turn it off.
 */
bool modIsTranquilizerEffectOn(void)
{
#ifndef PLATFORM_N64
	if (modGhostTrialRulesApply()) {
		return true;
	}
#endif

	return g_ModOptions.tranqeffect != 0;
}
