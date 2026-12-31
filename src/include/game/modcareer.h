#ifndef IN_GAME_MODCAREER_H
#define IN_GAME_MODCAREER_H

#include <ultra64.h>
#include <stddef.h>
#include "types.h"

/**
 * Perfect Random Gauntlet: a chain of complete randomized missions, each harder
 * than the last. See modcareer.c.
 *
 * (The "career" names are from the first stub and are kept so the hooks that
 * already call them - modoptions.c's wave size - did not have to move.)
 */
#define MODCAREER_UNLIMITED 0
#define MODCAREER_MINMISSIONS 4
#define MODCAREER_DEFAULTMISSIONS 6
#define MODCAREER_MAXMISSIONS 20

// The kinds of map a gauntlet can be dealt, in the order the pool lists them.
#define MODCAREER_KIND_SOLO  0 // a Perfect Dark mission
#define MODCAREER_KIND_GE    1 // a GoldenEye mission (GE Plus)
#define MODCAREER_KIND_ARENA 2 // a Combat Simulator map
#define MODCAREER_KIND_GEN   3 // a generated level (levelgenstage.c)
#define MODCAREER_KIND_CUSTOM 4
#define MODCAREER_NUMKINDS   5
#define MODCAREER_MAXPOOL    256

// The gauntlet's settings, saved in pd.ini (port/src/main.c) and edited from
// the Perfect Random > Gauntlet page.
extern s32 g_ModCareerLength;
extern s32 g_ModCareerBest;         // most missions cleared in one Perfect Agent run

// Perfect Rogue achievements (the Achievements page). Each is earned in a
// Gauntlet mission and remembers the highest difficulty it was done on:
// 0 = not yet, 1 = Agent (bronze), 2 = Special Agent (silver), 3 = Perfect Agent (gold).
// Saved in pd.ini (Mod.Achv*), not in the agent's profile, like the high score.
#define MODACHV_PACIFIST   0
#define MODACHV_PERFECTAIM 1
#define MODACHV_BANDIT     2
#define MODACHV_ACCIDENTS  3
#define MODACHV_WORTH      4 // "Proved your worth": clear mission 10; unlocks the Gauntlet's Starting Mission option
#define MODACHV_PERFECTGAUNTLET 5 // "Perfect Gauntlet": a Gauntlet run that has seen every fun map
#define MODACHV_ENJOYER    6 // "Gauntlet Enjoyer": clear mission 18; unlocks starting at mission 15
#define MODACHV_MASTER     7 // "Gauntlet Master": clear mission 25; unlocks starting at mission 20
#define MODACHV_COUNT      8
extern s32 g_ModCareerStartMission; // the Gauntlet's Starting Mission option: 0 = mission 1, 1 = mission 9 (needs Proved your worth), 2 = mission 15 (Gauntlet Enjoyer), 3 = mission 20 (Gauntlet Master)
s32 modCareerStartMissionNumber(s32 option); // the mission an option starts at
bool modCareerStartOptionUnlocked(s32 option);
bool modCareerStartMissionUnlocked(void);
extern s32 g_ModAchvLevel[MODACHV_COUNT];
extern s32 g_ModAchvLevelCoop[MODACHV_COUNT]; // co-op's own
extern s32 g_ModCareerBestCoop;
s32 *modAchvLevels(void); // co-op's own when it is co-op's menu or Gauntlet
struct prop;
s32 modCareerMe(void);               // the player the Gauntlet's own things are those of
s32 modCareerActAs(s32 playernum);   // ...for a while: returns what to put back
bool modCareerPropHasPerm(struct prop *prop, s32 perm);
bool modCareerWindowsPending(void);
const char *modAchvName(s32 index);
const char *modAchvDescription(s32 index);
extern s32 g_ModCareerHideUnfunMaps;
#define MODCAREER_NUMEVENTS 8
#define MODCAREER_BASE_WAVE_SIZE 2
#define MODCAREER_BASE_RESPAWN_CHANCE 25
#define MODCAREER_EVENT_SETTINGS_MASK 0x3ff // bit 1 stays reserved for removed Simulant Deathmatch
extern s32 g_ModCareerDebugStart20; // Debug: as Start9, but as if 19 missions were cleared
extern s32 g_ModCareerDebugStart9;   // Debug: start the gauntlet as if mission 9 (buffs, modifiers and permanent boons of 8 cleared missions)
extern s32 g_ModCareerDebugAllGrenades; // Debug: every enemy throws grenades
extern s32 g_ModCareerDebugAlienWar; // Debug: add Alien War to the special events
extern s32 g_ModCareerEventsOff;       // special events left out: bit n is event n + 1
const char *modCareerEventName(s32 index);
s32 modCareerEventKind(s32 index);    // compact menu index to saved/internal event number
bool modCareerEventAllowed(s32 kind);  // saved/internal event number 1..6
extern char g_ModCareerOff[1536];    // the maps left out: stage numbers, comma separated
extern s32 g_ModCareerStepGuards;   // extra guards per wave, per mission
extern s32 g_ModCareerStepSpawn;    // % faster waves, per mission
extern s32 g_ModCareerStepAccuracy; // % enemy accuracy, per mission
extern s32 g_ModCareerStepAkimbo;   // % more guards dual wielding, per mission
extern s32 g_ModCareerStepRespawn;
extern s32 g_ModCareerStepDamage;   // % damage to the player, per mission
// Starting difficulty preset and the saved Custom starting points.
extern s32 g_ModCareerStartPreset;
extern s32 g_ModCareerStartGuards;
extern s32 g_ModCareerStartAccuracy;
extern s32 g_ModCareerStartAkimbo;
extern s32 g_ModCareerStartRespawn;

