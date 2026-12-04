/* The Complex (2026-12-01, the user: "make a new layout type to showcase all
 * your enhancements"). A research complex in the rock, built to show off
 * what the generator does to rooms and halls:
 *
 *   junctions   a lattice of square junctions (9 x 9 cells, a high ceiling)
 *               with four pillars in their corners where the walkways leave
 *               room;
 *   halls       2-3 wide between neighbouring junctions, laid in solid rock
 *               so the hall shaping (lgShapeHalls) has room to jog them, vault
 *               or lower their ceilings and cut alcoves, and the writer dresses
 *               them (bevels, frames, kick strips). Junctions on different
 *               levels: the hall climbs on a ramp part way along;
 *   rooms       in the blocks between the halls, and outside the outer halls,
 *               each with rock round it so it can grow wings or have a corner
 *               cut (L shapes), joined to the hall beside it by a short
 *               passage (a second one to another hall now and then: loops);
 *               mezzanines and galleries as in the hub.
 * One or two lattice halls are left out on the bigger levels (the lattice
 * stays joined). Designed to be picked from the menus and the gauntlet, not
 * dealt by a seed (it comes after the designed levels in the layout list, so
 * the saved gauntlet picks of the others keep their numbers).
 */
#define LG_CX_J       9     /* a junction's side, cells */
#define LG_CX_JCEIL   420   /* its ceiling over its floor */
#define LG_CX_GAP     3     /* rock between a room and the halls */
#define LG_CX_MAXJ    16
#define LG_CX_MAXH    32
#define LG_CX_PILLARHALF 40  /* a junction pillar: 80 square */

static const struct {
	uint8_t cols, rows, spacing, margin, grid, drop, walks;   /* drop: lattice halls left out; walks: walkways at most */
} g_LgCx[LG_SIZE_COUNT] = {
	{ 2, 2, 30, 14, 68, 0, 1 },
	{ 3, 3, 28, 14, 96, 1, 2 },
	{ 4, 3, 26, 12, 112, 2, 3 },
};

#define LG_CX_WALKUP  320   /* a walkway's deck over its junction's floor (300 of headroom under it) */
#define LG_CX_MAXW    4

typedef struct {
	int16_t junction;       /* lattice index, then its area (jarea) */
	int16_t jarea, area;    /* the junction's area, the walkway's */
	int16_t hlo, hhi;       /* the lattice halls into it, on its low / high coordinate side */
	int16_t lo, hi;         /* those halls' end pieces at the junction */
	uint8_t axis;           /* 0: runs along x, 1: along z */
	uint8_t wd, pos;        /* its width and where across the junction it runs */
} LgCxWalk;

static LgCxWalk g_LgCxWalk[LG_CX_MAXW];
static int g_LgCxNumWalks;
static int16_t g_LgCxHallEnd[LG_CX_MAXH][2];   /* a lattice hall's pieces at its two ends */

/* the junctions the last Complex built (lgCxPillars) */
static int16_t g_LgCxJunction[LG_CX_MAXJ];
static int g_LgCxNumJunctions;

static int lgCxArea(LgLayout *lg, int x, int z, int w, int d, int floor, int floorlo, int ramp, int ceil, int theme)
{
	LgArea *a;
	int i, j;

	if (lg->numareas >= LG_MAXAREAS || w <= 0 || d <= 0) {
		return -1;
	}
	a = &lg->areas[lg->numareas];
	memset(a, 0, sizeof(*a));
	a->x = (int16_t)x; a->z = (int16_t)z; a->w = (int16_t)w; a->d = (int16_t)d;
	a->kind = LG_AREA_CORRIDOR;
	a->theme = (uint8_t)theme;
	a->room = -1;
	a->floor = (int16_t)floor;
	a->floorlo = (int16_t)floorlo;
	a->ramp = (uint8_t)ramp;
	a->ceil = (int16_t)ceil;
	a->dist = -1;
	a->centrepad = -1;
	for (j = z; j < z + d; j++) {
		for (i = x; i < x + w; i++) {
			lg->cells[j][i] = (int16_t)(lg->numareas + 1);
		}
	}
	return lg->numareas++;
}

