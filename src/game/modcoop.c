#include <ultra64.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "constants.h"
#include "game/activemenu.h"
#include "game/body.h"
#include "game/bondgun.h"
#include "game/chraction.h"
#include "game/chr.h"
#include "game/gamefile.h"
#include "game/hudmsg.h"
#include "game/music.h"
#include "game/inv.h"
#include "game/lv.h"
#include "game/menu.h"
#include "game/modalarm.h"
#include "game/modcareer.h"
#include "game/modcoop.h"
#include "game/modguide.h"
#include "game/modheads.h"
#include "game/modoptions.h"
#include "game/modrandom.h"
#include "game/modrun.h"
#include "game/mplayer/ingame.h"
#include "game/mplayer/mplayer.h"
#include "game/player.h"
#include "game/playermgr.h"
#include "game/prop.h"
#include "game/propobj.h"
#include "game/atan2f.h"
#include "game/title.h"
#include "bss.h"
#include "lib/collision.h"
#include "lib/joy.h"
#include "lib/main.h"
#include "lib/music.h"
#include "lib/rng.h"
#include <math.h>
#include "data.h"
#include "types.h"
#include "system.h"

/**
 * Perfect Rogue co-op: a Gauntlet for more than one player on one machine.
 *
 * Under it is the game's own co-op mode, which brings the guards' idea of whose
 * player they are after (chr->p1p2), a team that does not shoot itself, and an
 * inventory that outlives a death. What the mod adds is here:
 *
 * - Who "the player" is. The mod's rules were written for one player and asked
 *   for g_Vars.bond. They ask for modCoopLead() now: the first player still
 *   alive. So the mission goes on when player 1 is down.
 * - Dying: ten seconds' wait, then a new life beside a living teammate, paid for
 *   by everyone alive (modCoopTakeRespawnHealth()).
 */

s32 g_ModCoopPlayers = 1;
s32 g_ModCoopTestPlayers = 0;

static bool g_ModCoopArmed;            // the stage being loaded or played is one of ours
static bool g_ModCoopConfigsIn;        // player 1's solo settings are in slot 0 (see modCoopLoadPlayerConfigs())
static bool g_ModCoopHold;             // the match is paused for one of the mod's own windows
// Who each guard is after, by chrnum. A new model in the slot is a new guard.
static struct {
	struct model *model;
	s8 seek;         // the player it seeks, -1 for whoever is nearest
	bool punishment; // sent for that player's civilian: back to them once they are up again
	s8 fight;        // the player whose attacker slot it holds, -1 for none
} g_ModCoopGuards[1024];

static f32 g_ModCoopShield[MAX_PLAYERS]; // what a new life is owed beyond full health

static s32 modCoopWantedPlayers(void)
{
	return g_ModCoopPlayers < 1 ? 1 : g_ModCoopPlayers > MAX_PLAYERS ? MAX_PLAYERS : g_ModCoopPlayers;
}

/**
 * Who the next stage is for. Every place that starts one of the mod's missions
 * asks here, where each used to say "one player" for itself.
 */
void modCoopSetupPlayers(void)
{
	const s32 count = g_CoopBench > 0 ? MIN(g_CoopBench, MAX_PLAYERS) : modCareerIsOn() ? modCoopWantedPlayers() : 1;

	g_Vars.bondplayernum = 0;
	g_Vars.coopplayernum = count > 1 ? 1 : -1;
	g_Vars.antiplayernum = -1;
	setNumPlayers(count);

	g_ModCoopArmed = count > 1;

	if (g_ModCoopArmed) {
		g_Vars.coopfriendlyfire = false;
		g_Vars.coopradaron = true;
		g_Vars.numaibuddies = 0;
	}
}

static void modCoopSwapConfigs(void)
{
	const struct mpplayerconfig tmp = g_PlayerConfigsArray[MAX_PLAYERS];

	g_PlayerConfigsArray[MAX_PLAYERS] = g_PlayerConfigsArray[0];
	g_PlayerConfigsArray[0] = tmp;
	g_ModCoopConfigsIn = !g_ModCoopConfigsIn;
}

/** A stage is about to load (pdmain.c), its players known. */
void modCoopStageStarting(void)
{
	if (g_ModCoopHold) {
		g_ModCoopHold = false;
		mpSetPaused(MPPAUSEMODE_UNPAUSED);
	}

	memset(g_ModCoopShield, 0, sizeof(g_ModCoopShield));
	memset(g_ModCoopGuards, 0, sizeof(g_ModCoopGuards));

	if (g_Vars.coopplayernum < 0) {
		g_ModCoopArmed = false;
	}

	if (!g_ModCoopArmed && g_ModCoopConfigsIn) {
		modCoopSwapConfigs();
	}
}

/**
 * The settings each player plays with (mpReset()). A lone player's are kept in
 * the slot after the four players'; in co-op player 1 plays from slot 0, so the
 * two change places once and go back when the co-op is over. (The stock co-op
 * swaps at every stage and back at every endscreen, which a Gauntlet has none of.)
 */
void modCoopLoadPlayerConfigs(void)
{
	s32 playernum = 0;
	s32 i;

	if (!g_ModCoopConfigsIn) {
		modCoopSwapConfigs();
	}

	for (i = 0; i < MAX_PLAYERS && playernum < PLAYERCOUNT(); i++) {
		if (g_MpSetup.chrslots & MPCHRSLOT(i)) {
			g_Vars.playerstats[playernum].mpindex = i;
			g_PlayerConfigsArray[i].contpad1 = i;
			g_PlayerConfigsArray[i].contpad2 = 0;
			g_PlayerConfigsArray[i].base.displayoptions |= MPDISPLAYOPTION_RADAR;
			playernum++;
		}
	}

	g_MpNumChrs = playernum;
}

bool modCoopIsOn(void)
{
	return g_ModCoopArmed && g_Vars.coopplayernum >= 0 && !g_Vars.normmplayerisrunning;
}

/** The game stands still: by the solo pause, or by the one split screen uses. */
bool modCoopIsPaused(void)
{
	return lvIsPaused() || (modCoopIsOn() && mpIsPaused());
}

static bool modCoopIsAlive(const struct player *player)
{
	return player && player->prop && player->prop->chr && !player->isdead;
}

s32 modCoopNumAlive(void)
{
	s32 count = 0;
	s32 i;

	for (i = 0; i < PLAYERCOUNT(); i++) {
		if (modCoopIsAlive(g_Vars.players[i])) {
			count++;
		}
	}

	return count;
}

/** The first player alive: whose tick runs what is done once a frame. Player 1 when there is no one. */
struct player *modCoopLead(void)
{
	s32 i;

	if (modCoopIsOn()) {
		for (i = 0; i < PLAYERCOUNT(); i++) {
			if (modCoopIsAlive(g_Vars.players[i])) {
				return g_Vars.players[i];
			}
		}
	}

	return g_Vars.bond;
}

/** The living player nearest a point. */
struct player *modCoopNearest(const struct coord *pos)
{
	struct player *nearest = NULL;
	f32 best = 0;
	s32 i;

	if (modCoopIsOn()) {
		for (i = 0; i < PLAYERCOUNT(); i++) {
			struct player *player = g_Vars.players[i];

			if (modCoopIsAlive(player)) {
				const f32 x = player->prop->pos.x - pos->x;
				const f32 y = player->prop->pos.y - pos->y;
				const f32 z = player->prop->pos.z - pos->z;
				const f32 dist = x * x + y * y + z * z;

				if (nearest == NULL || dist < best) {
					nearest = player;
					best = dist;
				}
			}
		}
	}

	return nearest ? nearest : modCoopLead();
}

/** Whether a kill's player number is one of the people playing. */
bool modCoopIsPlayerNum(s32 playernum)
{
	return modCoopIsOn() ? playernum >= 0 && playernum < PLAYERCOUNT() : playernum == g_Vars.bondplayernum;
}

/** The number of players: what the hunter waves are multiplied by. */
s32 modCoopPlayerCount(void)
{
	return modCoopIsOn() ? PLAYERCOUNT() : 1;
}

/** Each living player in turn, a frame each: what a camera or a turret looks for. */
struct player *modCoopByTurn(void)
{
	return g_Vars.players[modCoopNextAlive(g_Vars.lvframenum % PLAYERCOUNT())];
}

/** One of the living, by chance. */
s32 modCoopRandomPlayerNum(void)
{
	const s32 alive = modCoopIsOn() ? modCoopNumAlive() : 0;
	s32 pick = alive > 1 ? (s32) ((rngRandom() >> 8) % (u32) alive) : 0;
	s32 i;

	for (i = 0; i < PLAYERCOUNT() && alive > 0; i++) {
		if (modCoopIsAlive(g_Vars.players[i]) && pick-- == 0) {
			return i;
		}
	}

	return playermgrGetPlayerNumByProp(modCoopLead()->prop);
}

/** The next living player after this one (the AI scripts' "try the other player"). */
s32 modCoopNextAlive(s32 playernum)
{
	s32 i;

	for (i = 1; i <= PLAYERCOUNT(); i++) {
		const s32 next = (playernum + i) % PLAYERCOUNT();

		if (modCoopIsAlive(g_Vars.players[next])) {
			return next;
		}
	}

	return playernum;
}

/**
 * A hunter seeks one player and no other for as long as that player lives; a
 * punishment guard seeks the one who killed the civilian. Either may still take
 * an attacker's place against another player it runs into (hunters only), which is
 * modCoopSetFight()'s business and does not change whom it seeks.
 */
void modCoopSetSeek(struct chrdata *chr, s32 playernum, bool punishment)
{
	const s32 id = chr->chrnum & 1023;

	if (!modCoopIsOn()) {
		return;
	}

	g_ModCoopGuards[id].model = chr->model;
	g_ModCoopGuards[id].seek = playernum;
	g_ModCoopGuards[id].punishment = punishment;
	g_ModCoopGuards[id].fight = -1;
	chr->p1p2 = playernum;
}

bool modCoopHasSeek(struct chrdata *chr)
{
	const s32 id = chr->chrnum & 1023;

	return modCoopIsOn() && g_ModCoopGuards[id].model == chr->model && g_ModCoopGuards[id].seek >= 0;
}

bool modCoopIsPunishing(struct chrdata *chr)
{
	return modCoopHasSeek(chr) && g_ModCoopGuards[chr->chrnum & 1023].punishment;
}

/** The player a guard goes for: its own, or the nearest for a guard that has none. */
struct player *modCoopSeekPlayer(struct chrdata *chr)
{
	const s32 id = chr->chrnum & 1023;

	if (!modCoopHasSeek(chr)) {
		return chr->prop ? modCoopNearest(&chr->prop->pos) : modCoopLead();
	}

	if (!modCoopIsAlive(g_Vars.players[g_ModCoopGuards[id].seek])) {
		if (modCoopNumAlive() == 0 || g_ModCoopGuards[id].punishment) {
			return modCoopNearest(&chr->prop->pos); // until the one it was sent for is back
		}

		g_ModCoopGuards[id].seek = modCoopRandomPlayerNum(); // theirs is dead: another, for good
	}

	return g_Vars.players[g_ModCoopGuards[id].seek];
}

/** The player whose attacker's place a guard has taken, or -1 when it has none. */
void modCoopSetFight(struct chrdata *chr, s32 playernum)
{
	const s32 id = chr->chrnum & 1023;

	if (!modCoopIsOn()) {
		return;
	}

	if (g_ModCoopGuards[id].model != chr->model) {
		g_ModCoopGuards[id].model = chr->model;
		g_ModCoopGuards[id].seek = -1;
		g_ModCoopGuards[id].punishment = false;
	}

	g_ModCoopGuards[id].fight = playernum;

	if (playernum >= 0) {
		struct prop *prop = g_Vars.players[playernum]->prop;

		chr->p1p2 = playernum;

		if (chr->target >= 0 && g_Vars.props[chr->target].type == PROPTYPE_PLAYER && &g_Vars.props[chr->target] != prop) {
			chr->target = prop - g_Vars.props;
		}
	}
}