bool modCareerIsOn(void);
void modCareerStart(void);
void modCareerStop(void);

// A gauntlet mission was completed. True when the next one has been started,
// false when that was the last (the caller then ends the stage as usual).
bool modCareerOnMissionComplete(void);

// The stage is ending for any other reason (death, abort): the gauntlet is over.
void modCareerOnStageEnded(void);

s32 modCareerMission(void);           // 0-based index of the mission being played
s32 modCareerLength(void);            // mission limit, or MODCAREER_UNLIMITED
const char *modCareerGetStatus(void); // one line for the menu

// The pool: every map a gauntlet could be dealt, built from what is installed.
s32 modCareerPoolCount(void);
s32 modCareerPoolKind(s32 index);
s32 modCareerPoolStage(s32 index);
const char *modCareerPoolName(s32 index);
bool modCareerPoolMapVisible(s32 index);
bool modCareerPoolPicked(s32 index);
void modCareerPoolSetPicked(s32 index, bool picked);
s32 modCareerPoolNumPicked(void);
s32 modCareerKindNumPicked(s32 kind);
s32 modCareerKindCount(s32 kind);
void modCareerKindPick(s32 kind, bool picked); // all of a kind on or off

// Difficulty ramp, by mission. All are neutral (1.0 / 0 / 100) when no
// gauntlet is on.
s32 modCareerExtraWaveGuards(void);  // added to Enemies Per Wave
s32 modCareerWaveSeconds(void);
s32 modCareerSpawnPercent(void);     // % of the Spawn Interval (lower = faster)
f32 modCareerAccuracyScale(void);    // enemy accuracy
s32 modCareerShieldChance(void);       // % of guards with a shield
s32 modCareerGrenadierChance(void);   // % of guards that throw grenades
bool modCareerChrIsGrenadier(struct chrdata *chr); // this guard was given grenades by the Gauntlet
s32 modCareerAkimboChance(void);       // % of guards that dual wield
s32 modCareerRespawnChance(void);      // % chance a dead guard returns
f32 modCareerPlayerDamageScale(void);// damage enemies do to the player