/* the lattice stays joined without the halls marked off */
static int lgCxJoined(int cols, int rows, const uint8_t *off, int nh, const int16_t (*hend)[2])
{
	int seen[LG_CX_MAXJ], stack[LG_CX_MAXJ], sp = 0, n = 0, i, k;

	memset(seen, 0, sizeof(seen));
	seen[0] = 1;
	stack[sp++] = 0;
	while (sp) {
		const int j = stack[--sp];

		n++;
		for (k = 0; k < nh; k++) {
			if (off[k]) continue;
			for (i = 0; i < 2; i++) {
				const int o = hend[k][1 - i];

				if (hend[k][i] == j && !seen[o]) {
					seen[o] = 1;
					stack[sp++] = o;
				}
			}
		}
	}
	return n == cols * rows;
}

static int lgPlaceComplex(LgLayout *lg, LgRng *r, char *err, int errlen)
{
	const int cols = g_LgCx[lg->size].cols, rows = g_LgCx[lg->size].rows, S = g_LgCx[lg->size].spacing;
	const int J = LG_CX_J;
	const int spanx = (cols - 1) * S + J, spanz = (rows - 1) * S + J;
	const int x0 = (lg->gw - spanx) / 2, z0 = (lg->gd - spanz) / 2;
	int16_t hend[LG_CX_MAXH][2];      /* the junctions a lattice hall joins */
	uint8_t hoff[LG_CX_MAXH];         /* left out */
	int16_t hpiece[LG_CX_MAXH];       /* its longest flat piece (the rooms' passages join it) */
	uint8_t level[LG_CX_MAXJ];
	LgRect slots[LG_MAXROOMS];
	int16_t slothall[LG_MAXROOMS][2]; /* the halls a room in it may join: [0] first choice */
	int nh = 0, nslots = 0, i, k, cx, cz;

	/* the lattice halls: along x, then along z */
	for (cz = 0; cz < rows; cz++) {
		for (cx = 0; cx + 1 < cols; cx++) {
			hend[nh][0] = (int16_t)(cz * cols + cx);
			hend[nh][1] = (int16_t)(cz * cols + cx + 1);
			nh++;
		}
	}
	for (cz = 0; cz + 1 < rows; cz++) {
		for (cx = 0; cx < cols; cx++) {
			hend[nh][0] = (int16_t)(cz * cols + cx);
			hend[nh][1] = (int16_t)((cz + 1) * cols + cx);
			nh++;
		}
	}
	memset(hoff, 0, sizeof(hoff));
	for (i = 0, k = 0; k < g_LgCx[lg->size].drop && i < 20; i++) {
		const int h = lgRange(r, 0, nh - 1);

		if (hoff[h]) continue;
		hoff[h] = 1;
		if (lgCxJoined(cols, rows, hoff, nh, (const int16_t (*)[2])hend)) {
			k++;
		} else {
			hoff[h] = 0;
		}
	}
	/* levels: each junction on the ground or one up, never more than one
	 * apart across a hall (they're 0 or 1 anyway) */
	for (i = 0; i < cols * rows; i++) {
		level[i] = (uint8_t)(lgRange(r, 0, 99) < 35);
	}

	/* the rooms' slots, first (rooms are the first areas): the blocks inside
	 * the lattice, then outside the outer halls */
	for (cz = 0; cz + 1 < rows; cz++) {
		for (cx = 0; cx + 1 < cols; cx++) {
			LgRect rc;
			const int hx_top = cz * (cols - 1) + cx, hx_bot = (cz + 1) * (cols - 1) + cx;
			const int hz_left = rows * (cols - 1) + cz * cols + cx, hz_right = hz_left + 1;
			const int cands[4] = { hx_top, hx_bot, hz_left, hz_right };
			int first = -1, second = -1, q;

			rc.x = (int16_t)(x0 + cx * S + J + LG_CX_GAP);
			rc.z = (int16_t)(z0 + cz * S + J + LG_CX_GAP);
			rc.w = rc.d = (int16_t)(S - J - 2 * LG_CX_GAP);
			rc.room = 0;
			for (q = 0; q < 4; q++) {
				const int h = cands[(q + lgRange(r, 0, 3)) & 3];

				if (hoff[h]) continue;
				if (first < 0) first = h; else if (second < 0 && h != first) second = h;
			}
			if (first < 0) continue;
			/* a big block takes two rooms side by side, each on its own hall */
			if (rc.w >= 16 && lgRange(r, 0, 99) < 50 && nslots + 2 <= LG_MAXROOMS) {
				const int half = (rc.w - LG_RINGGAP) / 2;
				LgRect a = rc, b = rc;

				a.w = (int16_t)half;
				b.x = (int16_t)(rc.x + rc.w - half);
				b.w = (int16_t)half;
				slots[nslots] = a; slothall[nslots][0] = (int16_t)(hoff[hz_left] ? first : hz_left); slothall[nslots][1] = (int16_t)first; nslots++;
				slots[nslots] = b; slothall[nslots][0] = (int16_t)(hoff[hz_right] ? first : hz_right); slothall[nslots][1] = (int16_t)first; nslots++;
			} else if (nslots < LG_MAXROOMS) {
				slots[nslots] = rc;
				slothall[nslots][0] = (int16_t)first;
				slothall[nslots][1] = (int16_t)(second >= 0 ? second : first);
				nslots++;
			}
		}
	}
	{
		const int margin = g_LgCx[lg->size].margin;

		for (i = 0; i < nh && nslots < LG_MAXROOMS; i++) {
			const int ja = hend[i][0], jb = hend[i][1];
			const int ax = ja % cols, az = ja / cols;
			const int alongx = jb == ja + 1;
			LgRect rc;

			if (hoff[i] || lgRange(r, 0, 99) >= 70) continue;
			if (alongx && az != 0 && az != rows - 1) continue;   /* outer halls only */
			if (!alongx && ax != 0 && ax != cols - 1) continue;
			rc.room = 0;
			if (alongx) {
				rc.x = (int16_t)(x0 + ax * S + J + LG_CX_GAP);
				rc.w = (int16_t)(S - J - 2 * LG_CX_GAP);
				rc.d = (int16_t)(margin - LG_CX_GAP - 2);
				rc.z = (int16_t)(az == 0 ? z0 - LG_CX_GAP - rc.d : z0 + spanz + LG_CX_GAP);
			} else {
				rc.z = (int16_t)(z0 + az * S + J + LG_CX_GAP);
				rc.d = (int16_t)(S - J - 2 * LG_CX_GAP);
				rc.w = (int16_t)(margin - LG_CX_GAP - 2);
				rc.x = (int16_t)(ax == 0 ? x0 - LG_CX_GAP - rc.w : x0 + spanx + LG_CX_GAP);
			}
			if (rc.x < 2 || rc.z < 2 || rc.x + rc.w > lg->gw - 2 || rc.z + rc.d > lg->gd - 2 || rc.w < 7 || rc.d < 7) continue;
			slots[nslots] = rc;
			slothall[nslots][0] = slothall[nslots][1] = (int16_t)i;
			nslots++;
		}
	}
	if (nslots < 4) {
		lgSetErr(err, errlen, "only %d room slots", nslots, 0);
		return 0;
	}

	/* the rooms in their slots: a type, a size up to the slot, somewhere in it */
	for (i = 0; i < nslots; i++) {
		const int type = lgPickRoomType(r);
		LgRect rc;
		int w, d;

		w = lgRange(r, g_LgRoomTypes[type].minw, g_LgRoomTypes[type].maxw);
		d = lgRange(r, g_LgRoomTypes[type].minw, g_LgRoomTypes[type].maxw);
		if (w > slots[i].w) w = slots[i].w;
		if (d > slots[i].d) d = slots[i].d;
		rc.w = (int16_t)w;
		rc.d = (int16_t)d;
		rc.x = (int16_t)(slots[i].x + lgRange(r, 0, slots[i].w - w));
		rc.z = (int16_t)(slots[i].z + lgRange(r, 0, slots[i].d - d));
		rc.room = (int16_t)i;
		lgSetRoomArea(&lg->areas[i], &rc, type, i, 0, g_LgRoomTypes[type].ceil);
		{
			int x, z;

			for (z = rc.z; z < rc.z + rc.d; z++) {
				for (x = rc.x; x < rc.x + rc.w; x++) lg->cells[z][x] = (int16_t)(i + 1);
			}
		}
	}
	lg->numrooms = (int16_t)nslots;
	lg->numareas = (int16_t)nslots;

	/* walkways: a junction with halls on both sides along one axis may have
	 * a raised walkway straight over it, two levels up, the two halls coming
	 * in at its height; never two side by side on one line */
	g_LgCxNumWalks = 0;
	{
		int order[LG_CX_MAXJ], n = cols * rows, q;

		for (q = 0; q < n; q++) order[q] = q;
		for (q = n - 1; q > 0; q--) {
			const int o = lgRange(r, 0, q), t = order[q];

			order[q] = order[o]; order[o] = t;
		}
		for (q = 0; q < n && g_LgCxNumWalks < g_LgCx[lg->size].walks; q++) {
			const int j = order[q], jx = j % cols, jz = j / cols;
			int axis, hl = -1, hh = -1, h, w;

			for (axis = lgRange(r, 0, 1), h = 0; h < 2 && hl < 0; h++, axis ^= 1) {
				int a = -1, b = -1;

				for (i = 0; i < nh; i++) {
					const int ax = hend[i][1] == hend[i][0] + 1;

					if (hoff[i] || ax != (axis == 0)) continue;
					if (hend[i][1] == j) a = i;
					if (hend[i][0] == j) b = i;
				}
				if (a >= 0 && b >= 0) {
					/* the junctions at the far ends have no walkway on this line */
					int clash = 0;

					for (w = 0; w < g_LgCxNumWalks; w++) {
						const int oj = g_LgCxWalk[w].junction;

						clash |= oj == hend[a][0] || oj == hend[b][1];
					}
					if (!clash) { hl = a; hh = b; break; }
				}
			}
			if (hl < 0 || lgRange(r, 0, 99) >= 60) continue;
			(void)jx; (void)jz;
			g_LgCxWalk[g_LgCxNumWalks].junction = (int16_t)j;
			g_LgCxWalk[g_LgCxNumWalks].axis = (uint8_t)axis;
			g_LgCxWalk[g_LgCxNumWalks].hlo = (int16_t)hl;
			g_LgCxWalk[g_LgCxNumWalks].hhi = (int16_t)hh;
			g_LgCxWalk[g_LgCxNumWalks].wd = (uint8_t)lgRange(r, 2, 3);
			g_LgCxWalk[g_LgCxNumWalks].pos = (uint8_t)lgRange(r, 2, J - 2 - g_LgCxWalk[g_LgCxNumWalks].wd);
			g_LgCxNumWalks++;
		}
	}

	/* the junctions (a walkway's: its ceiling high enough over the walkway) */
	g_LgCxNumJunctions = 0;
	for (i = 0; i < cols * rows; i++) {
		const int fl = level[i] * LG_LEVEL;
		int w, ceil = fl + LG_CX_JCEIL;

		for (w = 0; w < g_LgCxNumWalks; w++) {
			if (g_LgCxWalk[w].junction == i) ceil = fl + LG_CX_WALKUP + LG_CORRIDOR_CEIL;
		}
		{
			const int a = lgCxArea(lg, x0 + (i % cols) * S, z0 + (i / cols) * S, J, J, fl, fl, LG_RAMP_NONE, ceil, g_LgRoomTypes[LG_ROOM_HALL].theme);

			if (a < 0) {
				lgSetErr(err, errlen, "too many areas (%d)", lg->numareas, 0);
				return 0;
			}
			g_LgCxJunction[g_LgCxNumJunctions++] = (int16_t)a;
		}
	}
	/* the halls: flat, or flat - a ramp (stairs, as the writer draws most
	 * of them) - flat between ends at two heights; an end at a walkway comes
	 * in at the walkway's height, lined up with it */
	for (i = 0; i < nh; i++) {
		const int ja = hend[i][0], jb = hend[i][1];
		const int alongx = jb == ja + 1;
		int la = level[ja] * LG_LEVEL, lb = level[jb] * LG_LEVEL;
		const int L = S - J;
		const int u0 = alongx ? x0 + (ja % cols) * S + J : z0 + (ja / cols) * S + J;
		const int v0j = alongx ? z0 + (ja / cols) * S : x0 + (ja % cols) * S;
		int wd, pos, best = -1, bestlen = 0, w;

		hpiece[i] = -1;
		g_LgCxHallEnd[i][0] = g_LgCxHallEnd[i][1] = -1;
		if (hoff[i]) continue;
		wd = lgRange(r, 2, 3);
		pos = lgRange(r, 2, J - 2 - wd);   /* across the junction's side, clear of its corner pillars */
		for (w = 0; w < g_LgCxNumWalks; w++) {
			const LgCxWalk *wk = &g_LgCxWalk[w];

			if (wk->hlo == i || wk->hhi == i) {
				wd = wk->wd;
				pos = wk->pos;
				if (wk->hlo == i) lb = level[jb] * LG_LEVEL + LG_CX_WALKUP;   /* (the walkway's junction is this hall's high end) */
				else la = level[ja] * LG_LEVEL + LG_CX_WALKUP;
			}
		}
		if (la == lb) {
			const int a = alongx ? lgCxArea(lg, u0, v0j + pos, L, wd, la, la, LG_RAMP_NONE, la + LG_CORRIDOR_CEIL, LG_CORRIDOR_THEME)
				: lgCxArea(lg, v0j + pos, u0, wd, L, la, la, LG_RAMP_NONE, la + LG_CORRIDOR_CEIL, LG_CORRIDOR_THEME);

			if (a < 0) break;
			best = a;
			g_LgCxHallEnd[i][0] = g_LgCxHallEnd[i][1] = (int16_t)a;
		} else {
			const int hi = la > lb ? la : lb, lo = la < lb ? la : lb;
			const int rc = (hi - lo) / LG_LEVEL * LG_RAMPCELLS;
			const int rp = lgRange(r, 2, L - 2 - rc);
			const int rampdir = alongx ? (lb > la ? LG_RAMP_XP : LG_RAMP_XN) : (lb > la ? LG_RAMP_ZP : LG_RAMP_ZN);
			const int seg[3][2] = { { 0, rp }, { rp, rp + rc }, { rp + rc, L } };
			int s;

			if (rp + rc >= L) {
				lgSetErr(err, errlen, "hall %d too short for its climb", i, 0);
				return 0;
			}
			for (s = 0; s < 3; s++) {
				const int fl = s == 0 ? la : s == 2 ? lb : hi;
				const int flo = s == 1 ? lo : fl;
				const int len = seg[s][1] - seg[s][0];
				const int a = alongx ? lgCxArea(lg, u0 + seg[s][0], v0j + pos, len, wd, fl, flo, s == 1 ? rampdir : LG_RAMP_NONE, fl + LG_CORRIDOR_CEIL, LG_CORRIDOR_THEME)
					: lgCxArea(lg, v0j + pos, u0 + seg[s][0], wd, len, fl, flo, s == 1 ? rampdir : LG_RAMP_NONE, fl + LG_CORRIDOR_CEIL, LG_CORRIDOR_THEME);

				if (a < 0) break;
				if (s == 0) g_LgCxHallEnd[i][0] = (int16_t)a;
				if (s == 2) g_LgCxHallEnd[i][1] = (int16_t)a;
				if (s != 1 && len > bestlen) {
					bestlen = len;
					best = a;
				}
			}
		}
		hpiece[i] = (int16_t)best;
	}
	/* the walkways themselves: over their junctions, on the storey grid */
	{
		int w;

		for (w = 0; w < g_LgCxNumWalks; w++) {
			LgCxWalk *wk = &g_LgCxWalk[w];
			const int j = wk->junction;
			const int jx = x0 + (j % cols) * S, jz = z0 + (j / cols) * S;
			const int fl = level[j] * LG_LEVEL + LG_CX_WALKUP;
			LgArea *a;
			int x, z;

			if (lg->numareas >= LG_MAXAREAS) {
				lgSetErr(err, errlen, "too many areas (%d)", lg->numareas, 0);
				return 0;
			}
			a = &lg->areas[lg->numareas];
			memset(a, 0, sizeof(*a));
			if (wk->axis == 0) { a->x = (int16_t)jx; a->w = (int16_t)J; a->z = (int16_t)(jz + wk->pos); a->d = wk->wd; }
			else               { a->z = (int16_t)jz; a->d = (int16_t)J; a->x = (int16_t)(jx + wk->pos); a->w = wk->wd; }
			a->kind = LG_AREA_CORRIDOR;
			a->theme = LG_CORRIDOR_THEME;
			a->room = -1;
			a->layer = 1;
			a->special = LG_SPECIAL_BRIDGE;
			a->open = 1;   /* (no ceiling of its own: the junction's is over it; lit by the junction's lights) */
			a->floor = a->floorlo = (int16_t)fl;
			a->ceil = lg->areas[g_LgCxJunction[j]].ceil;
			a->dist = -1;
			a->centrepad = -1;
			for (z = a->z; z < a->z + a->d; z++) {
				for (x = a->x; x < a->x + a->w; x++) lg->cells2[z][x] = (int16_t)(lg->numareas + 1);
			}
			wk->area = lg->numareas;
			wk->jarea = g_LgCxJunction[j];
			wk->lo = g_LgCxHallEnd[wk->hlo][1];   /* the low-side hall's end at the junction */
			wk->hi = g_LgCxHallEnd[wk->hhi][0];
			if (g_LgHallNKeep + 2 <= (int)(sizeof(g_LgHallKeep) / sizeof(g_LgHallKeep[0]))) {
				g_LgHallKeep[g_LgHallNKeep++] = wk->lo;   /* (the hall shaping leaves them whole) */
				g_LgHallKeep[g_LgHallNKeep++] = wk->hi;
			}
			lg->numareas++;
		}
	}

	/* each room joined to its hall by a passage, and some to a second one;
	 * the rooms take their hall's floor */
	for (i = 0; i < nslots; i++) {
		const int h0 = slothall[i][0], h1 = slothall[i][1];
		int done = 0, t;

		/* (any flat piece of its halls: the longest first, then the ends) */
		for (t = 0; t < 6 && !done; t++) {
			const int h = t < 3 ? h0 : h1;
			int pc;

			if (h < 0 || h >= nh || hpiece[h] < 0 || (t >= 3 && h1 == h0)) continue;
			pc = t % 3 == 0 ? hpiece[h] : g_LgCxHallEnd[h][t % 3 - 1];
			if (pc < 0 || (t % 3 && pc == hpiece[h])) continue;
			lg->areas[i].floor = lg->areas[i].floorlo = lg->areas[pc].floor;
			lg->areas[i].ceil = (int16_t)(lg->areas[i].floor + g_LgRoomTypes[lg->areas[i].roomtype].ceil);
			done = lgPassage(lg, r, i, pc, 0, err, errlen);
			if (!done) {
				/* slide the room along its slot to face the piece, and try again */
				LgArea *ra = &lg->areas[i];
				const LgArea *pa = &lg->areas[pc];
				int nx = pa->x + pa->w / 2 - ra->w / 2, nz = pa->z + pa->d / 2 - ra->d / 2, x, z;

				if (nx < slots[i].x) nx = slots[i].x;
				if (nx > slots[i].x + slots[i].w - ra->w) nx = slots[i].x + slots[i].w - ra->w;
				if (nz < slots[i].z) nz = slots[i].z;
				if (nz > slots[i].z + slots[i].d - ra->d) nz = slots[i].z + slots[i].d - ra->d;
				if (nx != ra->x || nz != ra->z) {
					for (z = ra->z; z < ra->z + ra->d; z++) for (x = ra->x; x < ra->x + ra->w; x++) lg->cells[z][x] = 0;
					ra->x = (int16_t)nx;
					ra->z = (int16_t)nz;
					for (z = ra->z; z < ra->z + ra->d; z++) for (x = ra->x; x < ra->x + ra->w; x++) lg->cells[z][x] = (int16_t)(i + 1);
					done = lgPassage(lg, r, i, pc, 0, err, errlen);
				}
			}
		}
		if (!done) {
			lgSetErr(err, errlen, "no passage from room %d to its hall", i, 0);
			return 0;
		}
		if (h1 != h0 && h1 >= 0 && hpiece[h1] >= 0 && lg->areas[hpiece[h1]].floor == lg->areas[i].floor && lgRange(r, 0, 99) < 45) {
			lgPassage(lg, r, i, hpiece[h1], 40, err, errlen);
		}
	}
	return 1;
}