/** Whose player is settled here, so the AI scripts may not swap it for another. */
bool modCoopKeepsPlayer(struct chrdata *chr)
{
	const s32 id = chr->chrnum & 1023;

	return modCoopHasSeek(chr) || (modCoopIsOn() && g_ModCoopGuards[id].model == chr->model && g_ModCoopGuards[id].fight >= 0);
}

/** Every player's team: the bits of keep it has, and those of add. */
void modCoopAddTeam(u8 keep, u8 add)
{
	s32 i;

	for (i = 0; i < PLAYERCOUNT(); i++) {
		struct player *player = g_Vars.players[i];

		if (player && player->prop && player->prop->chr) {
			player->prop->chr->team = (player->prop->chr->team & keep) | add;
		}
	}
}

/** A message for everyone, each in their own part of the screen. */
void modCoopMessageAll(char *text, s32 type, u32 flags)
{
	const s32 prevplayernum = g_Vars.currentplayernum;
	s32 i;

	if (!modCoopIsOn()) {
		hudmsgCreateWithFlags(text, type, flags);
		return;
	}

	for (i = 0; i < PLAYERCOUNT(); i++) {
		setCurrentPlayerNum(i);
		hudmsgCreateWithFlags(text, type, flags);
	}

	setCurrentPlayerNum(prevplayernum);
}

/** One of the mod's own windows (briefing, boon, intermission) has opened: everyone waits for it. */
void modCoopHoldForMenu(void)
{
	if (modCoopIsOn()) {
		mpSetPaused(MPPAUSEMODE_PAUSED);
		g_ModCoopHold = true;
	}
}

/** Every player's tick (modRandomTick()). */
void modCoopTick(void)
{
	struct player *player = g_Vars.currentplayer;

	if (!modCoopIsOn() || !player) {
		return;
	}

	// someone's pause menu is open: the game waits, as it does for one player
	if (!g_ModCoopHold && !g_MainIsEndscreen && g_MenuData.root == MENUROOT_MPPAUSE
			&& g_Menus[g_Vars.currentplayerstats->mpindex].curdialog && !mpIsPaused()) {
		modCoopHoldForMenu();
	}

	if (g_ModCoopHold) {
		bool open = false;
		s32 i;

		for (i = 0; i < PLAYERCOUNT(); i++) {
			if (g_Menus[g_Vars.playerstats[i].mpindex].curdialog) {
				open = true;
			}
		}

		if (!open && !modCareerWindowsPending()) {
			g_ModCoopHold = false;
			mpSetPaused(MPPAUSEMODE_UNPAUSED);
		}
	}

	// the wait before a new life; deadtimer is the Combat Simulator's own, and
	// its countdown is drawn from it (mpRenderModalText())
	if (!player->isdead) {
		player->deadtimer = -1;
	} else if (player->deadtimer < 0) {
		player->deadtimer = TICKS(MODCOOP_RESPAWN_WAIT60);
	} else if (player->deadtimer > 0) {
		player->deadtimer -= g_Vars.lvupdate60;

		if (player->deadtimer < 0) {
			player->deadtimer = 0;
		}
	}
}

/** Whether the current, dead player may ask for their new life now. */
bool modCoopCanRespawn(void)
{
	return g_Vars.currentplayer->isdead && g_Vars.currentplayer->deadtimer == 0 && modCoopNumAlive() > 0;
}

/**
 * The current player's new life, paid for by the living. It is worth half of what
 * they have on average, health and shield together, and they pay it in equal
 * parts, shield first. Nobody is taken below MODCOOP_MINHEALTH and nobody comes
 * back with less, so a teammate with 1 health gives a life of 1 and keeps theirs.
 */
void modCoopTakeRespawnHealth(void)
{
	const s32 prevplayernum = g_Vars.currentplayernum;
	const s32 alive = modCoopNumAlive();
	f32 total = 0;
	f32 share;
	f32 life = 0;
	s32 i;

	if (alive <= 0) {
		return;
	}

	for (i = 0; i < PLAYERCOUNT(); i++) {
		if (modCoopIsAlive(g_Vars.players[i])) {
			total += g_Vars.players[i]->bondhealth + chrGetShield(g_Vars.players[i]->prop->chr) * 0.125f;
		}
	}

	share = total / alive * 0.5f / alive;

	for (i = 0; i < PLAYERCOUNT(); i++) {
		struct player *player = g_Vars.players[i];
		f32 shield;
		f32 take;

		if (!modCoopIsAlive(player)) {
			continue;
		}

		shield = chrGetShield(player->prop->chr) * 0.125f;
		take = player->bondhealth + shield - MODCOOP_MINHEALTH;
		take = take < 0 ? 0 : take > share ? share : take;
		life += take;

		setCurrentPlayerNum(i);
		playerDisplayHealth();

		if (take <= shield) {
			chrSetShield(player->prop->chr, (shield - take) * 8.0f);
		} else {
			chrSetShield(player->prop->chr, 0);
			player->bondhealth -= take - shield;
		}
	}

	setCurrentPlayerNum(prevplayernum);

	if (life < MODCOOP_MINHEALTH) {
		life = MODCOOP_MINHEALTH;
	}

	g_ModCoopShield[prevplayernum] = life > 1.0f ? life - 1.0f : 0;
	g_Vars.currentplayer->stealhealth = life > 1.0f ? 1.0f : life;

	sysLogPrintf(LOG_NOTE, "coop: player %d returns with %.2f, %.2f from each of %d", prevplayernum + 1, life, share, alive);
}

/** What a new life was worth beyond full health, once playerSpawn() has cleared the shield. */
void modCoopRestoreShield(void)
{
	const s32 playernum = g_Vars.currentplayernum;

	if (modCoopIsOn() && g_ModCoopShield[playernum] > 0) {
		chrSetShield(g_Vars.currentplayer->prop->chr, g_ModCoopShield[playernum] * 8.0f);
		g_ModCoopShield[playernum] = 0;
	}
}

/**
 * Where a player appears: beside a living teammate, at the start of a mission
 * (player 1 is on the spot the mission dealt) and after a death alike. False when
 * there is nobody to stand beside. A spot with a clear walk from the teammate is
 * looked for all round them, nearest first; failing that it is their own.
 */
bool modCoopTakeSpawn(struct coord *pos, RoomNum *rooms, f32 *angle)
{
	struct prop *self = g_Vars.currentplayer->prop;
	struct player *mate = NULL;
	s32 ring;
	s32 i;

	if (!modCoopIsOn()) {
		return false;
	}

	for (i = 0; i < PLAYERCOUNT() && !mate; i++) {
		if (g_Vars.players[i] != g_Vars.currentplayer && modCoopIsAlive(g_Vars.players[i])) {
			mate = g_Vars.players[i];
		}
	}

	if (!mate || mate->prop->rooms[0] <= 0) {
		return false;
	}

	*pos = mate->prop->pos;
	rooms[0] = mate->prop->rooms[0];
	rooms[1] = -1;
	*angle = mate->vv_theta * M_BADTAU / 360.0f;

	for (ring = 0; ring < 4; ring++) {
		for (i = 0; i < 8; i++) {
			// behind them first, then round to the front
			const f32 dir = *angle + M_BADTAU * 0.5f + ((i & 1) ? -1 : 1) * ((i + 1) / 2) * (M_BADTAU / 8);
			const f32 radius = 90.0f + ring * 60.0f;
			struct coord spot;
			RoomNum spotrooms[8];
			f32 ground;

			spot.x = mate->prop->pos.x - sinf(dir) * radius;
			spot.y = mate->prop->pos.y;
			spot.z = mate->prop->pos.z + cosf(dir) * radius;
			spotrooms[0] = -1;

			if (!cdTestLos11(&mate->prop->pos, mate->prop->rooms, &spot, spotrooms, CDTYPE_BG | CDTYPE_CLOSEDDOORS)
					|| spotrooms[0] <= 0) {
				continue;
			}

			ground = cdFindGroundAtCyl(&spot, 30, spotrooms, NULL, NULL);

			if (ground < mate->vv_manground - 60.0f || ground > mate->vv_manground + 60.0f) {
				continue; // off a ledge, or up on something
			}

			if (self) {
				propSetPerimEnabled(self, false);
			}

			const bool blocked = cdTestVolume(&spot, 30, spotrooms, CDTYPE_ALL, CHECKVERTICAL_YES,
					ground + 180.0f - spot.y, ground + 30.0f - spot.y) == CDRESULT_COLLISION;

			if (self) {
				propSetPerimEnabled(self, true);
			}

			if (blocked) {
				continue;
			}

			*pos = spot;
			rooms[0] = spotrooms[0];
			rooms[1] = -1;
			return true;
		}
	}

	sysLogPrintf(LOG_WARNING, "coop: no room beside a teammate for player %d", g_Vars.currentplayernum + 1);
	return true;
}

/** All dead, and their deaths played out: the Gauntlet is over. */
bool modCoopEveryoneIsDead(void)
{
	s32 i;

	for (i = 0; i < PLAYERCOUNT(); i++) {
		const struct player *player = g_Vars.players[i];

		if (player && (!player->isdead || !player->redbloodfinished || !player->deathanimfinished)) {
			return false;
		}
	}

	return true;
}

/* ---------------------------------------------------------------------
 * The lobby. It is the Combat Simulator's setup screen (MENUROOT_MPSETUP: a menu
 * for each player in a part of the screen, START to join, Ready) with
 * MPSETUPMENU_ROGUE for its page, so what is in it, its music and its background
 * are Perfect Rogue's. The menus themselves are in port/src/randommenu.c.
 *
 * START on another controller while the Perfect Rogue or Gauntlet page is open
 * turns that page into the lobby. Player 1 leaving closes it.
 * --------------------------------------------------------------------- */

extern struct menudialogdef g_MpReadyMenuDialog;
extern struct menudialogdef g_CiMenuViaPcMenuDialog;

s32 g_ModCoopPicked[MAX_PLAYERS]; // (none has, to begin with: they are as the co-op partners)

// What Player Model starts from when one does choose: Joanna, Velvet, Jonathan, an Institute soldier
s32 g_ModCoopBody[MAX_PLAYERS] = { MPBODY_DARK_COMBAT, MPBODY_DARK_LEATHER, MPBODY_JONATHAN, MPBODY_CISOLDIER };
s32 g_ModCoopHead[MAX_PLAYERS] = { MPHEAD_DARK_COMBAT, MPHEAD_VD, MPHEAD_JONATHAN, MPHEAD_ROSS };
extern u64 g_RngSeed;
u32 g_ModCoopTestButtons[MAX_PLAYERS];
s32 g_ModCoopLobbyTest = 0;

static u32 g_ModCoopSlots = 0;       // who was ready when the Gauntlet began, 0 if it was not begun in the lobby
static bool g_ModCoopReturn = false; // it was: back to the lobby when it is over
static u32 g_ModCoopReturning = 0;   // whose menus are to open again then
static bool g_ModCoopLeft = false;   // the lobby was left: the Perfect Rogue page is next

u32 modCoopSlots(void)
{
	return g_ModCoopSlots ? g_ModCoopSlots : (1u << PLAYERCOUNT()) - 1;
}

bool modCoopLobbyIsOpen(void)
{
	return g_MenuData.root == MENUROOT_MPSETUP && g_Vars.mpsetupmenu == MPSETUPMENU_ROGUE;
}

bool modCoopLobbyIsReady(s32 i)
{
	return g_Menus[i].curdialog && g_Menus[i].curdialog->definition == &g_MpReadyMenuDialog;
}

/** Perfect Rogue's own pages are open, for player 1 alone: another may press START. */
bool modCoopJoinOffered(void)
{
	const struct menu *menu = &g_Menus[0];
	s32 i;
	s32 j;

	if (g_MenuData.root != MENUROOT_MAINMENU || g_Vars.stagenum != STAGE_CITRAINING || !menu->curdialog || PLAYERCOUNT() != 1) {
		return false;
	}

	for (i = 0; i < menu->depth; i++) {
		for (j = 0; j < menu->layers[i].numsiblings; j++) {
			if (menu->layers[i].siblings[j]->definition == &g_PerfectRandomMenuDialog) {
				return true;
			}
		}
	}

	return false;
}