// Kill objectives a mission asks for: 2 on the first, 5 on the last, between
// on the ones in the middle. 0 when no gauntlet is on (the roll's own count).
s32 modCareerKillObjectives(void);

// Boons: after each mission the player picks one for the missions that follow;
// it applies to that one mission only.
#define MODCAREER_NUM_OFFERS 10
s32 modCareerBoonCount(void);          // how many are on offer this mission
bool modCareerAchievementsShown(void); // true when there is a previous mission to list
void modCareerAchievementText(s32 index, char *buf, size_t size); // line of the achievement list (3 of them)
struct prop;
void modCareerNoteHit(struct chrdata *chr, struct prop *aprop, bool gunfire); // the player hit a chr (gunfire: not a punch, whip or dart)
const char *modCareerBoonLabel(s32 slot); // the text of offer slot
bool modCareerBoonPending(void);      // a pick is owed before the mission is played
void modCareerBoonTake(s32 slot);     // the player's pick (an offer slot)

// Permanent boons: offered after every third mission cleared, kept for the run.
enum {
	MODCAREER_PERM_PHONE,      // Free Friend Phone (every mission)
	MODCAREER_PERM_KNIFE,      // Knife Expert: max knives, and they one-shot anything, shield or not
	MODCAREER_PERM_PSYCHOSIS_KNIVES,
	MODCAREER_PERM_PROXIMITY_MINER, // Proximity Miner: 5 proximity mines every mission
	MODCAREER_PERM_POCKET_SENTRY,   // Pocket Sentry: a throwable laptop sentry, 150 rounds, every mission
	// Offered only once every one above is owned (the list is refreshed with these)
	MODCAREER_PERM_AKIMBO_SMG, // Akimbo SMG Master: a second SMG of a kind picked up goes in the other hand
	MODCAREER_PERM_GRENADES,   // Grenade Master: 8 grenades at the start of every mission
	MODCAREER_PERM_VAMPIRE,    // Vampire Knives: every combat knife kill gives shield
	MODCAREER_PERM_NBOMBS,     // Neutron Dropper: 3 N-Bombs at the start of every mission
	MODCAREER_PERM_COUNT
};
#define MODCAREER_PERM_FIRST_REFRESH MODCAREER_PERM_AKIMBO_SMG
#define MODCAREER_VAMPIRE_SHIELD 0.1f // a knife kill, on top of the 10% a thrown knife to the head gives
#define MODCAREER_DROPPER_NBOMBS 3    // Neutron Dropper
#define MODCAREER_MASTER_GRENADES 8   // Grenade Master: in place of the usual 3
bool modCareerPermPending(void);       // a permanent pick is owed before the mission is played
s32 modCareerPermCount(void);          // how many are on offer
const char *modCareerPermLabel(s32 slot);
void modCareerPermTake(s32 slot);
bool modCareerHasPerm(s32 perm);
bool modCareerCanPairPickup(s32 weaponnum); // Akimbo SMG Master: another of this SMG would make a pair
#define MODCAREER_POCKET_SENTRIES 2     // thrown per mission with the Pocket Sentry boon
#define MODCAREER_POCKET_SENTRY_AMMO 250 // (255 would be unlimited)