/* pillars in the junctions' corners, where the walkways leave room (after
 * the nav pads: a pillar stays off them and off the lines between them) */
static int lgCxPillarOk(const LgLayout *lg, int ai, int cx, int cz)
{
	const int32_t px = lgWorldX(lg, cx) + LG_CELL / 2, pz = lgWorldZ(lg, cz) + LG_CELL / 2;
	int i, j;

	for (i = 0; i < lg->numpads; i++) {
		const LgPad *p = &lg->pads[i];

		if (p->area != ai) continue;
		if (lgAbs(p->x - px) < 150 && lgAbs(p->z - pz) < 150) return 0;
		if (p->kind != LG_PAD_NAV) continue;
		for (j = i + 1; j < lg->numpads; j++) {
			const LgPad *q = &lg->pads[j];

			if (q->area == ai && q->kind == LG_PAD_NAV && lgSegDist2(px, pz, p->x, p->z, q->x, q->z) < 130 * 130) return 0;
		}
	}
	for (i = 0; i < lg->numobst; i++) {
		if (lgAbs(lg->obst[i].cx - cx) < 2 && lgAbs(lg->obst[i].cz - cz) < 2) return 0;
	}
	return 1;
}

static int g_LgCxPillars;   /* pillars the last Complex stood in its junctions (tests) */