/** Perfect Rogue's pages, for one player or in the lobby: they have their own music and background. */
bool modRogueMenuIsOpen(void)
{
	return modCoopLobbyIsOpen() || modCoopJoinOffered();
}

/** Once a frame, the menus done (menuTick()): the music changes on the way into those pages and out. */
void modRogueMenuTick(void)
{
	static bool wasopen = false;
	const bool open = modRogueMenuIsOpen();

	// (with every menu closed, the closing itself ends the menu's music)
	if (open != wasopen && g_MenuData.count > 0) {
		musicStartMenu(); // (nothing, if it is playing already)
	}

	wasopen = open;
}

/**
 * A player with no menu open, outside the lobby (menuTick()). True if they may be
 * waiting to join. Someone who presses START while player 1 is deeper in the
 * options waits until player 1 is back.
 */
bool modCoopJoinTick(s32 i)
{
	const bool opening = g_MenuData.prevmenuroot == MENUROOT_MPSETUP && g_Vars.mpsetupmenu == MPSETUPMENU_ROGUE;

	if (i == 0 || (!opening && !modCoopJoinOffered())) {
		return false;
	}

	if (!opening) {
		g_ModCoopPlayers = 1; // (what the pages show is solo's)
	}

	if (joyGetButtonsPressedThisFrame(i, START_BUTTON)) {
		g_Vars.waitingtojoin[i] = true;
	} else if (joyGetButtonsPressedThisFrame(i, B_BUTTON)) {
		g_Vars.waitingtojoin[i] = false;
	}

	if (!opening && g_Vars.waitingtojoin[i] && g_MenuData.prevmenuroot == -1
			&& randomMenuIsJoinPage(g_Menus[0].curdialog->definition)) {
		g_ModCoopPlayers = 2; // (from here on what they show is co-op's)
		g_Vars.mpsetupmenu = MPSETUPMENU_ROGUE;
		func0f0f820c(&g_CoopLobbyDialog, MENUROOT_MPSETUP);
	}

	return true;
}

/**
 * A player's menu in the lobby has just been opened, and g_MpPlayerNum is them
 * (menuTick()). Someone new starts on their options, with the lobby's menu behind;
 * those back from a Gauntlet, on the lobby's menu.
 */
void modCoopLobbyJoined(s32 i)
{
	if (g_ModCoopReturning >> i & 1) {
		g_ModCoopReturning &= ~(1u << i);
	} else {
		menuPushDialog(&g_CoopPlayerOptionsDialog);
	}
}

/** Back from a Gauntlet begun in the lobby: the same players' menus open again. */
bool modCoopLobbyReturn(void)
{
	s32 i;

	if (!g_ModCoopReturn) {
		return false;
	}

	g_ModCoopReturn = false;
	g_ModCoopReturning = 0;
	g_ModCoopPlayers = 2;
	g_MpPlayerNum = 0;
	g_Menus[0].playernum = 0;
	g_Vars.mpsetupmenu = MPSETUPMENU_ROGUE;

	for (i = 1; i < MAX_PLAYERS; i++) {
		g_Vars.waitingtojoin[i] = (g_ModCoopSlots >> i & 1) && (joyGetConnectedControllers() >> i & 1);
		g_ModCoopReturning |= g_Vars.waitingtojoin[i] ? 1u << i : 0;
	}

	menuPushRootDialog(&g_CoopLobbyDialog, MENUROOT_MPSETUP);
	musicStartMenu();

	return true;
}

/** Once a frame while menus are open: without player 1 there is no lobby. */
void modCoopLobbyTick(void)
{
	s32 i;

	if (modCoopLobbyIsOpen() && g_MenuData.prevmenuroot == -1 && !g_Menus[0].curdialog) {
		for (i = 1; i < MAX_PLAYERS; i++) {
			g_Vars.waitingtojoin[i] = false;

			if (g_Menus[i].curdialog) {
				g_MpPlayerNum = i;
				func0f0f8120();
			}
		}
	}
}

/** The last menu in the lobby was closed (menuTick()). */
void modCoopLobbyLeft(void)
{
	g_ModCoopLeft = true;
	g_ModCoopPlayers = 1;
	g_Vars.mpsetupmenu = 0;
}

/** ...and the main menu is open in its place: the Perfect Rogue page on top of it. */
void modCoopLobbyClosed(void)
{
	if (g_ModCoopLeft) {
		g_ModCoopLeft = false;
		menuPushDialog(&g_PerfectRandomMenuDialog);
	}
}

/** Everyone is ready. */
void modCoopLobbyStart(void)
{
	s32 i;

	g_ModCoopSlots = g_MpSetup.chrslots & 0xf;
	g_ModCoopPlayers = 0;

	for (i = 0; i < MAX_PLAYERS; i++) {
		g_ModCoopPlayers += g_ModCoopSlots >> i & 1;
		g_Vars.waitingtojoin[i] = false;
	}

	sysLogPrintf(LOG_NOTE, "coop: a Gauntlet from the lobby, %d players (slots 0x%x)", g_ModCoopPlayers, g_ModCoopSlots);

	g_ModCoopReturn = true;
	g_Vars.mpsetupmenu = 0;
	menuStop();
	randomMenuGauntletBegin();
}

/** Player 1 starts one alone. */
void modCoopStartAlone(void)
{
	g_ModCoopPlayers = 1;
	g_ModCoopSlots = 0;
	g_ModCoopReturn = false;
}

/**
 * The look of a player who has not chosen one: the Co-op Partners' of Character
 * Models (Velvet, if that is left alone). Where it takes a face at random, or is
 * one of several, each player's is dealt once and kept until the setting changes:
 * this is asked for the body, the hands and the menu's picture, mission after mission.
 */
static void modCoopPartnerLook(s32 slot, s32 *bodynum, s32 *headnum)
{
	static struct { bool dealt; u32 setting; s32 body; s32 head; } looks[MAX_PLAYERS];
	u32 setting = g_RandomAllyModel * 31 + g_ModHeadsOnly;

	for (const char *pool = g_RandomModelPools[MOD_MODEL_PARTNER]; *pool; pool++) {
		setting = setting * 33 + *pool;
	}

	if (!looks[slot].dealt || looks[slot].setting != setting) {
		const u64 seed = g_RngSeed; // (a seeded run's rolls stay as they are)
		s32 body = BODY_DARK_COMBAT;
		s32 head = HEAD_VD;

		g_RngSeed = ((u64)osGetCount() << 20 ^ (slot + 1) * 0x9e3779b97f4a7c15ull) | 1;
		modRandomNpcLook(MOD_MODEL_PARTNER, &body, &head);
		g_RngSeed = seed;

		if (bodyGetRace(body) != RACE_HUMAN) { // (nobody can play as a Skedar)
			body = BODY_DARK_COMBAT;
			head = HEAD_VD;
		}

		looks[slot].dealt = true;
		looks[slot].setting = setting;
		looks[slot].body = body;
		looks[slot].head = head;
	}

	*bodynum = looks[slot].body;
	*headnum = g_HeadsAndBodies[*bodynum].unk00_01 ? -1 : looks[slot].head;
}

/** Who a player is: the Player Model they chose, or a co-op partner. */
void modCoopPlayerLook(s32 slot, s32 *bodynum, s32 *headnum)
{
	const s32 body = g_ModCoopBody[slot];
	const s32 head = g_ModCoopHead[slot];

	if (!g_ModCoopPicked[slot]) {
		modCoopPartnerLook(slot, bodynum, headnum);
		return;
	}

	*bodynum = mpGetBodyId(body < mpGetNumBodies() ? body : MPBODY_DARK_COMBAT);
	*headnum = mpGetHeadId(head < mpGetNumHeads2() ? head : MPHEAD_VD);
}

/**
 * The same in any Perfect Rogue mission; alone they are player 1. False: Joanna
 * in the mission's own outfit, for player 1 who chose her as she is in Combat, and
 * for everything that is not Perfect Rogue.
 */
bool modCoopChooseBodyAndHead(s32 *bodynum, s32 *headnum)
{
	s32 slot;

	if (!modRandomIsOn()) {
		return false;
	}

	slot = modCoopIsOn() ? g_Vars.currentplayerstats->mpindex & 3 : 0;

	if (slot == 0 && g_ModCoopPicked[0] && g_ModCoopBody[0] == MPBODY_DARK_COMBAT && g_ModCoopHead[0] == MPHEAD_DARK_COMBAT) {
		return false;
	}

	modCoopPlayerLook(slot, bodynum, headnum);

	return true;
}

/* ---------------------------------------------------------------------
 * --coop-test N: a Gauntlet for N players with nobody at the controls.
 * Results are in pd.log ("SELFTEST"), pictures beside it (coop-test-*.png).
 * --------------------------------------------------------------------- */

void gfx_request_screenshot(const char *path);

static struct {
	s32 phase;
	s32 since60;   // real frames in this phase
	s32 passed;
	s32 failed;
	s32 stage;
	s32 mission;
	s32 kitcount;
	s32 ammo;
	u32 clock;
	s8 seek[1024]; // + 1; whom each guard was first seen to seek
	struct model *seekmodel[1024];
	s32 seekers[MAX_PLAYERS];
	s32 changed;
	s32 punishers;
	s32 strays;    // punishment guards fighting someone else
	s32 crossed;   // hunters fighting a player they do not seek
	s32 mostfights[3][MAX_PLAYERS];
	u32 configsum;
	s32 bleed; // 0 not begun, 1 timing, 2 done
	u32 bleedclock;
} g_Ct;

static s32 g_ModCoopTestLook[3];

static void modCoopCheck(bool ok, const char *what, const char *detail)
{
	if (ok) {
		g_Ct.passed++;
		sysLogPrintf(LOG_NOTE, "SELFTEST PASS coop: %s (%s)", what, detail);
	} else {
		g_Ct.failed++;
		sysLogPrintf(LOG_ERROR, "SELFTEST FAIL coop: %s: %s", what, detail);
	}
}

static void modCoopTestPhase(s32 phase)
{
	g_Ct.phase = phase;
	g_Ct.since60 = 0;
}

static void modCoopTestEnd(void)
{
	sysLogPrintf(LOG_NOTE, "SELFTEST RESULT coop passed %d failed %d", g_Ct.passed, g_Ct.failed);
	exit(g_Ct.failed ? 1 : 0);
}

static f32 modCoopTestLife(s32 playernum)
{
	const struct player *player = g_Vars.players[playernum];

	return player->bondhealth + chrGetShield(player->prop->chr) * 0.125f;
}

static void modCoopTestSetLife(s32 playernum, f32 health, f32 shield)
{
	g_Vars.players[playernum]->bondhealth = health;
	chrSetShield(g_Vars.players[playernum]->prop->chr, shield * 8.0f);
}

static void modCoopTestKill(s32 playernum)
{
	const s32 prevplayernum = g_Vars.currentplayernum;

	setCurrentPlayerNum(playernum);
	g_Vars.currentplayer->invincible = false;
	g_Ct.kitcount = invGetCount();
	g_Ct.ammo = 0;

	for (s32 i = 0; i < ARRAYCOUNT(g_Vars.currentplayer->ammoheldarr); i++) {
		g_Ct.ammo += g_Vars.currentplayer->ammoheldarr[i];
	}

	playerDie(true);
	setCurrentPlayerNum(prevplayernum);
}

static void modCoopTestCloseMenus(void)
{
	const s32 prev = g_MpPlayerNum;
	s32 i;

	for (i = 0; i < MAX_PLAYERS; i++) {
		if (g_Menus[i].curdialog) {
			g_MpPlayerNum = i;
			menuPopDialog();
		}
	}

	g_MpPlayerNum = prev;
}

