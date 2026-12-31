#include <ultra64.h>
#include "constants.h"
#include "prcompat.h"
#include "bss.h"
#include "game/playermgr.h"
#include "game/game_0b0fd0.h"
#include "game/modcareer.h"
#include "game/modcoop.h"
#include "game/chraction.h"
#include "game/hudmsg.h"
#include "game/modghost.h"
#include "game/modoptions.h"
#include "game/modrandom.h"
#include "game/modrun.h"
#include "game/propsnd.h"
#include "game/lv.h"
#include "game/pdmode.h"
#include "game/bondgun.h"
#include "game/inv.h"
#include "game/player.h"
#include "game/title.h"
#include "lib/main.h"
#include "lib/rng.h"
#include "lib/vi.h"
#include "data.h"
#include "types.h"
#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "system.h"
#include "game/lang.h"
#include "game/stagetable.h"
#ifndef PLATFORM_N64
#include "game/mplayer/setup.h"
#include "game/game_1531a0.h"
#include "prmodloader.h"
#include "gelevels.h"
#include "arenatabs.h"
#include "config.h"
#include "levelgenstage.h"
#include "game/modlevelgen.h"
extern bool g_MpTrackSwitchDue; // mplayer.c: a new map picks a new track
#endif

/**
 * Perfect Random Gauntlet.
 *
 * Perfect Random missions back to back. Each is an ordinary Perfect
 * Random mission (the roll, the objectives, the reinforcement waves) - what the
 * gauntlet adds is the order and a difficulty ramp that is read from here by
 * the code that already owns each thing:
 *
 *   - wave size: modGetRandomSpawnCount() adds modCareerExtraWaveGuards()
 *   - wave rate: modalarm.c's modAlarmGetInterval60() uses modCareerSpawnPercent()
 *   - accuracy:  chraction.c's chrs shooting use modCareerAccuracyScale()
 *   - damage:    chraction.c's enemy-hits-player uses modCareerPlayerDamageScale()
 *
 * The mission is completed by modrandom.c's usual objective check, which asks
 * modCareerOnMissionComplete() before it ends the stage. Any other way the
 * stage can end (death, Abort Mission) goes through mainEndStage(), which calls
 * modCareerOnStageEnded() - the gauntlet is lost there.
 */

s32 g_ModCareerLength = MODCAREER_UNLIMITED; // kept for pd.ini; the Gauntlet is always unlimited now
s32 g_ModCareerBest;
s32 g_ModCareerHideUnfunMaps = 1;
char g_ModCareerOff[1536] = "";
s32 g_ModCareerEventsOff = 0;

// Alien War (6) is not in the list: it is a performance test, off unless the
// Debug menu's "Add Alien War (performance)" is on.
static const s32 g_ModCareerEventKinds[MODCAREER_NUMEVENTS] = { 1, 3, 4, 5, 7, 8, 9, 10 };
s32 g_ModCareerDebugAlienWar = 0;
s32 g_ModCareerDebugAllGrenades = 0; // Debug: every enemy is a grenade thrower
s32 g_ModCareerDebugStart9 = 0; // Debug: start at mission 9
s32 g_ModCareerDebugStart20 = 0; // Debug: start at mission 20
static bool g_ModCareerDebugStarted; // this run began as a debug "mission 9" start: no high score
static bool g_ModCareerStartOption;  // ...but only by the Starting Mission option: achievements still count

/**
 * Achievements (the Achievements page). Earned in Gauntlet missions only, and
 * never in a run that began as a debug "mission 9 / 20" start. The level kept
 * is the highest difficulty (modGetRunDifficulty) the achievement was earned
 * on: 1 Agent, 2 Special Agent, 3 Perfect Agent. Saved in pd.ini.
 */
#define MODACHV_PACIFIST_MISSION 9 // Pacifist counts from this mission on
#define MODACHV_BANDIT_CIVS      5 // civilians killed in one mission
#define MODACHV_AIM_MINSHOTS     1 // Perfect Aim needs at least this many shots fired

// The intermission shows the mission just cleared on its own: the run's
// totals now minus the totals when that mission began.
struct modcareerrunstats {
	s32 kills, civs, knockouts, friendlies;
	s32 region[7];
	s32 weaponkills[MODCAREER_KILLSLOTS];
	s32 knifeheads, psychosis, friendkills, explosions;
};

/** Achievements of the mission just played: each one unlocks a boon for the next. */
enum { ACH_CIVS, ACH_BUDDY, ACH_SURRENDER, ACH_COUNT };

/**
 * What is a player's own in a Gauntlet: the boons, what earns them, and the
 * stats. (The mission, the ramp and the modifiers are everyone's.) The names the
 * code uses, g_ModCareerBoonPick and so on, are those of the player it is running
 * for: modCareerMe().
 */
static struct modcareerplayer {
	s32 PermOwed; // permanent picks still to offer, one after the other
	s32 BoonPick; // pool entry taken for this mission, -1 for none
	s32 Offers[MODCAREER_NUM_OFFERS]; // the pool entries on offer
	char OfferLabels[MODCAREER_NUM_OFFERS][48];
	s32 NumOffers;
	bool BoonPending;
	bool BoonApplied;
	bool BriefDone; // the enemy briefing has been confirmed for this mission
	bool CloakReward;
	bool MineLayerHit; // 3 kills with one grenade this mission
	bool MineLayerOffer; // ...earned last mission: offered now
	s32 AlienReward; // bits: 1 Maian backup, 2 Skedar swarm, offered on next map
	bool BlondReward; // Mr Blonde killed in his revenge: a Devastator is offered on next map
	s32 StatRegion[7]; // by SHOTREGION: shots fired (TOTAL) and where the hits landed
	s32 StatWeaponKills[MODCAREER_KILLSLOTS]; // enemies the player killed, by weapon (and sentry type)
	bool Perm[MODCAREER_PERM_COUNT]; // the permanent boons owned this run
	s32 StatKnifeHeads; // combat knife hits to the head
	s32 StatPsychosis; // enemies sent psychotic by the player
	s32 StatExplosions; // the player's kills made by explosions
	s32 StatFriendKills; // enemies killed by friendlies (allies, not the player)
	s32 MostKills; // most kills in one map
	char MostKillsName[48];
	s32 KillBase; // kills at the start of the map being played
	struct modcareerrunstats Base; // the totals when the mission being played began
	struct modcareerrunstats Last; // the mission just cleared
	bool IntermissionPending;
	bool Hurt[ACH_COUNT]; // broken during the mission being played
	bool Earned[ACH_COUNT]; // earned in the mission before: what the boon pick is built from
	u8 ShotSurrender[1024]; // by chrnum: hit by the player while surrendering
	bool PermNew[MODCAREER_PERM_COUNT]; // taken at the start of this mission
	s32 PermOffers[MODCAREER_PERM_COUNT];
	s32 NumPermOffers;
	bool PermPending;
	s32 Charges[2];
	s32 PocketSentries;
	f32 CarryShield; // shield kept from the last mission
	s32 StatKills;
	s32 StatCivs;
	s32 StatKnockouts;
	s32 StatFriendlies;
	s32 StatShots;
	s32 StatHits;
} g_ModCareerPlayers[MAX_PLAYERS];

static s32 g_ModCareerFor = -1; // working for this player whoever's turn it is, -1 for no one

s32 modCareerMe(void)
{
	if (g_ModCareerFor >= 0) {
		return g_ModCareerFor;
	}

	return modCoopIsOn() && g_Vars.currentplayernum >= 0 && g_Vars.currentplayernum < MAX_PLAYERS ? g_Vars.currentplayernum : 0;
}

/** Work for one player until this is called again with what it returns. */
s32 modCareerActAs(s32 playernum)
{
	const s32 prev = g_ModCareerFor;

	g_ModCareerFor = playernum >= MAX_PLAYERS ? -1 : playernum;

	return prev;
}

/** The same, for the player whose chr this is. */
static s32 modCareerActAsProp(struct prop *prop)
{
	return modCareerActAs(modCoopIsOn() && prop && prop->type == PROPTYPE_PLAYER ? playermgrGetPlayerNumByProp(prop) : g_ModCareerFor);
}

// the block that follows, once for every player there may be
#define MODCAREER_EACH for (s32 each = 0, eachprev = modCareerActAs(0); each < MAX_PLAYERS || (modCareerActAs(eachprev), false); modCareerActAs(++each))

#define g_ModCareerPermOwed (g_ModCareerPlayers[modCareerMe()].PermOwed)
#define g_ModCareerBoonPick (g_ModCareerPlayers[modCareerMe()].BoonPick)
#define g_ModCareerOffers (g_ModCareerPlayers[modCareerMe()].Offers)
#define g_ModCareerOfferLabels (g_ModCareerPlayers[modCareerMe()].OfferLabels)
#define g_ModCareerNumOffers (g_ModCareerPlayers[modCareerMe()].NumOffers)
#define g_ModCareerBoonPending (g_ModCareerPlayers[modCareerMe()].BoonPending)
#define g_ModCareerBoonApplied (g_ModCareerPlayers[modCareerMe()].BoonApplied)
#define g_ModCareerBriefDone (g_ModCareerPlayers[modCareerMe()].BriefDone)
#define g_ModCareerCloakReward (g_ModCareerPlayers[modCareerMe()].CloakReward)
#define g_ModCareerMineLayerHit (g_ModCareerPlayers[modCareerMe()].MineLayerHit)
#define g_ModCareerMineLayerOffer (g_ModCareerPlayers[modCareerMe()].MineLayerOffer)
#define g_ModCareerAlienReward (g_ModCareerPlayers[modCareerMe()].AlienReward)
#define g_ModCareerBlondReward (g_ModCareerPlayers[modCareerMe()].BlondReward)
#define g_ModCareerStatRegion (g_ModCareerPlayers[modCareerMe()].StatRegion)
#define g_ModCareerStatWeaponKills (g_ModCareerPlayers[modCareerMe()].StatWeaponKills)
#define g_ModCareerPerm (g_ModCareerPlayers[modCareerMe()].Perm)
#define g_ModCareerStatKnifeHeads (g_ModCareerPlayers[modCareerMe()].StatKnifeHeads)
#define g_ModCareerStatPsychosis (g_ModCareerPlayers[modCareerMe()].StatPsychosis)
#define g_ModCareerStatExplosions (g_ModCareerPlayers[modCareerMe()].StatExplosions)
#define g_ModCareerStatFriendKills (g_ModCareerPlayers[modCareerMe()].StatFriendKills)
#define g_ModCareerMostKills (g_ModCareerPlayers[modCareerMe()].MostKills)
#define g_ModCareerMostKillsName (g_ModCareerPlayers[modCareerMe()].MostKillsName)
#define g_ModCareerKillBase (g_ModCareerPlayers[modCareerMe()].KillBase)
#define g_ModCareerBase (g_ModCareerPlayers[modCareerMe()].Base)
#define g_ModCareerLast (g_ModCareerPlayers[modCareerMe()].Last)
#define g_ModCareerIntermissionPending (g_ModCareerPlayers[modCareerMe()].IntermissionPending)
#define g_ModCareerHurt (g_ModCareerPlayers[modCareerMe()].Hurt)
#define g_ModCareerEarned (g_ModCareerPlayers[modCareerMe()].Earned)
#define g_ModCareerShotSurrender (g_ModCareerPlayers[modCareerMe()].ShotSurrender)
#define g_ModCareerPermNew (g_ModCareerPlayers[modCareerMe()].PermNew)
#define g_ModCareerPermOffers (g_ModCareerPlayers[modCareerMe()].PermOffers)
#define g_ModCareerNumPermOffers (g_ModCareerPlayers[modCareerMe()].NumPermOffers)
#define g_ModCareerPermPending (g_ModCareerPlayers[modCareerMe()].PermPending)
#define g_ModCareerCharges (g_ModCareerPlayers[modCareerMe()].Charges)
#define g_ModCareerPocketSentries (g_ModCareerPlayers[modCareerMe()].PocketSentries)
#define g_ModCareerCarryShield (g_ModCareerPlayers[modCareerMe()].CarryShield)
#define g_ModCareerStatKills (g_ModCareerPlayers[modCareerMe()].StatKills)
#define g_ModCareerStatCivs (g_ModCareerPlayers[modCareerMe()].StatCivs)
#define g_ModCareerStatKnockouts (g_ModCareerPlayers[modCareerMe()].StatKnockouts)
#define g_ModCareerStatFriendlies (g_ModCareerPlayers[modCareerMe()].StatFriendlies)
#define g_ModCareerStatShots (g_ModCareerPlayers[modCareerMe()].StatShots)
#define g_ModCareerStatHits (g_ModCareerPlayers[modCareerMe()].StatHits)

static s32 g_ModCareerMission; // (tentative definition: the gauntlet state below uses the same one)
s32 g_ModAchvLevel[MODACHV_COUNT];
s32 g_ModAchvLevelCoop[MODACHV_COUNT]; // co-op's own set: earned together, kept apart from solo's
s32 g_ModCareerBestCoop;                // and its own best score
static const struct { const char *name; const char *desc; } g_ModAchvInfo[MODACHV_COUNT] = {
	{ "Pacifist", "Beat a gauntlet mission 9+ without killing anyone besides objectives." },
	{ "Green star agent", "Beat a gauntlet mission without missing a shot." },
	{ "Bandit", "Kill 5 or more civs in one mission." },
	{ "Accidents will happen...", "Kill a pacify target, and finish the mission." },
	{ "Proved your worth", "Complete mission 10." },
	{ "Perfect Gauntlet", "Play a gauntlet game that sees every map. (Make sure all default maps are active)" },
	{ "Gauntlet Enjoyer", "Complete mission 18." },
	{ "Gauntlet Master", "Complete mission 25." },
};
#define MODACHV_WORTH_MISSION 10
#define MODACHV_ENJOYER_MISSION 18
#define MODACHV_MASTER_MISSION 25
s32 g_ModCareerStartMission = 0;
static s32 g_ModAchvNew[MODACHV_COUNT]; // earned (or upgraded) since the last mission began: the intermission lists them
static s32 g_ModAchvRun[MODACHV_COUNT]; // earned (or upgraded) in the whole run: each gets a popup when the run ends
static s32 g_ModAchvRunCursor;          // the next one of those to show

/** Solo's achievements or co-op's own, whichever the menu open or the Gauntlet starting is about. */
s32 *modAchvLevels(void)
{
	return modCoopIsOn() || g_ModCoopPlayers > 1 ? g_ModAchvLevelCoop : g_ModAchvLevel;
}

bool modCareerStartMissionUnlocked(void)
{
	return modAchvLevels()[MODACHV_WORTH] > 0;
}

/** The Starting Mission options: Mission 1, 9 (Proved your worth), 15 (Gauntlet Enjoyer), 20 (Gauntlet Master). */
s32 modCareerStartMissionNumber(s32 option)
{
	static const s32 missions[] = { 1, 9, 15, 20 };

	return option >= 0 && option < 4 ? missions[option] : 1;
}

bool modCareerStartOptionUnlocked(s32 option)
{
	switch (option) {
	case 1: return modAchvLevels()[MODACHV_WORTH] > 0;
	case 2: return modAchvLevels()[MODACHV_ENJOYER] > 0;
	case 3: return modAchvLevels()[MODACHV_MASTER] > 0;
	}

	return option == 0;
}
static s32 g_ModAchvMissionKills;    // this mission: the player's kills of anyone who is not an objective
static s32 g_ModAchvMissionCivs;     // this mission: civilians the player killed
static bool g_ModAchvPacifyKilled;   // this mission: the player killed a pacify target

const char *modAchvName(s32 index)
{
	return index >= 0 && index < MODACHV_COUNT ? g_ModAchvInfo[index].name : "";
}

const char *modAchvDescription(s32 index)
{
	return index >= 0 && index < MODACHV_COUNT ? g_ModAchvInfo[index].desc : "";
}