static void lgCxPillars(LgLayout *lg)
{
	int j, k;

	g_LgCxPillars = 0;
	for (j = 0; j < g_LgCxNumJunctions; j++) {
		const int ai = g_LgCxJunction[j];
		const LgArea *a = &lg->areas[ai];

		for (k = 0; k < 4 && lg->numobst < LG_MAXOBST; k++) {
			const int cx = a->x + ((k & 1) ? a->w - 2 : 1), cz = a->z + ((k & 2) ? a->d - 2 : 1);

			if (lgCxPillarOk(lg, ai, cx, cz)) {
				LgObstacle *o = &lg->obst[lg->numobst++];

				memset(o, 0, sizeof(*o));
				o->cx = (int16_t)cx;
				o->cz = (int16_t)cz;
				o->area = (int16_t)ai;
				o->x = lgWorldX(lg, cx) + LG_CELL / 2;
				o->z = lgWorldZ(lg, cz) + LG_CELL / 2;
				o->halfx = o->halfz = LG_CX_PILLARHALF;
				g_LgCxPillars++;
			}
		}
	}
}

/* a junction of the Complex (the validator lets its corner pillars stand a
 * cell in from its walls) */
static int lgCxIsJunction(const LgLayout *lg, int ai)
{
	const LgArea *a = &lg->areas[ai];

	return lg->theme.layout == LG_LAYOUT_COMPLEX && a->kind == LG_AREA_CORRIDOR && a->w == LG_CX_J && a->d == LG_CX_J
		&& !a->ramp && a->layer == 0 && a->theme == g_LgRoomTypes[LG_ROOM_HALL].theme;
}