/** Everyone in the level, near each other, on one team, with a gun. */
static void modCoopTestCheckStart(const char *when)
{
	char text[160];
	s32 near = 0;
	s32 armed = 0;
	s32 team = 0;
	f32 worst = 0;
	s32 i;

	for (i = 0; i < PLAYERCOUNT(); i++) {
		struct player *player = g_Vars.players[i];
		f32 dist = PLAYERCOUNT() > 1 ? 100000.0f : 0.0f; // to the nearest teammate
		s32 j;

		for (j = 0; j < PLAYERCOUNT(); j++) {
			if (j != i) {
				const f32 x = player->prop->pos.x - g_Vars.players[j]->prop->pos.x;
				const f32 z = player->prop->pos.z - g_Vars.players[j]->prop->pos.z;

				dist = MIN(dist, sqrtf(x * x + z * z));
			}
		}

		worst = dist > worst ? dist : worst;
		near += dist < 400.0f && player->prop->rooms[0] > 0;
		armed += player->hands[HAND_RIGHT].gset.weaponnum > WEAPON_UNARMED;
		team += player->prop->chr->team == TEAM_ALLY;
	}

	snprintf(text, sizeof(text), "%s, stage 0x%02x: %d players, %d near (%.0f at most), %d armed, %d on the team",
			when, g_Vars.stagenum, PLAYERCOUNT(), near, worst, armed, team);
	modCoopCheck(PLAYERCOUNT() == g_ModCoopTestPlayers && near == PLAYERCOUNT() && armed == PLAYERCOUNT() && team == PLAYERCOUNT(),
			"everyone starts together", text);
}

/** Everyone answers the window in front of them; the boons picked are different ones. */
static void modCoopTestAnswer(bool briefing)
{
	s32 i;

	for (i = 0; i < PLAYERCOUNT(); i++) {
		const s32 prev = modCareerActAs(i);

		if (briefing) {
			modCareerBriefAck();
		} else {
			modCareerBoonTake(i == 0 ? 0 : 3); // Extra Grenades for player 1, the Super Shotgun for the others
		}

		modCareerActAs(prev);
	}

	modCoopTestCloseMenus();
}

static bool modCoopTestHasGun(s32 playernum, s32 weaponnum)
{
	bool has;

	setCurrentPlayerNum(playernum);
	has = invHasSingleWeaponExcAllGuns(weaponnum);
	setCurrentPlayerNum(0);

	return has;
}

/** Two kills by player 2 were put on the books: they are theirs alone. */
static void modCoopTestCheckStats(void)
{
	char lines[MODCAREER_INTERMISSION_LINES][MODCAREER_SUMMARY_LINELEN];
	char title[32];
	char text[160];
	s32 kills[2] = { -1, -1 };
	s32 menus = 0;
	s32 i;

	for (i = 0; i < PLAYERCOUNT(); i++) {
		const s32 prev = modCareerActAs(i);

		modCareerIntermissionText(lines, title, sizeof(title));
		modCareerActAs(prev);
		menus += g_Menus[g_Vars.playerstats[i].mpindex].curdialog != NULL;

		if (i < 2) {
			sscanf(lines[3], "Kills: %d", &kills[i]);
		}
	}

	snprintf(text, sizeof(text), "kills %d and %d, %d windows open", kills[0], kills[1], menus);
	modCoopCheck(kills[1] == kills[0] + 2 && menus == PLAYERCOUNT(), "everyone sees their own stats", text);
}

/** Every guard with a player of its own: whether it keeps to them, and how many are on each player. */
static void modCoopTestWatchGuards(void)
{
	s32 fights[2][MAX_PLAYERS] = { 0 };
	s32 i;

	for (i = 0; i < chrsGetNumSlots(); i++) {
		struct chrdata *chr = &g_ChrSlots[i];
		const s32 id = chr->chrnum & 1023;

		if (chr->chrnum < 0 || !chr->prop || !chr->model || chrIsDead(chr) || !modCoopHasSeek(chr)) {
			continue;
		}

		if (g_Ct.seekmodel[id] != chr->model) {
			g_Ct.seekmodel[id] = chr->model;
			g_Ct.seek[id] = g_ModCoopGuards[id].seek;

			if (g_ModCoopGuards[id].punishment) {
				g_Ct.punishers++;
			} else {
				g_Ct.seekers[g_ModCoopGuards[id].seek]++;
			}
		} else if (g_Ct.seek[id] != g_ModCoopGuards[id].seek) {
			g_Ct.changed++;
		}

		if (g_ModCoopGuards[id].fight >= 0) {
			fights[g_ModCoopGuards[id].punishment][g_ModCoopGuards[id].fight]++;

			if (g_ModCoopGuards[id].fight != g_ModCoopGuards[id].seek) {
				if (g_ModCoopGuards[id].punishment) g_Ct.strays++; else g_Ct.crossed++;
			}
		}
	}

	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Ct.mostfights[0][i] = MAX(g_Ct.mostfights[0][i], fights[0][i]);
		g_Ct.mostfights[1][i] = MAX(g_Ct.mostfights[1][i], fights[1][i]);
	}
}

