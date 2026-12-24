#ifndef _IN_GAME_TILES_H
#define _IN_GAME_TILES_H
#include <ultra64.h>
#include "data.h"
#include "types.h"

void tilesReset(void);

#ifndef PLATFORM_N64
bool tilesIsGrateAt(const struct coord *pos);
bool tilesIsOpenFloorAt(const struct coord *pos);
bool tilesIsRailAt(const struct coord *pos);
bool tilesRailHit(const struct coord *from, const struct coord *to, struct coord *hit);
#endif

#endif