/* a walkway's openings, after the ground's: level onto its two halls' ends,
 * ledges (railed) down to the junction along both sides; the halls' own
 * ledges into the junction under the walkway's ends get no railing (the
 * walkway carries straight on from them) */
static int lgCxWalkPortals(LgLayout *lg, char *err, int errlen)
{
	int w, q;

	for (w = 0; w < g_LgCxNumWalks; w++) {
		const LgCxWalk *wk = &g_LgCxWalk[w];
		const LgArea *a = &lg->areas[wk->area];
		const int ax = wk->axis == 0;

		for (q = 0; q < lg->numportals; q++) {
			LgPortal *p = &lg->portals[q];

			if ((p->a == wk->jarea || p->b == wk->jarea) && (p->a == wk->lo || p->b == wk->lo || p->a == wk->hi || p->b == wk->hi)) {
				p->norail = 1;
				p->door = 0;
			}
		}
		if (wk->lo < 0 || wk->hi < 0
				|| !lgStPortal2(lg, !ax ? 0 : 1, ax ? a->x : a->z, ax ? a->z : a->x, ax ? a->z + a->d : a->x + a->w, wk->lo, wk->area, 0, 0, err, errlen)
				|| !lgStPortal2(lg, !ax ? 0 : 1, ax ? a->x + a->w : a->z + a->d, ax ? a->z : a->x, ax ? a->z + a->d : a->x + a->w, wk->area, wk->hi, 0, 0, err, errlen)
				|| !lgStPortal2(lg, ax ? 0 : 1, ax ? a->z : a->x, ax ? a->x : a->z, ax ? a->x + a->w : a->z + a->d, wk->jarea, wk->area, 1, 0, err, errlen)
				|| !lgStPortal2(lg, ax ? 0 : 1, ax ? a->z + a->d : a->x + a->w, ax ? a->x : a->z, ax ? a->x + a->w : a->z + a->d, wk->area, wk->jarea, 1, 0, err, errlen)) {
			if (wk->lo < 0 || wk->hi < 0) lgSetErr(err, errlen, "walkway %d has no hall end", w, 0);
			return 0;
		}
	}
	return 1;
}

static int lgTryComplex(LgLayout *lg, LgRng *r, char *err, int errlen)
{
	if (!lgPlaceComplex(lg, r, err, errlen)) {
		return 0;
	}
	return lgAddWings(lg, r, err, errlen)
		&& lgAddMezzanines(lg, err, errlen)
		&& lgFindPortals(lg, r, err, errlen)
		&& lgMezzPortals(lg, err, errlen)
		&& lgCxWalkPortals(lg, err, errlen)
		&& lgRaiseWings(lg, r, err, errlen)
		&& lgAreaGraph(lg, r, err, errlen)
		&& lgBuildNav(lg, err, errlen)
		&& lgBuildSpawns(lg, r, err, errlen)
		&& (lgPlaceObstacles(lg), lgCxPillars(lg), lgPlaceCover(lg, r), 1)
		&& modLevelGenValidate(lg, err, errlen);
}