void modCoopTestTick(void)
{
	char text[160];
	s32 i;

	if (g_ModCoopTestPlayers <= 0 || !g_Vars.currentplayer || g_Vars.currentplayernum != 0) {
		return;
	}

	if (++g_Ct.since60 > 60 * 200) {
		snprintf(text, sizeof(text), "phase %d, stage 0x%02x, frame %d", g_Ct.phase, g_Vars.stagenum, g_Vars.lvframenum);
		modCoopCheck(false, "no step takes this long", text);
		modCoopTestEnd();
	}

	if (g_Ct.phase == 12) {
		g_Ct.since60 = MIN(g_Ct.since60, 60); // (it is timed by the game's own clock)
	}

	if ((g_Ct.phase >= 2 && g_Ct.phase <= 7) || g_Ct.phase == 12) {
		for (i = 0; i < PLAYERCOUNT(); i++) {
			if (!g_Vars.players[i]->isdead) {
				g_Vars.players[i]->invincible = true;
			}
		}
	}

	switch (g_Ct.phase) {
	case 0:
		if (g_Ct.since60 > 90) { // (the agent menu may hold the level still)
			menuStop();
			g_ModCoopPlayers = g_ModCoopTestPlayers;
			g_Ct.configsum = g_PlayerConfigsArray[MAX_PLAYERS].options;
			sysLogPrintf(LOG_NOTE, "SELFTEST START coop, %d players", g_ModCoopPlayers);

			if (g_ModCoopTestPlayers == 1) { // (Player Model, alone; put back below)
				g_ModCoopTestLook[0] = g_ModCoopBody[0];
				g_ModCoopTestLook[1] = g_ModCoopHead[0];
				g_ModCoopTestLook[2] = g_ModCoopPicked[0];
				g_ModCoopPicked[0] = 1;
				g_ModCoopBody[0] = MPBODY_JONATHAN;
				g_ModCoopHead[0] = MPHEAD_JONATHAN;
			}

			modCareerStart();
			g_Ct.stage = g_Vars.stagenum;
			modCoopTestPhase(1);
		}
		break;
	case 1: // the first mission is up, its briefing open
		if (modCoopIsOn() == (g_ModCoopTestPlayers > 1) && modCareerIsOn() && modRandomIsOn() && g_Vars.lvframenum >= 10
				&& g_Ct.since60 > 60 && g_Menus[0].curdialog && modCoopIsPaused()) {
			modCoopTestCheckStart("first mission");

			if (g_ModCoopTestPlayers == 1) {
				const struct chrdata *chr = g_Vars.players[0]->prop->chr;

				snprintf(text, sizeof(text), "body %d, head %d", chr->bodynum, chr->headnum);
				modCoopCheck(chr->bodynum == BODY_JONATHAN && chr->headnum == HEAD_JONATHAN, "alone, the player is who they chose", text);
				g_ModCoopBody[0] = g_ModCoopTestLook[0];
				g_ModCoopHead[0] = g_ModCoopTestLook[1];
				g_ModCoopPicked[0] = g_ModCoopTestLook[2];
			}

			modCoopCheck(g_ModCoopTestPlayers == 1 || (g_Vars.playerstats[0].mpindex == 0 && g_Vars.playerstats[1].mpindex == 1
					&& g_PlayerConfigsArray[0].options == (u16)g_Ct.configsum), "player 1 keeps their own settings", "slot 0");
			gfx_request_screenshot("coop-test-1-briefing.png");
			modCoopTestPhase(2);
		}
		break;
	case 2: // the windows one after the other
		if (g_Ct.since60 == 50) {
			gfx_request_screenshot("coop-test-1b-boons.png");
		}

		if (g_Ct.since60 % 30 == 29 && g_Menus[0].curdialog) {
			modCoopTestAnswer(g_Ct.since60 < 45);
		} else if (g_Ct.since60 > 240 && !modCoopIsPaused()) {
			g_Ct.clock = g_Vars.lvframe60;
			modCoopTestPhase(3);

			if (PLAYERCOUNT() > 1) {
				snprintf(text, sizeof(text), "%d a wave, %d at once", modGetRandomSpawnCount(), modGetAlertedGuards());
				modCoopCheck(modGetRandomSpawnCount() == MODCAREER_BASE_WAVE_SIZE * PLAYERCOUNT()
						&& modGetAlertedGuards() == modGetRandomMaxGuards() * PLAYERCOUNT(), "waves are multiplied by the players", text);
				modAlarmStartCivilianPunishment(1);
				modCoopTestPhase(12);
			}
		}
		break;
	case 12: // a minute of hunters, and a punishment for player 2
		modCoopTestWatchGuards();

		// a wound's clock: one hit drips every four seconds, however many windows there are
		if (g_Ct.bleed == 0) {
			struct chrdata *chr = g_Vars.players[1]->prop->chr;

			g_Ct.bleed = 1;
			g_Ct.bleedclock = g_Vars.lvframe60;
			chr->bulletstaken = 1;
			chr->tickssincesplat = 0;
		} else if (g_Ct.bleed == 1 && g_Vars.lvframe60 - g_Ct.bleedclock >= TICKS(120)) {
			const s32 ran = g_Vars.lvframe60 - g_Ct.bleedclock;
			const s32 bled = g_Vars.players[1]->prop->chr->tickssincesplat;

			g_Ct.bleed = 2;
			snprintf(text, sizeof(text), "%d ticks of bleeding in %d of the game", bled, ran);
			modCoopCheck(bled > ran * 0.7f && bled < ran * 1.3f, "wounds drip no faster for more players", text);
		}

		if (g_Vars.lvframe60 - g_Ct.clock > TICKS(60 * 60)) {
			snprintf(text, sizeof(text), "hunters seeking players 1-4: %d %d %d %d; changed their mind %d; fighting another they met %d (samples)",
					g_Ct.seekers[0], g_Ct.seekers[1], g_Ct.seekers[2], g_Ct.seekers[3], g_Ct.changed, g_Ct.crossed);
			modCoopCheck(g_Ct.seekers[0] + g_Ct.seekers[1] + g_Ct.seekers[2] + g_Ct.seekers[3] > 0 && g_Ct.changed == 0,
					"each hunter seeks one player", text);

			{
				s32 draws[MAX_PLAYERS] = { 0 };
				bool fair = true;

				for (i = 0; i < 4000; i++) {
					draws[modCoopRandomPlayerNum()]++;
				}

				for (i = 0; i < PLAYERCOUNT(); i++) {
					fair = fair && draws[i] > 3600 / PLAYERCOUNT() && draws[i] < 4400 / PLAYERCOUNT();
				}

				snprintf(text, sizeof(text), "of 4000: %d %d %d %d", draws[0], draws[1], draws[2], draws[3]);
				modCoopCheck(fair, "every player is as likely", text);
			}

			snprintf(text, sizeof(text), "%d guards, %d samples of one fighting someone else", g_Ct.punishers, g_Ct.strays);
			modCoopCheck(g_Ct.punishers >= 4 && g_Ct.strays == 0, "a punishment is for the player who earned it", text);
			snprintf(text, sizeof(text), "hunters %d %d %d %d, punishment %d %d %d %d", g_Ct.mostfights[0][0], g_Ct.mostfights[0][1],
					g_Ct.mostfights[0][2], g_Ct.mostfights[0][3], g_Ct.mostfights[1][0], g_Ct.mostfights[1][1],
					g_Ct.mostfights[1][2], g_Ct.mostfights[1][3]);
			modCoopCheck(g_Ct.mostfights[1][1] <= 6 && g_Ct.mostfights[1][0] == 0 && g_Ct.mostfights[0][0] + g_Ct.mostfights[0][1] > 0,
					"most attackers on each player", text);
			g_Ct.clock = g_Vars.lvframe60;
			modCoopTestPhase(3);
		}
		break;
	case 3: // it runs; then player 2 dies
		if (g_Ct.since60 > 300) {
			snprintf(text, sizeof(text), "%d ticks in 300 frames, %d alive", g_Vars.lvframe60 - g_Ct.clock, modCoopNumAlive());
			modCoopCheck(g_Vars.lvframe60 - g_Ct.clock > 50 && modCoopNumAlive() == PLAYERCOUNT(), "the mission runs", text);
			gfx_request_screenshot("coop-test-2-playing.png");

			if (PLAYERCOUNT() > 1) {
				s32 done = 0;

				snprintf(text, sizeof(text), "Super Shotgun: player 1 %d, player 2 %d", modCoopTestHasGun(0, WEAPON_SHOTGUN), modCoopTestHasGun(1, WEAPON_SHOTGUN));
				modCoopCheck(!modCoopTestHasGun(0, WEAPON_SHOTGUN) && modCoopTestHasGun(1, WEAPON_SHOTGUN), "a boon each", text);

				for (i = 0; i < chrsGetNumSlots() && done < 2; i++) {
					struct chrdata *chr = &g_ChrSlots[i];

					if (chr->chrnum >= 0 && chr->prop && chr->model && chr->prop->type == PROPTYPE_CHR && chr->team == TEAM_ENEMY
							&& !modRandomIsCivilianChr(chr)) {
						modCareerRecordDeath(chr, 1);
						done++;
					}
				}
			}
			modCoopTestKill(PLAYERCOUNT() > 1 ? 1 : 0);
			g_Ct.clock = g_Vars.lvframe60;
			modCoopTestPhase(PLAYERCOUNT() > 1 ? 4 : 10); // (alone, a death is the end, as ever)
		}
		break;
	case 4: // the wait
		if (g_Vars.players[1]->deadtimer > 0 && g_Vars.lvframe60 - g_Ct.clock > TICKS(300) && g_Ct.since60 % 10 == 0) {
			gfx_request_screenshot("coop-test-3-waiting.png");
		}

		if (g_Vars.players[1]->isdead && g_Vars.players[1]->deathanimfinished && g_Vars.players[1]->deadtimer == 0) {
			const f32 waited = (g_Vars.lvframe60 - g_Ct.clock) / 60.0f;
			f32 before;
			f32 after = 0;

			snprintf(text, sizeof(text), "%.1f s", waited);
			modCoopCheck(waited > 9.5f && waited < 13.0f, "ten seconds before a new life", text);

			for (i = 0; i < PLAYERCOUNT(); i++) {
				if (i != 1) {
					modCoopTestSetLife(i, i == 0 ? 0.8f : 0.6f, i == 0 ? 0.2f : 0);
				}
			}

			before = modCoopTestLife(0);
			setCurrentPlayerNum(1);
			modCoopTakeRespawnHealth();
			g_Vars.currentplayer->dostartnewlife = true;
			after = g_Vars.currentplayer->stealhealth;
			setCurrentPlayerNum(0);

			snprintf(text, sizeof(text), "teammate %.2f -> %.2f (shield %.2f), new life %.2f", before, modCoopTestLife(0),
					chrGetShield(g_Vars.players[0]->prop->chr) * 0.125f, after);
			modCoopCheck(PLAYERCOUNT() != 2 || (after > 0.49f && after < 0.51f && modCoopTestLife(0) > 0.49f && modCoopTestLife(0) < 0.51f),
					"half of a teammate's health, shield first", text);
			modCoopTestPhase(5);
		}
		break;
	case 5: // back; then player 1 dies with player 2 on 1 health
		if (!g_Vars.players[1]->isdead && g_Ct.since60 > 8) {
			const s32 prevcount = g_Ct.kitcount;
			s32 count;
			s32 ammo = 0;

			setCurrentPlayerNum(1);
			count = invGetCount();

			for (i = 0; i < ARRAYCOUNT(g_Vars.currentplayer->ammoheldarr); i++) {
				ammo += g_Vars.currentplayer->ammoheldarr[i];
			}

			setCurrentPlayerNum(0);
			snprintf(text, sizeof(text), "%d items before, %d after, spare ammo %d before, %d after, health %.2f", prevcount, count, g_Ct.ammo, ammo, g_Vars.players[1]->bondhealth);
			modCoopCheck(count >= prevcount && ammo >= g_Ct.ammo - 20 && g_Vars.players[1]->bondhealth > 0.3f, "a new life keeps its guns", text);
			modCoopTestCheckStart("after a death");
			gfx_request_screenshot("coop-test-4-back.png");
			modCoopTestKill(0);
			g_Ct.clock = g_Vars.lvframe60;
			modCoopTestPhase(6);
		}
		break;
	case 6: // the mission goes on without player 1
		if (g_Vars.players[0]->isdead && g_Vars.players[0]->deathanimfinished && g_Vars.players[0]->deadtimer == 0) {
			modCoopCheck(modCoopLead() == g_Vars.players[1] && !g_MainIsEndscreen, "the mission goes on without player 1", "player 2 leads");

			for (i = 1; i < PLAYERCOUNT(); i++) {
				modCoopTestSetLife(i, MODCOOP_MINHEALTH, 0);
			}

			modCoopTakeRespawnHealth();
			snprintf(text, sizeof(text), "teammate %.3f, new life %.3f", modCoopTestLife(1), g_Vars.currentplayer->stealhealth);
			modCoopCheck(modCoopTestLife(1) > 0.009f && modCoopTestLife(1) < 0.011f
					&& g_Vars.currentplayer->stealhealth > 0.009f && g_Vars.currentplayer->stealhealth < 0.011f,
					"1 health gives a life of 1", text);
			g_Vars.currentplayer->dostartnewlife = true;
			modCoopTestPhase(7);
		}
		break;
	case 7: // the mission is cleared: on to the next
		if (!g_Vars.players[0]->isdead && g_Ct.since60 > 60) {
			g_Ct.stage = g_Vars.stagenum;
			modCareerOnMissionComplete();
			modCoopTestPhase(8);
		}
		break;
	case 8:
		if (modCareerIntermissionPending()) {
			if (g_Ct.since60 == 40) {
				gfx_request_screenshot("coop-test-5-cleared.png");
			}

			if (g_Ct.since60 > 60 && g_Menus[0].curdialog) {
				modCoopTestCheckStats();

				for (i = 0; i < PLAYERCOUNT(); i++) {
					const s32 prev = modCareerActAs(i);

					modCareerIntermissionAck();
					modCareerActAs(prev);
				}

				modCoopTestCloseMenus();
			}
		} else if (modCareerMission() == 1 && modCoopIsOn() && g_Vars.lvframenum >= 10 && g_Vars.lvframenum < 200 && g_Ct.since60 > 60 && g_Menus[0].curdialog) {
			modCoopTestCheckStart("second mission");
			modCoopCheck(g_PlayerConfigsArray[0].options == (u16)g_Ct.configsum, "player 1's settings on the second map", "slot 0");
			modCoopTestAnswer(true);
			modCoopTestPhase(9);
		}
		break;
	case 9:
		if (g_Ct.since60 % 30 == 29 && g_Menus[0].curdialog) {
			modCoopTestAnswer(false);
		} else if (g_Ct.since60 > 240 && !mpIsPaused()) {
			for (i = 0; i < PLAYERCOUNT(); i++) {
				modCoopTestKill(i);
			}
			modCoopTestPhase(10);
		}
		break;
	case 10: // all dead: over
		if (g_MainIsEndscreen && g_Menus[0].curdialog) {
			if (g_Ct.since60 % 200 == 150) {
				gfx_request_screenshot("coop-test-6-over.png");
			} else if (g_Ct.since60 % 200 == 199) {
				modCoopCheck(!modCareerIsOn(), "the Gauntlet ends when everyone is dead", "closing screen up");
				modCoopTestCloseMenus();
				modCoopTestPhase(11);
			}
		}
		break;
	case 11: // home
		if (g_Vars.stagenum == STAGE_CITRAINING && g_Vars.lvframenum > 30) {
			snprintf(text, sizeof(text), "%d player, co-op %d", PLAYERCOUNT(), modCoopIsOn());
			modCoopCheck(PLAYERCOUNT() == 1 && !modCoopIsOn() && !g_Vars.mplayerisrunning
					&& g_PlayerConfigsArray[MAX_PLAYERS].options == (u16)g_Ct.configsum, "one player again at the Institute", text);
			modCoopTestEnd();
		}
		break;
	}
}

/** How many pages deep player 1 and the others are. */
static void modCoopTestDepths(u32 mask, s32 first, s32 others, const char *what)
{
	char text[80];
	bool ok = true;

	for (s32 i = 0; i < MAX_PLAYERS; i++) {
		ok &= !(mask >> i & 1) || g_Menus[i].depth == (i == 0 ? first : others);
	}

	snprintf(text, sizeof(text), "depths %d %d %d %d", g_Menus[0].depth, g_Menus[1].depth, g_Menus[2].depth, g_Menus[3].depth);
	modCoopCheck(ok, what, text);
}

static bool modCoopTestIsLook(s32 playernum)
{
	const struct chrdata *chr = g_Vars.players[playernum]->prop->chr;
	s32 body;
	s32 head;

	modCoopPlayerLook(g_Vars.playerstats[playernum].mpindex & 3, &body, &head);
	sysLogPrintf(LOG_NOTE, "coop: player %d is body %d head %d; look %d, %d, picked %d", playernum + 1, chr->bodynum, chr->headnum, body, head,
			g_ModCoopPicked[g_Vars.playerstats[playernum].mpindex & 3]);

	return chr->bodynum == body && chr->headnum == head;
}

/**
 * --coop-lobby-test MASK: the lobby, from the Perfect Rogue page to a Gauntlet
 * and back, by pressing its buttons. MASK has a bit for each player who joins
 * (player 1 is always in it): 3, 15, or 5 for one with a gap in it.
 */
