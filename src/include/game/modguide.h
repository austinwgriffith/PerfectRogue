#ifndef IN_GAME_MODGUIDE_H
#define IN_GAME_MODGUIDE_H

#include <ultra64.h>
#include "types.h"

/**
 * Guide Arrows: see-through arrows on the ground that lead to the current
 * objective, for players who do not know the map. Each player has them on or off
 * for themselves, and sees only their own (g_PlayerExtCfg[].guidearrows).
 */
extern s32 g_ModGuideDrawn[MAX_PLAYERS]; // arrows drawn for each player last frame (the test)

Gfx *modGuideRender(Gfx *gdl);
bool modGuideHighlight(struct chrdata *chr, s32 *colour); // Highlight Allies and Highlight Objectives
bool modGuideCheckPath(s32 playernum, char *text, size_t size); // the test: is there a whole path

f32 modGuideFacing(s32 playernum); // ...and which way it sets off

#endif