// Kill types for the closing screen past the weapon numbers: sentries count
// on their own, not as the gun their shots are modelled on.
#define MODCAREER_KILL_LAPTOPSENTRY (WEAPON_PSYCHOSIS_KNIFE + 1)
#define MODCAREER_KILL_POCKETSENTRY (WEAPON_PSYCHOSIS_KNIFE + 2)
#define MODCAREER_KILLSLOTS         (WEAPON_PSYCHOSIS_KNIFE + 3)
extern s32 g_ModCareerSentryShot; // while a player's sentry shot is applied: its kill type, else 0
s32 modCareerPocketSentries(void);     // Pocket Sentries left this mission
void modCareerUsePocketSentry(void);
bool modCareerPocketSentryOwned(void);
void modCareerDebugGivePocketSentries(void);
f32 modCareerCivShieldScale(void);     // 2.0: a civilian kill always gives double shield
// Mine Layer: 4 enemies killed by one of the player's grenades earns it as an offer next mission.
void modCareerGrenadeExploding(bool on); // a player grenade is exploding: explosions made now are its
s16 modCareerGrenadeTag(void);           // the id to give an explosion being made
void modCareerGrenadeSource(s16 id);     // damage from this grenade's explosion is being dealt (0: not)
s32 modCareerChargesLeft(s32 weaponnum); // Friend Phone / Riot Button charges held (-1 for anything else)
bool modCareerSpendCharge(s32 weaponnum); // a Friend Phone / Riot Button was used: true if another is left (keep the item)
void modCareerCloakReward(void);
void modCareerAlienWarReward(bool maian); // offer a faction reward on the next map
void modCareerBlondReward(void); // offer the Devastator boon on the next map
struct chrdata;
void modCareerRecordDeath(struct chrdata *chr, s32 aplayernum); // a chr died (aplayernum >= 0: by the player)
void modCareerRecordKnockout(struct chrdata *chr);
bool modCareerLeaveToGauntletPage(void); // the closing screen's button: back to the Gauntlet page, not the title
bool modCareerGauntletPageDue(void);
void modCareerGauntletPageDone(void);
bool modCareerSummaryTake(bool *won); // true once after a gauntlet ends: show its closing screen
#define MODCAREER_SUMMARY_LINES 13
#define MODCAREER_SUMMARY_LINELEN 72
#define MODCAREER_HITS_LINES 6
#define MODCAREER_WEAPONS_LINES 6
void modCareerSummaryText(char lines[][MODCAREER_SUMMARY_LINELEN], char *title, size_t titlesize); // page 1: the run
void modCareerSummaryHitsText(char lines[][MODCAREER_SUMMARY_LINELEN]);    // page 2: where the player's hits landed
void modCareerSummaryWeaponsText(char lines[][MODCAREER_SUMMARY_LINELEN]); // page 3: the weapons most used on NPCs
// The intermission: after a mission is cleared, a window at the start of the next one shows that mission's stats alone.
#define MODCAREER_INTERMISSION_LINES 19 // 14 of stats, then up to 5 achievements earned (a row with no text is hidden)
bool modCareerIntermissionPending(void);
void modCareerIntermissionAck(void); // its Continue button
void modCareerIntermissionText(char lines[][MODCAREER_SUMMARY_LINELEN], char *title, size_t titlesize);
void modAchvRunBegin(void);                                   // the run ended: start the achievement popups over
bool modAchvRunNext(char lines[][MODCAREER_SUMMARY_LINELEN], char *title, size_t titlesize); // the next unlocked achievement's popup text (false: none left)
struct gset;
struct prop;
// The player's gun (or knife) hit an NPC, in the damage code.
void modCareerRecordWeaponHit(struct chrdata *chr, struct gset *gset, struct prop *aprop, s32 hitpart);
// The player is about to psychosis an NPC (call before the flag is set).
void modCareerNoteSurrender(struct chrdata *chr);
void modCareerNotePsychosis(struct chrdata *chr, struct prop *aprop);
bool modCareerObjectiveAkimbo(void);   // the modifier makes every kill target dual wield (not the Farsight)
bool modCareerObjectiveShield(void);   // the modifier gives kill targets shields
void modCareerModsText(char *buf, size_t size); // "Modifiers: ..." for the briefing
void modCareerTickMods(void);          // once a frame: the enemy modifiers
void modCareerBriefAck(void);         // the enemy briefing was confirmed
const char *modCareerRampNew(void);
const char *modCareerModNew(void);
const char *modCareerRampNote(void);  // what the last mission made worse
void modCareerTick(void);             // once a frame while a mission is played
#ifndef PLATFORM_N64
Gfx *modCareerRenderHudNames(Gfx *gdl);
#endif


#endif