void modCoopLobbyTestTick(void)
{
	static s32 phase = 0;
	static s32 t = 0;
	static s32 waited = 0;
	const u32 mask = g_ModCoopLobbyTest | 1;
	char text[160];
	u32 open = 0;
	s32 count = 0;
	s32 i;

	if (g_ModCoopLobbyTest <= 0 || !g_Vars.currentplayer || g_Vars.currentplayernum != 0) {
		return;
	}

	memset(g_ModCoopTestButtons, 0, sizeof(g_ModCoopTestButtons));

	for (i = 0; i < MAX_PLAYERS; i++) {
		count += mask >> i & 1;
		open |= (g_Menus[i].curdialog != NULL) << i;
	}

	if (++t > 6000) {
		snprintf(text, sizeof(text), "phase %d, root %d, menus 0x%x, stage 0x%02x", phase, g_MenuData.root, open, g_Vars.stagenum);
		modCoopCheck(false, "no step takes this long", text);
		modCoopTestEnd();
	}

	switch (phase) {
	case 0: // the Perfect Rogue page, as player 1 finds it
		if (t == 90) {
			menuStop();
			modCoopTestCloseMenus();
			gamefileSetFlag(GAMEFILEFLAG_ROGUE_WELCOMESEEN);
			g_FileState = FILESTATE_SELECTED; // (as if an agent had been picked)
			g_MpPlayerNum = 0;
			g_Menus[0].playernum = 0;
			menuPushRootDialog(&g_CiMenuViaPcMenuDialog, MENUROOT_MAINMENU);
			lvSetPaused(true);
			g_Vars.currentplayer->pausemode = PAUSEMODE_PAUSED;
			musicStartMenu();
		} else if (t == 140) {
			snprintf(text, sizeof(text), "track %d", g_MenuTrack);
			modCoopCheck(!modRogueMenuIsOpen() && g_MenuTrack == MUSIC_MAINMENU, "the main menu keeps its music", text);
			gfx_request_screenshot("lobby-0-main.png");
		} else if (t == 150) {
			g_MpPlayerNum = 0;
			menuPushDialog(&g_PerfectRandomMenuDialog);
		} else if (t == 200) {
			snprintf(text, sizeof(text), "root %d, menus 0x%x, track %d", g_MenuData.root, open, g_MenuTrack);
			modCoopCheck(modCoopJoinOffered() && open == 1 && g_MenuTrack == MUSIC_ALIEN_CONFLICT,
					"the Perfect Rogue page has its music and offers START", text);
			gfx_request_screenshot("lobby-1-page.png");
		} else if (t == 210) {
			g_ModCoopTestButtons[0] = D_CBUTTONS;
		} else if (t == 230) {
			g_ModCoopTestButtons[0] = A_BUTTON;
		} else if (t == 400) {
			snprintf(text, sizeof(text), "depth %d, menus 0x%x", g_Menus[0].depth, open);
			modCoopCheck(g_Menus[0].depth == 3 && modRogueMenuIsOpen(), "Player Model opens from the Perfect Rogue page", text);
			gfx_request_screenshot("lobby-1b-model.png");
		} else if (t == 420) {
			g_ModCoopTestButtons[0] = B_BUTTON;
		} else if (t == 480) {
			phase++; t = 0;
		}
		break;
	case 1: // the others join, one after the other
		for (i = 1; i < MAX_PLAYERS; i++) {
			if ((mask >> i & 1) && t == i * 60) {
				g_ModCoopTestButtons[i] = START_BUTTON;
			}
		}

		if (t == 300) {
			snprintf(text, sizeof(text), "menus 0x%x of 0x%x, %d joined, music %d", open, mask, g_MpNumJoined, menuChooseMusic());
			modCoopCheck(modCoopLobbyIsOpen() && open == mask && g_MpNumJoined == count && menuChooseMusic() == MUSIC_ALIEN_CONFLICT,
					"a menu for everyone who pressed START", text);
			modCoopTestDepths(mask, 1, 2, "who joins starts on their options");
			gfx_request_screenshot("lobby-2-joined.png");
		} else if (t >= 310) {
			phase++; t = 0;
		}
		break;
	case 2: // the pages: one step down and A, each player in turn for their own
		for (i = 0; i < MAX_PLAYERS; i++) {
			if (mask >> i & 1) {
				if (t == 10 && i == 0) g_ModCoopTestButtons[i] = D_CBUTTONS; // (player 1 opens them)
				if (t == 30 && i == 0) g_ModCoopTestButtons[i] = A_BUTTON;
				if (t == 70) g_ModCoopTestButtons[i] = A_BUTTON;
			}
		}

		if (t == 160) {
			modCoopTestDepths(mask, 3, 3, "Player Model opens from there");
			gfx_request_screenshot("lobby-3-characters.png");
		} else if (t == 170 || t == 190) {
			for (i = 0; i < MAX_PLAYERS; i++) {
				if ((mask >> i & 1) && g_Menus[i].depth > 1) g_ModCoopTestButtons[i] = B_BUTTON;
			}
		} else if (t == 220) {
			snprintf(text, sizeof(text), "menus 0x%x", open);
			modCoopCheck(open == mask, "the pages go back to the menu", text);
			phase = 20; t = 0;
		}
		break;
	case 20: // more of the pages: Maps, and those that take the whole screen
		if (t == 10 || t == 250 || t == 600 || t == 900) g_ModCoopTestButtons[0] = D_CBUTTONS;
		if (t == 30 || t == 270 || t == 620 || t == 920) g_ModCoopTestButtons[0] = A_BUTTON;
		if (t == 520 || t == 550 || t == 850 || t == 1150) g_ModCoopTestButtons[0] = B_BUTTON;
		if (t == 230) gfx_request_screenshot("lobby-3b-setup.png");
		if (t == 500) gfx_request_screenshot("lobby-3c-maps.png");
		if (t == 830) gfx_request_screenshot("lobby-3d-whole.png");
		if (t == 1130) gfx_request_screenshot("lobby-3e-whole.png");

		if (t == 830 || t == 1130) {
			modCoopCheck(g_MenuSoloPlayer == 0 && g_Menus[0].depth == 2, "a page with the whole screen", t == 830 ? "Achievements" : "Options");
		}

		if (t == 1200) {
			snprintf(text, sizeof(text), "menus 0x%x, depth %d", open, g_Menus[0].depth);
			modCoopCheck(open == mask && g_Menus[0].depth == 1 && g_MenuSoloPlayer < 0, "and back to everyone's", text);
			phase = 3; t = 0;
		}
		break;
	case 3: // the last to join leaves, and comes back
		for (i = MAX_PLAYERS - 1; !(mask >> i & 1); i--);

		if (t == 10) g_ModCoopTestButtons[i] = B_BUTTON;

		if (t == 60) {
			snprintf(text, sizeof(text), "menus 0x%x, depth %d", open, g_Menus[i].depth);
			modCoopCheck(open == mask && g_Menus[i].depth == 2, "leaving is asked about", text);
			gfx_request_screenshot("lobby-4-leaving.png");
		}

		if (t == 70) g_ModCoopTestButtons[i] = A_BUTTON;

		if (t == 120) {
			snprintf(text, sizeof(text), "menus 0x%x", open);
			modCoopCheck(open == (mask & ~(1u << i)), "a player can leave", text);
			g_ModCoopTestButtons[i] = START_BUTTON;
		}

		if (t == 180) {
			modCoopCheck(open == mask && g_Menus[i].depth == 2, "and come back, on their options", "");
			phase++; t = 0;
		}
		break;
	case 4: // ready, one short of everyone; then everyone
		for (i = 0; i < MAX_PLAYERS; i++) {
			if ((mask >> i & 1) && t == (i == 0 ? 140 : 10)) {
				g_ModCoopTestButtons[i] = START_BUTTON;
			}
		}

		if (t == 130) {
			modCoopCheck(modCoopLobbyIsOpen() && open == mask, "it waits for the last to be ready", "");
			gfx_request_screenshot("lobby-5-ready.png");
		}

		if (t > 150 && modCoopIsOn() && modCareerIsOn() && g_Vars.lvframenum >= 10 && open == mask) {
			s32 seats = 0;
			s32 bodies = 0;

			for (i = 0; i < PLAYERCOUNT(); i++) {
				const s32 slot = g_Vars.playerstats[i].mpindex;

				seats |= 1 << slot;
				bodies += modCoopTestIsLook(i);
			}

			snprintf(text, sizeof(text), "%d players, slots 0x%x, menus 0x%x, %d as they should look", PLAYERCOUNT(), seats, open, bodies);
			modCoopCheck(PLAYERCOUNT() == count && seats == mask && open == mask, "a Gauntlet for those who were ready", text);
			gfx_request_screenshot("lobby-6-briefing.png");
			phase++; t = 0;
		}
		break;
	case 5: // play a little, then all die
		if (t > 20 && t % 30 == 29 && g_Menus[g_Vars.playerstats[0].mpindex].curdialog) {
			modCoopTestAnswer(t < 45);
		}

		if (t == 300) {
			s32 bodies = 0;

			for (i = 0; i < PLAYERCOUNT(); i++) {
				bodies += modCoopTestIsLook(i);
			}

			snprintf(text, sizeof(text), "%d of %d", bodies, PLAYERCOUNT());
			modCoopCheck(bodies == PLAYERCOUNT(), "everyone is a co-op partner, or who they chose", text);
			gfx_request_screenshot("lobby-7-playing.png");
		} else if (t == 310) {
			for (i = 0; i < PLAYERCOUNT(); i++) {
				modCoopTestKill(i);
			}
			phase++; t = 0;
		}
		break;
	case 6: // the closing screens, answered by hand
		if (g_MainIsEndscreen && t % 200 == 199) {
			modCoopTestCloseMenus();
		}

		if (g_Vars.stagenum == STAGE_CITRAINING && modCoopLobbyIsOpen() && ++waited > 90) {
			snprintf(text, sizeof(text), "menus 0x%x of 0x%x, co-op %d, %d player in the level", open, mask, modCoopIsOn(), PLAYERCOUNT());
			modCoopCheck(open == mask && !modCoopIsOn() && PLAYERCOUNT() == 1, "back in the lobby together", text);
			gfx_request_screenshot("lobby-8-back.png");
			phase++; t = 0;
		}
		break;
	case 7: // player 1 leaves: the page it came from, solo's again
		if (t == 20) g_ModCoopTestButtons[0] = B_BUTTON;
		if (t == 70) g_ModCoopTestButtons[0] = A_BUTTON;

		if (t == 200) {
			snprintf(text, sizeof(text), "root %d, menus 0x%x, depth %d, %d players next, track %d", g_MenuData.root, open,
					g_Menus[0].depth, g_ModCoopPlayers, g_MenuTrack);
			modCoopCheck(!modCoopLobbyIsOpen() && modCoopJoinOffered() && open == 1 && g_ModCoopPlayers == 1
					&& g_MenuTrack == MUSIC_ALIEN_CONFLICT, "player 1 leaving closes the lobby", text);
			gfx_request_screenshot("lobby-9-left.png");
		} else if (t == 215) {
			g_ModCoopTestButtons[0] = B_BUTTON;
		} else if (t == 330) {
			snprintf(text, sizeof(text), "menus 0x%x, depth %d, track %d", open, g_Menus[0].depth, g_MenuTrack);
			modCoopCheck(open == 1 && !modRogueMenuIsOpen() && g_MenuTrack == MUSIC_MAINMENU, "back on the main menu, its music again", text);
			gfx_request_screenshot("lobby-a-main.png");
		} else if (t == 345) {
			modCoopTestEnd();
		}
		break;
	}
}

s32 g_ModCoopEventsTest = 0;
s32 g_ModCoopEventsFrom = 0; // --coop-events-from I: begin with the Ith

/**
 * --coop-events-test N: a Gauntlet for N players through every special event, a
 * mission each, then the pause menu and Abort. The boxes are ticked by the
 * event having something to show for itself and by the game still running.
 */