/** Earn an achievement on the run's difficulty; remembered only if it beats the best so far. */
static void modAchvAward(s32 index)
{
	s32 *const levels = modCoopIsOn() ? g_ModAchvLevelCoop : g_ModAchvLevel;
	static const char *const diffname[] = { "", "Agent", "Special Agent", "Perfect Agent" };
	char text[96];
	s32 level;

	if (index < 0 || index >= MODACHV_COUNT || (g_ModCareerDebugStarted && !g_ModCareerStartOption)) {
		return;
	}

	level = modGetRunDifficulty() - DIFF_A + 1;

	if (level < 1) level = 1;
	if (level > 3) level = 3;

	if (level <= levels[index]) {
		return;
	}

	levels[index] = level;
	g_ModAchvNew[index] = level;
	g_ModAchvRun[index] = level;
	snprintf(text, sizeof(text), "Achievement: %s (%s)\n", g_ModAchvInfo[index].name, diffname[level]);
	modCoopMessageAll(text, HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
#ifndef PLATFORM_N64
	configSave(CONFIG_PATH);
#endif
}

static void modAchvStartMission(void)
{
	// (the list for the intermission is cleared by modAchvClearNew, when the next mission begins)
	g_ModAchvMissionKills = 0;
	g_ModAchvMissionCivs = 0;
	g_ModAchvPacifyKilled = false;
}

static void modAchvClearNew(void)
{
	memset(g_ModAchvNew, 0, sizeof(g_ModAchvNew));
}

/** The run's end: start the popups over, one for each achievement the run unlocked. */
void modAchvRunBegin(void)
{
	g_ModAchvRunCursor = 0;
}

/**
 * The next unlocked achievement's popup text (a title and four rows, an empty row is hidden).
 * False when every one has been shown.
 */
bool modAchvRunNext(char lines[][MODCAREER_SUMMARY_LINELEN], char *title, size_t titlesize)
{
	static const char *const diffname[] = { "", "Agent", "Special Agent", "Perfect Agent" };
	static const char *const medal[] = { "", "Bronze", "Silver", "Gold" };

	for (s32 a = g_ModAchvRunCursor; a < MODACHV_COUNT; a++) {
		if (g_ModAchvRun[a] > 0) {
			const s32 level = g_ModAchvRun[a] > 3 ? 3 : g_ModAchvRun[a];
			const char *desc = g_ModAchvInfo[a].desc;
			s32 cut = (s32)strlen(desc);

			g_ModAchvRunCursor = a + 1;
			snprintf(title, titlesize, "Achievement Unlocked");
			snprintf(lines[0], MODCAREER_SUMMARY_LINELEN, "%s\n", g_ModAchvInfo[a].name);
			snprintf(lines[1], MODCAREER_SUMMARY_LINELEN, "%s medal - %s\n", medal[level], diffname[level]);

			// the requirement, on two rows at most
			if (cut > 46) {
				cut = 46;
				while (cut > 0 && desc[cut] != ' ') {
					cut--;
				}
				if (cut == 0) {
					cut = 46;
				}
			}

			snprintf(lines[2], MODCAREER_SUMMARY_LINELEN, "%.*s\n", cut, desc);

			if (desc[cut] != '\0') {
				snprintf(lines[3], MODCAREER_SUMMARY_LINELEN, "%.46s\n", desc + cut + (desc[cut] == ' ' ? 1 : 0));
			} else {
				lines[3][0] = '\0';
			}

			return true;
		}
	}

	return false;
}

/** A mission was cleared (call before its per-mission counters are banked and reset). */
static void modAchvMissionCleared(void)
{
	s32 shots = 0;
	s32 hits = 0;
	s32 i;
	s32 p;

	// (co-op: everyone's shots together)
	for (p = 0; p < PLAYERCOUNT(); p++) {
		const struct playerstats *stats = &g_Vars.playerstats[p];

		shots += stats->shotcount[SHOTREGION_TOTAL];

		for (i = SHOTREGION_HEAD; i <= SHOTREGION_OBJECT; i++) {
			hits += stats->shotcount[i];
		}
	}

	if (g_ModCareerMission + 1 >= MODACHV_PACIFIST_MISSION && g_ModAchvMissionKills == 0) {
		modAchvAward(MODACHV_PACIFIST);
	}

	// every shot fired found something to hit (the stats count one hit per shot)
	if (shots >= MODACHV_AIM_MINSHOTS && hits >= shots) {
		modAchvAward(MODACHV_PERFECTAIM);
	}

	if (g_ModAchvPacifyKilled) {
		modAchvAward(MODACHV_ACCIDENTS);
	}

	if (g_ModCareerMission + 1 >= MODACHV_WORTH_MISSION) {
		modAchvAward(MODACHV_WORTH);
	}

	if (g_ModCareerMission + 1 >= MODACHV_ENJOYER_MISSION) {
		modAchvAward(MODACHV_ENJOYER);
	}

	if (g_ModCareerMission + 1 >= MODACHV_MASTER_MISSION) {
		modAchvAward(MODACHV_MASTER);
	}

	modAchvStartMission();
}

s32 modCareerEventKind(s32 index)
{
	return index >= 0 && index < MODCAREER_NUMEVENTS ? g_ModCareerEventKinds[index] : 0;
}

const char *modCareerEventName(s32 index)
{
	const char *name = modRandomEventName(modCareerEventKind(index));
	return name ? name : "Event";
}

bool modCareerEventAllowed(s32 kind)
{
	// Event 2 was Simulant Deathmatch. Keep its saved-settings bit reserved so
	// existing pd.ini event selections retain their meaning.
	if (kind == 6) {
		return g_ModCareerDebugAlienWar != 0; // Alien War: debug option only
	}

	return kind >= 1 && kind <= 10 && kind != 2 && (g_ModCareerEventsOff & (1 << (kind - 1))) == 0;
}
s32 g_ModCareerStepGuards = 1;
s32 g_ModCareerStepSpawn = 25;
s32 g_ModCareerStepAccuracy = 40;
s32 g_ModCareerStepDamage = 20; // unused: damage is no longer ramped
s32 g_ModCareerStepAkimbo = 10;  // % more guards dual wielding, per mission
s32 g_ModCareerStepRespawn = 25;
s32 g_ModCareerStartPreset = 2; // Perfect Agent preserves today's opening
s32 g_ModCareerStartGuards = 0;
s32 g_ModCareerStartAccuracy = 1;
s32 g_ModCareerStartAkimbo = 0;
s32 g_ModCareerStartRespawn = 0;

static bool g_ModCareerOn;
static s32 g_ModCareerMission;

// Each mission after the first makes the enemy one step worse in exactly one
// way, taken in turn (round robin); the levels add up over the gauntlet.
enum { RAMP_GUARDS, RAMP_ACCURACY, RAMP_AKIMBO, RAMP_RESPAWN, RAMP_COUNT };
static s32 g_ModCareerLevel[RAMP_COUNT];
static s32 g_ModCareerInitialRespawnChance;
static const char *g_ModCareerRampText[RAMP_COUNT] = {
	"Bigger reinforcement waves",
	"Enemies shoot more accurately",
	"More enemies dual wield",
	"Higher enemy respawn chance",
};
static const char *g_ModCareerAnnounce = NULL;
static s32 g_ModCareerLastRamp = -1;

static void modCareerRollRamp(void)
{
	if (g_ModCareerMission <= 0) {
		// the first mission always carries an accuracy buff
		g_ModCareerLastRamp = RAMP_ACCURACY;
		g_ModCareerLevel[RAMP_ACCURACY]++;
		g_ModCareerAnnounce = g_ModCareerRampText[RAMP_ACCURACY];
		return;
	}

	{
		// round robin: the next stat after the last one raised (the order is
		// the RAMP_ enum: guards, accuracy, akimbo, respawn)
		s32 which = (g_ModCareerLastRamp + 1) % RAMP_COUNT;

		if (g_ModCareerLastRamp < 0) {
			which = RAMP_GUARDS;
		}

		g_ModCareerLastRamp = which; // this turn of the cycle, whatever it is spent on

		// the respawn chance is as high as it goes: the turn goes to the hunters instead
		if (which == RAMP_RESPAWN && modCareerRespawnChance() >= 100) {
			which = RAMP_GUARDS;
		}

		g_ModCareerLevel[which]++;
		g_ModCareerAnnounce = g_ModCareerRampText[which];
		sysLogPrintf(LOG_NOTE, "gauntlet: mission %d ramps stat %d to level %d", g_ModCareerMission + 1, which, g_ModCareerLevel[which]);
	}
}
static s32 g_ModCareerUsed[MODCAREER_MAXPOOL];
static s32 g_ModCareerNumUsed;
static char g_ModCareerStatus[96] = "";

// Boons picked so far, whether one is still owed for the mission just loaded,
// and whether this mission's have been handed out yet.
#ifndef PLATFORM_N64
static char g_ModCareerMapName[48];
static u32 g_ModCareerMapNameStart60;
#endif
static s16 g_ModCareerGrenadePending;  // the id an explosion made now gets
static s16 g_ModCareerGrenadeCurrent;  // whose explosion is dealing damage now
static s32 g_ModCareerGrenadeNext;
static struct { s16 id; s16 kills; } g_ModCareerGrenadeTally[8];
static s32 g_ModCareerGrenadeTallyPos;

void modCareerGrenadeExploding(bool on)
{
	if (on && g_ModCareerOn) {
		g_ModCareerGrenadeNext = g_ModCareerGrenadeNext >= 30000 ? 1 : g_ModCareerGrenadeNext + 1;
		g_ModCareerGrenadePending = g_ModCareerGrenadeNext;
	} else {
		g_ModCareerGrenadePending = 0;
	}
}

s16 modCareerGrenadeTag(void)
{
	return g_ModCareerGrenadePending;
}

void modCareerGrenadeSource(s16 id)
{
	g_ModCareerGrenadeCurrent = id;
}

void modCareerBriefAck(void)
{
	g_ModCareerBriefDone = true;
}

// Every third mission the gauntlet adds a permanent modifier, drawn from this
// list without repeats; they stay for the rest of the run.
#define MODCAREER_GRENADIER_PERCENT 10 // share of guards that may throw grenades (the Grenadiers modifier)
enum { MOD_OBJECTIVE_SHIELD, MOD_SHIELDED, MOD_GRENADIERS, MOD_OBJECTIVE_AKIMBO, MOD_COUNT };
static const char *g_ModCareerModNames[MOD_COUNT] = {
	"Objective shields", "Shielded enemies", "10% grenadiers", "Objective akimbo",
};
static const char *g_ModCareerModAnnounce[MOD_COUNT] = {
	"Objective gets shields", "Some enemies get shields",
	"10% of enemies throw grenades", "Objectives dual wield",
};
static bool g_ModCareerModOn[MOD_COUNT];
static const char *g_ModCareerModNew;

static void modCareerResetMods(void)
{
	memset(g_ModCareerModOn, 0, sizeof(g_ModCareerModOn));
	g_ModCareerModNew = NULL;
}

static void modCareerRollMod(void)
{
	s32 left[MOD_COUNT];
	s32 n = 0;
	s32 i;

	for (i = 0; i < MOD_COUNT; i++) {
		if (!g_ModCareerModOn[i]) {
			left[n++] = i;
		}
	}

	if (n > 0) {
		const s32 pick = left[rngRandom() % n];

		g_ModCareerModOn[pick] = true;
		g_ModCareerModNew = g_ModCareerModAnnounce[pick];
		sysLogPrintf(LOG_NOTE, "gauntlet: mission %d adds modifier %d", g_ModCareerMission + 1, pick);
	}
}

bool modCareerObjectiveAkimbo(void)
{
	return g_ModCareerOn && g_ModCareerModOn[MOD_OBJECTIVE_AKIMBO];
}

bool modCareerObjectiveShield(void)
{
	return g_ModCareerOn && g_ModCareerModOn[MOD_OBJECTIVE_SHIELD];
}

void modCareerModsText(char *buf, size_t size)
{
	size_t used;
	s32 count = 0;
	s32 i;

	snprintf(buf, size, "Modifiers:");

	for (i = 0; i < MOD_COUNT; i++) {
		if (g_ModCareerModOn[i]) {
			used = strlen(buf);
			snprintf(buf + used, size - used, "%s %s", count ? "," : "", g_ModCareerModNames[i]);
			count++;
		}
	}

	if (count == 0) {
		snprintf(buf, size, "Modifiers: none yet");
	}
}

extern struct prop *chrGiveWeaponWithAutoModel(struct chrdata *chr, s32 weaponnum, u32 flags);

#define MODCAREER_MAXMEMO 512
static struct { s32 chrnum; void *model; bool grenadier; } g_ModCareerMemo[MODCAREER_MAXMEMO];

static bool modCareerPercent(s32 chrnum, u32 salt, u32 pct)
{
	u32 h = ((u32)chrnum + salt) * 2654435761u;

	h ^= h >> 15;
	h *= 2246822519u;

	return ((h >> 8) % 100) < pct;
}

/**
 * The modifiers on the enemies already in the level. Each enemy is looked at
 * once (by chr number and model, as a slot is reused), and which of them are
 * picked is by number, so a given enemy is the same in every run of a seed.
 */
void modCareerTickMods(void)
{
	struct player *player = modCoopLead();
	s32 i;

	if (!g_ModCareerOn || !player || !player->prop || g_Vars.currentplayer != player || modCoopIsPaused()
			|| (!g_ModCareerModOn[MOD_SHIELDED] && !modCareerAkimboChance() && !g_ModCareerModOn[MOD_GRENADIERS]
				&& !g_ModCareerDebugAllGrenades)) {
		return;
	}

	for (i = 0; i < g_NumChrSlots && i < MODCAREER_MAXMEMO; i++) {
		struct chrdata *chr = &g_ChrSlots[i];

		if (chr->chrnum < 0 || !chr->prop || !chr->model || chr->prop->type != PROPTYPE_CHR
				|| chr == player->prop->chr || chr->race != RACE_HUMAN || chrIsDead(chr)
				|| (chr->team & (TEAM_ALLY | TEAM_NONCOMBAT | TEAM_00 | 0x6c)) // 0x6c: the special events' teams
				|| modRandomIsObjectiveChr(chr->chrnum)) {
			continue;
		}

		if (g_ModCareerMemo[i].chrnum == chr->chrnum && g_ModCareerMemo[i].model == chr->model) {
			continue;
		}

		// dual wielding needs the gun in the hand first
		if (modCareerAkimboChance() && !chr->weapons_held[HAND_RIGHT]) {
			continue;
		}

		// Mr Blonde's Revenge: the event's own Blonde has his one rocket launcher, never a pair
		const bool blonde = (chr->hidden2 & CHRH2FLAG_BLONDREVENGE) != 0;

		g_ModCareerMemo[i].chrnum = chr->chrnum;
		g_ModCareerMemo[i].model = chr->model;
		g_ModCareerMemo[i].grenadier = false;

		if (g_ModCareerModOn[MOD_SHIELDED] && modCareerPercent(chr->chrnum, 0x1111, 5)) {
			chrSetShield(chr, 4.0f);
		}

		if (g_ModCareerDebugAllGrenades
				|| (g_ModCareerModOn[MOD_GRENADIERS] && modCareerPercent(chr->chrnum, 0x2222, MODCAREER_GRENADIER_PERCENT))) {
			chr->flags |= CHRFLAG0_CAN_THROW_GRENADES;
			chr->flags2 |= CHRFLAG1_THROWGRENADEFIRST; // the AI only reaches its throw by this flag or the break-cover one
			g_ModCareerMemo[i].grenadier = true;
		}

		if (!blonde && modCareerAkimboChance() && modCareerPercent(chr->chrnum, 0x3333, modCareerAkimboChance())
				&& !chr->weapons_held[HAND_LEFT]) {
			const s32 gun = chr->weapons_held[HAND_RIGHT]->weapon->weaponnum;

			if (modCanAkimbo(gun)) {
				chrGiveWeaponWithAutoModel(chr, gun, OBJFLAG_WEAPON_LEFTHANDED);
			}
		}
	}
}

// What the whole gauntlet adds up to, for the closing screen. Kept to what the
// player did: kills, civilians, knock outs and friendlies are the player's own.
static s32 g_ModCareerStatMissions;       // missions cleared
// Run totals for the closing screen's detail pages.
s32 g_ModCareerSentryShot = 0;

/** The kill type of the hit being applied: a sentry's own, else the weapon's (0 = none). */
static s32 modCareerKillSlot(void)
{
	const s32 weapon = weaponHost(g_ChrDamageWeapon);

	if (g_ModCareerSentryShot > 0 && g_ModCareerSentryShot < MODCAREER_KILLSLOTS) {
		return g_ModCareerSentryShot;
	}

	return weapon > WEAPON_UNARMED && weapon <= WEAPON_PSYCHOSIS_KNIFE ? weapon : 0;
}
static s32 g_ModCareerLongestTime60;      // longest time spent in one map (60 ticks a second)
static char g_ModCareerLongestName[48];
static u32 g_ModCareerShotgunFrame;       // the frame a shotgun hit was last counted (a blast's pellets count once)
static bool g_ModCareerSummaryPending;
static bool g_ModCareerSummaryWon;

static s32 g_ModCareerLastTime60;
static s32 g_ModCareerTotalTime60;         // every map of the run added up
static s32 g_ModCareerLastNumber;                 // 1-based
static char g_ModCareerLastName[48];
static bool g_ModCareerAdvancePending; // a mission is cleared; its intermission is up (or about to be) and the next map loads after it
static bool modCareerAdvance(void);

static void modCareerResetStats(void)
{
	MODCAREER_EACH {
		memset(&g_ModCareerBase, 0, sizeof(g_ModCareerBase));
		memset(&g_ModCareerLast, 0, sizeof(g_ModCareerLast));
		g_ModCareerIntermissionPending = false;
		g_ModCareerStatKills = g_ModCareerStatCivs = g_ModCareerStatKnockouts = g_ModCareerStatFriendlies = 0;
		g_ModCareerStatShots = g_ModCareerStatHits = 0;
		memset(g_ModCareerStatRegion, 0, sizeof(g_ModCareerStatRegion));
		memset(g_ModCareerStatWeaponKills, 0, sizeof(g_ModCareerStatWeaponKills));
		g_ModCareerStatKnifeHeads = g_ModCareerStatPsychosis = g_ModCareerStatFriendKills = g_ModCareerStatExplosions = 0;
		g_ModCareerMostKills = g_ModCareerKillBase = 0;
		g_ModCareerMostKillsName[0] = '\0';
	}

	g_ModCareerLastTime60 = g_ModCareerLastNumber = g_ModCareerTotalTime60 = 0;
	g_ModCareerLastName[0] = '\0';
	g_ModCareerAdvancePending = false;
	g_ModCareerStatMissions = 0;
	g_ModCareerLongestTime60 = 0;
	g_ModCareerLongestName[0] = '\0';
	g_ModCareerShotgunFrame = 0;
	g_ModCareerSummaryPending = false;
	g_ModCareerSummaryWon = false;
}

/** Achievements of the mission just played: each one unlocks a boon for the next. */
static const char *g_ModCareerAchName[ACH_COUNT] = {
	"No harm to civilians", "No partner killed", "A guard surrendered and none was killed",
};
static bool g_ModCareerSawSurrender;      // a guard (not an objective, not a civilian) gave up this mission

/** A guard surrendered: the Psychosis Gun achievement can only be earned if one ever did. */
void modCareerNoteSurrender(struct chrdata *chr)
{
	if (g_ModCareerOn && chr && chr->team != TEAM_NONCOMBAT && chr->team != TEAM_ALLY && !modRandomIsCivilianChr(chr)) {
		g_ModCareerSawSurrender = true;
	}
}

/**
 * A guard that gave up and then went back to the fight (pulled a sidearm, or
 * rushed the player with its fists) is a fighting enemy again, not a
 * surrendering one: the lost-gun AI can do either after a surrender roll.
 */
static bool modCareerChrFightingBack(const struct chrdata *chr)
{
	return chr->actiontype == ACT_ATTACK || chr->actiontype == ACT_ATTACKWALK
		|| chr->actiontype == ACT_ATTACKROLL || chr->actiontype == ACT_ATTACKAMOUNT
		|| chr->actiontype == ACT_PUNCH;
}

static void modCareerNoteDeath(struct chrdata *chr, s32 aplayernum)
{
	if (!g_ModCareerOn || !chr) {
		return;
	}

	if (aplayernum < 0) {
		// Not the player's kill: an enemy a friendly (an ally of the player) brought down
		if (chr->lastattacker && chr->lastattacker->team == TEAM_ALLY
				&& chr->team != TEAM_ALLY && chr->team != TEAM_NONCOMBAT && !modRandomIsCivilianChr(chr)) {
			MODCAREER_EACH {
				g_ModCareerStatFriendKills++; // (friends are everyone's)
			}
		}

		return;
	}

	// Vampire Knives: a kill with the combat knife, thrown or slashed
	if (g_ModCareerPerm[MODCAREER_PERM_VAMPIRE] && !g_ChrDamageExplosion && g_ModCareerSentryShot == 0
			&& weaponHost(g_ChrDamageWeapon) == WEAPON_COMBATKNIFE && aplayernum < PLAYERCOUNT()
			&& g_Vars.players[aplayernum] && g_Vars.players[aplayernum]->prop && !g_Vars.players[aplayernum]->isdead) {
		const s32 prevplayernum = g_Vars.currentplayernum;

		setCurrentPlayerNum(aplayernum);
		playerAddBonusShield(MODCAREER_VAMPIRE_SHIELD);
		setCurrentPlayerNum(prevplayernum);
	}

	if (chr->chrnum >= 0 && g_ModCareerShotSurrender[chr->chrnum & 1023]
			&& !modCareerChrFightingBack(chr)
			&& chr->team != TEAM_NONCOMBAT && chr->team != TEAM_ALLY && !modRandomIsCivilianChr(chr)) {
		g_ModCareerHurt[ACH_SURRENDER] = true;
	}

	// Achievements: Pacifist (anyone but an objective), Accidents (a pacify target)
	if (!modRandomIsObjectiveChr(chr->chrnum)) {
		g_ModAchvMissionKills++;
	}

	if (modRandomIsPacifyTargetChr(chr->chrnum) && !g_ChrDamageNpcGrenade) {
		g_ModAchvPacifyKilled = true;
	}

	if (g_ChrDamageMine && (chr->team == TEAM_NONCOMBAT || chr->team == TEAM_ALLY || modRandomIsCivilianChr(chr))) {
		// a civilian or partner caught in the player's proximity mine: no
		// achievement lost, no civ/friendly count, and no civ grenade; it is
		// still one of the player's explosive kills
		g_ModCareerStatKills++;
		g_ModCareerStatExplosions++;

		{
			const s32 killslot = modCareerKillSlot();

			if (killslot > 0) {
				g_ModCareerStatWeaponKills[killslot]++;
			}
		}
	} else if (chr->team == TEAM_NONCOMBAT || modRandomIsCivilianChr(chr)) {
		g_ModCareerHurt[ACH_CIVS] = true; // killed, however it was done
		g_ModCareerStatCivs++;

		if (++g_ModAchvMissionCivs >= MODACHV_BANDIT_CIVS) {
			modAchvAward(MODACHV_BANDIT);
		}

		// Every civilian the player kills gives a grenade (up to the most they can hold)
		{
			const s32 ammo = bgunGetAmmoTypeForWeapon(WEAPON_GRENADE, FUNC_PRIMARY);
			const s32 held = bgunGetAmmoCount(ammo);

			if (held < bgunGetCapacityByAmmotype(ammo)) {
				invGiveSingleWeapon(WEAPON_GRENADE);
				bgunSetAmmoQuantity(ammo, held + 1);
			}
		}
	} else if (chr->team == TEAM_ALLY) {
		g_ModCareerStatFriendlies++;
		// a partner killed: no Friend Phone next mission. A psychosis'd enemy
		// fighting for the player is not a partner.
		if (!(chr->hidden & CHRHFLAG_PSYCHOSISED)) {
			g_ModCareerHurt[ACH_BUDDY] = true;
		}
	} else {
		g_ModCareerStatKills++;

		if (g_ChrDamageExplosion) {
			g_ModCareerStatExplosions++;
		}

		{
			// the weapon of the hit that killed it
			const s32 killslot = modCareerKillSlot();

			if (killslot > 0) {
				g_ModCareerStatWeaponKills[killslot]++;
			}
		}

		if (g_ModCareerGrenadeCurrent > 0) {
			s32 slot = -1;

			for (s32 i = 0; i < 8; i++) {
				if (g_ModCareerGrenadeTally[i].id == g_ModCareerGrenadeCurrent) {
					slot = i;
				}
			}

			if (slot < 0) {
				slot = g_ModCareerGrenadeTallyPos++ % 8;
				g_ModCareerGrenadeTally[slot].id = g_ModCareerGrenadeCurrent;
				g_ModCareerGrenadeTally[slot].kills = 0;
			}

			if (++g_ModCareerGrenadeTally[slot].kills >= 3 && !g_ModCareerMineLayerHit) {
				g_ModCareerMineLayerHit = true;
				hudmsgCreateWithFlags("3 kills with one grenade: Mine Layer next mission\n", HUDMSGTYPE_DEFAULT,
						HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
			}
		}
	}
}

/** A death on the books. What it gives (a grenade, a message) goes to the player who caused it. */
void modCareerRecordDeath(struct chrdata *chr, s32 aplayernum)
{
	const s32 prevplayernum = g_Vars.currentplayernum;
	const bool other = modCoopIsOn() && modCoopIsPlayerNum(aplayernum) && aplayernum != prevplayernum;

	if (other) {
		setCurrentPlayerNum(aplayernum);
	}

	modCareerNoteDeath(chr, aplayernum);

	if (other) {
		setCurrentPlayerNum(prevplayernum);
	}
}

void modCareerRecordKnockout(struct chrdata *chr)
{
	struct prop *attacker = chr && chr->lastattacker ? chr->lastattacker->prop : NULL;
	const s32 prev = modCareerActAsProp(attacker);

	// (an NPC's knockout is no player's)
	if (g_ModCareerOn && attacker && attacker->type == PROPTYPE_PLAYER && chr->team != TEAM_ALLY && chr->team != TEAM_NONCOMBAT) {
		g_ModCareerStatKnockouts++;
	}

	modCareerActAs(prev);
}

/** The mission just played, added to the totals (its own counters reset with the next stage). */
static void modCareerBankShots(void)
{
	const struct playerstats *stats = &g_Vars.playerstats[modCareerMe()];
	s32 hits = 0;
	s32 i;

	for (i = SHOTREGION_HEAD; i <= SHOTREGION_OBJECT; i++) {
		hits += stats->shotcount[i];
	}

	g_ModCareerStatShots += stats->shotcount[SHOTREGION_TOTAL];
	g_ModCareerStatHits += hits;

	for (i = 0; i < 7; i++) {
		g_ModCareerStatRegion[i] += stats->shotcount[i];
	}
}

/** The mission just played: its time and kills against the run's records (call before the next map is chosen). */
static void modCareerBankMap(void)
{
	const s32 time60 = g_Vars.currentplayer ? playerGetMissionTime() : 0;

	g_ModCareerLastTime60 = time60;
	g_ModCareerTotalTime60 += time60;
	snprintf(g_ModCareerLastName, sizeof(g_ModCareerLastName), "%s", g_ModCareerMapName);

	if (time60 > g_ModCareerLongestTime60) {
		g_ModCareerLongestTime60 = time60;
		snprintf(g_ModCareerLongestName, sizeof(g_ModCareerLongestName), "%s", g_ModCareerMapName);
	}

	MODCAREER_EACH {
		const s32 kills = g_ModCareerStatKills - g_ModCareerKillBase;

		g_ModCareerKillBase = g_ModCareerStatKills;

		if (kills > g_ModCareerMostKills) {
			g_ModCareerMostKills = kills;
			snprintf(g_ModCareerMostKillsName, sizeof(g_ModCareerMostKillsName), "%s", g_ModCareerMapName);
		}
	}
}

static void modCareerTakeStats(struct modcareerrunstats *out)
{
	out->kills = g_ModCareerStatKills;
	out->civs = g_ModCareerStatCivs;
	out->knockouts = g_ModCareerStatKnockouts;
	out->friendlies = g_ModCareerStatFriendlies;
	memcpy(out->region, g_ModCareerStatRegion, sizeof(out->region));
	memcpy(out->weaponkills, g_ModCareerStatWeaponKills, sizeof(out->weaponkills));
	out->knifeheads = g_ModCareerStatKnifeHeads;
	out->psychosis = g_ModCareerStatPsychosis;
	out->friendkills = g_ModCareerStatFriendKills;
	out->explosions = g_ModCareerStatExplosions;
}

/** A mission was just cleared (after its shots and map are banked): work out what it alone came to and queue the intermission. */
static void modCareerBankIntermission(s32 each)
{
	struct modcareerrunstats now;
	s32 i;

	modCareerTakeStats(&now);

	g_ModCareerLast.kills = now.kills - g_ModCareerBase.kills;
	g_ModCareerLast.civs = now.civs - g_ModCareerBase.civs;
	g_ModCareerLast.knockouts = now.knockouts - g_ModCareerBase.knockouts;
	g_ModCareerLast.friendlies = now.friendlies - g_ModCareerBase.friendlies;
	g_ModCareerLast.knifeheads = now.knifeheads - g_ModCareerBase.knifeheads;
	g_ModCareerLast.psychosis = now.psychosis - g_ModCareerBase.psychosis;
	g_ModCareerLast.friendkills = now.friendkills - g_ModCareerBase.friendkills;
	g_ModCareerLast.explosions = now.explosions - g_ModCareerBase.explosions;

	for (i = 0; i < 7; i++) {
		g_ModCareerLast.region[i] = now.region[i] - g_ModCareerBase.region[i];
	}

	for (i = 0; i < MODCAREER_KILLSLOTS; i++) {
		g_ModCareerLast.weaponkills[i] = now.weaponkills[i] - g_ModCareerBase.weaponkills[i];
	}

	g_ModCareerBase = now;
	g_ModCareerLastNumber = g_ModCareerMission + 1;
	g_ModCareerIntermissionPending = each < PLAYERCOUNT();
}

bool modCareerIntermissionPending(void)
{
	return g_ModCareerOn && g_ModCareerIntermissionPending;
}

void modCareerIntermissionAck(void)
{
	g_ModCareerIntermissionPending = false;
}

/** The player's weapon hit an NPC. Melee and shots that do not count in the shot totals are left out. */
void modCareerRecordWeaponHit(struct chrdata *chr, struct gset *gset, struct prop *aprop, s32 hitpart)
{
	s32 weaponnum;

	if (!g_ModCareerOn || !chr || !gset || !aprop || aprop->type != PROPTYPE_PLAYER || hitpart == 0) {
		return;
	}

	weaponnum = weaponHost(gset->weaponnum);

	if (weaponnum <= WEAPON_UNARMED || weaponnum > WEAPON_PSYCHOSIS_KNIFE
			|| weaponHasFlag(weaponnum, WEAPONFLAG_DONTCOUNTSHOTS)) {
		return;
	}

	if (weaponnum == WEAPON_COMBATKNIFE && hitpart == HITPART_HEAD) {
		const s32 prev = modCareerActAsProp(aprop);

		g_ModCareerStatKnifeHeads++;
		modCareerActAs(prev);
	}
}

/** The player is sending an NPC psychotic: counts enemies only, once each. */
void modCareerNotePsychosis(struct chrdata *chr, struct prop *aprop)
{
	if (!g_ModCareerOn || !chr || !aprop || aprop->type != PROPTYPE_PLAYER
			|| (chr->hidden & CHRHFLAG_PSYCHOSISED)
			|| chr->team == TEAM_NONCOMBAT || chr->team == TEAM_ALLY || modRandomIsCivilianChr(chr)) {
		return;
	}

	const s32 prev = modCareerActAsProp(aprop);

	g_ModCareerStatPsychosis++;
	modCareerActAs(prev);
}

static bool g_ModCareerLeaveToMenu;   // the closing screen is up: its button goes back to the Gauntlet page
static s32 g_ModCareerLeftStage;      // the map it goes back from: its last frames are not the arrival
static bool g_ModCareerOpenOnArrival; // and the page is opened once the Institute is loaded

/** The closing screen was dismissed: true once, if it should go to the Gauntlet page and not the title. */
bool modCareerLeaveToGauntletPage(void)
{
	const bool leave = g_ModCareerLeaveToMenu;

	g_ModCareerLeaveToMenu = false;
	g_ModCareerOpenOnArrival = leave;
	g_ModCareerLeftStage = g_Vars.stagenum;

	return leave;
}

/** True once, in the stage the closing screen went to, when the Gauntlet page should open. */
bool modCareerGauntletPageDue(void)
{
	return g_ModCareerOpenOnArrival && g_Vars.stagenum != g_ModCareerLeftStage;
}

void modCareerGauntletPageDone(void)
{
	g_ModCareerOpenOnArrival = false;
}

bool modCareerSummaryTake(bool *won)
{
	const bool pending = g_ModCareerSummaryPending;

	g_ModCareerSummaryPending = false;
	g_ModCareerLeaveToMenu = pending;
	*won = g_ModCareerSummaryWon;

	return pending;
}

static void modCareerFormatTime(char *buf, size_t size, s32 time60)
{
	const s32 secs = time60 / 60;

	snprintf(buf, size, "%d:%02d", secs / 60, secs % 60);
}

/** h:mm:ss once the time passes an hour, else m:ss */
static void modCareerFormatTimeLong(char *buf, size_t size, s32 time60)
{
	const s32 secs = time60 / 60;

	if (secs >= 3600) {
		snprintf(buf, size, "%d:%02d:%02d", secs / 3600, (secs / 60) % 60, secs % 60);
	} else {
		snprintf(buf, size, "%d:%02d", secs / 60, secs % 60);
	}
}

/** A weapon's name with the line break the game's strings carry cut off. */
static void modCareerWeaponName(char *buf, size_t size, s32 weaponnum)
{
	const char *name = weaponnum == MODCAREER_KILL_LAPTOPSENTRY ? "Laptop Sentry"
		: weaponnum == MODCAREER_KILL_POCKETSENTRY ? "Pocket Sentry"
		: (weaponnum > 0 && weaponnum <= WEAPON_PSYCHOSIS_KNIFE && g_Weapons[weaponnum])
		? bgunGetName(weaponnum) : "Unknown";

	snprintf(buf, size, "%s", name);
	buf[strcspn(buf, "\r\n")] = '\0';
}

void modCareerSummaryText(char lines[][MODCAREER_SUMMARY_LINELEN], char *title, size_t titlesize)
{
	const s32 acc = g_ModCareerStatShots > 0
		? (s32)((g_ModCareerStatHits > g_ModCareerStatShots ? g_ModCareerStatShots : g_ModCareerStatHits) * 1000 / g_ModCareerStatShots)
		: 0;
	char timebuf[16];

	snprintf(title, titlesize, g_ModCareerSummaryWon ? "Gauntlet Complete" : "Gauntlet Over");
	if (modCareerLength() == MODCAREER_UNLIMITED) {
		snprintf(lines[0], MODCAREER_SUMMARY_LINELEN, "Missions cleared: %d\n", g_ModCareerStatMissions);
	} else {
		snprintf(lines[0], MODCAREER_SUMMARY_LINELEN, "Missions cleared: %d of %d\n", g_ModCareerStatMissions, modCareerLength());
	}
	snprintf(lines[1], MODCAREER_SUMMARY_LINELEN, "Total kills: %d\n", g_ModCareerStatKills);
	snprintf(lines[2], MODCAREER_SUMMARY_LINELEN, "Civs killed: %d\n", g_ModCareerStatCivs);
	snprintf(lines[3], MODCAREER_SUMMARY_LINELEN, "Knock outs: %d\n", g_ModCareerStatKnockouts);
	snprintf(lines[4], MODCAREER_SUMMARY_LINELEN, "Friendlies killed: %d\n", g_ModCareerStatFriendlies);
	snprintf(lines[5], MODCAREER_SUMMARY_LINELEN, "Total accuracy: %d.%d%%\n", acc / 10, acc % 10);
	if (g_ModCareerStatPsychosis > 0) {
		snprintf(lines[6], MODCAREER_SUMMARY_LINELEN, "Enemies psycho'd: %d\n", g_ModCareerStatPsychosis);
	} else {
		lines[6][0] = '\0'; // hidden at zero
	}
	snprintf(lines[7], MODCAREER_SUMMARY_LINELEN, "Combat knife headshots: %d\n", g_ModCareerStatKnifeHeads);
	snprintf(lines[10], MODCAREER_SUMMARY_LINELEN, modCoopPlayerCount() >= 3 ? "Friendlies' kills: %d\n" : "Enemies killed by Friendlies: %d\n", g_ModCareerStatFriendKills);
	snprintf(lines[11], MODCAREER_SUMMARY_LINELEN, "Explosion kills: %d\n", g_ModCareerStatExplosions);
	modCareerFormatTimeLong(timebuf, sizeof(timebuf), g_ModCareerTotalTime60);
	snprintf(lines[12], MODCAREER_SUMMARY_LINELEN, "Total time: %s\n", timebuf);

	if (g_ModCareerLongestTime60 > 0 && g_ModCareerLongestName[0]) {
		modCareerFormatTime(timebuf, sizeof(timebuf), g_ModCareerLongestTime60);
		snprintf(lines[8], MODCAREER_SUMMARY_LINELEN, "Longest map: %.32s (%s)\n", g_ModCareerLongestName, timebuf);
	} else {
		snprintf(lines[8], MODCAREER_SUMMARY_LINELEN, "Longest map: none\n");
	}

	if (g_ModCareerMostKills > 0 && g_ModCareerMostKillsName[0]) {
		snprintf(lines[9], MODCAREER_SUMMARY_LINELEN, "Most kills in a map: %.28s (%d)\n", g_ModCareerMostKillsName, g_ModCareerMostKills);
	} else {
		snprintf(lines[9], MODCAREER_SUMMARY_LINELEN, "Most kills in a map: none\n");
	}
}

/** Where the player's hits landed, as the single player end screen lists them. */
void modCareerSummaryHitsText(char lines[][MODCAREER_SUMMARY_LINELEN])
{
	const s32 head = g_ModCareerStatRegion[SHOTREGION_HEAD];
	const s32 body = g_ModCareerStatRegion[SHOTREGION_BODY];
	const s32 limb = g_ModCareerStatRegion[SHOTREGION_LIMB];
	const s32 other = g_ModCareerStatRegion[SHOTREGION_GUN] + g_ModCareerStatRegion[SHOTREGION_HAT];
	const s32 npc = head + body + limb + other;
	const s32 vals[4] = { head, body, limb, other };
	static const char *const names[4] = { "Head Shots", "Body Shots", "Limb Shots", "Gun Shots" };

	snprintf(lines[0], MODCAREER_SUMMARY_LINELEN, "Shot Total: %d\n", g_ModCareerStatRegion[SHOTREGION_TOTAL]);
	snprintf(lines[1], MODCAREER_SUMMARY_LINELEN, "Hits on NPCs: %d\n", npc);

	for (s32 i = 0; i < 4; i++) {
		const s32 pct = npc > 0 ? (vals[i] * 1000 + npc / 2) / npc : 0;

		snprintf(lines[2 + i], MODCAREER_SUMMARY_LINELEN, "%s: %d (%d.%d%%)\n", names[i], vals[i], pct / 10, pct % 10);
	}
}

/** The weapons the player hit NPCs with most, most first. */
void modCareerSummaryWeaponsText(char lines[][MODCAREER_SUMMARY_LINELEN])
{
	bool used[MODCAREER_KILLSLOTS];
	char name[40];

	memset(used, 0, sizeof(used));

	for (s32 row = 0; row < MODCAREER_WEAPONS_LINES; row++) {
		s32 best = -1;

		for (s32 w = 1; w < MODCAREER_KILLSLOTS; w++) {
			if (!used[w] && g_ModCareerStatWeaponKills[w] > 0
					&& (best < 0 || g_ModCareerStatWeaponKills[w] > g_ModCareerStatWeaponKills[best])) {
				best = w;
			}
		}

		if (best < 0) {
			snprintf(lines[row], MODCAREER_SUMMARY_LINELEN, row == 0 ? "No weapon kills yet\n" : " \n");
			continue;
		}

		used[best] = true;
		modCareerWeaponName(name, sizeof(name), best);
		snprintf(lines[row], MODCAREER_SUMMARY_LINELEN, "%d. %s: %d %s\n", row + 1, name,
				g_ModCareerStatWeaponKills[best], g_ModCareerStatWeaponKills[best] == 1 ? "kill" : "kills");
	}
}

/** The window shown between missions: the mission just cleared, on its own. */
void modCareerIntermissionText(char lines[][MODCAREER_SUMMARY_LINELEN], char *title, size_t titlesize)
{
	const struct modcareerrunstats *m = &g_ModCareerLast;
	const s32 head = m->region[SHOTREGION_HEAD];
	const s32 body = m->region[SHOTREGION_BODY];
	const s32 limb = m->region[SHOTREGION_LIMB];
	const s32 other = m->region[SHOTREGION_GUN] + m->region[SHOTREGION_HAT];
	const s32 npc = head + body + limb + other;
	const s32 shots = m->region[SHOTREGION_TOTAL];
	const s32 hits = npc + m->region[SHOTREGION_OBJECT];
	const s32 acc = shots > 0 ? (s32)((hits > shots ? shots : hits) * 1000 / shots) : 0;
	const s32 vals[4] = { head, body, limb, other };
	static const char *const names[4] = { "Head Shots", "Body Shots", "Limb Shots", "Gun Shots" };
	char timebuf[16];
	char wname[40];
	s32 best = -1;
	s32 w;

	snprintf(title, titlesize, "Mission %d Complete", g_ModCareerLastNumber);
	snprintf(lines[0], MODCAREER_SUMMARY_LINELEN, "Map: %.40s\n", g_ModCareerLastName[0] ? g_ModCareerLastName : "?");
	modCareerFormatTime(timebuf, sizeof(timebuf), g_ModCareerLastTime60);
	snprintf(lines[1], MODCAREER_SUMMARY_LINELEN, "Mission time: %s\n", timebuf);

	for (w = 1; w < MODCAREER_KILLSLOTS; w++) {
		if (m->weaponkills[w] > 0 && (best < 0 || m->weaponkills[w] > m->weaponkills[best])) {
			best = w;
		}
	}

	if (best >= 0) {
		modCareerWeaponName(wname, sizeof(wname), best);
		snprintf(lines[2], MODCAREER_SUMMARY_LINELEN, "Weapon of choice: %s (%d %s)\n", wname, m->weaponkills[best],
				m->weaponkills[best] == 1 ? "kill" : "kills");
	} else {
		snprintf(lines[2], MODCAREER_SUMMARY_LINELEN, "Weapon of choice: none\n");
	}

	snprintf(lines[3], MODCAREER_SUMMARY_LINELEN, "Kills: %d\n", m->kills);
	snprintf(lines[4], MODCAREER_SUMMARY_LINELEN, modCoopPlayerCount() >= 3 ? "Civs %d, KOs %d, Friendlies %d\n"
			: "Civs killed: %d, Knock outs: %d, Friendlies killed: %d\n",
			m->civs, m->knockouts, m->friendlies);
	snprintf(lines[5], MODCAREER_SUMMARY_LINELEN, "Accuracy: %d.%d%%\n", acc / 10, acc % 10);
	snprintf(lines[6], MODCAREER_SUMMARY_LINELEN, "Shot Total: %d\n", shots);

	for (s32 i = 0; i < 4; i++) {
		const s32 pct = npc > 0 ? (vals[i] * 1000 + npc / 2) / npc : 0;

		snprintf(lines[7 + i], MODCAREER_SUMMARY_LINELEN, "%s: %d (%d.%d%%)\n", names[i], vals[i], pct / 10, pct % 10);
	}

	if (m->psychosis > 0) {
		snprintf(lines[11], MODCAREER_SUMMARY_LINELEN, "Enemies psycho'd: %d, Combat knife headshots: %d\n",
				m->psychosis, m->knifeheads);
	} else {
		snprintf(lines[11], MODCAREER_SUMMARY_LINELEN, "Combat knife headshots: %d\n", m->knifeheads);
	}
	snprintf(lines[12], MODCAREER_SUMMARY_LINELEN, modCoopPlayerCount() >= 3 ? "Friendlies' kills: %d\n" : "Enemies killed by Friendlies: %d\n", m->friendkills);
	snprintf(lines[13], MODCAREER_SUMMARY_LINELEN, "Explosion kills: %d\n", m->explosions);

	// the achievements this mission earned (or raised to a higher difficulty)
	{
		static const char *const diffname[] = { "", "Agent", "Special Agent", "Perfect Agent" };
		s32 row = 14;

		for (s32 a = 0; a < MODACHV_COUNT && row < MODCAREER_INTERMISSION_LINES; a++) {
			if (g_ModAchvNew[a] > 0) {
				snprintf(lines[row++], MODCAREER_SUMMARY_LINELEN, "Achievement earned: %s (%s)\n",
						g_ModAchvInfo[a].name, diffname[g_ModAchvNew[a] > 3 ? 3 : g_ModAchvNew[a]]);
			}
		}

		while (row < MODCAREER_INTERMISSION_LINES) {
			lines[row++][0] = '\0'; // hidden
		}
	}
}

/** The stat this mission made harder, or NULL (the first mission, or already announced). */
const char *modCareerRampNew(void)
{
	return g_ModCareerAnnounce;
}

/** The modifier this mission added, or NULL. */
const char *modCareerModNew(void)
{
	return g_ModCareerModNew;
}

const char *modCareerRampNote(void)
{
	return g_ModCareerAnnounce ? g_ModCareerAnnounce : (g_ModCareerMission > 0 ? "Harder: more of the same" : "No buffs yet");
}

#ifndef PLATFORM_N64
bool randomMenuBriefShow(void); // port/src/randommenu.c: true while the briefing is up
bool randomMenuBoonShow(void); // port/src/randommenu.c: true while the pick is up
bool randomMenuPermShow(void); // port/src/randommenu.c: true while the permanent pick is up
bool randomMenuIntermissionShow(void); // port/src/randommenu.c: true while the intermission is up
#endif

static bool modCareerBoonsLeft(void)
{
	return true; // every mission offers all of them again
}

// Boon pool "achievement" codes of the three always-offered starting boons
// (negative: not unlocked by an achievement; -1 is the old "always").
#define MODCAREER_BOON_GRENADES  -5
#define MODCAREER_BOON_RIFLEAMMO -6
#define MODCAREER_BOON_AKIMBO    -7
#define MODCAREER_BOON_SHOTGUN   -9

struct modcareerboon {
	s32 weaponnum; // 0 for the shield, which is not an item
	s32 ammotype;  // 0 for an item with no ammunition
	s32 quantity;  // rounds; for the shield, the percentage added
	const char *name;
	s32 achievement; // the achievement that unlocks it, -1 for always
};

static const struct modcareerboon g_ModCareerBoonPool[] = {
	{ WEAPON_GRENADE,          0,                0,   "Extra Grenades",       MODCAREER_BOON_GRENADES },  // +2 grenades
	{ WEAPON_AR34,             AMMOTYPE_RIFLE,   150, "Rifle Ammo Bag (150)", MODCAREER_BOON_RIFLEAMMO }, // +150 rifle rounds
	{ WEAPON_FALCON2,          0,                0,   "Akimbo Pistol",        MODCAREER_BOON_AKIMBO },    // the starting pistol, in both hands
	{ WEAPON_SHOTGUN,           0,                0,   "Super Shotgun",       MODCAREER_BOON_SHOTGUN },   // with its ammunition full
	{ WEAPON_PRESIDENTSCANNER, 0,                0,   "Riot Button", ACH_CIVS },      // see modrandom.c
	{ WEAPON_TESTER,           0,                0,   "Friend Phone", ACH_BUDDY },     // see modrandom.c
	{ WEAPON_PSYCHOSISGUN,     AMMOTYPE_PSYCHOSIS, 24, "Psychosis Gun", ACH_SURRENDER }, // 24 rounds
	{ WEAPON_DISGUISE40,       0,                0,   "Maian Backup", -2 },
	{ WEAPON_DISGUISE41,       0,                0,   "Skedar Swarm", -2 },
	{ WEAPON_CLOAKINGDEVICE, AMMOTYPE_CLOAK, 30, "Cloaking Device", -3 },
	{ WEAPON_TIMEDMINE,      0,                0,   "Mine Layer",  -4 }, // 3 of each mine; earned by 3 kills with one grenade
	{ WEAPON_DEVASTATOR,     AMMOTYPE_DEVASTATOR, 16, "Devastator", -8 }, // 16 rounds; earned by killing Mr Blonde in his revenge
};


/*
 * Permanent boons: every third mission cleared (before missions 4, 7, 10...)
 * the player picks one more, from a window of its own (green, not the blue
 * mission pick), and keeps it for the rest of the run. Each can be taken once.
 */
// (the window is as wide as the screen allows: about 20 letters of its font)
static const char *const g_ModCareerPermName[MODCAREER_PERM_COUNT] = {
	[MODCAREER_PERM_PHONE] = "Free Friend Phone",
	[MODCAREER_PERM_PSYCHOSIS_KNIVES] = "Psychosis Knives",
	[MODCAREER_PERM_PROXIMITY_MINER] = "Proximity Miner", // 5 proximity mines every mission
	[MODCAREER_PERM_POCKET_SENTRY] = "Pocket Sentry",     // a throwable sentry every mission
	[MODCAREER_PERM_KNIFE] = "Knife Expert",         // max knives; a knife kills in one hit, shield or not
	[MODCAREER_PERM_AKIMBO_SMG] = "Akimbo SMG Master", // pick up a second SMG of a kind to dual wield it
	[MODCAREER_PERM_GRENADES] = "Grenade Master",    // 8 grenades every mission
	[MODCAREER_PERM_VAMPIRE] = "Vampire Knives",     // knife kills give shield
	[MODCAREER_PERM_NBOMBS] = "Neutron Dropper",     // 3 N-Bombs every mission
};

// Friend Phones and Riot Button held this mission: a boon and a permanent
// boon stack, and using one keeps the item while another is left.

static s32 modCareerChargeIndex(s32 weaponnum)
{
	return weaponnum == WEAPON_TESTER ? 0 : weaponnum == WEAPON_PRESIDENTSCANNER ? 1 : -1;
}

static void modCareerAddCharge(s32 weaponnum)
{
	const s32 i = modCareerChargeIndex(weaponnum);

	invGiveSingleWeapon(weaponnum);

	if (i >= 0) {
		g_ModCareerCharges[i]++;
	}
}

s32 modCareerChargesLeft(s32 weaponnum)
{
	const s32 i = modCareerChargeIndex(weaponnum);

	return (g_ModCareerOn && i >= 0) ? g_ModCareerCharges[i] : -1;
}

bool modCareerSpendCharge(s32 weaponnum)
{
	const s32 i = modCareerChargeIndex(weaponnum);

	if (!g_ModCareerOn || i < 0 || g_ModCareerCharges[i] <= 1) {
		if (i >= 0) {
			g_ModCareerCharges[i] = 0;
		}
		return false;
	}

	g_ModCareerCharges[i]--;
	{
		char text[64];

		snprintf(text, sizeof(text), "%s: %d left\n", i == 0 ? "Friend Phone" : "Riot Button", g_ModCareerCharges[i]);
		hudmsgCreateWithFlags(text, HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
	}
	return true;
}


/** Owned through the boon, or handed out by the debug "Max throwables" option. */
bool modCareerPocketSentryOwned(void)
{
	return g_ModRandomDebugMaxGrenades || (g_ModCareerOn && g_ModCareerPerm[MODCAREER_PERM_POCKET_SENTRY]);
}

s32 modCareerPocketSentries(void)
{
	return modCareerPocketSentryOwned() ? g_ModCareerPocketSentries : 0;
}

void modCareerDebugGivePocketSentries(void)
{
	g_ModCareerPocketSentries = MODCAREER_POCKET_SENTRIES;
}

void modCareerUsePocketSentry(void)
{
	if (g_ModCareerPocketSentries > 0) {
		g_ModCareerPocketSentries--;
	}
}

/** Whether the player with this prop has a permanent boon. */
bool modCareerPropHasPerm(struct prop *prop, s32 perm)
{
	const s32 prev = modCareerActAsProp(prop);
	const bool has = modCareerHasPerm(perm);

	modCareerActAs(prev);

	return has;
}

bool modCareerHasPerm(s32 perm)
{
	return g_ModCareerOn && perm >= 0 && perm < MODCAREER_PERM_COUNT && g_ModCareerPerm[perm];
}

bool modCareerCanPairPickup(s32 weaponnum)
{
	if (!modCareerHasPerm(MODCAREER_PERM_AKIMBO_SMG) || !weaponHasFlag(weaponnum, WEAPONFLAG_DUALWIELD)
			|| !invHasSingleWeaponExcAllGuns(weaponnum) || invHasDoubleWeaponExcAllGuns(weaponnum, weaponnum)) {
		return false;
	}

	switch (weaponHost(weaponnum)) {
	// (the Callisto and RCP-120 are two-handed: the game has no pair of them)
	case WEAPON_CMP150:
	case WEAPON_CYCLONE:
	case WEAPON_KL01313:
	case WEAPON_ZZT:
	case WEAPON_DMC:
	case WEAPON_RCP45:
		return true;
	}

	return false;
}

f32 modCareerCivShieldScale(void)
{
	return 2.0f; // MOD: civilian kills always give double shield (was the Double Civ Shields permanent boon)
}

static void modCareerRollPermOffers(void)
{
	g_ModCareerNumPermOffers = 0;

	for (s32 i = 0; i < MODCAREER_PERM_FIRST_REFRESH; i++) {
		if (!g_ModCareerPerm[i]) {
			g_ModCareerPermOffers[g_ModCareerNumPermOffers++] = i;
		}
	}

	// every one of those taken: the second set (Akimbo SMG Master, Grenade
	// Master, Vampire Knives and Neutron Dropper)
	if (g_ModCareerNumPermOffers == 0) {
		for (s32 i = MODCAREER_PERM_FIRST_REFRESH; i < MODCAREER_PERM_COUNT; i++) {
			if (!g_ModCareerPerm[i]) {
				g_ModCareerPermOffers[g_ModCareerNumPermOffers++] = i;
			}
		}
	}

	g_ModCareerPermPending = g_ModCareerNumPermOffers > 0;
}

bool modCareerPermPending(void)
{
	return g_ModCareerOn && g_ModCareerPermPending;
}

s32 modCareerPermCount(void)
{
	return g_ModCareerNumPermOffers;
}

const char *modCareerPermLabel(s32 slot)
{
	return slot >= 0 && slot < g_ModCareerNumPermOffers ? g_ModCareerPermName[g_ModCareerPermOffers[slot]] : "";
}

void modCareerPermTake(s32 slot)
{
	if (slot >= 0 && slot < g_ModCareerNumPermOffers) {
		const s32 perm = g_ModCareerPermOffers[slot];

		g_ModCareerPerm[perm] = true;
		g_ModCareerPermNew[perm] = true;
		sysLogPrintf(LOG_NOTE, "gauntlet: permanent boon %d (%s) taken", perm, g_ModCareerPermName[perm]);
	}

	g_ModCareerPermPending = false;

	if (g_ModCareerPermOwed > 0) { // the debug mission 9 start owes more than one pick
		g_ModCareerPermOwed--;
		modCareerRollPermOffers();
	}
}

/** Deal this mission's offers: the defaults, and a boon for each achievement earned last mission. */

static void modCareerRollOffers(void)
{
	s32 i;

	g_ModCareerNumOffers = 0;

	for (i = 0; i < (s32)ARRAYCOUNT(g_ModCareerBoonPool) && g_ModCareerNumOffers < MODCAREER_NUM_OFFERS; i++) {
		const struct modcareerboon *boon = &g_ModCareerBoonPool[i];

		if (boon->achievement >= 0 && !g_ModCareerEarned[boon->achievement]) {
			continue;
		}
		if (boon->achievement == -2 && ((boon->weaponnum == WEAPON_DISGUISE40 && !(g_ModCareerAlienReward & 1))
				|| (boon->weaponnum == WEAPON_DISGUISE41 && !(g_ModCareerAlienReward & 2)))) continue;

		if (boon->achievement == -8 && !g_ModCareerBlondReward) continue;

		if (boon->achievement == -3 && !g_ModCareerCloakReward) continue;

		if (boon->achievement == -4 && !g_ModCareerMineLayerOffer) continue;

		g_ModCareerOffers[g_ModCareerNumOffers] = i;

		if (boon->ammotype && boon->quantity < 100) {
			snprintf(g_ModCareerOfferLabels[g_ModCareerNumOffers], sizeof(g_ModCareerOfferLabels[0]), "%s (%d)",
					boon->name, boon->quantity);
		} else {
			snprintf(g_ModCareerOfferLabels[g_ModCareerNumOffers], sizeof(g_ModCareerOfferLabels[0]), "%s", boon->name);
		}

		g_ModCareerNumOffers++;
	}
	g_ModCareerAlienReward = 0;
	g_ModCareerBlondReward = false;
	g_ModCareerCloakReward = false;
	g_ModCareerMineLayerOffer = false;
}

void modCareerCloakReward(void)
{
	if (g_ModCareerOn) g_ModCareerCloakReward = true;
}

void modCareerAlienWarReward(bool maian)
{
	if (g_ModCareerOn) g_ModCareerAlienReward |= maian ? 1 : 2;
}

void modCareerBlondReward(void)
{
	if (g_ModCareerOn) g_ModCareerBlondReward = true;
}

s32 modCareerBoonCount(void)
{
	return g_ModCareerNumOffers;
}

/** The player did something to a chr: note any achievement it breaks. */
void modCareerNoteHit(struct chrdata *chr, struct prop *aprop, bool gunfire)
{
	if (!g_ModCareerOn || !chr || !aprop || aprop->type != PROPTYPE_PLAYER || chr->prop == aprop) {
		return;
	}

	if (g_ChrDamageMine) {
		return; // a proximity mine's blast breaks no achievement
	}

	const s32 prev = modCareerActAsProp(aprop);

	if (chr->team == TEAM_NONCOMBAT || modRandomIsCivilianChr(chr)) {
		// shooting one fails it even if they live; a punch, a pistol whip or a
		// dart that leaves them standing or knocked out does not (a kill does:
		// see modCareerRecordDeath)
		if (gunfire) {
			g_ModCareerHurt[ACH_CIVS] = true;
		}
	} else if (chr->team == TEAM_ALLY) {
		// a partner hit, even lethally wounded, costs nothing: only a kill
		// breaks the Friend Phone achievement (modCareerRecordDeath)
	} else if (chr->chrnum >= 0 && modCareerChrFightingBack(chr)) {
		// it is fighting again: whatever it was hit for while surrendering is forgiven
		g_ModCareerShotSurrender[chr->chrnum & 1023] = 0;
	} else if (chr->actiontype == ACT_SURRENDER && chr->chrnum >= 0) {
		// only killing a surrendering guard breaks the achievement (see
		// modCareerRecordDeath); a knock out is fine
		g_ModCareerShotSurrender[chr->chrnum & 1023] = 1;
	}

	modCareerActAs(prev);
}

/** The mission just ended well: what was earned in it decides the next pick. */
static void modCareerBankAchievements(void)
{
	MODCAREER_EACH {
		s32 i;

		for (i = 0; i < ACH_COUNT; i++) {
			g_ModCareerEarned[i] = !g_ModCareerHurt[i];
			g_ModCareerHurt[i] = false;
		}

		// no guard ever surrendered: nothing to be spared, no Psychosis Gun
		if (!g_ModCareerSawSurrender) {
			g_ModCareerEarned[ACH_SURRENDER] = false;
		}

		memset(g_ModCareerShotSurrender, 0, sizeof(g_ModCareerShotSurrender));
	}

	g_ModCareerSawSurrender = false;
}

static void modCareerClearAchievements(void)
{
	g_ModCareerSawSurrender = false;

	MODCAREER_EACH {
		memset(g_ModCareerHurt, 0, sizeof(g_ModCareerHurt));
		memset(g_ModCareerShotSurrender, 0, sizeof(g_ModCareerShotSurrender));
		memset(g_ModCareerEarned, 0, sizeof(g_ModCareerEarned));
	}
}

/** True once there is a mission behind the pick: the list below is only meaningful then. */
bool modCareerAchievementsShown(void)
{
	return g_ModCareerMission > 0;
}

/** One line of the list shown with the pick: what was earned (or not) and the boon it brings. */
void modCareerAchievementText(s32 index, char *buf, size_t size)
{
	static const char *const reward[ACH_COUNT] = { "Riot Button", "Friend Phone", "Psychosis Gun" };

	if (index < 0 || index >= ACH_COUNT) {
		snprintf(buf, size, "%s", "");
		return;
	}

	snprintf(buf, size, "%s: %s (%s)\n", g_ModCareerEarned[index] ? "Earned" : "Missed",
			g_ModCareerAchName[index], reward[index]);
}

const char *modCareerBoonLabel(s32 slot)
{
	return slot >= 0 && slot < g_ModCareerNumOffers ? g_ModCareerOfferLabels[slot] : "";
}

bool modCareerBoonPending(void)
{
	return g_ModCareerOn && g_ModCareerBoonPending;
}

void modCareerBoonTake(s32 slot)
{
	if (slot >= 0 && slot < g_ModCareerNumOffers) {
		g_ModCareerBoonPick = g_ModCareerOffers[slot];
	}

	g_ModCareerBoonPending = false;
	sysLogPrintf(LOG_NOTE, "gauntlet: boon slot %d taken (pool %d)", slot, g_ModCareerBoonPick);
}

/** Whether any player still has a window of the Gauntlet's to get through: the game waits for them all. */
bool modCareerWindowsPending(void)
{
	bool pending = false;

	if (!g_ModCareerOn) {
		return false;
	}

	MODCAREER_EACH {
		if (each < PLAYERCOUNT() && (g_ModCareerAdvancePending ? g_ModCareerIntermissionPending
				: !g_ModCareerBoonApplied && g_Vars.players[each] && !g_Vars.players[each]->isdead)) {
			pending = true;
		}
	}

	return pending;
}

/**
 * Called every frame of a gauntlet mission. Once the player is in control the
 * pick owed from the last mission is put to them (the game stops while they
 * choose), and then the boons they hold are handed out, once per mission.
 */
void modCareerTick(void)
{
	struct player *pl = g_Vars.currentplayer;


#ifndef PLATFORM_N64
	// A mission was just cleared: its intermission comes first, over the map
	// just played, and the next map only starts loading once it is dismissed.
	if (g_ModCareerOn && g_ModCareerAdvancePending) {
		if (g_ModCareerIntermissionPending) {
			// (co-op: a player who is down when the mission ends still gets theirs)
			if (pl && pl->prop && (!pl->isdead || modCoopIsOn()) && !g_InCutscene && !g_Vars.in_cutscene) {
				randomMenuIntermissionShow();
			}
			return;
		}

		if (modCareerWindowsPending()) {
			return; // another player is still reading
		}

		g_ModCareerAdvancePending = false;
		if (!modCareerAdvance()) {
			mainEndStage();
		}
		return;
	}

#endif
	if (!g_ModCareerOn || g_ModCareerBoonApplied || !pl || !pl->prop || pl->isdead
			|| g_InCutscene || g_Vars.in_cutscene || g_Vars.lvframenum < 10) {
		return;
	}

#ifndef PLATFORM_N64
	if (!g_ModCareerBriefDone) {
		randomMenuBriefShow();
		return;
	}

	if (g_ModCareerPermPending) {
		randomMenuPermShow();
		return;
	}

	if (g_ModCareerBoonPending && modCareerBoonsLeft()) {
		randomMenuBoonShow();
		return;
	}
#endif

	g_ModCareerBoonPending = false;
	g_ModCareerBoonApplied = true;
#ifndef PLATFORM_N64
	g_ModCareerMapNameStart60 = g_Vars.lvframe60;
#endif

	if (g_ModCareerCarryShield > 0.0f) {
		playerSetBonusShield(g_ModCareerCarryShield);
		g_ModCareerCarryShield = 0.0f;
	}

	if (g_ModCareerModNew) {
		char note[80];

		snprintf(note, sizeof(note), "New modifier: %s\n", g_ModCareerModNew);
		modCoopMessageAll(note, HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
		g_ModCareerModNew = NULL;
	}

	if (g_ModCareerAnnounce) {
		char note[80];

		snprintf(note, sizeof(note), "Harder: %s\n", g_ModCareerAnnounce);
		modCoopMessageAll(note, HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
		g_ModCareerAnnounce = NULL;
	}

	// the alien items are good for the one mission after the event: an unused one is taken back
	invRemoveItemByNum(WEAPON_DISGUISE40);
	invRemoveItemByNum(WEAPON_DISGUISE41);

	if (g_ModCareerBoonPick >= 0 && g_ModCareerBoonPick < (s32)ARRAYCOUNT(g_ModCareerBoonPool)) {
		const struct modcareerboon *boon = &g_ModCareerBoonPool[g_ModCareerBoonPick];
		char text[64];

		if (boon->weaponnum == 0) {
			playerAddBonusShield(boon->quantity * 0.01f);
		} else if (boon->achievement == MODCAREER_BOON_GRENADES) {
			// Extra Grenades: 2 more than the starting 3 (up to the most that can be held)
			const s32 ammo = bgunGetAmmoTypeForWeapon(WEAPON_GRENADE, FUNC_PRIMARY);
			const s32 cap = bgunGetCapacityByAmmotype(ammo);
			const s32 held = bgunGetAmmoCount(ammo) + 2;

			invGiveSingleWeapon(WEAPON_GRENADE);
			bgunSetAmmoQuantity(ammo, held > cap ? cap : held);
		} else if (boon->achievement == MODCAREER_BOON_RIFLEAMMO) {
			// Rifle Ammo Bag: 150 rounds of rifle ammunition (AR34, K7 Avenger, Dragon...)
			const s32 cap = bgunGetCapacityByAmmotype(AMMOTYPE_RIFLE);
			const s32 held = bgunGetAmmoCount(AMMOTYPE_RIFLE) + boon->quantity;

			bgunSetAmmoQuantity(AMMOTYPE_RIFLE, held > cap ? cap : held);
		} else if (boon->achievement == MODCAREER_BOON_SHOTGUN) {
			// Super Shotgun: the gun, and as much ammunition as can be held
			const s32 ammo = bgunGetAmmoTypeForWeapon(WEAPON_SHOTGUN, FUNC_PRIMARY);

			invGiveSingleWeapon(WEAPON_SHOTGUN);
			bgunSetAmmoQuantity(ammo, bgunGetCapacityByAmmotype(ammo));
		} else if (boon->achievement == MODCAREER_BOON_AKIMBO) {
			// Akimbo Pistol: the pistol this mission started with, now one in each hand
			const s32 pistol = g_DefaultWeapons[HAND_RIGHT];

			if (pistol > WEAPON_UNARMED && weaponHasFlag(pistol, WEAPONFLAG_DUALWIELD) && invGiveDoubleWeapon(pistol, pistol)) {
				bgunEquipWeapon2(HAND_RIGHT, pistol);
				bgunEquipWeapon2(HAND_LEFT, pistol);
			} else {
				hudmsgCreateWithFlags("This pistol cannot be dual wielded\n", HUDMSGTYPE_DEFAULT,
						HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
			}
		} else if (boon->achievement == -4) {
			// Mine Layer: 3 of each mine (they are thrown from the quick throw)
			static const s32 mines[] = { WEAPON_TIMEDMINE, WEAPON_PROXIMITYMINE, WEAPON_REMOTEMINE };

			for (s32 m = 0; m < 3; m++) {
				const s32 ammo = bgunGetAmmoTypeForWeapon(mines[m], FUNC_PRIMARY);

				invGiveSingleWeapon(mines[m]);
				bgunSetAmmoQuantity(ammo, bgunGetReservedAmmoCount(ammo) + 3);
			}
		} else {
			modCareerAddCharge(boon->weaponnum);

			if (boon->ammotype) {
				bgunSetAmmoQuantity(boon->ammotype, boon->ammotype == AMMOTYPE_CLOAK ? boon->quantity * TICKS(60) : boon->quantity);
			}
		}

		snprintf(text, sizeof(text), "Boon: %s\n", boon->name);
		hudmsgCreateWithFlags(text, HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
	}

	// The permanent boons: their items every mission, on top of the pick above
	// (Free Friend Phone + a Friend Phone pick = two of them).
	if (g_ModCareerPerm[MODCAREER_PERM_PHONE]) {
		modCareerAddCharge(WEAPON_TESTER);
	}

	if (g_ModCareerPermNew[MODCAREER_PERM_GRENADES]) {
		modRunTopUpGrenades(); // (from the next mission on, modRunGiveStartingGrenades() deals all 8)
	}

	if (g_ModCareerPermNew[MODCAREER_PERM_KNIFE]) {
		modRunFillKnives();
	}

	if (g_ModCareerPerm[MODCAREER_PERM_PSYCHOSIS_KNIVES]) {
		invGiveSingleWeapon(WEAPON_PSYCHOSIS_KNIFE);
		bgunSetAmmoQuantity(AMMOTYPE_PSYCHOSIS_KNIFE, 3);
	}

	// Pocket Sentry: a fresh set of throwable sentries every mission
	g_ModCareerPocketSentries = g_ModCareerPerm[MODCAREER_PERM_POCKET_SENTRY] || g_ModRandomDebugMaxGrenades ? MODCAREER_POCKET_SENTRIES : 0;

	// Proximity Miner: 5 proximity mines every mission (on top of any Mine Layer)
	if (g_ModCareerPerm[MODCAREER_PERM_PROXIMITY_MINER]) {
		const s32 pmammo = bgunGetAmmoTypeForWeapon(WEAPON_PROXIMITYMINE, FUNC_PRIMARY);

		invGiveSingleWeapon(WEAPON_PROXIMITYMINE);
		bgunSetAmmoQuantity(pmammo, bgunGetReservedAmmoCount(pmammo) + 5);
	}

	// Neutron Dropper: 3 N-Bombs every mission
	if (g_ModCareerPerm[MODCAREER_PERM_NBOMBS]) {
		const s32 nbammo = bgunGetAmmoTypeForWeapon(WEAPON_NBOMB, FUNC_PRIMARY);

		invGiveSingleWeapon(WEAPON_NBOMB);
		bgunSetAmmoQuantity(nbammo, bgunGetReservedAmmoCount(nbammo) + MODCAREER_DROPPER_NBOMBS);
	}

	memset(g_ModCareerPermNew, 0, sizeof(g_ModCareerPermNew));

	for (s32 i = 0; i < 2; i++) {
		if (g_ModCareerCharges[i] > 1) {
			char text[64];

			snprintf(text, sizeof(text), "%s x%d\n", i == 0 ? "Friend Phone" : "Riot Button", g_ModCareerCharges[i]);
			hudmsgCreateWithFlags(text, HUDMSGTYPE_DEFAULT, HUDMSGFLAG_ONLYIFALIVE | HUDMSGFLAG_ALLOWDUPES);
		}
	}
}

#ifndef PLATFORM_N64
Gfx *modCareerRenderHudNames(Gfx *gdl)
{
	if (!g_Vars.currentplayer || (g_Vars.currentplayer != g_Vars.bond && !modCoopIsOn()) || g_Vars.currentplayer->isdead
			|| modCoopIsPaused() || g_InCutscene || g_Vars.in_cutscene) {
		return gdl;
	}

	const bool showMap = g_ModCareerOn && g_ModCareerBoonApplied && g_ModCareerMapName[0]
		&& g_Vars.lvframe60 - g_ModCareerMapNameStart60 < TICKS(5 * 60);
	const char *event = modRandomGetActiveEventName();
	if (!showMap && !event) {
		return gdl;
	}

	const s32 oldscale = g_ScaleX;
	g_ScaleX = g_ViRes == VIRES_HI ? 2 : 1;
	const s32 left = viGetViewLeft() / g_ScaleX + 27;
	/* Leave the first line clear for the optional FPS counter. */
	const s32 top = viGetViewTop() + 28;

	textBackupAndResetBlends();
	gSPExtraGeometryModeEXT(gdl++, G_ASPECT_MODE_EXT, hudAlignModeForView(false));
	gdl = text0f153628(gdl);
	if (showMap) {
		s32 x = left;
		s32 y = top;
		gdl = textRender(gdl, &x, &y, g_ModCareerMapName, g_CharsHandelGothicSm, g_FontHandelGothicSm,
				0xffffffff, 0x000000b0, viGetWidth(), viGetHeight(), 0, 0);
	}
	if (event) {
		s32 x = left;
		s32 y = top + (showMap ? 14 : 0);
		gdl = textRender(gdl, &x, &y, (char *)event, g_CharsHandelGothicSm, g_FontHandelGothicSm,
				0x80caffff, 0x000000b0, viGetWidth(), viGetHeight(), 0, 0);
	}
	gdl = text0f153780(gdl);
	gSPClearExtraGeometryModeEXT(gdl++, G_ASPECT_MODE_EXT);
	textRestoreBlends();
	g_ScaleX = oldscale;
	return gdl;
}
#endif

/**
 * The pool: Perfect Dark's missions, GoldenEye's (GE Plus), and the Combat
 * Simulator's maps, whichever of them this install has. Generated (PR) maps are
 * left out on purpose.
 *
 * Built from the game's own tables, so a new mod map joins it without anything
 * here changing. What is left out is remembered, not what is taken: a map that
 * arrives later is in until the player says otherwise.
 */
struct modcareerentry {
	s32 kind;
	s32 stage;
	char name[48];
};

static struct modcareerentry g_ModCareerPool[MODCAREER_MAXPOOL];
static s32 g_ModCareerPoolCount;
static s32 g_ModCareerPoolSig = -1;

static void modCareerPoolAdd(s32 kind, s32 stage, const char *name)
{
	struct modcareerentry *entry;
	s32 len;

	if (g_ModCareerPoolCount >= MODCAREER_MAXPOOL || stage <= 0) {
		return;
	}

	entry = &g_ModCareerPool[g_ModCareerPoolCount++];
	entry->kind = kind;
	entry->stage = stage;
	snprintf(entry->name, sizeof(entry->name), "%s", name && name[0] ? name : "Map");

	// Perfect Dark's names end in a line break
	len = strlen(entry->name);
	while (len > 0 && (entry->name[len - 1] == '\n' || entry->name[len - 1] == ' ')) {
		entry->name[--len] = '\0';
	}
}

static char *modCareerOffFind(s32 stage);

static bool modCareerPoolHasStage(s32 stage)
{
	s32 i;

	for (i = 0; i < g_ModCareerPoolCount; i++) {
		if (g_ModCareerPool[i].stage == stage) {
			return true;
		}
	}

	return false;
}

static void modCareerPoolBuild(void)
{
	s32 i;

	g_ModCareerPoolCount = 0;

	// Perfect Dark's missions, up to Skedar Ruins; the four special stages
	// after it (Mr. Blonde's Revenge, Maian SOS, War!, The Duel) are not missions
	for (i = 0; i < NUM_SOLOSTAGES; i++) {
		if (g_SoloStages[i].stagenum == STAGE_MBR) {
			break;
		}

		modCareerPoolAdd(MODCAREER_KIND_SOLO, g_SoloStages[i].stagenum, langGet(g_SoloStages[i].name3));
	}

#ifndef PLATFORM_N64
	// GoldenEye's missions, when GE Plus has them: its own order first, then
	// any other converted mission the loader knows (a ROM hack's)
	for (i = 0; i < 32; i++) {
		const s32 stage = modloaderMissionStageOf(NULL, i);

		if (stage && !modCareerPoolHasStage(stage)) {
			const char *name = modloaderGetStageMapName(stage);

			modCareerPoolAdd(MODCAREER_KIND_GE, stage, name ? name : "GoldenEye mission");
		}
	}

	for (i = 1; i <= STAGE_MAX_ID; i++) {
		if (modloaderStageIsMission(i) && !modCareerPoolHasStage(i)) {
			const char *name = modloaderGetStageMapName(i);

			modCareerPoolAdd(MODCAREER_KIND_GE, i, name ? name : "GoldenEye mission");
		}
	}

	// The Combat Simulator's maps, the ones a Perfect Random mission can be
	// started on from the Combat Maps page
	arenaTabsSync();

	for (i = 0; i < mpGetNumStages() && i < mpGetNumStages(); i++) {
		const s32 stage = g_MpArenas[i].stagenum;
		const char *name = modloaderGetStageMapName(stage);

		if (arenaTabsIsMissionCopyRow(i) || modCareerPoolHasStage(stage)) {
			continue; // the mission copies (arenatabs.c) are not arenas, nor is a mission twice
		}

		if (stage == STAGE_MP_RANDOM || !STAGE_IS_LEVEL(stage) || stageGetIndex(stage) < 0) {
			continue;
		}

		if (name && strncmp(name, "PR ", 3) == 0) {
			continue;
		}

		modCareerPoolAdd(MODCAREER_KIND_ARENA, stage, name ? name : mpGetArenaName(i));
	}

	// The level generator's levels, one entry per layout ("(GEN) Lab"): a new
	// level of that layout for every mission it is dealt. They start out left
	// off (the first time the pool is built; the marker -2 in the off list
	// says that has been done), so a gauntlet only has them once the player
	// ticks them on the Gauntlet page. (2026-11-15: before, one "Generated
	// Level" entry under the stage number, marker -1; whoever had ticked that
	// one on gets every layout on.)
	if (levelgenIsStage(LEVELGEN_STAGENUM) && !modCareerPoolHasStage(LEVELGEN_POOLID(0))) {
		static const char *names[LG_LAYOUT_COUNT] = { "(GEN) Hub", "(GEN) Lab", "(GEN) Streets", "(GEN) Ravine", "(GEN) Rooftops", "(GEN) Villa", "(GEN) Docks", "(GEN) Backwoods", "(GEN) Penthouse", "(GEN) Building Site", "(GEN) Market Town", "(GEN) Mall", "(GEN) Pipeworks" };
		const bool firsttime = strstr(g_ModCareerOff, ",-2,") == NULL;
		const bool firstStation = strstr(g_ModCareerOff, ",-4,") == NULL;
		const bool wason = strstr(g_ModCareerOff, ",-1,") != NULL && modCareerOffFind(LEVELGEN_STAGENUM) == NULL;
		s32 l;

		for (l = 0; l < LG_LAYOUT_COUNT; l++) {
			if (LG_LAYOUT_REMOVED(l)) {
				continue;   // (the market town and the pipeworks were removed 2026-11-19; the building site, backwoods and villa 2026-12-01)
			}
			modCareerPoolAdd(MODCAREER_KIND_GEN, LEVELGEN_POOLID(l), names[l]);

			// (the streets are one of the fun maps: on from the start, or Perfect
			// Gauntlet, which needs every one of them, could not be earned)
			if (firsttime && !wason && l != LG_LAYOUT_STREET) {
				modCareerPoolSetPicked(g_ModCareerPoolCount - 1, false);
			}

			// Whoever has a list from before that had them left off by this and
			// not by choice: ticked on, the once (marker -6)
			if (l == LG_LAYOUT_STREET && strstr(g_ModCareerOff, ",-6,") == NULL
					&& strlen(g_ModCareerOff) + 4 < sizeof(g_ModCareerOff)) {
				modCareerPoolSetPicked(g_ModCareerPoolCount - 1, true);
				strcat(g_ModCareerOff, strlen(g_ModCareerOff) == 0 ? ",-6," : "-6,");
			}
		}

		if (firsttime && strlen(g_ModCareerOff) + 4 < sizeof(g_ModCareerOff)) {
			strcat(g_ModCareerOff, strlen(g_ModCareerOff) == 0 ? ",-2," : "-2,");
		}

		if (g_ModCareerPoolCount < MODCAREER_MAXPOOL) {
			modCareerPoolAdd(MODCAREER_KIND_GEN, LEVELGEN_POOLID(LG_LAYOUT_STATION), "(GEN) Switchback Station");
			if (firstStation && !wason) {
				modCareerPoolSetPicked(g_ModCareerPoolCount - 1, false);
			}
			if (firstStation && strlen(g_ModCareerOff) + 4 < sizeof(g_ModCareerOff)) {
				strcat(g_ModCareerOff, strlen(g_ModCareerOff) == 0 ? ",-4," : "-4,");
			}
		}

		// Bunker 2 (2026-11-26): a designed level, off until ticked on the Gauntlet page
		if (g_ModCareerPoolCount < MODCAREER_MAXPOOL) {
			const bool firstBunker = strstr(g_ModCareerOff, ",-5,") == NULL;

			modCareerPoolAdd(MODCAREER_KIND_GEN, LEVELGEN_POOLID(LG_LAYOUT_BUNKER2), "(GEN) Bunker 3");
			if (firstBunker && !wason) {
				modCareerPoolSetPicked(g_ModCareerPoolCount - 1, false);
			}
			if (firstBunker && strlen(g_ModCareerOff) + 4 < sizeof(g_ModCareerOff)) {
				strcat(g_ModCareerOff, strlen(g_ModCareerOff) == 0 ? ",-5," : "-5,");
			}
		}

		// the Complex (2026-12-01): random, built to show the shaped halls and
		// rooms; ticked on from the start (untick it on the Gauntlet page)
		if (g_ModCareerPoolCount < MODCAREER_MAXPOOL) {
			modCareerPoolAdd(MODCAREER_KIND_GEN, LEVELGEN_POOLID(LG_LAYOUT_COMPLEX), "(GEN) Complex");
		}
	}
	for (i = 0; i < customLevelsCount(); i++) {
		const s32 stage = customLevelsStageAt(i);
		modCareerPoolAdd(MODCAREER_KIND_CUSTOM, stage, customLevelsName(stage));
	}
#endif
}

// Rebuilt when the number of maps the game knows changes (a mod loaded).
static void modCareerPoolEnsure(void)
{
	s32 sig = 0;

#ifndef PLATFORM_N64
	sig = mpGetNumStages() + 1000;
#endif

	if (sig != g_ModCareerPoolSig || g_ModCareerPoolCount == 0) {
		g_ModCareerPoolSig = sig;
		modCareerPoolBuild();
	}
}

s32 modCareerPoolCount(void)
{
	modCareerPoolEnsure();
	return g_ModCareerPoolCount;
}

s32 modCareerPoolKind(s32 index)
{
	modCareerPoolEnsure();
	return index >= 0 && index < g_ModCareerPoolCount ? g_ModCareerPool[index].kind : 0;
}

s32 modCareerPoolStage(s32 index)
{
	modCareerPoolEnsure();
	return index >= 0 && index < g_ModCareerPoolCount ? g_ModCareerPool[index].stage : 0;
}

const char *modCareerPoolName(s32 index)
{
	modCareerPoolEnsure();
	return index >= 0 && index < g_ModCareerPoolCount ? g_ModCareerPool[index].name : "";
}

bool modCareerPoolMapVisible(s32 index)
{
	static const s32 funStages[] = {
		STAGE_DEFECTION, STAGE_INVESTIGATION, STAGE_VILLA, STAGE_CHICAGO,
		STAGE_G5BUILDING, STAGE_AIRFORCEONE, STAGE_DEFENSE,
		STAGE_AIRBASE, STAGE_INFILTRATION, STAGE_ESCAPE, STAGE_RESCUE,
		STAGE_MP_SKEDAR, STAGE_MP_PIPES, STAGE_MP_RAVINE, STAGE_MP_G5BUILDING,
		STAGE_MP_SEWERS, STAGE_MP_WAREHOUSE, STAGE_MP_GRID,
		STAGE_MP_AREA52, STAGE_MP_BASE, STAGE_MP_FORTRESS, STAGE_MP_VILLA,
		STAGE_MP_TEMPLE, STAGE_MP_COMPLEX, STAGE_MP_FELICITY,
	};
	static const char *const funGeNames[] = {
		"Facility", "Bunker 1", "Bunker 2", "Control", "Aztec", "Egyptian",
	};

	modCareerPoolEnsure();
	if (index < 0 || index >= g_ModCareerPoolCount) return false;
	if (!g_ModCareerHideUnfunMaps) return true;

	const s32 kind = g_ModCareerPool[index].kind;
	const s32 stage = g_ModCareerPool[index].stage;

	// Custom maps are not on the fun list; they only show with the filter off.
	if (kind == MODCAREER_KIND_CUSTOM) {
		return false;
	}

	if (kind == MODCAREER_KIND_GE) {
		// Converted missions are assigned stage numbers as they are loaded.
		const char *name = g_ModCareerPool[index].name;
		for (s32 i = 0; i < ARRAYCOUNT(funGeNames); i++) {
			if (strcmp(name, funGeNames[i]) == 0) return true;
		}
	} else if (kind == MODCAREER_KIND_SOLO || kind == MODCAREER_KIND_ARENA) {
		for (s32 i = 0; i < ARRAYCOUNT(funStages); i++) {
			if (stage == funStages[i]) return true;
		}
#ifndef PLATFORM_N64
	} else if (kind == MODCAREER_KIND_GEN) {
		return stage == LEVELGEN_POOLID(LG_LAYOUT_STREET);
#endif
	}

	return false;
}

// g_ModCareerOff is ",12,40," style: find ",<stage>," in it
static char *modCareerOffFind(s32 stage)
{
	char key[16];

	snprintf(key, sizeof(key), ",%d,", stage);

	return strstr(g_ModCareerOff, key);
}

bool modCareerPoolPicked(s32 index)
{
	return modCareerPoolStage(index) > 0 && modCareerOffFind(modCareerPoolStage(index)) == NULL;
}

static bool modCareerPoolEligible(s32 index)
{
	return modCareerPoolMapVisible(index) && modCareerPoolPicked(index);
}

void modCareerPoolSetPicked(s32 index, bool picked)
{
	const s32 stage = modCareerPoolStage(index);
	char *found = stage > 0 ? modCareerOffFind(stage) : NULL;
	char key[16];

	if (stage <= 0) {
		return;
	}

	snprintf(key, sizeof(key), ",%d,", stage);

	if (picked && found) {
		// ",12,40," without ",12" is ",40,"; keep the comma that follows
		char *rest = found + strlen(key) - 1;

		memmove(found, rest, strlen(rest) + 1);

		if (strcmp(g_ModCareerOff, ",") == 0) {
			g_ModCareerOff[0] = '\0';
		}
	} else if (!picked && !found) {
		const size_t len = strlen(g_ModCareerOff);

		if (len + strlen(key) < sizeof(g_ModCareerOff)) {
			// "" becomes ",12,", and ",12," becomes ",12,40,"
			strcat(g_ModCareerOff, len == 0 ? key : key + 1);
		}
	}
}

s32 modCareerPoolNumPicked(void)
{
	s32 i;
	s32 count = 0;

	for (i = 0; i < modCareerPoolCount(); i++) {
		if (modCareerPoolEligible(i)) {
			count++;
		}
	}

	return count;
}

s32 modCareerKindCount(s32 kind)
{
	s32 i;
	s32 count = 0;

	for (i = 0; i < modCareerPoolCount(); i++) {
		if (modCareerPoolKind(i) == kind) {
			count++;
		}
	}

	return count;
}

s32 modCareerKindNumPicked(s32 kind)
{
	s32 i;
	s32 count = 0;

	for (i = 0; i < modCareerPoolCount(); i++) {
		if (modCareerPoolKind(i) == kind && modCareerPoolPicked(i)) {
			count++;
		}
	}

	return count;
}

void modCareerKindPick(s32 kind, bool picked)
{
	s32 i;

	for (i = 0; i < modCareerPoolCount(); i++) {
		if (modCareerPoolKind(i) == kind) {
			modCareerPoolSetPicked(i, picked);
		}
	}
}

s32 modCareerLength(void)
{
	// The Gauntlet has no mission limit: it runs until the player is out.
	// (A "Mod.GauntletLength" left in an old pd.ini is ignored.)
	return MODCAREER_UNLIMITED;
}

bool modCareerIsOn(void)
{
	return g_ModCareerOn;
}

s32 modCareerMission(void)
{
	return g_ModCareerMission;
}

const char *modCareerGetStatus(void)
{
	if (g_ModCareerOn) {
		if (modCareerLength() == MODCAREER_UNLIMITED) {
			snprintf(g_ModCareerStatus, sizeof(g_ModCareerStatus), "Unlimited Gauntlet: mission %d\n", g_ModCareerMission + 1);
		} else {
			snprintf(g_ModCareerStatus, sizeof(g_ModCareerStatus), "Gauntlet: mission %d of %d\n",
					g_ModCareerMission + 1, modCareerLength());
		}
	} else if (g_ModCareerStatus[0] == '\0') {
		snprintf(g_ModCareerStatus, sizeof(g_ModCareerStatus), "Missions get harder as you go\n");
	}

	return g_ModCareerStatus;
}

s32 modCareerExtraWaveGuards(void)
{
	// the first increase is double (+2 for a step of 1), each one after is a single step
	const s32 level = g_ModCareerLevel[RAMP_GUARDS];

	return g_ModCareerOn && level > 0 ? (level + 1) * g_ModCareerStepGuards : 0;
}

s32 modCareerSpawnPercent(void)
{
	return 100; // the wave interval is no longer ramped
}

/** Seconds between reinforcement waves: a fixed 30 in the gauntlet. */
s32 modCareerWaveSeconds(void)
{
	return 30;
}

f32 modCareerAccuracyScale(void)
{
	return g_ModCareerOn ? 1.0f + g_ModCareerLevel[RAMP_ACCURACY] * g_ModCareerStepAccuracy * 0.01f : 1.0f;
}

f32 modCareerPlayerDamageScale(void)
{
	return 1.0f; // the ramp no longer touches damage
}

s32 modCareerShieldChance(void)
{
	return g_ModCareerOn && g_ModCareerModOn[MOD_SHIELDED] ? 10 : 0; // shown as 10%; the real chance is 5% (the roll in modCareerDress)
}

s32 modCareerGrenadierChance(void)
{
	return g_ModCareerOn && g_ModCareerModOn[MOD_GRENADIERS] ? MODCAREER_GRENADIER_PERCENT : 0;
}

/** True when the Gauntlet's "10% of enemies throw grenades" gave [chr] its grenades. */
bool modCareerChrIsGrenadier(struct chrdata *chr)
{
	s32 i = chr - g_ChrSlots;

	return g_ModCareerOn && (g_ModCareerModOn[MOD_GRENADIERS] || g_ModCareerDebugAllGrenades) && i >= 0 && i < MODCAREER_MAXMEMO && i < g_NumChrSlots
		&& g_ModCareerMemo[i].chrnum == chr->chrnum && g_ModCareerMemo[i].model == chr->model
		&& g_ModCareerMemo[i].grenadier;
}

/** Percent of guards that dual wield: the ramp's steps (Difficulty Increase). */
s32 modCareerAkimboChance(void)
{
	s32 pct;

	if (!g_ModCareerOn) {
		return 0;
	}

	pct = g_ModCareerLevel[RAMP_AKIMBO] * g_ModCareerStepAkimbo;

	return pct > 100 ? 100 : pct;
}

/** Guard respawn chance after applying the starting preset and difficulty increases. */
s32 modCareerRespawnChance(void)
{
	s32 pct = g_ModCareerOn ? g_ModCareerInitialRespawnChance
		+ g_ModCareerLevel[RAMP_RESPAWN] * g_ModCareerStepRespawn : 0;
	return pct > 100 ? 100 : pct;
}

s32 modCareerKillObjectives(void)
{
	if (!g_ModCareerOn) {
		return 0;
	}

	const s32 length = modCareerLength();
	// Unlimited: two objectives, one more every two missions, up to five.
	if (length == MODCAREER_UNLIMITED) {
		return 2 + MIN(g_ModCareerMission / 2, 3);
	}
	const s32 last = length - 1;
	return 2 + (3 * MIN(g_ModCareerMission, last) + last / 2) / last;
}

static bool modCareerWasUsed(s32 stage)
{
	s32 i;

	for (i = 0; i < g_ModCareerNumUsed; i++) {
		if (g_ModCareerUsed[i] == stage) {
			return true;
		}
	}

	return false;
}

/**
 * The next mission is one of the visible, picked maps. Prefer maps that
 * haven't appeared in this cycle. Returns -1 if none are eligible.
 */
static s32 modCareerChooseMap(void)
{
	s32 pick[MODCAREER_MAXPOOL];
	s32 fresh[MODCAREER_MAXPOOL];
	s32 num = 0;
	s32 numfresh = 0;
	const s32 count = modCareerPoolCount();
	s32 i;

	for (i = 0; i < count; i++) {
		if (modCareerPoolEligible(i)) {
			pick[num++] = i;
		}
	}

	if (num == 0) {
		return -1;
	}

	for (i = 0; i < num; i++) {
		if (!modCareerWasUsed(modCareerPoolStage(pick[i]))) {
			fresh[numfresh++] = pick[i];
		}
	}

	if (numfresh == 0 || g_ModCareerNumUsed == ARRAYCOUNT(g_ModCareerUsed)) {
		const s32 previous = g_ModCareerUsed[g_ModCareerNumUsed - 1];

		g_ModCareerNumUsed = 0;
		numfresh = 0;
		for (i = 0; i < num; i++) {
			if (modCareerPoolStage(pick[i]) != previous) {
				fresh[numfresh++] = pick[i];
			}
		}
		if (numfresh == 0) {
			fresh[numfresh++] = pick[0];
		}
	}

	{
		s32 combat[MODCAREER_MAXPOOL];
		s32 other[MODCAREER_MAXPOOL];
		s32 numcombat = 0;
		s32 numother = 0;

		for (i = 0; i < numfresh; i++) {
			const s32 kind = modCareerPoolKind(fresh[i]);
			if (kind == MODCAREER_KIND_ARENA || kind == MODCAREER_KIND_CUSTOM) {
				combat[numcombat++] = fresh[i];
			} else {
				other[numother++] = fresh[i];
			}
		}

		if (numcombat && (!numother || rngRandom() % 2 == 0)) {
			return combat[rngRandom() % numcombat];
		}
		return other[rngRandom() % numother];
	}
}

/**
 * Perfect Gauntlet: the run has entered every fun map. Only counts when the
 * "Hide unfun maps" filter is on and no fun map is switched off, checked when
 * the run starts and again at every mission (a run that ever fails it is out).
 */
static s32 g_ModAchvSeenStage[MODCAREER_MAXPOOL];
static s32 g_ModAchvNumSeen;
static bool g_ModAchvPerfectOk;

static bool modAchvPerfectPoolIsDefault(void)
{
	s32 i;
	s32 visible = 0;

	if (!g_ModCareerHideUnfunMaps) {
		return false;
	}

	for (i = 0; i < modCareerPoolCount(); i++) {
		if (modCareerPoolMapVisible(i)) {
			visible++;

			if (!modCareerPoolPicked(i)) {
				return false;
			}
		}
	}

	return visible > 0;
}

static void modAchvPerfectStart(void)
{
	g_ModAchvNumSeen = 0;
	g_ModAchvPerfectOk = modAchvPerfectPoolIsDefault();
}

static void modAchvPerfectEnter(s32 stage)
{
	s32 i;
	bool seen = false;

	if (!modAchvPerfectPoolIsDefault()) {
		g_ModAchvPerfectOk = false;
	}

	if (!g_ModAchvPerfectOk) {
		return;
	}

	for (i = 0; i < g_ModAchvNumSeen; i++) {
		if (g_ModAchvSeenStage[i] == stage) {
			seen = true;
		}
	}

	if (!seen && g_ModAchvNumSeen < ARRAYCOUNT(g_ModAchvSeenStage)) {
		g_ModAchvSeenStage[g_ModAchvNumSeen++] = stage;
	}

	for (i = 0; i < modCareerPoolCount(); i++) {
		s32 j;
		bool found = false;

		if (!modCareerPoolMapVisible(i)) {
			continue;
		}

		for (j = 0; j < g_ModAchvNumSeen; j++) {
			if (g_ModAchvSeenStage[j] == modCareerPoolStage(i)) {
				found = true;
			}
		}

		if (!found) {
			return;
		}
	}

	modAchvAward(MODACHV_PERFECTGAUNTLET);
}

static bool modCareerEnter(void)
{
	const s32 index = modCareerChooseMap();
	if (index < 0) {
		sysLogPrintf(LOG_WARNING, "gauntlet: no eligible maps");
		return false;
	}

	const s32 stage = modCareerPoolStage(index);
	const s32 kind = modCareerPoolKind(index);

	g_ModCareerUsed[g_ModCareerNumUsed++] = stage;
	MODCAREER_EACH {
		g_ModCareerBoonApplied = false;
		g_ModCareerBriefDone = false;
		g_ModCareerBoonPick = -1; // a boon is for the one mission it was picked for
		memset(g_ModCareerCharges, 0, sizeof(g_ModCareerCharges));
		g_ModCareerMineLayerHit = false;
		modCareerRollOffers();
	}
	memset(g_ModCareerGrenadeTally, 0, sizeof(g_ModCareerGrenadeTally));
	if (modCareerLength() == MODCAREER_UNLIMITED) {
		sysLogPrintf(LOG_NOTE, "gauntlet: mission %d on stage 0x%02x (%s)", g_ModCareerMission + 1, stage,
				modCareerPoolName(index));
	} else {
		sysLogPrintf(LOG_NOTE, "gauntlet: mission %d of %d on stage 0x%02x (%s)",
				g_ModCareerMission + 1, modCareerLength(), stage, modCareerPoolName(index));
	}

	g_ModOptions.randomendless = 0;
	g_ModOptions.randomversion = MODRANDOM_VERSION_DEFAULT;

#ifndef PLATFORM_N64
	const char *mapName = modCareerPoolName(index);
	snprintf(g_ModCareerMapName, sizeof(g_ModCareerMapName), "%s", mapName);
	g_ModCareerMapName[strcspn(g_ModCareerMapName, "\r\n")] = '\0';

	if (kind == MODCAREER_KIND_GEN) {
		// a fresh level from a fresh seed, run as an arena mission
		u32 genseed = (u32)rngRandom();

		if (genseed == 0) {
			genseed = 1;
		}

		const s32 layout = LEVELGEN_POOLID_LAYOUT(stage);
		bool started;

		sysLogPrintf(LOG_NOTE, "gauntlet: generated level, layout %d, seed %u", layout, genseed);

		// the entry's layout, for this level only (-1, an old entry: the seed's)
		modLevelGenForceTheme((layout >= 0 && layout < LG_LAYOUT_COUNT) || layout == LG_LAYOUT_STATION || layout == LG_LAYOUT_BUNKER2 || layout == LG_LAYOUT_COMPLEX ? layout : -1, -1);
		started = levelgenStart(genseed, g_LevelGenSizeSetting);
		modLevelGenForceTheme(-1, -1);

		if (started) {
			modAchvPerfectEnter(stage); // (seen only once it is really on its way)
			const LgLayout *generated = levelgenGetLayout();
			if (generated) {
				snprintf(g_ModCareerMapName, sizeof(g_ModCareerMapName), "%s", modLevelGenLayoutName(generated->theme.layout));
			}
			return true;
		}

		sysLogPrintf(LOG_WARNING, "gauntlet: the generated level did not start");
		return false;
	}

	if (kind == MODCAREER_KIND_ARENA || kind == MODCAREER_KIND_GE || kind == MODCAREER_KIND_CUSTOM) {
		// A Combat Simulator map is a Perfect Random mission by way of the
		// arena start the Combat Maps page uses (it arms the roll itself).
		// So is a GoldenEye level: its setup is an arena's (gelevels.c).
		modRunStartArenaMission(stage);
		modAchvPerfectEnter(stage);
		return true;
	}
#endif

	modAchvPerfectEnter(stage);

	// A Perfect Dark or GoldenEye mission. An arena mission just before it
	// left its flag on.
	modRunStop();
	modRandomArmMission();
	g_MissionConfig.iscoop = false;
	g_MissionConfig.isanti = false;
	g_MissionConfig.stagenum = stage;
	g_MissionConfig.difficulty = modGetRunDifficulty();
	modCoopSetupPlayers();
	g_MpTrackSwitchDue = true; // MOD: gauntlet music - each map draws its own track
	titleSetNextStage(stage);
	lvSetDifficulty(g_MissionConfig.difficulty);
	titleSetNextMode(TITLEMODE_SKIP);
	mainChangeToStage(stage);
	viBlack(true);
	return true;
}

void modCareerStart(void)
{
	s32 i;
	g_ModCareerOn = true;
	modRandomEventHistoryReset();
	modRandomAlienItemsSet(true);
	g_ModCareerMission = 0;
	g_ModCareerNumUsed = 0;
	memset(g_ModCareerLevel, 0, sizeof(g_ModCareerLevel));
	if (g_ModCareerStartPreset == 1) {
		for (i = 0; i < RAMP_COUNT; i++) g_ModCareerLevel[i] = 1;
	} else if (g_ModCareerStartPreset == 2) {
		g_ModCareerLevel[RAMP_ACCURACY] = 1;
	} else if (g_ModCareerStartPreset >= 3) {
		g_ModCareerLevel[RAMP_GUARDS] = g_ModCareerStartGuards < 0 ? 0 : g_ModCareerStartGuards > 10 ? 10 : g_ModCareerStartGuards;
		g_ModCareerLevel[RAMP_ACCURACY] = g_ModCareerStartAccuracy < 0 ? 0 : g_ModCareerStartAccuracy > 10 ? 10 : g_ModCareerStartAccuracy;
		g_ModCareerLevel[RAMP_AKIMBO] = g_ModCareerStartAkimbo < 0 ? 0 : g_ModCareerStartAkimbo > 10 ? 10 : g_ModCareerStartAkimbo;
		g_ModCareerLevel[RAMP_RESPAWN] = g_ModCareerStartRespawn < 0 ? 0 : g_ModCareerStartRespawn > 4 ? 4 : g_ModCareerStartRespawn;
	}
	g_ModCareerInitialRespawnChance = MODCAREER_BASE_RESPAWN_CHANCE + g_ModCareerLevel[RAMP_RESPAWN] * 25;
	g_ModCareerLevel[RAMP_RESPAWN] = 0;
	modCareerResetStats();
	modCareerClearAchievements();
	modAchvStartMission();
	modAchvClearNew();
	memset(g_ModAchvRun, 0, sizeof(g_ModAchvRun));
	g_ModAchvRunCursor = 0;
	modAchvPerfectStart();
	modCareerResetMods();
	g_ModCareerLastRamp = -1;
	g_ModCareerAnnounce = NULL;
	// Perfect Agent preserves the old opening accuracy step; other presets set
	// the opening point directly and the random ramp starts after mission one.
	g_ModCareerLastRamp = RAMP_ACCURACY;
	g_ModCareerAnnounce = NULL;
	MODCAREER_EACH {
		g_ModCareerCloakReward = false;
		g_ModCareerAlienReward = 0;
		g_ModCareerBlondReward = false;
		g_ModCareerCarryShield = 0.0f;
		g_ModCareerPermOwed = 0;
		memset(g_ModCareerPerm, 0, sizeof(g_ModCareerPerm));
		g_ModCareerMineLayerOffer = false;
		memset(g_ModCareerPermNew, 0, sizeof(g_ModCareerPermNew));
		g_ModCareerNumPermOffers = 0;
		g_ModCareerPermPending = false;
		g_ModCareerBoonPick = -1;
		g_ModCareerBoonPending = false;
	}
	g_ModCareerStatus[0] = '\0';
	modGhostDisarmTrial();
	g_ModOptions.randomendless = 0;
	g_ModCareerDebugStarted = false;
	g_ModCareerStartOption = false;
	// The Starting Mission option (earned with "Proved your worth", "Gauntlet Enjoyer"
	// and "Gauntlet Master": missions 9, 15, 20) starts at that mission exactly as the debug option does: the buffs, modifiers and
	// permanent boons of the eight missions skipped, no high score, and no
	// achievements in that run.
	if (g_ModCareerDebugStart9 || g_ModCareerDebugStart20
			|| (g_ModCareerStartMission >= 1 && modCareerStartOptionUnlocked(g_ModCareerStartMission))) {
		const s32 startat = g_ModCareerDebugStart20 ? 20
				: g_ModCareerDebugStart9 ? 9 : modCareerStartMissionNumber(g_ModCareerStartMission);

		// Debug: start as if missions 1-8 had been cleared: their enemy buffs,
		// modifiers and permanent boons (the picks before missions 4 and 7 are
		// the player's, offered one after the other).
		g_ModCareerDebugStarted = true;
		g_ModCareerStartOption = !g_ModCareerDebugStart9 && !g_ModCareerDebugStart20;
		for (g_ModCareerMission = 1; g_ModCareerMission <= startat - 1; g_ModCareerMission++) {
			modCareerRollRamp();
			if (g_ModCareerMission % 3 == 2) modCareerRollMod();
		}
		g_ModCareerMission = startat - 1;
		MODCAREER_EACH {
			g_ModCareerPermOwed = (startat - 1) / 3 - 1; // a pick per three cleared missions: this one and the rest owed
			modCareerRollPermOffers();
		}
		sysLogPrintf(LOG_NOTE, "gauntlet: debug start at mission %d", startat);
	}
	g_ModOptions.randomversion = MODRANDOM_VERSION_DEFAULT;
	if (!modCareerEnter()) {
		modCareerStop();
		return;
	}
	MODCAREER_EACH g_ModCareerBoonPending = modCareerBoonsLeft(); // the first mission offers a boon too
}

void modCareerStop(void)
{
	g_ModCareerOn = false;
	g_ModCareerAdvancePending = false;
	modRandomAlienItemsSet(false);
	g_ModCareerMission = 0;
}

/**
 * The second half of a cleared mission: pick the next one and start loading it.
 * False if there is no next map (the gauntlet is stopped and the stage ends as
 * an ordinary one).
 */
static bool modCareerAdvance(void)
{
	modAchvClearNew();
	if (g_ModCareerMission < INT_MAX - 1) {
		g_ModCareerMission++;
	}
	modCareerRollRamp();

	if (g_ModCareerMission % 3 == 2) {
		modCareerRollMod(); // the third map, the sixth...
	}
	if (g_ModCareerMission % 3 == 0) {
		MODCAREER_EACH modCareerRollPermOffers(); // three cleared, six cleared...: a permanent boon
	}
	MODCAREER_EACH g_ModCareerBoonPending = modCareerBoonsLeft();
	if (modCareerEnter()) {
		return true;
	}
	snprintf(g_ModCareerStatus, sizeof(g_ModCareerStatus),
			"Last gauntlet: stopped after %d missions\n", g_ModCareerStatMissions);
	g_ModCareerSummaryPending = true;
	g_ModCareerSummaryWon = false;
	modCareerStop();
	return false;
}

/**
 * A mission was cleared. Banks it and, if the gauntlet goes on, holds the
 * stage: the intermission is shown here, over the map just cleared, and
 * modCareerTick() loads the next map once the player dismisses it. True means
 * the caller must not end the stage.
 */
bool modCareerOnMissionComplete(void)
{
	sysLogPrintf(LOG_NOTE, "gauntlet: mission %d complete (gauntlet %s)", g_ModCareerMission + 1, g_ModCareerOn ? "on" : "off");

	if (!g_ModCareerOn) {
		return false;
	}

	{
		const s32 prevplayernum = g_Vars.currentplayernum;

		MODCAREER_EACH {
			if (each < PLAYERCOUNT()) {
				setCurrentPlayerNum(modCoopIsOn() ? each : prevplayernum);
				g_ModCareerCarryShield = !g_Vars.currentplayer->isdead ? playerGetShieldFracRaw() : 0.0f;
				modCareerBankShots();
			}
		}

		setCurrentPlayerNum(prevplayernum);
	}

	modCareerBankMap();
	MODCAREER_EACH modCareerBankIntermission(each);
	modAchvMissionCleared();
	modCareerBankAchievements();
	MODCAREER_EACH g_ModCareerMineLayerOffer = g_ModCareerMineLayerHit;
	g_ModCareerStatMissions = g_ModCareerMission + 1;
	// the high score is for Perfect Agent runs only
	s32 *const bestscore = modCoopIsOn() ? &g_ModCareerBestCoop : &g_ModCareerBest; // (co-op's is a score of its own)

	if (g_ModCareerStatMissions > *bestscore && modGetRunDifficulty() == DIFF_PA && !g_ModCareerDebugStarted) {
		*bestscore = g_ModCareerStatMissions;
#ifndef PLATFORM_N64
		configSave(CONFIG_PATH);
#endif
	}

	const s32 length = modCareerLength();
	if (length == MODCAREER_UNLIMITED || g_ModCareerStatMissions < length) {
#ifndef PLATFORM_N64
		g_ModCareerAdvancePending = true;
		return true;
#else
		return modCareerAdvance();
#endif
	}

	// The last one: the stage ends as an ordinary completed mission.
	snprintf(g_ModCareerStatus, sizeof(g_ModCareerStatus), "Last gauntlet: cleared all %d missions\n", modCareerLength());
	g_ModCareerSummaryPending = true;
	g_ModCareerSummaryWon = true;
	modCareerStop();
	return false;
}

void modCareerOnStageEnded(void)
{
	if (!g_ModCareerOn) {
		return;
	}

	sysLogPrintf(LOG_NOTE, "gauntlet: stage ended on mission %d - gauntlet over", g_ModCareerMission + 1);
	MODCAREER_EACH {
		if (each < PLAYERCOUNT()) modCareerBankShots();
	}
	modCareerBankMap();
	g_ModCareerStatMissions = g_ModCareerMission; // the one that ended it was not cleared
	g_ModCareerSummaryPending = true;
	g_ModCareerSummaryWon = false;
	if (modCareerLength() == MODCAREER_UNLIMITED) {
		snprintf(g_ModCareerStatus, sizeof(g_ModCareerStatus), "Last gauntlet: cleared %d missions\n", g_ModCareerStatMissions);
	} else {
		snprintf(g_ModCareerStatus, sizeof(g_ModCareerStatus), "Last gauntlet: failed on mission %d of %d\n",
				g_ModCareerMission + 1, modCareerLength());
	}
	modCareerStop();

#ifndef PLATFORM_N64
	// The Gauntlet is over, and so is whatever it armed: left on, the next
	// stage this game loads (Retry, or a mission picked from the menu) was
	// dealt as a Gauntlet arena - the Combat Simulator's setup file, no
	// weapons - and the player died in it again and again.
	modRunStop();
	modRandomDisarmMission();
#endif
}
