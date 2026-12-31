#ifndef IN_GAME_MODCOOP_H
#define IN_GAME_MODCOOP_H

#include <ultra64.h>
#include "types.h"

/**
 * Perfect Rogue co-op: a Gauntlet for more than one player on one machine. See
 * modcoop.c.
 *
 * It runs on the game's own co-op mode (g_Vars.coopplayernum >= 0). Alone, every
 * function here answers for the one player, so solo is as it was.
 */
#define MODCOOP_RESPAWN_WAIT60 (10 * 60) // how long a dead player waits (60 a second)
#define MODCOOP_MINHEALTH      0.01f     // "1 health": nobody is taken below this, nobody returns with less

extern s32 g_ModCoopPlayers;     // players the next Gauntlet starts with, 1 to MAX_PLAYERS
extern s32 g_ModCoopTestPlayers; // --coop-test N

void modCoopSetupPlayers(void);
void modCoopStageStarting(void);
void modCoopLoadPlayerConfigs(void);
bool modCoopIsOn(void);
bool modCoopIsPaused(void);
s32 modCoopNumAlive(void);
struct player *modCoopLead(void);
struct player *modCoopNearest(const struct coord *pos);
bool modCoopIsPlayerNum(s32 playernum);
s32 modCoopPlayerCount(void);
struct player *modCoopByTurn(void);
s32 modCoopRandomPlayerNum(void);
void modCoopSetSeek(struct chrdata *chr, s32 playernum, bool punishment);
struct player *modCoopSeekPlayer(struct chrdata *chr);
bool modCoopHasSeek(struct chrdata *chr);
bool modCoopIsPunishing(struct chrdata *chr);
void modCoopSetFight(struct chrdata *chr, s32 playernum);
bool modCoopKeepsPlayer(struct chrdata *chr);
s32 modCoopNextAlive(s32 playernum);
void modCoopAddTeam(u8 keep, u8 add);
void modCoopMessageAll(char *text, s32 type, u32 flags);
void modCoopHoldForMenu(void);
void modCoopTick(void);
bool modCoopCanRespawn(void);
void modCoopTakeRespawnHealth(void);
bool modCoopTakeSpawn(struct coord *pos, RoomNum *rooms, f32 *angle);
void modCoopRestoreShield(void);
bool modCoopEveryoneIsDead(void);
void modCoopTestTick(void);
void modCoopLobbyTestTick(void);
void modCoopEventsTestTick(void);
void modGuideTestTick(void);
void modWheelTestTick(void);
void modHelpersTestTick(void);
void modCoopBenchTick(void); // modstress.c

// The lobby (the Combat Simulator's setup screen, with Perfect Rogue's own menu in it)
extern s32 g_CoopBench;              // --coop-bench N (modstress.c)
extern s32 g_CoopBenchKills;
extern s32 g_CoopBenchWave;
extern s32 g_ModGuideTest;            // --guide-test N
extern s32 g_ModGuideTestStage;
extern s32 g_ModWheelTest;            // --wheel-test N
extern s32 g_ModHelpersTest;          // --helpers-test N
extern s32 g_ModCoopEventsFrom;
extern s32 g_ModCoopEventsTest;      // --coop-events-test N
extern s32 g_ModCoopLobbyTest;       // --coop-lobby-test N
extern u32 g_ModCoopTestButtons[MAX_PLAYERS];
extern s32 g_ModCoopBody[MAX_PLAYERS]; // who each player is, as the Combat Simulator numbers them
extern s32 g_ModCoopHead[MAX_PLAYERS];
extern s32 g_ModCoopPicked[MAX_PLAYERS]; // whether they chose that; if not they look like a co-op partner
void modCoopPlayerLook(s32 slot, s32 *bodynum, s32 *headnum);
u32 modCoopSlots(void);              // the players taking part, a bit each (they are their controllers' numbers)
bool modCoopLobbyIsOpen(void);
bool modCoopJoinOffered(void);
bool modRogueMenuIsOpen(void);
void modRogueMenuTick(void);
bool modCoopJoinTick(s32 i);
void modCoopStartAlone(void);
bool modCoopLobbyReturn(void);
void modCoopLobbyTick(void);
void modCoopLobbyLeft(void);
void modCoopLobbyClosed(void);
void modCoopLobbyStart(void);
bool modCoopLobbyIsReady(s32 i);
bool modCoopChooseBodyAndHead(s32 *bodynum, s32 *headnum);

// port/src/randommenu.c
void randomMenuSummaryReopen(s32 playernum);
bool randomMenuIsJoinPage(struct menudialogdef *dialogdef);
void randomMenuGauntletBegin(void);
extern struct menudialogdef g_PerfectRandomMenuDialog;
extern struct menudialogdef g_CoopLobbyDialog;
extern struct menudialogdef g_CoopPlayerOptionsDialog;
void modCoopLobbyJoined(s32 i);
extern struct menudialogdef g_GameplayHelpersDialog;
void gameplayHelpersOpen(s32 player); // randommenu.c: that player's Gameplay Helpers page

#endif