void modCoopEventsTestTick(void)
{
	static const s32 kinds[] = { 1, 3, 4, 5, 7, 8, 9, 10, 6 };
	static s32 phase = 0;
	static s32 t = 0;
	static s32 which = 0;
	static s32 before = 0;
	static s32 peak = 0;
	static u32 clock = 0;
	char text[160];
	s32 up = 0;
	s32 i;

	if (g_ModCoopEventsTest <= 0 || !g_Vars.currentplayer || g_Vars.currentplayernum != 0) {
		return;
	}

	memset(g_ModCoopTestButtons, 0, sizeof(g_ModCoopTestButtons));

	for (i = 0; i < chrsGetNumSlots(); i++) {
		const struct chrdata *chr = &g_ChrSlots[i];

		up += chr->chrnum >= 0 && chr->prop && chr->model && chr->prop->type == PROPTYPE_CHR && !chrIsDead((struct chrdata *)chr);
	}

	if (which < g_ModCoopEventsFrom) {
		which = MIN(g_ModCoopEventsFrom, ARRAYCOUNT(kinds) - 1);
	}

	if (++t > 40000) {
		snprintf(text, sizeof(text), "phase %d, event %d, stage 0x%02x, root %d, paused %d, windows due %d, frame %d", phase, which,
				g_Vars.stagenum, g_MenuData.root, modCoopIsPaused(), modCareerWindowsPending(), g_Vars.lvframenum);
		modCoopCheck(false, "no step takes this long", text);
		modCoopTestEnd();
	}

	if (phase >= 1 && phase <= 5 && modCoopIsOn()) {
		for (i = 0; i < PLAYERCOUNT(); i++) {
			g_Vars.players[i]->invincible = true;
		}
	}

	switch (phase) {
	case 0:
		if (t == 90) {
			menuStop();
			g_ModCoopPlayers = g_ModCoopEventsTest;
			modCareerStart();
			phase++; t = 0;
		}
		break;
	case 1: // answer what is asked until the mission runs
		if (modCoopIsOn() && g_Vars.lvframenum >= 10 && t > 60) {
			if (modCoopIsPaused()) {
				if (t % 30 == 29) {
					for (i = 0; i < PLAYERCOUNT(); i++) {
						const s32 prev = modCareerActAs(i);

						if (modCareerIntermissionPending()) {
							modCareerIntermissionAck();
						} else if (modCareerPermPending()) {
							modCareerPermTake(0);
						} else if (t / 30 & 1) {
							modCareerBriefAck();
						} else {
							modCareerBoonTake(0);
						}

						modCareerActAs(prev);
					}

					modCoopTestCloseMenus();
				}
			} else if (!modCareerWindowsPending() && g_Vars.lvframe60 > TICKS(200)) {
				before = up;
				peak = 0;
				clock = g_Vars.lvframe60;
				modRandomTestEvent(kinds[which]);
				phase++; t = 0;
			}
		}
		break;
	case 2: // half a minute of it
		peak = MAX(peak, up);

		if (t == 35 || t == 150) {
			snprintf(text, sizeof(text), "coop-event-%d%s.png", kinds[which], t == 35 ? "-banner" : "");
			gfx_request_screenshot(text);
		}

		if (g_Vars.lvframe60 - clock > TICKS(30 * 60) && t > 160) {
			snprintf(text, sizeof(text), "%s: %d up before, %d at most since, stage 0x%02x", modRandomEventName(kinds[which]), before, peak, g_Vars.stagenum);
			modCoopCheck(modCoopIsOn() && modCoopNumAlive() == PLAYERCOUNT()
					&& (kinds[which] == 3 || kinds[which] == 5 || peak > before), "a special event", text);

			if (++which < ARRAYCOUNT(kinds)) {
				modCareerOnMissionComplete();
				phase = 1; t = 0;
			} else {
				phase = 3; t = 0;
			}
		}
		break;
	case 3: // the pause menu
		if (t == 30) {
			setCurrentPlayerNum(PLAYERCOUNT() - 1);
			mpPushPauseDialog(); // (what START does in a mission: bondmove.c)
			setCurrentPlayerNum(0);
		}

		if (t == 100) {
			snprintf(text, sizeof(text), "root %d, paused %d", g_MenuData.root, mpIsPaused());
			modCoopCheck(g_Menus[PLAYERCOUNT() - 1].curdialog && mpIsPaused(), "a player's pause menu stops the game", text);
			gfx_request_screenshot("coop-pause.png");
		}

		if (t == 110) g_ModCoopTestButtons[PLAYERCOUNT() - 1] = B_BUTTON;

		if (t == 170) {
			modCoopCheck(!mpIsPaused() && !g_Menus[PLAYERCOUNT() - 1].curdialog, "and closing it goes on", "");
			g_Vars.players[PLAYERCOUNT() - 1]->aborted = true;
			mainEndStage();
			phase++; t = 0;
		}
		break;
	case 4: // Abort: the run is over for everyone, stats and all
		if (t == 150) {
			u32 open = 0;

			for (i = 0; i < MAX_PLAYERS; i++) {
				open |= (g_Menus[i].curdialog != NULL) << i;
			}

			snprintf(text, sizeof(text), "menus 0x%x, Gauntlet %d", open, modCareerIsOn());
			modCoopCheck(g_MainIsEndscreen && !modCareerIsOn() && open == (1u << g_ModCoopEventsTest) - 1, "Abort ends it for everyone", text);
			gfx_request_screenshot("coop-aborted.png");
		} else if (t > 160 && t % 100 == 0) {
			modCoopTestCloseMenus();
		}

		if (t > 160 && g_Vars.stagenum == STAGE_CITRAINING && g_Vars.lvframenum > 10) {
			modCoopCheck(PLAYERCOUNT() == 1 && !modCoopIsOn(), "one player again at the Institute", "");
			modCoopTestEnd();
		}
		break;
	}
}

s32 g_ModGuideTest = 0;
s32 g_ModGuideTestStage = 0;

/**
 * --guide-test N [--guide-stage S]: a mission for N players with Guide Arrows on for the
 * last of them only: there is a way to every objective, its arrows are drawn in
 * that window and in no other, and following it gets there.
 */
void modGuideTestTick(void)
{
	static s32 phase = 0;
	static s32 t = 0;
	static s32 saved[MAX_PLAYERS];
	static s32 target = -1;
	static s32 shots = 0;
	static s32 idle = 0;
	const s32 last = g_ModGuideTest - 1;
	struct player *player;
	char text[260];
	char path[180];
	s32 i;

	if (g_ModGuideTest <= 0 || !g_Vars.currentplayer || g_Vars.currentplayernum != 0) {
		return;
	}

	if (++t > 20000) {
		snprintf(text, sizeof(text), "phase %d, stage 0x%02x, target %d", phase, g_Vars.stagenum, modRandomGetObjectiveTarget());
		modCoopCheck(false, "no step takes this long", text);
		phase = 9;
	}

	switch (phase) {
	case 0:
		if (t == 90 || sysArgCheck("--random-mission")) { // (that one is up already)
			for (i = 0; i < MAX_PLAYERS; i++) {
				saved[i] = g_PlayerExtCfg[i].guidearrows;
				g_PlayerExtCfg[i].guidearrows = i == last;
			}

			if (sysArgCheck("--random-mission")) {
				phase = 1;
				break;
			}

			menuStop();
			g_CoopBench = g_ModGuideTest; // (that many players, with no Gauntlet's windows to answer)
			g_CoopBenchWave = 1;
			modRunStartArenaMission(g_ModGuideTestStage ? g_ModGuideTestStage : 0x32);
			phase = 1;
			t = 0;
		}
		break;
	case 1: // an objective is out; the arrows for it
		if (PLAYERCOUNT() != g_ModGuideTest || !modRandomIsOn() || g_Vars.stagenum == STAGE_CITRAINING) {
			break;
		}

		for (i = 0; i < PLAYERCOUNT(); i++) {
			g_Vars.players[i]->invincible = true;
		}

		if (g_InCutscene || g_Vars.in_cutscene || modRandomGetObjectiveTarget() < 0 || modRandomGetObjectiveTarget() == target) {
			t = 0; // (a cutscene, or the next one still to come)
			if (++idle > 20000) t = 20000;
			break;
		}

		if (t < 60) {
			break;
		}

		player = g_Vars.players[last];

		{
			const bool ok = modGuideCheckPath(last, path, sizeof(path));
			s32 others = 0;

			for (i = 0; i < last; i++) {
				others += g_ModGuideDrawn[i];
			}

			target = modRandomGetObjectiveTarget();
			snprintf(text, sizeof(text), "stage 0x%02x, chr %d: %s; %d on the others' screens", g_Vars.stagenum, target, path, others);
			modCoopCheck(ok && g_ModGuideDrawn[last] > 0 && others == 0, "arrows to the objective, for one player", text);
			player->vv_theta = modGuideFacing(last);
			player->vv_verta = -18.0f;
			phase = 2;
			t = 0;
		}
		break;
	case 2:
		if (t == 20) {
			snprintf(text, sizeof(text), "guide-%02x-%d.png", g_Vars.stagenum, ++shots);
			gfx_request_screenshot(text);
		} else if (t == 40) { // the objective is done: on to the next
			struct chrdata *chr = chrFindByLiteralId(target);
			struct coord dir = {0, 0, 1};
			struct gset gset = {0};

			gset.weaponnum = WEAPON_FALCON2;

			if (chr && shots < 3) {
				chrBeginDeath(chr, &dir, 0, HITPART_TORSO, &gset, false, 0);
				modRandomOnChrDeath(chr, 0);
			}

			phase = shots < 3 ? 1 : 9;
			t = 0;
		}
		break;
	case 9:
		for (i = 0; i < MAX_PLAYERS; i++) {
			g_PlayerExtCfg[i].guidearrows = saved[i];
		}

		modCoopTestEnd();
		break;
	}
}

s32 g_ModWheelTest = 0;

/**
 * --wheel-test N: N players, player 1 with an armful of guns. The fire button in
 * the weapon menu goes through all of them, a page at a time, each once, and
 * round to the first page; the one picked out when the menu closes is equipped.
 */
void modWheelTestTick(void)
{
	static s32 phase = 0;
	static s32 t = 0;
	static s32 pages = 0;
	static s32 seen[256];
	struct activemenu *am = &g_AmMenus[0];
	char text[200];
	s32 i;

	if (g_ModWheelTest <= 0 || !g_Vars.currentplayer || g_Vars.currentplayernum != 0) {
		return;
	}

	if (++t > 20000) {
		snprintf(text, sizeof(text), "phase %d, stage 0x%02x", phase, g_Vars.stagenum);
		modCoopCheck(false, "no step takes this long", text);
		modCoopTestEnd();
	}

	switch (phase) {
	case 0:
		if (t == 90) {
			menuStop();
			g_CoopBench = g_ModWheelTest;
			g_CoopBenchWave = 1;
			modRunStartArenaMission(0x32);
			phase++; t = 0;
		}
		break;
	case 1:
		if (PLAYERCOUNT() == g_ModWheelTest && modRandomIsOn() && g_Vars.lvframenum > 90) {
			for (i = WEAPON_FALCON2; i <= WEAPON_FARSIGHT; i++) {
				invGiveSingleWeapon(i);
			}

			g_AmIndex = 0;
			g_AmTestHold = 1;
			amOpen();
			phase++; t = 0;
		}
		break;
	case 2: // a page
		g_Vars.currentplayer->invincible = true;

		if (t == 40) {
			for (i = 0; i < ARRAYCOUNT(am->invindexes); i++) {
				if (am->invindexes[i] < invGetCount()) {
					seen[am->invindexes[i]]++;
				}
			}

			snprintf(text, sizeof(text), "wheel-%d.png", am->weaponpage + 1);
			gfx_request_screenshot(text);
			pages++;
		} else if (t == 60) {
			g_AmTestClick = 1;
		} else if (t == 80) {
			if (am->weaponpage == 0 || pages > 20) {
				s32 once = 0;
				s32 more = 0;
				s32 missing = 0;

				for (i = 0; i < invGetCount(); i++) {
					const s32 weaponnum = invGetWeaponNumByIndex(i);

					once += seen[i] == 1;
					more += seen[i] > 1;
					missing += seen[i] == 0 && weaponnum <= WEAPON_FARSIGHT;
				}

				snprintf(text, sizeof(text), "%d pages of %d, %d things carried: %d shown once, %d more than once, %d guns never",
						pages, am->numweaponpages, invGetCount(), once, more, missing);
				modCoopCheck(pages == am->numweaponpages && pages > 1 && more == 0 && missing == 0 && am->screenindex == 0,
						"every weapon is on a page, once", text);
				g_AmTestClick = 1; // to the second page, for a gun there
				phase++;
			}

			t = 0;
		}
		break;
	case 3:
		if (t == 20) {
			const s32 want = invGetWeaponNumByIndex(am->invindexes[1]);

			seen[0] = want;
			am->slotnum = 1;
			am->returntimer = 1000;
			g_AmTestHold = 0;
		} else if (t == 200) {
			snprintf(text, sizeof(text), "weapon %d wanted, %d in hand, menu %d", seen[0], bgunGetWeaponNum(HAND_RIGHT), g_Vars.currentplayer->activemenumode);
			modCoopCheck(bgunGetWeaponNum(HAND_RIGHT) == seen[0] && g_Vars.currentplayer->activemenumode == AMMODE_CLOSED,
					"letting go takes the one picked out", text);
			modCoopTestEnd();
		}
		break;
	}
}

s32 g_ModHelpersTest = 0;

/** A gun dropped at the current player's feet and picked up. */
static void modHelpersPickUp(s32 weaponnum)
{
	struct chrdata *chr = g_Vars.currentplayer->prop->chr;
	struct prop *prop;

	for (s32 i = 0; !chr->model && i < chrsGetNumSlots(); i++) { // (a player on their own has no body to carry it: a guard drops theirs)
		if (g_ChrSlots[i].model && g_ChrSlots[i].prop && !chrIsDead(&g_ChrSlots[i]) && g_ChrSlots[i].race == RACE_HUMAN
				&& g_ChrSlots[i].weapons_held[HAND_RIGHT]) {
			chr = &g_ChrSlots[i];
		}
	}

	if (!chr->model) {
		sysLogPrintf(LOG_NOTE, "helpers: nobody to carry weapon %d", weaponnum);
		return;
	}

	prop = chr != g_Vars.currentplayer->prop->chr ? chr->weapons_held[HAND_RIGHT] : weaponCreateForChr(chr, playermgrGetModelOfWeapon(weaponnum), weaponnum, OBJFLAG_WEAPON_LEFTHANDED, NULL, NULL); // (the other hand is taken)

	if (prop) {
		prop->obj->flags &= ~OBJFLAG_WEAPON_LEFTHANDED;
		prop->weapon->weaponnum = weaponnum;
		objSetDropped(prop, DROPTYPE_DEFAULT);
		objDrop(prop, true);
		s32 op = propPickupByPlayer(prop, true);

		sysLogPrintf(LOG_NOTE, "helpers: weapon %d dropped, op %d, held %d, update %d, dead %d", weaponnum, op,
				invHasSingleWeaponIncAllGuns(weaponnum), g_Vars.lvupdate240, g_Vars.currentplayer->isdead);
		propExecuteTickOperation(prop, op);
	} else {
		sysLogPrintf(LOG_NOTE, "helpers: weapon %d not made", weaponnum);
	}
}

/**
 * --helpers-test N: the Gameplay Helpers, on for the last of N players only. A gun
 * they pick up comes out with a full clip, and the first player's doesn't; allies
 * are green in their view alone; the next and previous weapon buttons never stop
 * on something the quick throw has.
 */
void modHelpersTestTick(void)
{
	static const u8 throwables[] = { WEAPON_GRENADE, WEAPON_NBOMB, WEAPON_TIMEDMINE, WEAPON_PROXIMITYMINE, WEAPON_REMOTEMINE, WEAPON_COMBATKNIFE };
	static s32 phase = 0;
	static s32 t = 0;
	static struct extplayerconfig saved[MAX_PLAYERS];
	static s32 firstclip = -1;
	const s32 last = g_ModHelpersTest - 1;
	struct player *player;
	char text[260];
	s32 i;
	s32 j;

	if (g_ModHelpersTest <= 0 || !g_Vars.currentplayer || g_Vars.currentplayernum != 0) {
		return;
	}

	if (++t > 20000) {
		snprintf(text, sizeof(text), "phase %d, stage 0x%02x", phase, g_Vars.stagenum);
		modCoopCheck(false, "no step takes this long", text);
		phase = 9;
	}

	switch (phase) {
	case 0:
		if (t == 60) {
			memcpy(saved, g_PlayerExtCfg, sizeof(saved));
			menuPushDialog(&g_CoopPlayerOptionsDialog);
		} else if (t == 160) {
			gfx_request_screenshot("helpers-page.png");
		} else if (t == 190) {
			menuStop();

			for (i = 0; i < MAX_PLAYERS; i++) {
				g_PlayerExtCfg[i].gunsloaded = g_PlayerExtCfg[i].highlightallies = g_PlayerExtCfg[i].highlightobjectives = i == last;
			}

			g_CoopBench = g_ModHelpersTest;
			g_CoopBenchWave = 1;
			modRunStartArenaMission(0x32);
			phase++; t = 0;
		}
		break;
	case 1:
		if (PLAYERCOUNT() != g_ModHelpersTest || !modRandomIsOn() || g_Vars.lvframenum < 400) {
			break;
		}

		for (i = 0; i < PLAYERCOUNT(); i++) {
			setCurrentPlayerNum(i);
			player = g_Vars.currentplayer;
			player->invincible = true;
			player->ammoheldarr[AMMOTYPE_RIFLE] = 0;
			player->ammoheldarr[AMMOTYPE_DEVASTATOR] = 0;
			modHelpersPickUp(WEAPON_K7AVENGER);
			modHelpersPickUp(WEAPON_SUPERDRAGON);
			player->ammoheldarr[AMMOTYPE_RIFLE] = i == last ? 0 : player->ammoheldarr[AMMOTYPE_RIFLE]; // (it needs none)

			for (j = 0; j < ARRAYCOUNT(throwables); j++) {
				invGiveSingleWeapon(throwables[j]);
				bgunSetAmmoQuantity(bgunGetAmmoTypeForWeapon(throwables[j], FUNC_PRIMARY), 4);
			}

			bgunEquipWeapon2(HAND_LEFT, WEAPON_NONE);
			bgunEquipWeapon2(HAND_RIGHT, WEAPON_K7AVENGER);
		}

		setCurrentPlayerNum(0);
		modRandomUseFriendPhone();
		phase++; t = 0;
		break;
	case 2:
		if (t == 200) {
			player = g_Vars.players[last];
			firstclip = g_Vars.players[0]->hands[HAND_RIGHT].loadedammo[0];
			snprintf(text, sizeof(text), "K7 Avenger clip %d of %d (player 1: %d)", player->hands[HAND_RIGHT].loadedammo[0],
					player->hands[HAND_RIGHT].clipsizes[0], firstclip);
			modCoopCheck(player->gunctrl.weaponnum == WEAPON_K7AVENGER && player->hands[HAND_RIGHT].loadedammo[0] == player->hands[HAND_RIGHT].clipsizes[0]
					&& player->hands[HAND_RIGHT].clipsizes[0] > 0 && (last == 0 || (firstclip > 0 && firstclip < player->hands[HAND_RIGHT].clipsizes[0])),
					"a gun picked up is loaded, with the helper on", text);

			// one more like it: a gun that has been used isn't filled again
			setCurrentPlayerNum(last);
			player->hands[HAND_RIGHT].loadedammo[0] = 3;
			modHelpersPickUp(WEAPON_K7AVENGER);
			snprintf(text, sizeof(text), "3 rounds, then %d; %d spare", player->hands[HAND_RIGHT].loadedammo[0], player->ammoheldarr[AMMOTYPE_RIFLE]);
			modCoopCheck(player->hands[HAND_RIGHT].loadedammo[0] == 3 && player->ammoheldarr[AMMOTYPE_RIFLE] > 0, "but not one already used, from another", text);
			bgunEquipWeapon2(HAND_RIGHT, WEAPON_SUPERDRAGON);
			setCurrentPlayerNum(0);
		} else if (t >= 420 && (t >= 3000 || (g_Vars.players[last]->gunctrl.weaponnum == WEAPON_SUPERDRAGON
				&& g_Vars.players[last]->hands[HAND_RIGHT].gset.weaponnum == WEAPON_SUPERDRAGON
				&& g_Vars.players[last]->hands[HAND_RIGHT].clipsizes[1] > 0))) { // (once it is out)
			player = g_Vars.players[last];
			snprintf(text, sizeof(text), "SuperDragon %d of %d, grenades %d of %d", player->hands[HAND_RIGHT].loadedammo[0], player->hands[HAND_RIGHT].clipsizes[0],
					player->hands[HAND_RIGHT].loadedammo[1], player->hands[HAND_RIGHT].clipsizes[1]);
			modCoopCheck(player->gunctrl.weaponnum == WEAPON_SUPERDRAGON && player->hands[HAND_RIGHT].loadedammo[0] == player->hands[HAND_RIGHT].clipsizes[0]
					&& player->hands[HAND_RIGHT].loadedammo[1] == player->hands[HAND_RIGHT].clipsizes[1], "both of a SuperDragon's clips", text);
			phase++; t = 0;
		}
		break;
	case 3: // round the weapons, each way (in one frame: the button only says what to switch to)
		{
			s32 stops[2] = { 0, 0 };
			s32 bad = 0;
			u8 seen[256];
			s32 dir;

			setCurrentPlayerNum(last);

			for (dir = 0; dir < 2; dir++) {
				memset(seen, 0, sizeof(seen));

				for (i = 0; i < 40; i++) {
					s32 weaponnum;

					if (dir == 0) bgunCycleForward(); else bgunCycleBack();

					weaponnum = bgunGetSwitchToWeapon(HAND_RIGHT);
					stops[dir] += !seen[weaponnum & 0xff];
					seen[weaponnum & 0xff] = 1;

					for (j = 0; j < ARRAYCOUNT(throwables); j++) {
						bad += weaponnum == throwables[j];
					}
				}
			}

			setCurrentPlayerNum(0);
			snprintf(text, sizeof(text), "%d and %d weapons gone through, %d stops on throwables", stops[0], stops[1], bad);
			modCoopCheck(bad == 0 && stops[0] >= 3 && stops[0] == stops[1], "the next weapon is never a throwable", text);
			phase++; t = 0;
		}
		break;
	case 4: // allies
		if (t == 60 || t == 200) {
			s32 green = 0;
			s32 objectives = 0;
			struct chrdata *target = NULL;
			s32 wrong = 0;
			s32 others = 0;
			struct chrdata *show = NULL;

			for (i = 0; i < PLAYERCOUNT(); i++) {
				setCurrentPlayerNum(i);

				for (j = 0; j < chrsGetNumSlots(); j++) {
					struct chrdata *chr = &g_ChrSlots[j];
					s32 colour[4];

					if (!chr->model || !chr->prop || !modGuideHighlight(chr, colour)) {
						continue;
					}

					if (i != last) {
						others++;
					} else if (modRandomObjectiveKind(chr->chrnum) && chr->prop->type == PROPTYPE_CHR) {
						objectives += colour[0] == (modRandomObjectiveKind(chr->chrnum) == 2 ? 48 : 255);
						target = chr;
					} else if ((chr->team & TEAM_ALLY) && colour[0] == 0) {
						green++;
						if (chr->prop->type == PROPTYPE_CHR || !show) show = chr;
					} else {
						wrong++;
					}
				}
			}

			setCurrentPlayerNum(0);

			if (t == 200) {
				snprintf(text, sizeof(text), "%d green, %d wrong, %d for the others; %d objectives", green, wrong, others, objectives);
				modCoopCheck(green >= PLAYERCOUNT() && wrong == 0 && others == 0 && objectives == 1, "allies are green and the objective its colour, for one player", text);
			}

			if (t == 200 && target) { // (the objective brought here for the picture)
				player = g_Vars.players[last];
				chrMoveToPos(target, &(struct coord){ player->prop->pos.x + sinf((360.0f - player->vv_theta) * (M_PI / 180.0f)) * 200.0f, player->prop->pos.y,
						player->prop->pos.z + cosf((360.0f - player->vv_theta) * (M_PI / 180.0f)) * 200.0f }, player->prop->rooms, 0, true);
				show = NULL;
			}

			if (show) { // (a look at one)
				player = g_Vars.players[last];
				player->vv_theta = atan2f(-(show->prop->pos.x - player->prop->pos.x), show->prop->pos.z - player->prop->pos.z) * (180.0f / M_PI);
				if (player->vv_theta < 0) player->vv_theta += 360.0f;
				player->vv_verta = 0;
			}
		} else if (t == 80 || t == 215) {
			gfx_request_screenshot(t == 80 ? "helpers-allies-1.png" : "helpers-allies-2.png");
		} else if (t == 240) {
			phase = 9;
		}
		break;
	case 9:
		memcpy(g_PlayerExtCfg, saved, sizeof(saved));
		modCoopTestEnd();
		break;
	}
}
