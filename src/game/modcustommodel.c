/**
 * MOD: custom character models. See src/include/game/modcustommodel.h and
 * claude/custom-models-plan.md.
 *
 * A custom body is a template body (its skeleton, hit boxes, head spot,
 * animations) whose display lists are switched off and replaced by one new
 * DL node per joint, built from an OBJ mesh. The new display lists follow
 * the same addressing as ROM models (segment 3 matrices, 4 vertices,
 * 5 the node's base, 6 the colours after the vertices), so the bullet hit
 * test, ragdoll meshes and gore read them like any other body.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ultra64.h>
#include "constants.h"
#include "bss.h"
#include "data.h"
#include "types.h"
#include "gbiex.h"
#include "lib/memp.h"
#include "lib/model.h"

static void cmHitTest(struct chrdata *chr, s32 shot);
static s32 g_CmHitTestShot = -1;
#include "lib/vars.h"
#include "game/chraction.h"
#include "game/atan2f.h"
#include "game/modeldef.h"
#include "lib/dma.h"
#include "game/modcustommodel.h"
#include "guardwardrobe.h"
#include "game/propobj.h"
#include "lib/model.h"
#include "game/modheads.h"
#include "fs.h"
#include "system.h"

// stb_image, built into the port (port/src/hdtext.c)
extern unsigned char *stbi_load_from_memory(const unsigned char *buffer, int len, int *x, int *y, int *comp, int req_comp);
extern void stbi_image_free(void *retval_from_stbi_load);
extern void videoFreeCachedTexture(const void *texptr); // video.c (CE v3: through the render thread when it is on)

#define CM_MAXBODIES   CUSTOMMODEL_MAX
#define CM_MAXJOINTS   64
#define CM_MAXMATS     64
#define CM_BATCH       16
#define CM_PATHLEN     256
#define CM_TRI         8   // per triangle: v0 v1 v2 material joint vt0 vt1 vt2
#define CM_TEXMAX      65536 // texels a texture may have (256x256; larger than
                            // 2048 loads as a tile, which the PC renderer takes whole)

// MOD: detail levels (see "detail levels" below). Level 1 from
// Video.ModelLodNear, level 2 from Video.ModelLodFar (world units, cm)
#define CM_LODS        2
#define CM_LODVERSION  1
static const f32 g_CmLodRatio[CM_LODS] = { 0.35f, 0.15f }; // target share of the triangles
static const f32 g_CmLodError[CM_LODS] = { 0.006f, 0.015f }; // most the surface may move (share of the mesh's size)
s32 g_ModelLod = 1;          // Video.ModelLod: 0 draws every model in full at any distance
s32 g_ModelLodNear = 1500;   // Video.DetailNear (15 m)
s32 g_ModelLodFar = 3500;    // Video.DetailFar (35 m)
static s32 g_CmLodMade = 0;  // levels worked out this session (for the log)
static s32 g_CmLodCached = 0;

struct cmjoint {
	struct modelnode *node;
	s32 mtx;          // matrix index (mtxindexes[0] / chrinfo mtxindex)
	s32 part;         // animation part
	s32 parentmtx;
	f32 abs[3];       // rest position relative to the root
};

struct cmpiece {
	s32 mtx;
	Gfx *gdl;         // also the node's segment 5 base
	Vtx *vtx;         // colours follow, 8-aligned
	s32 numvtx;
	s32 numtris;
};

struct cmmesh {
	s32 bodynum;
	s32 slot;                      // own slot ("model"/"head" line), or -1 ("body" line)
	bool ishead;                   // a "head" line
	s32 headslot;                  // "head=<slot>" on a model line: its own head, or -1
	s32 neckbody;                  // "neck=<body>" on a model line: donor for head fitting
	char name[48];
	char file[CM_PATHLEN];
	bool tried;
	bool ok;
	s32 numpieces;
	struct cmpiece pieces[CM_MAXJOINTS];
	s32 numoverrides;              // "joint <N> x y z" lines: moved joints
	s32 overridemtx[CM_MAXJOINTS];
	f32 overrideabs[CM_MAXJOINTS][3];
	s32 numtris;                   // MOD: detail levels - the full mesh's triangles
	s32 lodlevels;                 // reduced copies made (0: always drawn in full)
	s32 lodtris[CM_LODS];
	s32 lodnumpieces[CM_LODS];
	struct cmpiece lodpieces[CM_LODS][CM_MAXJOINTS];
	bool lodhasmerged[CM_LODS];    // MOD: perf - each level also as one list, by material (what's drawn)
	struct cmpiece lodmerged[CM_LODS];
};

static struct cmmesh g_CmMeshes[CM_MAXBODIES];
static struct cmmesh g_CmBankMeshes[MODHEADS_MAX];
static s32 g_CmNumMeshes = 0;
static bool g_CmConfigRead = false;
static bool g_CmConfigFromMod = false;
static bool g_CmDumped[NUM_HEADSANDBODIES];

// White 4x4 texture, so the game's character combiner modes (room light,
// fog) treat the vertex colours as the surface colour
static u16 g_CmWhiteTex[16] __attribute__((aligned(16))) = {
	0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
	0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
};

/* ---------------------------------------------------------------- config */

// strtok_r isn't in MinGW's C library; same behaviour
static char *cmTok(char *str, const char *delims, char **save)
{
	char *end;

	if (str == NULL) {
		str = *save;
	}

	if (str == NULL) {
		return NULL;
	}

	str += strspn(str, delims);

	if (*str == '\0') {
		*save = NULL;
		return NULL;
	}

	end = str + strcspn(str, delims);

	if (*end == '\0') {
		*save = NULL;
	} else {
		*end = '\0';
		*save = end + 1;
	}

	return str;
}

static void cmReadConfig(void)
{
	u32 size = 0;
	char *buf;
	char *line;
	char *save = NULL;

	if (g_CmConfigRead) {
		return;
	}

	g_CmConfigRead = true;

	if (fsFileSize("models/models.txt") <= 0) {
		return;
	}

	{
		char basepath[FS_MAXPATH];
		snprintf(basepath, sizeof(basepath), "%s", fsFullPath("$B/models/models.txt"));
		g_CmConfigFromMod = strcmp(basepath, fsFullPath("models/models.txt")) != 0;
	}

	buf = fsFileLoad("models/models.txt", &size);

	if (!buf) {
		return;
	}

	{
		char *text = malloc(size + 1);
		memcpy(text, buf, size);
		text[size] = '\0';
		sysMemFree(buf);
		buf = text;
	}

	for (line = cmTok(buf, "\r\n", &save); line; line = cmTok(NULL, "\r\n", &save)) {
		char kw[32];
		char num[32];
		char file[CM_PATHLEN];

		while (*line == ' ' || *line == '\t') {
			line++;
		}

		if (*line == '#' || *line == '\0') {
			continue;
		}

		if ((strncmp(line, "model", 5) == 0 && (line[5] == ' ' || line[5] == '\t'))
				|| (strncmp(line, "head", 4) == 0 && (line[4] == ' ' || line[4] == '\t'))) {
			// model <slot> <template body> <obj> <name...>
			// head  <slot> <template head> <obj> <name...>
			char slotstr[32], tplstr[32];
			s32 used = 0;

			if (sscanf(line, "%31s %31s %31s %255s %n", kw, slotstr, tplstr, file, &used) >= 4 && used > 0) {
				s32 slot = strtol(slotstr, NULL, 0);
				s32 tpl = strtol(tplstr, NULL, 0);
				const char *name = line + used;
				s32 k;
				bool dup = false;
				s32 headslot = -1;
				s32 neckbody = -1;
				s32 scalepercent = 0;

				// model <slot> <template> <obj> head=<head slot> <name...>:
				// the body wears that custom head
				if (strncmp(name, "head=", 5) == 0) {
					char *end;
					headslot = strtol(name + 5, &end, 0);
					name = end;

					while (*name == ' ' || *name == '\t') {
						name++;
					}
				}

				if (kw[0] == 'm' && strncmp(name, "neck=", 5) == 0) {
					char *end;
					long donor = strtol(name + 5, &end, 0);

					if (end != name + 5 && (*end == ' ' || *end == '\t')
							&& donor >= 0 && donor < CUSTOMMODEL_FIRST
								&& g_HeadsAndBodies[donor].filenum) {
						neckbody = donor;
						name = end + strspn(end, " \t");
					}
				}

				if (kw[0] == 'm' && strncmp(name, "scale=", 6) == 0) {
					char *end;
					long percent = strtol(name + 6, &end, 10);
					if (end != name + 6 && (*end == ' ' || *end == '\t')
							&& percent >= 50 && percent <= 150) {
						scalepercent = percent;
						name = end + strspn(end, " \t");
					}
				}

				for (k = 0; k < g_CmNumMeshes; k++) {
					if (g_CmMeshes[k].slot == slot) {
						dup = true;
					}
				}

				if (slot >= 0 && slot < (kw[0] == 'h' ? CUSTOMMODEL_HEAD_MAX : CUSTOMMODEL_MAX)
						&& !dup && tpl >= 0 && tpl < CUSTOMMODEL_FIRST
						&& g_HeadsAndBodies[tpl].filenum != 0 && g_CmNumMeshes < CM_MAXBODIES) {
					struct cmmesh *mesh = &g_CmMeshes[g_CmNumMeshes++];
					struct headorbody *row = &g_HeadsAndBodies[CUSTOMMODEL_FIRST + slot];

					memset(mesh, 0, sizeof(*mesh));
					mesh->bodynum = CUSTOMMODEL_FIRST + slot;
					mesh->slot = slot;
					mesh->ishead = (kw[0] == 'h');
					mesh->headslot = mesh->ishead ? -1 : headslot;
					mesh->neckbody = neckbody;
					if (strncmp(name, "(MOD) ", 6) == 0) {
						name += 6;
					}
					snprintf(mesh->name, sizeof(mesh->name), "(MOD) %s", *name ? name : file);
					snprintf(mesh->file, sizeof(mesh->file), "models/%s", file);

					// The template's row: its file, gender, scale and flags
					*row = g_HeadsAndBodies[tpl];
					row->modeldef = NULL;
					if (kw[0] == 'm') {
						// Custom outfits have their own capped variation.
						row->canvaryheight = false;
					}
					if (scalepercent) {
						row->scale *= scalepercent / 100.0f;
						row->height = (row->height * scalepercent + 50) / 100;
						sysLogPrintf(LOG_NOTE, "customModel: slot %d scale %d%%, height %d",
								slot, scalepercent, row->height);
					}

					sysLogPrintf(LOG_NOTE, "customModel: model slot %d (body %d) \"%s\" from body 0x%02x -> %s",
							slot, mesh->bodynum, mesh->name, tpl, mesh->file);
				} else {
					sysLogPrintf(LOG_WARNING, "customModel: bad model line in models.txt: %s", line);
				}
			}
		} else if (sscanf(line, "%31s %31s %255s", kw, num, file) == 3 && strcmp(kw, "body") == 0) {
			s32 bodynum = strtol(num, NULL, 0);

			if (bodynum >= 0 && bodynum < ARRAYCOUNT(g_HeadsAndBodies) - 1 && g_CmNumMeshes < CM_MAXBODIES) {
				struct cmmesh *mesh = &g_CmMeshes[g_CmNumMeshes++];
				memset(mesh, 0, sizeof(*mesh));
				mesh->headslot = -1;
				mesh->neckbody = -1;
				mesh->bodynum = bodynum;
				mesh->slot = -1;
				snprintf(mesh->file, sizeof(mesh->file), "models/%s", file);
				sysLogPrintf(LOG_NOTE, "customModel: body 0x%02x -> %s", bodynum, mesh->file);
			} else {
				sysLogPrintf(LOG_WARNING, "customModel: bad line in models.txt: %s", line);
			}
		}
	}

	free(buf);
}

/* ---------------------------------------------------------------- joints */

static void cmNodeRest(struct modelnode *node, f32 *out)
{
	out[0] = out[1] = out[2] = 0;

	while (node) {
		u32 type = node->type & 0xff;

		if (type == MODELNODETYPE_POSITION) {
			out[0] += node->rodata->position.pos.x;
			out[1] += node->rodata->position.pos.y;
			out[2] += node->rodata->position.pos.z;
		} else if (type == MODELNODETYPE_POSITIONHELD) {
			out[0] += node->rodata->positionheld.pos.x;
			out[1] += node->rodata->positionheld.pos.y;
			out[2] += node->rodata->positionheld.pos.z;
		}

		node = node->parent;
	}
}

static struct modelnode *cmNodeChild(struct modelnode *node, bool nearonly)
{
	u32 type = node->type & 0xff;

	if (type == MODELNODETYPE_DISTANCE) {
		if (nearonly && node->rodata->distance.near > 0.0f) {
			return NULL;
		}

		return node->child ? node->child : node->rodata->distance.target;
	}

	if (type == MODELNODETYPE_TOGGLE) {
		return node->child ? node->child : node->rodata->toggle.target;
	}

	if (type == MODELNODETYPE_HEADSPOT) {
		return NULL;
	}

	return node->child;
}

static s32 cmNodeMtx(struct modelnode *node)
{
	u32 type = node->type & 0xff;

	if (type == MODELNODETYPE_CHRINFO) {
		return node->rodata->chrinfo.mtxindex;
	}

	if (type == MODELNODETYPE_POSITION) {
		return node->rodata->position.mtxindexes[0];
	}

	return -1;
}

static s32 cmCollectJointsRec(struct modelnode *node, struct cmjoint *joints, s32 num, s32 parentmtx, s32 depth)
{
	for (; node && depth < 64; node = node->next) {
		s32 mtx = cmNodeMtx(node);
		s32 childparent = parentmtx;
		struct modelnode *child;

		if (mtx >= 0) {
			s32 i;
			bool seen = false;

			for (i = 0; i < num; i++) {
				if (joints[i].mtx == mtx) {
					seen = true;
					break;
				}
			}

			if (!seen && num < CM_MAXJOINTS) {
				joints[num].node = node;
				joints[num].mtx = mtx;
				joints[num].part = (node->type & 0xff) == MODELNODETYPE_CHRINFO
					? node->rodata->chrinfo.animpart : node->rodata->position.part;
				joints[num].parentmtx = parentmtx;
				cmNodeRest(node, joints[num].abs);
				num++;
			}

			childparent = mtx;
		}

		child = cmNodeChild(node, true);

		if (child) {
			num = cmCollectJointsRec(child, joints, num, childparent, depth + 1);
		}
	}

	return num;
}

static s32 cmCollectJoints(struct modeldef *modeldef, struct cmjoint *joints)
{
	s32 num = cmCollectJointsRec(modeldef->rootnode, joints, 0, -1, 0);

	if (num == 0 && modeldef->rootnode) {
		// A head: no joints of its own; its display lists load matrix 0 (the
		// body's neck) and its vertices are in that joint's space
		memset(&joints[0], 0, sizeof(joints[0]));
		joints[0].node = modeldef->rootnode;
		joints[0].mtx = 0;
		joints[0].parentmtx = -1;
		num = 1;
	}

	return num;
}

static struct cmjoint *cmFindJoint(struct cmjoint *joints, s32 num, s32 mtx)
{
	s32 i;

	for (i = 0; i < num; i++) {
		if (joints[i].mtx == mtx) {
			return &joints[i];
		}
	}

	return NULL;
}

// Joint whose matrix a mid-list gSPMatrix loads (any of a position's three)
static struct modelnode *cmFindNodeByAnyMtx(struct modelnode *node, s32 mtx, s32 depth)
{
	for (; node && depth < 64; node = node->next) {
		u32 type = node->type & 0xff;
		struct modelnode *child;

		if (type == MODELNODETYPE_CHRINFO && node->rodata->chrinfo.mtxindex == mtx) {
			return node;
		}

		if (type == MODELNODETYPE_POSITION
				&& (node->rodata->position.mtxindexes[0] == mtx
					|| node->rodata->position.mtxindexes[1] == mtx
					|| node->rodata->position.mtxindexes[2] == mtx)) {
			return node;
		}

		child = cmNodeChild(node, false);

		if (child) {
			struct modelnode *found = cmFindNodeByAnyMtx(child, mtx, depth + 1);

			if (found) {
				return found;
			}
		}
	}

	return NULL;
}

static s32 cmNearestMtx(struct modelnode *node)
{
	while (node) {
		s32 mtx = cmNodeMtx(node);

		if (mtx >= 0) {
			return mtx;
		}

		node = node->parent;
	}

	return 0;
}

/* ------------------------------------------------------------------ dump */

struct cmdumpctx {
	struct modeldef *modeldef;
	FILE *f;
	s32 numverts;
	s32 numuvs;
	s32 curtex;       // texture number in use, -1 none
	s32 texw, texh;
	s32 curmtx;
};

static struct tex *cmFindTexByData(void *data);

static void cmDumpDl(struct cmdumpctx *ctx, struct modelnode *dlnode, Gfx *gdl, Vtx *vertices, s32 numvertices)
{
	s32 slots[16];
	s32 uvslots[16];
	f32 offset[3];
	s32 n, i;
	s32 mtx = cmNearestMtx(dlnode);

	cmNodeRest(dlnode, offset);

	for (i = 0; i < 16; i++) {
		slots[i] = -1;
	}

	for (n = 0; n < 8192; n++, gdl++) {
		s8 cmd = (s8) gdl->dma.cmd;

		if (cmd == (s8) G_ENDDL || cmd == (s8) G_DL) {
			break;
		}

		if (cmd == (s8) G_SETTIMG) {
			// The texture the following triangles use (a pointer to the
			// loaded texture's pixels once the model is loaded)
			struct tex *tex = cmFindTexByData((void *) (uintptr_t) gdl->words.w1);

			if (tex) {
				if (tex->texturenum != ctx->curtex) {
					fprintf(ctx->f, "usemtl tex_%04x\n", tex->texturenum);
				}
				ctx->curtex = tex->texturenum;
				ctx->texw = tex->width;
				ctx->texh = tex->height;
			}
		} else if (cmd == (s8) G_MTX) {
			s32 idx = (s32)((UNSEGADDR(gdl->words.w1) & 0xffffff) / sizeof(Mtxf));

			fprintf(ctx->f, "# G_MTX %d\n", idx);
			struct modelnode *mnode = cmFindNodeByAnyMtx(ctx->modeldef->rootnode, idx, 0);

			if (mnode) {
				cmNodeRest(mnode, offset);
				mtx = cmNodeMtx(mnode);
			}
		} else if (cmd == (s8) G_VTX) {
			s32 start = (s32)((UNSEGADDR(gdl->words.w1) & 0xffffff) / sizeof(Vtx));
			u32 b1 = gdl->bytes[GFX_W0_BYTE(1)];
			s32 count = (s32)(b1 >> 4) + 1;
			s32 v0 = (s32)(b1 & 0xf);
			s32 v;

			if (mtx != ctx->curmtx) {
				fprintf(ctx->f, "g j%d\n", mtx);
				ctx->curmtx = mtx;
			}

			for (v = 0; v < count && v0 + v < 16; v++) {
				s32 vi = start + v;

				if (vi < 0 || vi >= numvertices) {
					slots[v0 + v] = -1;
				} else {
					fprintf(ctx->f, "v %g %g %g\nvj %d\n",
							vertices[vi].x + offset[0], vertices[vi].y + offset[1], vertices[vi].z + offset[2], mtx);
					slots[v0 + v] = ++ctx->numverts;

					if (ctx->texw > 0) {
						// s, t are texels in 10.5 fixed point; OBJ v runs upwards
						fprintf(ctx->f, "vt %g %g\n", vertices[vi].s / 32.0f / ctx->texw,
								1.0f - vertices[vi].t / 32.0f / ctx->texh);
						uvslots[v0 + v] = ++ctx->numuvs;
					} else {
						uvslots[v0 + v] = 0;
					}
				}
			}
		} else if (cmd == (s8) G_TRI1 || cmd == (s8) G_TRI4) {
			s32 tris[4][3];
			s32 numtris;
			s32 t;

			if (cmd == (s8) G_TRI1) {
				tris[0][0] = gdl->tri.tri.v[GFX_TRI_VTX(0)] / 10;
				tris[0][1] = gdl->tri.tri.v[GFX_TRI_VTX(1)] / 10;
				tris[0][2] = gdl->tri.tri.v[GFX_TRI_VTX(2)] / 10;
				numtris = 1;
			} else {
				tris[0][0] = gdl->tri4.x1; tris[0][1] = gdl->tri4.y1; tris[0][2] = gdl->tri4.z1;
				tris[1][0] = gdl->tri4.x2; tris[1][1] = gdl->tri4.y2; tris[1][2] = gdl->tri4.z2;
				tris[2][0] = gdl->tri4.x3; tris[2][1] = gdl->tri4.y3; tris[2][2] = gdl->tri4.z3;
				tris[3][0] = gdl->tri4.x4; tris[3][1] = gdl->tri4.y4; tris[3][2] = gdl->tri4.z4;
				numtris = 4;
			}

			for (t = 0; t < numtris; t++) {
				s32 a = tris[t][0], b = tris[t][1], c = tris[t][2];

				if (cmd == (s8) G_TRI4 && a == 0 && b == 0 && c == 0) {
					continue;
				}

				if (a < 0 || a >= 16 || b < 0 || b >= 16 || c < 0 || c >= 16
						|| slots[a] < 0 || slots[b] < 0 || slots[c] < 0) {
					continue;
				}

				if (uvslots[a] && uvslots[b] && uvslots[c]) {
					fprintf(ctx->f, "f %d/%d %d/%d %d/%d\n", slots[a], uvslots[a], slots[b], uvslots[b], slots[c], uvslots[c]);
				} else {
					fprintf(ctx->f, "f %d %d %d\n", slots[a], slots[b], slots[c]);
				}
			}
		}
	}
}

static void cmDumpWalk(struct cmdumpctx *ctx, struct modelnode *node, s32 depth)
{
	for (; node && depth < 64; node = node->next) {
		struct modelnode *child;

		if ((node->type & 0xff) == MODELNODETYPE_DL) {
			struct modelrodata_dl *rodata = &node->rodata->dl;

			if (rodata->opagdl && rodata->vertices) {
				Gfx *gdl = (Gfx *)((uintptr_t) rodata->colours + ((uintptr_t) UNSEGADDR(rodata->opagdl) & 0xffffff));
				cmDumpDl(ctx, node, gdl, rodata->vertices, rodata->numvertices);

				if (rodata->xlugdl) {
					gdl = (Gfx *)((uintptr_t) rodata->colours + ((uintptr_t) UNSEGADDR(rodata->xlugdl) & 0xffffff));
					cmDumpDl(ctx, node, gdl, rodata->vertices, rodata->numvertices);
				}
			}
		}

		child = cmNodeChild(node, true);

		if (child) {
			cmDumpWalk(ctx, child, depth + 1);
		}
	}
}

static void cmDumpAs(const char *base, s32 bodynum, struct modeldef *modeldef);

static void cmDump(s32 bodynum, struct modeldef *modeldef)
{
	char base[64];
	snprintf(base, sizeof(base), "models/dump/body-%02x", bodynum);
	cmDumpAs(base, bodynum, modeldef);
}

static void cmDumpAs(const char *base, s32 bodynum, struct modeldef *modeldef)
{
	struct cmjoint joints[CM_MAXJOINTS];
	s32 numjoints = cmCollectJoints(modeldef, joints);
	char path[CM_PATHLEN];
	struct cmdumpctx ctx;
	FILE *f;
	s32 i;

	fsCreateDir("models");
	fsCreateDir("models/dump");

	snprintf(path, sizeof(path), "%s-skeleton.txt", base);
	f = fsFileOpenWrite(path);

	if (f) {
		fprintf(f, "# body 0x%02x file %d scale %g skel %d\n", bodynum,
				g_HeadsAndBodies[bodynum].filenum, modeldef->scale,
				modeldef->skel == &g_SkelChr ? SKEL_CHR : -1);
		fprintf(f, "# joint <mtx> part <animpart> parent <mtx or -1> rest <x> <y> <z>\n");

		for (i = 0; i < numjoints; i++) {
			fprintf(f, "joint %d part %d parent %d rest %g %g %g\n", joints[i].mtx, joints[i].part,
					joints[i].parentmtx, joints[i].abs[0], joints[i].abs[1], joints[i].abs[2]);
		}

		{
			struct modelnode *headspot = modelGetPart(modeldef, MODELPART_CHR_HEADSPOT);

			if (headspot) {
				f32 rest[3];
				cmNodeRest(headspot, rest);
				fprintf(f, "headspot parent %d rest %g %g %g\n", cmNearestMtx(headspot), rest[0], rest[1], rest[2]);
			}
		}

		fclose(f);
	}

	snprintf(path, sizeof(path), "%s.obj", base);
	f = fsFileOpenWrite(path);

	if (f) {
		fprintf(f, "# body 0x%02x rest pose, model units; group j<N> = joint with matrix N\n", bodynum);
		ctx.modeldef = modeldef;
		ctx.f = f;
		ctx.numverts = 0;
		ctx.numuvs = 0;
		ctx.curtex = -1;
		ctx.texw = ctx.texh = 0;
		ctx.curmtx = -12345;
		cmDumpWalk(&ctx, modeldef->rootnode, 0);
		fclose(f);
	}

	sysLogPrintf(LOG_NOTE, "customModel: dumped body 0x%02x (%d joints)", bodynum, numjoints);
}

/* ------------------------------------------------------------------- OBJ */

// A material's picture, in the RDP's 16-bit RGBA (5551, big-endian), kept for
// the session; drawn as one load block, so at most CM_TEXMAX texels
struct cmtex {
	u16 *pixels;
	s32 w, h;
	s32 masks, maskt;
	bool wrap;     // repeats ("map_Kd -clamp off"), else clamped at its edges
	u8 *skinmask;
	struct cmtex *next;
};

struct cmobj {
	f32 *uv;       // 2 per texture coordinate ("vt")
	s32 numuv, capuv;
	struct cmtex *mattex[CM_MAXMATS];
	f32 *pos;      // 3 per vertex
	f32 *rgb;      // 3 per vertex, or -1 when unset
	s32 *vj;       // per vertex: joint (matrix index) from a "vj" line, or -1
	s32 numpos, cappos;
	s32 *tris;     // per tri: v0 v1 v2 mat joint
	s32 numtris, captris;
	s32 *ownlod[CM_LODS];   // the file's own detail levels ("lf1"/"lf2" lines), as tris
	s32 numownlod[CM_LODS], capownlod[CM_LODS];
	char matnames[CM_MAXMATS][64];
	f32 matrgb[CM_MAXMATS][3];
	s32 nummats;
	s32 numoverrides;
	s32 overridemtx[CM_MAXJOINTS];
	f32 overrideabs[CM_MAXJOINTS][3];
};

static char *cmLoadText(const char *path)
{
	u32 size = 0;
	char *buf;
	char *text;

	if (fsFileSize(path) <= 0) {
		return NULL;
	}

	buf = fsFileLoad(path, &size);

	if (!buf) {
		return NULL;
	}

	text = malloc(size + 1);
	memcpy(text, buf, size);
	text[size] = '\0';
	sysMemFree(buf);

	return text;
}

static s32 cmFindMat(struct cmobj *obj, const char *name)
{
	s32 i;

	for (i = 0; i < obj->nummats; i++) {
		if (strcmp(obj->matnames[i], name) == 0) {
			return i;
		}
	}

	return -1;
}

static s32 cmLog2(s32 v)
{
	s32 n = 0;

	while ((1 << n) < v) {
		n++;
	}

	return (1 << n) == v ? n : -1;
}

static struct cmtex *g_CmTexList;
static bool g_CmLodPrepass = false; // MOD: perf - customModelPrepareLods() is reading OBJs
static struct cmtex g_CmStubTexWrap = { .wrap = true };
static struct cmtex g_CmStubTexClamp;

static struct cmtex *cmFindCustomTexture(const void *pixels)
{
	for (struct cmtex *tex = g_CmTexList; tex; tex = tex->next) {
		if (tex->pixels == pixels) {
			return tex;
		}
	}
	return NULL;
}

static void cmLoadSkinMask(struct cmtex *tex, const char *path)
{
	u32 size;
	s32 width, height, comp;
	u8 *file = fsFileLoad(path, &size);
	u8 *mask = file ? stbi_load_from_memory(file, size, &width, &height, &comp, 1) : NULL;
	if (file) {
		sysMemFree(file);
	}
	if (!mask || width != tex->w || height != tex->h) {
		stbi_image_free(mask);
		sysLogPrintf(LOG_WARNING, "customModel: invalid skin mask %s", path);
		return;
	}
	tex->skinmask = mask;
}

static struct cmtex *cmLoadTexture(const char *path)
{
	u32 size = 0;
	u8 *file;
	u8 *rgba;
	s32 w, h, comp, i;
	struct cmtex *tex;

	if (fsFileSize(path) <= 0 || !(file = fsFileLoad(path, &size))) {
		sysLogPrintf(LOG_WARNING, "customModel: can't read texture %s", path);
		return NULL;
	}

	rgba = stbi_load_from_memory(file, size, &w, &h, &comp, 4);
	sysMemFree(file);

	if (!rgba) {
		sysLogPrintf(LOG_WARNING, "customModel: can't decode texture %s", path);
		return NULL;
	}

	if (w * h > CM_TEXMAX || cmLog2(w) < 0 || cmLog2(h) < 0) {
		sysLogPrintf(LOG_WARNING, "customModel: texture %s is %dx%d: needs power-of-two sides and at most %d pixels",
				path, w, h, CM_TEXMAX);
		stbi_image_free(rgba);
		return NULL;
	}

	tex = calloc(1, sizeof(*tex));
	tex->w = w;
	tex->h = h;
	tex->masks = cmLog2(w);
	tex->maskt = cmLog2(h);
	tex->pixels = calloc(w * h + 8, sizeof(u16));

	for (i = 0; i < w * h; i++) {
		const u8 *p = &rgba[i * 4];
		u16 v = (u16)((p[0] >> 3) << 11 | (p[1] >> 3) << 6 | (p[2] >> 3) << 1 | (p[3] >= 128 ? 1 : 0));
		// The RDP reads texels big-endian
		((u8 *) tex->pixels)[i * 2 + 0] = v >> 8;
		((u8 *) tex->pixels)[i * 2 + 1] = v & 0xff;
	}

	stbi_image_free(rgba);
	sysLogPrintf(LOG_NOTE, "customModel: texture %s %dx%d", path, w, h);

	tex->next = g_CmTexList;
	g_CmTexList = tex;

	return tex;
}

static void cmLoadMtl(struct cmobj *obj, const char *objpath, const char *mtlname)
{
	char path[CM_PATHLEN];
	const char *slash = strrchr(objpath, '/');
	char *text;
	char *line;
	char *save = NULL;
	s32 cur = -1;

	if (slash) {
		snprintf(path, sizeof(path), "%.*s/%s", (int)(slash - objpath), objpath, mtlname);
	} else {
		snprintf(path, sizeof(path), "%s", mtlname);
	}

	text = cmLoadText(path);

	if (!text) {
		sysLogPrintf(LOG_WARNING, "customModel: can't read %s", path);
		return;
	}

	for (line = cmTok(text, "\r\n", &save); line; line = cmTok(NULL, "\r\n", &save)) {
		char name[64];
		f32 r, g, b;

		while (*line == ' ' || *line == '\t') {
			line++;
		}

		if (sscanf(line, "newmtl %63s", name) == 1) {
			cur = cmFindMat(obj, name);

			if (cur < 0 && obj->nummats < CM_MAXMATS) {
				cur = obj->nummats++;
				strcpy(obj->matnames[cur], name);
				obj->matrgb[cur][0] = obj->matrgb[cur][1] = obj->matrgb[cur][2] = 0.8f;
			}
		} else if (cur >= 0 && strncmp(line, "map_Kd", 6) == 0) {
			char texname[CM_PATHLEN] = "";
			char maskname[CM_PATHLEN] = "";
			char texpath[CM_PATHLEN];
			char opt[CM_PATHLEN];
			const char *p = line + 6;
			bool wrap = false;
			s32 n;

			// map_Kd [-clamp on|off] [-skinmask file] <texture>
			while (sscanf(p, "%255s%n", opt, &n) == 1) {
				p += n;

				if (strcmp(opt, "-clamp") == 0 && sscanf(p, "%255s%n", opt, &n) == 1) {
					p += n;
					wrap = (strcmp(opt, "off") == 0);
				} else if (strcmp(opt, "-skinmask") == 0 && sscanf(p, "%255s%n", maskname, &n) == 1) {
					p += n;
				} else {
					snprintf(texname, sizeof(texname), "%s", opt);
				}
			}

			if (slash) {
				snprintf(texpath, sizeof(texpath), "%.*s/%s", (int)(slash - objpath), objpath, texname);
			} else {
				snprintf(texpath, sizeof(texpath), "%s", texname);
			}

			// MOD: perf - the game-start detail pass only needs to know which
			// pictures tile, not the pictures
			if (g_CmLodPrepass) {
				obj->mattex[cur] = wrap ? &g_CmStubTexWrap : &g_CmStubTexClamp;
			} else {
				obj->mattex[cur] = cmLoadTexture(texpath);

				if (obj->mattex[cur]) {
					obj->mattex[cur]->wrap = wrap;
					if (*maskname) {
						if (slash) {
							snprintf(texpath, sizeof(texpath), "%.*s/%s", (int)(slash - objpath), objpath, maskname);
						} else {
							snprintf(texpath, sizeof(texpath), "%s", maskname);
						}
						cmLoadSkinMask(obj->mattex[cur], texpath);
					}
				}
			}
		} else if (cur >= 0 && sscanf(line, "Kd %f %f %f", &r, &g, &b) == 3) {
			obj->matrgb[cur][0] = r;
			obj->matrgb[cur][1] = g;
			obj->matrgb[cur][2] = b;
		}
	}

	free(text);
}

static s32 cmParseIndex(const char *tok, s32 numpos)
{
	s32 i = atoi(tok);

	if (i < 0) {
		i = numpos + i;
	} else {
		i--;
	}

	return i;
}

static s32 cmGroupJoint(const char *name)
{
	// j<N>, optionally followed by anything that isn't a digit (j5_arm, j5.001)
	if (name[0] == 'j' && name[1] >= '0' && name[1] <= '9') {
		return atoi(name + 1);
	}

	return -1;
}

static bool cmLoadObj(struct cmobj *obj, const char *path)
{
	char *text = cmLoadText(path);
	char *line;
	char *save = NULL;
	s32 curmat = -1;
	s32 curjoint = -1;
	s32 skipped = 0;

	memset(obj, 0, sizeof(*obj));

	if (!text) {
		sysLogPrintf(LOG_WARNING, "customModel: can't read %s", path);
		return false;
	}

	for (line = cmTok(text, "\r\n", &save); line; line = cmTok(NULL, "\r\n", &save)) {
		while (*line == ' ' || *line == '\t') {
			line++;
		}

		if (line[0] == 'v' && (line[1] == ' ' || line[1] == '\t')) {
			f32 x, y, z, r, g, b;
			s32 n = sscanf(line + 2, "%f %f %f %f %f %f", &x, &y, &z, &r, &g, &b);

			if (n >= 3) {
				if (obj->numpos == obj->cappos) {
					obj->cappos = obj->cappos ? obj->cappos * 2 : 1024;
					obj->pos = realloc(obj->pos, obj->cappos * 3 * sizeof(f32));
					obj->rgb = realloc(obj->rgb, obj->cappos * 3 * sizeof(f32));
					obj->vj = realloc(obj->vj, obj->cappos * sizeof(s32));
				}

				obj->vj[obj->numpos] = -1;

				obj->pos[obj->numpos * 3 + 0] = x;
				obj->pos[obj->numpos * 3 + 1] = y;
				obj->pos[obj->numpos * 3 + 2] = z;
				obj->rgb[obj->numpos * 3 + 0] = n >= 6 ? r : -1;
				obj->rgb[obj->numpos * 3 + 1] = n >= 6 ? g : -1;
				obj->rgb[obj->numpos * 3 + 2] = n >= 6 ? b : -1;
				obj->numpos++;
			}
		} else if (line[0] == 'v' && line[1] == 't' && (line[2] == ' ' || line[2] == '\t')) {
			f32 u = 0, v = 0;

			sscanf(line + 3, "%f %f", &u, &v);

			if (obj->numuv == obj->capuv) {
				obj->capuv = obj->capuv ? obj->capuv * 2 : 1024;
				obj->uv = realloc(obj->uv, obj->capuv * 2 * sizeof(f32));
			}

			obj->uv[obj->numuv * 2 + 0] = u;
			obj->uv[obj->numuv * 2 + 1] = v;
			obj->numuv++;
		} else if (strncmp(line, "joint", 5) == 0 && (line[5] == ' ' || line[5] == '\t')) {
			// joint <N> <x> <y> <z>: this model moves joint N to that rest
			// position (its children move with it)
			s32 mtx;
			f32 x, y, z;

			if (sscanf(line + 6, "%d %f %f %f", &mtx, &x, &y, &z) == 4 && obj->numoverrides < CM_MAXJOINTS) {
				obj->overridemtx[obj->numoverrides] = mtx;
				obj->overrideabs[obj->numoverrides][0] = x;
				obj->overrideabs[obj->numoverrides][1] = y;
				obj->overrideabs[obj->numoverrides][2] = z;
				obj->numoverrides++;
			}
		} else if (line[0] == 'v' && line[1] == 'j' && (line[2] == ' ' || line[2] == '\t')) {
			// vj <joint>: the vertex above follows that joint (stitching
			// across joints, like the game's own models)
			if (obj->numpos > 0) {
				obj->vj[obj->numpos - 1] = atoi(line + 3);
			}
		} else if ((line[0] == 'g' || line[0] == 'o') && (line[1] == ' ' || line[1] == '\t')) {
			char name[128] = "";
			sscanf(line + 2, "%127s", name);
			curjoint = cmGroupJoint(name);
		} else if (strncmp(line, "usemtl", 6) == 0) {
			char name[64] = "";
			sscanf(line + 6, "%63s", name);
			curmat = cmFindMat(obj, name);
		} else if (strncmp(line, "mtllib", 6) == 0) {
			char name[CM_PATHLEN] = "";
			sscanf(line + 6, "%255s", name);
			cmLoadMtl(obj, path, name);
		} else if ((line[0] == 'f' && (line[1] == ' ' || line[1] == '\t'))
				|| (line[0] == 'l' && line[1] == 'f' && line[2] >= '1' && line[2] < '1' + CM_LODS
					&& (line[3] == ' ' || line[3] == '\t'))) {
			// lf1, lf2 <v/vt ...>: a face of the model's own detail level (near, far),
			// drawn instead of one the game works out. Older builds skip these lines
			const s32 lod = line[0] == 'l' ? line[2] - '1' : -1;
			s32 **tris = lod >= 0 ? &obj->ownlod[lod] : &obj->tris;
			s32 *numtris = lod >= 0 ? &obj->numownlod[lod] : &obj->numtris;
			s32 *captris = lod >= 0 ? &obj->capownlod[lod] : &obj->captris;
			s32 idx[32];
			s32 uvi[32];
			s32 n = 0;
			char *tok;
			char *tsave = NULL;
			s32 i;

			for (tok = cmTok(line + (lod >= 0 ? 4 : 2), " \t", &tsave); tok && n < 32; tok = cmTok(NULL, " \t", &tsave)) {
				const char *sl = strchr(tok, '/');
				idx[n] = cmParseIndex(tok, obj->numpos);
				uvi[n] = (sl && sl[1] && sl[1] != '/') ? cmParseIndex(sl + 1, obj->numuv) : -1;
				if (uvi[n] >= obj->numuv) {
					uvi[n] = -1;
				}
				n++;
			}

			if (curjoint < 0) {
				skipped++;
				continue;
			}

			for (i = 1; i + 1 < n; i++) {
				if (idx[0] < 0 || idx[i] < 0 || idx[i + 1] < 0
						|| idx[0] >= obj->numpos || idx[i] >= obj->numpos || idx[i + 1] >= obj->numpos) {
					continue;
				}

				if (*numtris == *captris) {
					*captris = *captris ? *captris * 2 : 1024;
					*tris = realloc(*tris, *captris * CM_TRI * sizeof(s32));
				}

				(*tris)[*numtris * CM_TRI + 0] = idx[0];
				(*tris)[*numtris * CM_TRI + 1] = idx[i];
				(*tris)[*numtris * CM_TRI + 2] = idx[i + 1];
				(*tris)[*numtris * CM_TRI + 3] = curmat;
				(*tris)[*numtris * CM_TRI + 4] = curjoint;
				(*tris)[*numtris * CM_TRI + 5] = uvi[0];
				(*tris)[*numtris * CM_TRI + 6] = uvi[i];
				(*tris)[*numtris * CM_TRI + 7] = uvi[i + 1];
				(*numtris)++;
			}
		}
	}

	free(text);

	if (skipped) {
		sysLogPrintf(LOG_WARNING, "customModel: %s: %d faces outside a j<N> group were skipped", path, skipped);
	}

	return obj->numtris > 0;
}

static void cmFreeObj(struct cmobj *obj)
{
	free(obj->pos);
	free(obj->rgb);
	free(obj->uv);
	free(obj->vj);
	free(obj->tris);
	for (s32 l = 0; l < CM_LODS; l++) {
		free(obj->ownlod[l]);
	}
	memset(obj, 0, sizeof(*obj));
}

/* ----------------------------------------------------------------- build */

static u8 cmToByte(f32 v)
{
	return v <= 0 ? 0 : v >= 1 ? 255 : (u8)(v * 255.0f + 0.5f);
}

static s16 cmToS16(f32 v)
{
	return v < -32767 ? -32767 : v > 32767 ? 32767 : (s16)(v >= 0 ? v + 0.5f : v - 0.5f);
}

// Corner colour: material or vertex colour, with lighting baked in (light
// from above, darker towards the sides), as ROM models have theirs baked
static u32 cmCornerColour(struct cmobj *obj, s32 v, s32 mat, const f32 *normals)
{
	const f32 *n = &normals[v * 3];
	f32 base[3];
	f32 shade = 0.72f + 0.22f * n[1] + 0.06f * fabsf(n[2]) - 0.08f * fabsf(n[0]);
	Col col;

	if (obj->rgb[v * 3] >= 0) {
		base[0] = obj->rgb[v * 3 + 0];
		base[1] = obj->rgb[v * 3 + 1];
		base[2] = obj->rgb[v * 3 + 2];
	} else if (mat >= 0) {
		base[0] = obj->matrgb[mat][0];
		base[1] = obj->matrgb[mat][1];
		base[2] = obj->matrgb[mat][2];
	} else {
		base[0] = base[1] = base[2] = 0.8f;
	}

	col.r = cmToByte(base[0] * shade);
	col.g = cmToByte(base[1] * shade);
	col.b = cmToByte(base[2] * shade);
	col.a = 0xff;

	return col.word;
}

static s32 cmCornerJoint(struct cmobj *obj, s32 v, s32 facejoint, struct cmjoint *joints, s32 numjoints)
{
	s32 j = obj->vj[v];

	if (j >= 0 && cmFindJoint(joints, numjoints, j)) {
		return j;
	}

	return facejoint;
}

/**
 * One DL node's display list: the faces of one OBJ group. Triangles go by
 * material (each textured material loads its picture first; the rest use a
 * white texel, so the game's combiner modes still light them) and are packed
 * into batches of up to 16 vertices; each batch loads its colours, then for
 * each joint its vertices follow, that joint's matrix and those vertices into
 * consecutive slots (so a face can span two joints and bend smoothly, the way
 * the game's own models are stitched), then G_TRI4s.
 */
static void cmLoadTex(Gfx **gp, struct cmtex *tex)
{
	Gfx *g = *gp;

	gDPPipeSync(g++);

	if (tex) {
		u32 cm = tex->wrap ? (G_TX_WRAP | G_TX_NOMIRROR) : (G_TX_CLAMP | G_TX_NOMIRROR);

		if (tex->w * tex->h <= 2048) {
			gDPLoadTextureBlock(g++, tex->pixels, G_IM_FMT_RGBA, G_IM_SIZ_16b, tex->w, tex->h, 0,
					cm, cm, tex->masks, tex->maskt, G_TX_NOLOD, G_TX_NOLOD);
		} else {
			// Past one load block: load it as a tile (the PC renderer has
			// no 4 KB TMEM to fit)
			gDPLoadTextureTile(g++, tex->pixels, G_IM_FMT_RGBA, G_IM_SIZ_16b, tex->w, tex->h,
					0, 0, tex->w - 1, tex->h - 1, 0, cm, cm, tex->masks, tex->maskt, G_TX_NOLOD, G_TX_NOLOD);
		}
	} else {
		gDPLoadTextureBlock(g++, g_CmWhiteTex, G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, 4, 0,
				G_TX_WRAP | G_TX_NOMIRROR, G_TX_WRAP | G_TX_NOMIRROR, 2, 2, G_TX_NOLOD, G_TX_NOLOD);
	}

	*gp = g;
}

static void cmBuildPiece(struct cmpiece *piece, struct cmobj *obj, const f32 *normals,
		s32 piecejoint, struct cmjoint *joints, s32 numjoints)
{
	s32 numtris = 0;
	s32 *order;
	s32 i, t, k;
	Gfx *gfx;
	Gfx *g;
	Vtx *vtx;
	u32 *cols;
	s32 numvtx = 0;
	s32 keyv[CM_BATCH];
	u32 keycol[CM_BATCH];
	s32 keyj[CM_BATCH];
	s32 keyuv[CM_BATCH];
	s32 batchtris[CM_BATCH * 4][3];
	s32 nkeys = 0;
	s32 nbtris = 0;
	u8 *vblock;
	s32 colofs;
	struct cmtex *curtex = NULL;
	bool started = false;

	order = calloc(obj->numtris + 1, sizeof(s32));

	// This group's triangles, by material
	for (k = -1; k < obj->nummats; k++) {
		for (t = 0; t < obj->numtris; t++) {
			// MOD: perf - piecejoint < 0: every triangle of a known joint (one
			// list for the whole mesh, by material)
			if ((piecejoint >= 0 ? obj->tris[t * CM_TRI + 4] == piecejoint
						: cmFindJoint(joints, numjoints, obj->tris[t * CM_TRI + 4]) != NULL)
					&& obj->tris[t * CM_TRI + 3] == k) {
				order[numtris++] = t;
			}
		}
	}

	piece->mtx = piecejoint;
	piece->numtris = numtris;

	vtx = calloc(numtris * 3 + 1, sizeof(Vtx));
	cols = calloc(numtris * 3 + 1, sizeof(u32));
	// per batch at most: colour, 16 x (matrix + vertex), 16 tri4, a texture load
	gfx = calloc(40 + (numtris + 1) * 60, sizeof(Gfx));
	g = gfx;

	gDPPipeSync(g++);
	gSPClearGeometryMode(g++, G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
	gSPSetGeometryMode(g++, G_SHADE | G_SHADING_SMOOTH);
	gSPSetExtraGeometryModeEXT(g++, G_SINGLE_TEXTURE_EXT);
	gSPTexture(g++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);

	for (i = 0; i <= numtris; i++) {
		s32 c;
		s32 cv[3], cj[3], cuv[3];
		u32 ccol[3];
		s32 numnew = 0;
		bool flush = (i == numtris);
		struct cmtex *tex = NULL;

		t = i < numtris ? order[i] : -1;

		if (!flush) {
			s32 mat = obj->tris[t * CM_TRI + 3];

			tex = mat >= 0 ? obj->mattex[mat] : NULL;

			for (c = 0; c < 3; c++) {
				bool found = false;

				cv[c] = obj->tris[t * CM_TRI + c];
				cj[c] = cmCornerJoint(obj, cv[c], piecejoint >= 0 ? piecejoint : obj->tris[t * CM_TRI + 4], joints, numjoints);
				ccol[c] = cmCornerColour(obj, cv[c], mat, normals);
				cuv[c] = tex ? obj->tris[t * CM_TRI + 5 + c] : -1;

				for (k = 0; k < nkeys; k++) {
					if (keyv[k] == cv[c] && keycol[k] == ccol[c] && keyj[k] == cj[c] && keyuv[k] == cuv[c]) {
						found = true;
						break;
					}
				}

				for (k = 0; k < c && !found; k++) {
					if (cv[k] == cv[c] && ccol[k] == ccol[c] && cj[k] == cj[c] && cuv[k] == cuv[c]) {
						found = true;
					}
				}

				if (!found) {
					numnew++;
				}
			}

			if (nkeys + numnew > CM_BATCH || nbtris >= CM_BATCH * 4 || (started && tex != curtex)) {
				flush = true;
			}
		}

		if (flush && nbtris > 0) {
			s32 ord[CM_BATCH];
			s32 newslot[CM_BATCH];
			s32 n = 0;
			s32 start, q;

			// Slots grouped by joint, so each joint's vertices load together
			for (q = 0; q < nkeys; q++) {
				bool seen = false;

				for (k = 0; k < q; k++) {
					if (keyj[k] == keyj[q]) {
						seen = true;
						break;
					}
				}

				if (!seen) {
					for (k = q; k < nkeys; k++) {
						if (keyj[k] == keyj[q]) {
							ord[n++] = k;
						}
					}
				}
			}

			for (q = 0; q < nkeys; q++) {
				struct cmjoint *joint = cmFindJoint(joints, numjoints, keyj[ord[q]]);
				const f32 *pos = &obj->pos[keyv[ord[q]] * 3];
				Vtx *out = &vtx[numvtx + q];
				s32 uv = keyuv[ord[q]];

				newslot[ord[q]] = q;
				out->x = cmToS16(pos[0] - joint->abs[0]);
				out->y = cmToS16(pos[1] - joint->abs[1]);
				out->z = cmToS16(pos[2] - joint->abs[2]);
				out->flags = 0;
				out->colour = q * 4;

				if (uv >= 0 && curtex) {
					// Texels in 10.5 fixed point; OBJ v runs upwards
					out->s = cmToS16(obj->uv[uv * 2 + 0] * curtex->w * 32.0f);
					out->t = cmToS16((1.0f - obj->uv[uv * 2 + 1]) * curtex->h * 32.0f);
				} else {
					out->s = 0;
					out->t = 0;
				}

				cols[numvtx + q] = keycol[ord[q]];
			}

			gSPColor(g++, SEGADDR(SPSEGMENT_MODEL_COL2 << 24 | (numvtx * sizeof(Col))), nkeys);

			for (start = 0; start < nkeys; ) {
				s32 j = keyj[ord[start]];
				s32 end = start;

				while (end < nkeys && keyj[ord[end]] == j) {
					end++;
				}

				gSPMatrix(g++, SEGADDR(SPSEGMENT_MODEL_MTX << 24 | (j * sizeof(Mtxf))),
						G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
				gSPVertex(g++, SEGADDR(SPSEGMENT_MODEL_VTX << 24 | ((numvtx + start) * sizeof(Vtx))), end - start, start);
				start = end;
			}

			for (q = 0; q < nbtris; q += 4) {
				s32 tri[4][3];
				s32 m;

				for (m = 0; m < 4; m++) {
					if (q + m < nbtris) {
						tri[m][0] = newslot[batchtris[q + m][0]];
						tri[m][1] = newslot[batchtris[q + m][1]];
						tri[m][2] = newslot[batchtris[q + m][2]];
					} else {
						tri[m][0] = tri[m][1] = tri[m][2] = 0;
					}
				}

				gSPTri4(g++, tri[0][0], tri[0][1], tri[0][2], tri[1][0], tri[1][1], tri[1][2],
						tri[2][0], tri[2][1], tri[2][2], tri[3][0], tri[3][1], tri[3][2]);
			}

			numvtx += nkeys;
			nkeys = 0;
			nbtris = 0;
		}

		if (i == numtris) {
			break;
		}

		if (!started || tex != curtex) {
			cmLoadTex(&g, tex);
			curtex = tex;
			started = true;
		}

		for (c = 0; c < 3; c++) {
			s32 slot = -1;

			for (k = 0; k < nkeys; k++) {
				if (keyv[k] == cv[c] && keycol[k] == ccol[c] && keyj[k] == cj[c] && keyuv[k] == cuv[c]) {
					slot = k;
					break;
				}
			}

			if (slot < 0) {
				keyv[nkeys] = cv[c];
				keycol[nkeys] = ccol[c];
				keyj[nkeys] = cj[c];
				keyuv[nkeys] = cuv[c];
				slot = nkeys++;
			}

			batchtris[nbtris][c] = slot;
		}

		nbtris++;
	}

	gSPClearExtraGeometryModeEXT(g++, G_SINGLE_TEXTURE_EXT);
	gSPEndDisplayList(g++);

	// Vertices, then the colours 8-aligned after them (where the game looks)
	colofs = (numvtx * sizeof(Vtx) + 7) & ~7;
	vblock = calloc(1, colofs + numvtx * sizeof(Col) + 8);
	memcpy(vblock, vtx, numvtx * sizeof(Vtx));
	memcpy(vblock + colofs, cols, numvtx * sizeof(Col));

	piece->vtx = (Vtx *) vblock;
	piece->numvtx = numvtx;
	piece->gdl = calloc(g - gfx, sizeof(Gfx));
	memcpy(piece->gdl, gfx, (g - gfx) * sizeof(Gfx));

	free(order);
	free(vtx);
	free(cols);
	free(gfx);
}

/**
 * Apply a model's moved joints: joints[] (parents first, as collected) get
 * their new rest positions, children moving with their parents. With
 * writenodes, the position nodes of this body's modeldef are changed too.
 */
static void cmApplyOverrides(struct cmmesh *mesh, struct cmjoint *joints, s32 numjoints, bool writenodes)
{
	f32 orig[CM_MAXJOINTS][3];
	s32 i, k;

	for (i = 0; i < numjoints; i++) {
		orig[i][0] = joints[i].abs[0];
		orig[i][1] = joints[i].abs[1];
		orig[i][2] = joints[i].abs[2];
	}

	for (i = 0; i < numjoints; i++) {
		s32 parent = -1;
		bool moved = false;

		for (k = 0; k < i; k++) {
			if (joints[k].mtx == joints[i].parentmtx) {
				parent = k;
			}
		}

		for (k = 0; k < mesh->numoverrides; k++) {
			if (mesh->overridemtx[k] == joints[i].mtx) {
				joints[i].abs[0] = mesh->overrideabs[k][0];
				joints[i].abs[1] = mesh->overrideabs[k][1];
				joints[i].abs[2] = mesh->overrideabs[k][2];
				moved = true;
			}
		}

		if (!moved && parent >= 0) {
			joints[i].abs[0] = joints[parent].abs[0] + orig[i][0] - orig[parent][0];
			joints[i].abs[1] = joints[parent].abs[1] + orig[i][1] - orig[parent][1];
			joints[i].abs[2] = joints[parent].abs[2] + orig[i][2] - orig[parent][2];
		}

		if (moved && writenodes && (joints[i].node->type & 0xff) == MODELNODETYPE_POSITION) {
			f32 base[3] = { 0, 0, 0 };

			if (parent >= 0) {
				base[0] = joints[parent].abs[0];
				base[1] = joints[parent].abs[1];
				base[2] = joints[parent].abs[2];
			}

			joints[i].node->rodata->position.pos.x = joints[i].abs[0] - base[0];
			joints[i].node->rodata->position.pos.y = joints[i].abs[1] - base[1];
			joints[i].node->rodata->position.pos.z = joints[i].abs[2] - base[2];
		}
	}
}

/* ------------------------------------------------------------ detail levels */

/**
 * MOD: model detail levels. A reduced copy of a mesh's triangles, made when
 * the model is first built, so no model needs to ship its own.
 *
 * Quadric error metric (Garland & Heckbert) with half-edge collapses: a
 * vertex merges into a neighbour and takes that neighbour's place, so the
 * mesh's positions, colours and joints stay the author's own; only the
 * triangle list (and some texture positions) change. Collapses go in passes,
 * cheapest first, each vertex touched at most once a pass, until the target
 * count is reached or nothing more can go.
 *
 * Outlines are kept: an open edge (a hem, the neck, a sleeve end) or an edge
 * where two materials meet is a feature line. A vertex on one may only slide
 * along it into the next vertex of the same line, and the line's error
 * counts heavily, so hems and colour borders keep their shape. Kept as they
 * are (locked):
 * - vertices where joint groups meet (where the pieces are stitched), and a
 *   vertex only merges into one that follows the same joint
 * - corners of feature lines (three or more feature edges meet)
 * - vertices sitting on another vertex (seams the author made)
 * - vertices of a clamped picture (a face or hair atlas) where its texture
 *   positions split or another material meets it
 * Tiled pictures (map_Kd -clamp off: the box-mapped fabrics) and plain
 * colours don't lock: a moved corner gets the texture position its own
 * triangle's mapping gives at the new spot. A collapse is refused when a
 * remaining triangle would turn over or shrink to nothing, or when it would
 * move the surface by more than maxerr of the mesh's size (every triangle
 * counts the same, so hands and noses don't melt away for being small).
 *
 * in:  CM_TRI ints per triangle (v0 v1 v2 mat joint vt0 vt1 vt2); uvfree[mat]
 *      true where texture positions may be worked out anew
 * out: same layout, at most numtris triangles; returns how many. *outuv gets
 *      the texture positions (the old ones, then new ones; caller frees)
 */
struct cmsquadric {
	double a[10]; // xx xy xz xw yy yz yw zz zw ww
};

struct cmscand {
	double cost;
	s32 from, to;
};

struct cmshalf {
	u64 key;
	s32 face;
};

static void cmsQuadricAddPlane(struct cmsquadric *q, double a, double b, double c, double d, double w)
{
	q->a[0] += w * a * a; q->a[1] += w * a * b; q->a[2] += w * a * c; q->a[3] += w * a * d;
	q->a[4] += w * b * b; q->a[5] += w * b * c; q->a[6] += w * b * d;
	q->a[7] += w * c * c; q->a[8] += w * c * d;
	q->a[9] += w * d * d;
}

static double cmsQuadricEval(const struct cmsquadric *q, const f32 *p)
{
	double x = p[0], y = p[1], z = p[2];

	return q->a[0] * x * x + 2 * q->a[1] * x * y + 2 * q->a[2] * x * z + 2 * q->a[3] * x
		+ q->a[4] * y * y + 2 * q->a[5] * y * z + 2 * q->a[6] * y
		+ q->a[7] * z * z + 2 * q->a[8] * z
		+ q->a[9];
}

static int cmsCandCmp(const void *a, const void *b)
{
	double ca = ((const struct cmscand *) a)->cost;
	double cb = ((const struct cmscand *) b)->cost;

	return ca < cb ? -1 : ca > cb ? 1 : 0;
}

static int cmsHalfCmp(const void *a, const void *b)
{
	u64 ka = ((const struct cmshalf *) a)->key;
	u64 kb = ((const struct cmshalf *) b)->key;

	return ka < kb ? -1 : ka > kb ? 1 : 0;
}

static int cmsKeyCmp(const void *a, const void *b)
{
	u64 ka = *(const u64 *) a;
	u64 kb = *(const u64 *) b;

	return ka < kb ? -1 : ka > kb ? 1 : 0;
}

static void cmsTriNormal(const f32 *pos, s32 a, s32 b, s32 c, double *n)
{
	const f32 *p0 = &pos[a * 3], *p1 = &pos[b * 3], *p2 = &pos[c * 3];
	double u[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
	double v[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };

	n[0] = u[1] * v[2] - u[2] * v[1];
	n[1] = u[2] * v[0] - u[0] * v[2];
	n[2] = u[0] * v[1] - u[1] * v[0];
}

static u64 cmsEdgeKey(s32 a, s32 b)
{
	return a < b ? ((u64) (u32) a << 32) | (u32) b : ((u64) (u32) b << 32) | (u32) a;
}

// Texture position at point x in triangle tri's own mapping (carried past its
// edges: x is a neighbouring vertex)
static void cmsReprojectUv(const f32 *pos, const f32 *uv, const s32 *tri, const f32 *x, f32 *outuv)
{
	const f32 *p0 = &pos[tri[0] * 3], *p1 = &pos[tri[1] * 3], *p2 = &pos[tri[2] * 3];
	double e0[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
	double e1[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
	double e2[3] = { x[0] - p0[0], x[1] - p0[1], x[2] - p0[2] };
	double d00 = e0[0] * e0[0] + e0[1] * e0[1] + e0[2] * e0[2];
	double d01 = e0[0] * e1[0] + e0[1] * e1[1] + e0[2] * e1[2];
	double d11 = e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2];
	double d20 = e2[0] * e0[0] + e2[1] * e0[1] + e2[2] * e0[2];
	double d21 = e2[0] * e1[0] + e2[1] * e1[1] + e2[2] * e1[2];
	double den = d00 * d11 - d01 * d01;
	double b1, b2;
	s32 k;

	if (fabs(den) < 1e-12) {
		outuv[0] = uv[tri[5] * 2];
		outuv[1] = uv[tri[5] * 2 + 1];
		return;
	}

	b1 = (d11 * d20 - d01 * d21) / den;
	b2 = (d00 * d21 - d01 * d20) / den;

	for (k = 0; k < 2; k++) {
		outuv[k] = (f32) ((1 - b1 - b2) * uv[tri[5] * 2 + k] + b1 * uv[tri[6] * 2 + k] + b2 * uv[tri[7] * 2 + k]);
	}
}

// The feature edges of the live triangles (sorted keys) and how many meet at
// each vertex. Returns the count.
static s32 cmsFeatures(const s32 *t, const bool *alive, s32 numtris, s32 numpos, struct cmshalf *half, u64 *fkeys, s32 *fdeg)
{
	s32 nh = 0, nf = 0;
	s32 f, k, i;

	for (f = 0; f < numtris; f++) {
		if (alive[f]) {
			for (k = 0; k < 3; k++) {
				half[nh].key = cmsEdgeKey(t[f * CM_TRI + k], t[f * CM_TRI + (k + 1) % 3]);
				half[nh].face = f;
				nh++;
			}
		}
	}

	qsort(half, nh, sizeof(struct cmshalf), cmsHalfCmp);
	memset(fdeg, 0, numpos * sizeof(s32));

	for (i = 0; i < nh; ) {
		s32 j = i + 1;
		bool feature;

		while (j < nh && half[j].key == half[i].key) {
			j++;
		}

		feature = j - i != 2 || t[half[i].face * CM_TRI + 3] != t[half[i + 1].face * CM_TRI + 3];

		if (feature) {
			fkeys[nf++] = half[i].key;
			fdeg[(s32) (half[i].key >> 32)]++;
			fdeg[(s32) (half[i].key & 0xffffffff)]++;
		}

		i = j;
	}

	return nf;
}

static s32 cmSimplify(const f32 *pos, s32 numpos, const s32 *vj, const s32 *tris, s32 numtris,
		const f32 *uvin, s32 numuv, const bool *uvfree, s32 target, f32 maxerr,
		s32 *out, f32 **outuv, s32 *outnumuv)
{
	double maxcost;
	s32 capuv = numuv + numtris + 16;
	f32 *uv = malloc(capuv * 2 * sizeof(f32));
	s32 *t = malloc(numtris * CM_TRI * sizeof(s32));
	bool *alive = malloc(numtris * sizeof(bool));
	bool *locked = calloc(numpos, sizeof(bool));
	bool *clamped = calloc(numpos, sizeof(bool));
	bool *touched = malloc(numpos * sizeof(bool));
	s32 *firstface = malloc((numpos + 1) * sizeof(s32));
	s32 *fill = malloc((numpos + 1) * sizeof(s32));
	s32 *facelist = malloc(numtris * 3 * sizeof(s32));
	s32 *vmat = malloc(numpos * sizeof(s32));
	s32 *vjoint = malloc(numpos * sizeof(s32));
	s32 *vuv = malloc(numpos * sizeof(s32));
	s32 *fdeg = malloc(numpos * sizeof(s32));
	struct cmsquadric *q = calloc(numpos, sizeof(struct cmsquadric));
	struct cmscand *cand = malloc(numtris * 3 * 2 * sizeof(struct cmscand));
	struct cmshalf *half = malloc(numtris * 3 * sizeof(struct cmshalf));
	u64 *fkeys = malloc(numtris * 3 * sizeof(u64));
	s32 live = numtris;
	s32 i, k, f, pass, nf;

	*outuv = NULL;
	*outnumuv = 0;

	if (!uv || !t || !alive || !locked || !clamped || !touched || !firstface || !fill || !facelist
			|| !vmat || !vjoint || !vuv || !fdeg || !q || !cand || !half || !fkeys) {
		live = 0;
		goto done;
	}

	memcpy(t, tris, numtris * CM_TRI * sizeof(s32));

	// The most a collapse may move the surface: maxerr of the mesh's size
	{
		f32 mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
		double size;

		for (i = 0; i < numpos; i++) {
			for (k = 0; k < 3; k++) {
				mn[k] = pos[i * 3 + k] < mn[k] ? pos[i * 3 + k] : mn[k];
				mx[k] = pos[i * 3 + k] > mx[k] ? pos[i * 3 + k] : mx[k];
			}
		}

		size = sqrt((mx[0] - mn[0]) * (mx[0] - mn[0]) + (mx[1] - mn[1]) * (mx[1] - mn[1]) + (mx[2] - mn[2]) * (mx[2] - mn[2]));
		maxcost = (maxerr * size) * (maxerr * size) * 4;
	}

	if (numuv > 0) {
		memcpy(uv, uvin, numuv * 2 * sizeof(f32));
	}

	for (i = 0; i < numpos; i++) {
		vmat[i] = vjoint[i] = vuv[i] = -2;
	}

	// Locks, and each triangle's plane in its corners' quadrics
	for (f = 0; f < numtris; f++) {
		s32 *tri = &t[f * CM_TRI];
		bool clampedmat = tri[3] >= 0 && !uvfree[tri[3]];
		double n[3], len;

		alive[f] = tri[0] != tri[1] && tri[1] != tri[2] && tri[0] != tri[2];

		if (!alive[f]) {
			live--;
			continue;
		}

		for (k = 0; k < 3; k++) {
			s32 v = tri[k];

			if (clampedmat) {
				clamped[v] = true;
			}

			if (vmat[v] == -2) {
				vmat[v] = tri[3];
				vjoint[v] = tri[4];
				vuv[v] = tri[5 + k];
			} else {
				if (vjoint[v] != tri[4]) {
					locked[v] = true; // pieces stitched here
				}

				if (vmat[v] != tri[3]) {
					vmat[v] = -3; // materials meet (fine unless a clamped picture is one)
				} else if (vuv[v] != tri[5 + k] && clampedmat) {
					locked[v] = true;
				}
			}
		}

		cmsTriNormal(pos, tri[0], tri[1], tri[2], n);
		len = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);

		if (len > 1e-9) {
			const f32 *p0 = &pos[tri[0] * 3];
			double a = n[0] / len, b = n[1] / len, c = n[2] / len;
			double d = -(a * p0[0] + b * p0[1] + c * p0[2]);

			for (k = 0; k < 3; k++) {
				cmsQuadricAddPlane(&q[tri[k]], a, b, c, d, 1);
			}
		}
	}

	for (i = 0; i < numpos; i++) {
		if (clamped[i] && vmat[i] == -3) {
			locked[i] = true;
		}
	}

	// Feature lines weigh heavily: a plane through each feature edge, upright
	// on its triangle
	nf = cmsFeatures(t, alive, numtris, numpos, half, fkeys, fdeg);

	for (f = 0; f < numtris && nf > 0; f++) {
		s32 *tri = &t[f * CM_TRI];

		if (!alive[f]) {
			continue;
		}

		for (k = 0; k < 3; k++) {
			s32 a = tri[k];
			s32 b = tri[(k + 1) % 3];
			u64 key = cmsEdgeKey(a, b);
			double n[3], e[3], p[3], len, elen;

			if (!bsearch(&key, fkeys, nf, sizeof(u64), cmsKeyCmp)) {
				continue;
			}

			cmsTriNormal(pos, tri[0], tri[1], tri[2], n);
			e[0] = pos[b * 3] - pos[a * 3];
			e[1] = pos[b * 3 + 1] - pos[a * 3 + 1];
			e[2] = pos[b * 3 + 2] - pos[a * 3 + 2];
			elen = sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
			p[0] = e[1] * n[2] - e[2] * n[1];
			p[1] = e[2] * n[0] - e[0] * n[2];
			p[2] = e[0] * n[1] - e[1] * n[0];
			len = sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);

			if (len > 1e-9 && elen > 1e-6) {
				double d;

				p[0] /= len;
				p[1] /= len;
				p[2] /= len;
				d = -(p[0] * pos[a * 3] + p[1] * pos[a * 3 + 1] + p[2] * pos[a * 3 + 2]);
				cmsQuadricAddPlane(&q[a], p[0], p[1], p[2], d, 2);
				cmsQuadricAddPlane(&q[b], p[0], p[1], p[2], d, 2);
			}
		}
	}

	// Vertices sitting on another one: a seam the author made
	{
		s32 *order = malloc(numpos * sizeof(s32));

		if (order) {
			for (i = 0; i < numpos; i++) {
				order[i] = i;
			}

			for (s32 gap = numpos / 2; gap > 0; gap /= 2) {
				for (i = gap; i < numpos; i++) {
					s32 tmp = order[i];
					s32 j = i;

					while (j >= gap && pos[order[j - gap] * 3] > pos[tmp * 3]) {
						order[j] = order[j - gap];
						j -= gap;
					}

					order[j] = tmp;
				}
			}

			for (i = 0; i < numpos; i++) {
				for (k = i + 1; k < numpos && pos[order[k] * 3] - pos[order[i] * 3] < 0.01f; k++) {
					const f32 *a = &pos[order[i] * 3], *b = &pos[order[k] * 3];

					if (fabsf(a[1] - b[1]) < 0.01f && fabsf(a[2] - b[2]) < 0.01f) {
						locked[order[i]] = true;
						locked[order[k]] = true;
					}
				}
			}

			free(order);
		}
	}

	for (pass = 0; pass < 64 && live > target; pass++) {
		s32 nc = 0;
		s32 done = 0;

		if (pass > 0) {
			nf = cmsFeatures(t, alive, numtris, numpos, half, fkeys, fdeg);
		}

		// Vertex -> triangles
		memset(firstface, 0, (numpos + 1) * sizeof(s32));

		for (f = 0; f < numtris; f++) {
			if (alive[f]) {
				for (k = 0; k < 3; k++) {
					firstface[t[f * CM_TRI + k] + 1]++;
				}
			}
		}

		for (i = 0; i < numpos; i++) {
			firstface[i + 1] += firstface[i];
		}

		memcpy(fill, firstface, numpos * sizeof(s32));

		for (f = 0; f < numtris; f++) {
			if (alive[f]) {
				for (k = 0; k < 3; k++) {
					facelist[fill[t[f * CM_TRI + k]]++] = f;
				}
			}
		}

		// Candidates: every edge, both ways. An inside vertex goes anywhere;
		// one on a feature line only along it
		for (f = 0; f < numtris; f++) {
			if (!alive[f]) {
				continue;
			}

			for (k = 0; k < 3; k++) {
				s32 a = t[f * CM_TRI + k];
				s32 b = t[f * CM_TRI + (k + 1) % 3];
				s32 dir;

				for (dir = 0; dir < 2; dir++) {
					s32 from = dir ? b : a;
					s32 to = dir ? a : b;
					struct cmsquadric sum;

					if (locked[from] || (vj && vj[from] != vj[to]) || vjoint[from] != vjoint[to]) {
						continue;
					}

					if (fdeg[from] != 0) {
						u64 key = cmsEdgeKey(from, to);

						if (fdeg[from] != 2 || clamped[from] || !bsearch(&key, fkeys, nf, sizeof(u64), cmsKeyCmp)) {
							continue;
						}
					}

					for (i = 0; i < 10; i++) {
						sum.a[i] = q[from].a[i] + q[to].a[i];
					}

					cand[nc].cost = cmsQuadricEval(&sum, &pos[to * 3]);

					if (cand[nc].cost > maxcost) {
						continue;
					}

					cand[nc].from = from;
					cand[nc].to = to;
					nc++;
				}
			}
		}

		if (nc == 0) {
			break;
		}

		qsort(cand, nc, sizeof(struct cmscand), cmsCandCmp);
		memset(touched, 0, numpos * sizeof(bool));

		for (i = 0; i < nc && live > target; i++) {
			s32 from = cand[i].from;
			s32 to = cand[i].to;
			bool ok = true;
			bool shared = false;
			s32 touv = -1;
			s32 j;

			if (touched[from] || touched[to]) {
				continue;
			}

			// The triangles around "from" after the move: none may turn over
			// or collapse; the ones holding both ends go
			for (j = firstface[from]; j < firstface[from + 1] && ok; j++) {
				s32 *tri;
				double n0[3], n1[3], l0, l1;
				s32 c[3];
				bool hasto = false;

				f = facelist[j];

				if (!alive[f]) {
					continue;
				}

				tri = &t[f * CM_TRI];

				for (k = 0; k < 3; k++) {
					c[k] = tri[k];

					if (c[k] == to) {
						hasto = true;
						touv = tri[5 + k];
					}
				}

				if (hasto) {
					shared = true;
					continue;
				}

				cmsTriNormal(pos, c[0], c[1], c[2], n0);

				for (k = 0; k < 3; k++) {
					if (c[k] == from) {
						c[k] = to;
					}
				}

				cmsTriNormal(pos, c[0], c[1], c[2], n1);
				l0 = sqrt(n0[0] * n0[0] + n0[1] * n0[1] + n0[2] * n0[2]);
				l1 = sqrt(n1[0] * n1[0] + n1[1] * n1[1] + n1[2] * n1[2]);

				if (l1 < 1e-6 * (l0 + 1e-6) || n0[0] * n1[0] + n0[1] * n1[1] + n0[2] * n1[2] < 0.3 * l0 * l1) {
					ok = false;
				}
			}

			if (!ok || !shared) {
				continue;
			}

			for (j = firstface[from]; j < firstface[from + 1]; j++) {
				s32 *tri;
				bool hasto = false;

				f = facelist[j];

				if (!alive[f]) {
					continue;
				}

				tri = &t[f * CM_TRI];

				for (k = 0; k < 3; k++) {
					if (tri[k] == to) {
						hasto = true;
					}
				}

				if (hasto) {
					alive[f] = false;
					live--;
					continue;
				}

				for (k = 0; k < 3; k++) {
					if (tri[k] != from) {
						continue;
					}

					if (tri[3] < 0 || uvfree[tri[3]]) {
						// Tiled picture or plain colour: where this triangle's
						// own mapping puts "to"
						if (tri[5] >= 0 && tri[6] >= 0 && tri[7] >= 0) {
							if (numuv + 1 > capuv) {
								f32 *grown = realloc(uv, capuv * 2 * 2 * sizeof(f32));

								if (grown) {
									uv = grown;
									capuv *= 2;
								}
							}

							if (numuv + 1 <= capuv) {
								cmsReprojectUv(pos, uv, tri, &pos[to * 3], &uv[numuv * 2]);
								tri[5 + k] = numuv++;
							}
						}
					} else {
						tri[5 + k] = touv; // the texture position "to" has on this side
					}

					tri[k] = to;
				}
			}

			for (k = 0; k < 10; k++) {
				q[to].a[k] += q[from].a[k];
			}

			touched[from] = touched[to] = true;

			for (j = firstface[from]; j < firstface[from + 1]; j++) {
				for (k = 0; k < 3; k++) {
					touched[t[facelist[j] * CM_TRI + k]] = true;
				}
			}

			for (j = firstface[to]; j < firstface[to + 1]; j++) {
				for (k = 0; k < 3; k++) {
					touched[t[facelist[j] * CM_TRI + k]] = true;
				}
			}

			locked[from] = true; // gone
			done++;
		}

		if (done == 0) {
			break;
		}
	}

	{
		s32 n = 0;

		for (f = 0; f < numtris; f++) {
			if (alive[f]) {
				memcpy(&out[n * CM_TRI], &t[f * CM_TRI], CM_TRI * sizeof(s32));
				n++;
			}
		}

		live = n;
		*outuv = uv;
		*outnumuv = numuv;
		uv = NULL;
	}

done:
	free(uv);
	free(t);
	free(alive);
	free(locked);
	free(clamped);
	free(touched);
	free(firstface);
	free(fill);
	free(facelist);
	free(vmat);
	free(vjoint);
	free(vuv);
	free(fdeg);
	free(q);
	free(cand);
	free(half);
	free(fkeys);

	return live;
}

/*
 * The reduced triangle lists are kept in $S/cache/models/, one file per
 * model, so each is worked out once: a file whose key (the OBJ's bytes, which
 * pictures tile, the level settings and this code's version) doesn't match
 * is made again.
 */
#define CM_LODCACHE_PARENT "$S/cache"
#define CM_LODCACHE_DIR    CM_LODCACHE_PARENT "/models"
#define CM_LODCACHE_MAGIC  0x444f4c4d // "MLOD"

static u64 cmFnv(u64 h, const void *data, size_t len)
{
	const u8 *p = data;
	size_t i;

	for (i = 0; i < len; i++) {
		h ^= p[i];
		h *= 0x100000001b3ull;
	}

	return h;
}

static void cmLodCachePath(const char *objfile, char *out, size_t outlen)
{
	char name[CM_PATHLEN];
	size_t i;

	snprintf(name, sizeof(name), "%s", objfile);

	for (i = 0; name[i]; i++) {
		if (name[i] == '/' || name[i] == '\\' || name[i] == ':' || name[i] == '$') {
			name[i] = '_';
		}
	}

	snprintf(out, outlen, "%s", fsFullPath(CM_LODCACHE_DIR "/"));
	strncat(out, name, outlen - strlen(out) - 1);
	strncat(out, ".lod", outlen - strlen(out) - 1);
}

struct cmlodlevel {
	s32 numtris;
	s32 *tris;       // CM_TRI ints each
	s32 numuv;       // texture positions in all (the OBJ's, then new ones)
	f32 *uv;
};

static bool cmLodCacheRead(const char *objfile, u64 key, s32 objnumuv, struct cmlodlevel *levels)
{
	char path[FS_MAXPATH + 1];
	FILE *f;
	u32 head[4];
	u64 filekey;
	s32 l;
	bool ok = true;

	cmLodCachePath(objfile, path, sizeof(path));
	f = fopen(path, "rb");

	if (!f) {
		return false;
	}

	if (fread(head, sizeof(head), 1, f) != 1 || head[0] != CM_LODCACHE_MAGIC || head[1] != CM_LODVERSION
			|| head[2] != CM_LODS || fread(&filekey, sizeof(filekey), 1, f) != 1 || filekey != key) {
		fclose(f);
		return false;
	}

	for (l = 0; l < CM_LODS && ok; l++) {
		s32 counts[2];
		s32 extra;

		if (fread(counts, sizeof(counts), 1, f) != 1 || counts[0] < 0 || counts[0] > 1000000
				|| counts[1] < objnumuv || counts[1] > 4000000) {
			ok = false;
			break;
		}

		levels[l].numtris = counts[0];
		levels[l].numuv = counts[1];
		levels[l].tris = malloc((counts[0] + 1) * CM_TRI * sizeof(s32));
		levels[l].uv = malloc((counts[1] + 1) * 2 * sizeof(f32));
		extra = counts[1] - objnumuv;

		if (!levels[l].tris || !levels[l].uv
				|| fread(levels[l].tris, CM_TRI * sizeof(s32), counts[0], f) != (size_t) counts[0]
				|| (extra > 0 && fread(&levels[l].uv[objnumuv * 2], 2 * sizeof(f32), extra, f) != (size_t) extra)) {
			ok = false;
		}
	}

	fclose(f);

	return ok;
}

static void cmLodCacheWrite(const char *objfile, u64 key, s32 objnumuv, struct cmlodlevel *levels)
{
	char path[FS_MAXPATH + 1];
	FILE *f;
	u32 head[4] = { CM_LODCACHE_MAGIC, CM_LODVERSION, CM_LODS, 0 };
	s32 l;

	if (fsFileSize(CM_LODCACHE_PARENT) < 0) {
		fsCreateDir(CM_LODCACHE_PARENT);
	}

	if (fsFileSize(CM_LODCACHE_DIR) < 0) {
		fsCreateDir(CM_LODCACHE_DIR);
	}

	cmLodCachePath(objfile, path, sizeof(path));
	f = fopen(path, "wb");

	if (!f) {
		return;
	}

	fwrite(head, sizeof(head), 1, f);
	fwrite(&key, sizeof(key), 1, f);

	for (l = 0; l < CM_LODS; l++) {
		s32 counts[2] = { levels[l].numtris, levels[l].numuv };
		s32 extra = levels[l].numuv - objnumuv;

		fwrite(counts, sizeof(counts), 1, f);
		fwrite(levels[l].tris, CM_TRI * sizeof(s32), levels[l].numtris, f);

		if (extra > 0) {
			fwrite(&levels[l].uv[objnumuv * 2], 2 * sizeof(f32), extra, f);
		}
	}

	fclose(f);
}

/**
 * The mesh's reduced levels: triangle lists (from the cache or worked out
 * now), then display lists the same way as the full mesh's. A level that
 * barely saves anything over the one before is left out.
 */
// The levels' triangle lists for an OBJ: from the cache, or worked out now
// and written to it. False when they couldn't be made (levels freed).
static bool cmLodTriLists(const char *file, struct cmobj *obj, struct cmlodlevel *levels, bool *cached)
{
	bool uvfree[CM_MAXMATS];
	char *text;
	u64 key = 0xcbf29ce484222325ull;
	s32 l, i;

	memset(levels, 0, sizeof(struct cmlodlevel) * CM_LODS);

	// The file has its own levels: those, as they are
	for (l = 0; l < CM_LODS && obj->numownlod[l] > 0; l++);

	if (l == CM_LODS) {
		for (l = 0; l < CM_LODS; l++) {
			levels[l].tris = malloc(obj->numownlod[l] * CM_TRI * sizeof(s32));
			levels[l].uv = malloc((obj->numuv + 1) * 2 * sizeof(f32));

			if (!levels[l].tris || !levels[l].uv) {
				goto fail;
			}

			memcpy(levels[l].tris, obj->ownlod[l], obj->numownlod[l] * CM_TRI * sizeof(s32));
			if (obj->numuv > 0) {
				memcpy(levels[l].uv, obj->uv, obj->numuv * 2 * sizeof(f32));
			}
			levels[l].numtris = obj->numownlod[l];
			levels[l].numuv = obj->numuv;
		}

		*cached = true;
		return true;
	}

	for (i = 0; i < CM_MAXMATS; i++) {
		uvfree[i] = i >= obj->nummats || !obj->mattex[i] || obj->mattex[i]->wrap;
	}

	text = cmLoadText(file);

	if (text) {
		key = cmFnv(key, text, strlen(text));
		free(text);
	}

	key = cmFnv(key, uvfree, sizeof(uvfree));
	key = cmFnv(key, g_CmLodRatio, sizeof(g_CmLodRatio));
	key = cmFnv(key, g_CmLodError, sizeof(g_CmLodError));
	key = cmFnv(key, &obj->numtris, sizeof(obj->numtris));
	key = cmFnv(key, &obj->numuv, sizeof(obj->numuv));

	*cached = cmLodCacheRead(file, key, obj->numuv, levels);

	if (*cached) {
		for (l = 0; l < CM_LODS; l++) {
			if (obj->numuv > 0) {
				memcpy(levels[l].uv, obj->uv, obj->numuv * 2 * sizeof(f32));
			}
		}
	} else {
		for (l = 0; l < CM_LODS; l++) {
			free(levels[l].tris);
			free(levels[l].uv);
			levels[l].tris = malloc((obj->numtris + 1) * CM_TRI * sizeof(s32));
			levels[l].uv = NULL;

			if (!levels[l].tris) {
				goto fail;
			}

			// Each level from the full mesh (reducing the level before would
			// add up both levels' errors)
			levels[l].numtris = cmSimplify(obj->pos, obj->numpos, obj->vj, obj->tris, obj->numtris,
					obj->uv, obj->numuv, uvfree, (s32) (obj->numtris * g_CmLodRatio[l]), g_CmLodError[l],
					levels[l].tris, &levels[l].uv, &levels[l].numuv);

			if (levels[l].numtris <= 0 || !levels[l].uv) {
				goto fail;
			}
		}

		cmLodCacheWrite(file, key, obj->numuv, levels);
	}

	return true;

fail:
	for (l = 0; l < CM_LODS; l++) {
		free(levels[l].tris);
		free(levels[l].uv);
		levels[l].tris = NULL;
		levels[l].uv = NULL;
	}

	return false;
}

static void cmBuildLods(struct cmmesh *mesh, struct cmobj *obj, const f32 *normals,
		struct cmjoint *joints, s32 numjoints, s32 fulltris)
{
	struct cmlodlevel levels[CM_LODS];
	u32 start = sysGetMicroseconds();
	bool cached = false;
	s32 l, i, t;

	mesh->lodlevels = 0;

	if (!g_ModelLod || fulltris < 600 || !cmLodTriLists(mesh->file, obj, levels, &cached)) {
		return;
	}

	for (l = 0; l < CM_LODS; l++) {
		struct cmobj lodobj = *obj;
		s32 prev = l == 0 ? obj->numtris : levels[l - 1].numtris;

		if (levels[l].numtris > prev * 85 / 100) {
			break;
		}

		lodobj.tris = levels[l].tris;
		lodobj.numtris = levels[l].numtris;
		lodobj.uv = levels[l].uv;
		lodobj.numuv = levels[l].numuv;
		mesh->lodnumpieces[l] = 0;
		mesh->lodtris[l] = 0;

		for (i = 0; i < numjoints && mesh->lodnumpieces[l] < CM_MAXJOINTS; i++) {
			bool used = false;

			for (t = 0; t < lodobj.numtris; t++) {
				if (lodobj.tris[t * CM_TRI + 4] == joints[i].mtx) {
					used = true;
					break;
				}
			}

			if (used) {
				struct cmpiece *piece = &mesh->lodpieces[l][mesh->lodnumpieces[l]++];
				cmBuildPiece(piece, &lodobj, normals, joints[i].mtx, joints, numjoints);
				mesh->lodtris[l] += piece->numtris;
			}
		}

		// MOD: perf - the whole level as one list sorted by material: drawn
		// instead of the per-joint lists (which stay for hit tests), so a
		// guard costs a draw call per material, not per joint and material
		mesh->lodhasmerged[l] = false;

		if (mesh->lodnumpieces[l] > 0) {
			cmBuildPiece(&mesh->lodmerged[l], &lodobj, normals, -1, joints, numjoints);
			mesh->lodhasmerged[l] = mesh->lodmerged[l].numtris > 0;
		}

		mesh->lodlevels = l + 1;
	}

	if (cached) {
		g_CmLodCached++;
	} else {
		g_CmLodMade++;
	}

	if (mesh->lodlevels == 0) {
		sysLogPrintf(LOG_NOTE, "customModel: detail levels for %s: none (%d tris barely reduce)", mesh->file, fulltris);
	} else if (mesh->lodlevels == 1) {
		sysLogPrintf(LOG_NOTE, "customModel: detail levels for %s: %d tris, then %d from %d m (no far level: it barely saves more); %s in %d ms",
				mesh->file, fulltris, mesh->lodtris[0], g_ModelLodNear / 100,
				obj->numownlod[0] > 0 && cached ? "the file's own" : cached ? "read from the cache" : "worked out", (s32) ((sysGetMicroseconds() - start) / 1000));
	} else {
		sysLogPrintf(LOG_NOTE, "customModel: detail levels for %s: %d tris, then %d from %d m, %d from %d m; %s in %d ms",
				mesh->file, fulltris, mesh->lodtris[0], g_ModelLodNear / 100, mesh->lodtris[1], g_ModelLodFar / 100,
				obj->numownlod[0] > 0 && cached ? "the file's own" : cached ? "read from the cache" : "worked out", (s32) ((sysGetMicroseconds() - start) / 1000));
	}

	for (l = 0; l < CM_LODS; l++) {
		free(levels[l].tris);
		free(levels[l].uv);
	}
}

static void cmPrepareLodFile(const char *file, s32 *made, s32 *cached)
{
	struct cmobj obj;
	struct cmlodlevel levels[CM_LODS];
	bool wascached = false;
	s32 l;

	if (fsFileSize(file) <= 0) {
		return;
	}

	g_CmLodPrepass = true;

	if (cmLoadObj(&obj, file) && obj.numtris >= 600 && cmLodTriLists(file, &obj, levels, &wascached)) {
		if (wascached) {
			(*cached)++;
		} else {
			(*made)++;
		}

		for (l = 0; l < CM_LODS; l++) {
			free(levels[l].tris);
			free(levels[l].uv);
		}
	}

	g_CmLodPrepass = false;
	cmFreeObj(&obj);
}

/**
 * MOD: perf - with the first body loaded (at boot), every custom model's and
 * custom head's detail levels are made (once: they go in the cache), so none
 * is worked out the first time a model shows up in a mission.
 */
void customModelPrepareLods(void)
{
	u64 start = sysGetMicroseconds();
	s32 made = 0, cached = 0;
	s32 i;

	if (!g_ModelLod) {
		return;
	}

	cmReadConfig();

	for (i = 0; i < g_CmNumMeshes; i++) {
		if (strcmp(g_CmMeshes[i].file, "models/-") != 0) {
			cmPrepareLodFile(g_CmMeshes[i].file, &made, &cached);
		}
	}

	for (i = 0; i < MODHEADS_MAX; i++) {
		char path[CM_PATHLEN];

		snprintf(path, sizeof(path), "models/heads/%02d.obj", i);
		cmPrepareLodFile(path, &made, &cached);
	}

	if (made || cached) {
		sysLogPrintf(LOG_NOTE, "customModel: detail levels ready for %d models (%d made now, %d from the cache) in %d ms",
				made + cached, made, cached, (s32) ((sysGetMicroseconds() - start) / 1000));
	}
}

static bool cmBuildMesh(struct cmmesh *mesh, struct modeldef *modeldef)
{
	struct cmjoint joints[CM_MAXJOINTS];
	s32 numjoints = cmCollectJoints(modeldef, joints);
	struct cmobj obj;
	f32 *normals;
	s32 t, i;
	s32 totaltris = 0;
	s32 unknown = 0;

	if (!cmLoadObj(&obj, mesh->file)) {
		cmFreeObj(&obj);
		return false;
	}

	mesh->numoverrides = obj.numoverrides;
	memcpy(mesh->overridemtx, obj.overridemtx, sizeof(mesh->overridemtx));
	memcpy(mesh->overrideabs, obj.overrideabs, sizeof(mesh->overrideabs));
	cmApplyOverrides(mesh, joints, numjoints, false);

	// Smooth vertex normals (area weighted), for the baked lighting
	normals = calloc(obj.numpos * 3, sizeof(f32));

	for (t = 0; t < obj.numtris; t++) {
		const f32 *a = &obj.pos[obj.tris[t * CM_TRI + 0] * 3];
		const f32 *b = &obj.pos[obj.tris[t * CM_TRI + 1] * 3];
		const f32 *c = &obj.pos[obj.tris[t * CM_TRI + 2] * 3];
		f32 u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
		f32 v[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
		f32 n[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
		s32 k;

		for (k = 0; k < 3; k++) {
			f32 *out = &normals[obj.tris[t * CM_TRI + k] * 3];
			out[0] += n[0];
			out[1] += n[1];
			out[2] += n[2];
		}
	}

	for (i = 0; i < obj.numpos; i++) {
		f32 *n = &normals[i * 3];
		f32 len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);

		if (len > 0) {
			n[0] /= len;
			n[1] /= len;
			n[2] /= len;
		}
	}

	mesh->numpieces = 0;

	// One piece per joint that has triangles
	for (i = 0; i < numjoints && mesh->numpieces < CM_MAXJOINTS; i++) {
		bool used = false;

		for (t = 0; t < obj.numtris; t++) {
			if (obj.tris[t * CM_TRI + 4] == joints[i].mtx) {
				used = true;
				break;
			}
		}

		if (used) {
			struct cmpiece *piece = &mesh->pieces[mesh->numpieces++];
			cmBuildPiece(piece, &obj, normals, joints[i].mtx, joints, numjoints);
			totaltris += piece->numtris;
		}
	}

	for (t = 0; t < obj.numtris; t++) {
		if (!cmFindJoint(joints, numjoints, obj.tris[t * CM_TRI + 4])) {
			unknown++;
		}
	}

	if (unknown) {
		sysLogPrintf(LOG_WARNING, "customModel: %s: %d triangles name a joint body 0x%02x doesn't have",
				mesh->file, unknown, mesh->bodynum);
	}

	sysLogPrintf(LOG_NOTE, "customModel: built %s for body 0x%02x: %d joints, %d tris",
			mesh->file, mesh->bodynum, mesh->numpieces, totaltris);

	mesh->numtris = totaltris;
	cmBuildLods(mesh, &obj, normals, joints, numjoints, totaltris); // MOD: detail levels

	free(normals);
	cmFreeObj(&obj);

	return mesh->numpieces > 0;
}

/* ---------------------------------------------------------------- attach */

static void cmDisableDls(struct modelnode *node, s32 depth, s32 *mcount)
{
	for (; node && depth < 64; node = node->next) {
		struct modelnode *child;

		if ((node->type & 0xff) == MODELNODETYPE_DL) {
			if (*mcount < 0 && node->rodata->dl.opagdl) {
				*mcount = node->rodata->dl.mcount;
			}

			node->rodata->dl.opagdl = NULL;
			node->rodata->dl.xlugdl = NULL;
		}

		child = cmNodeChild(node, false);

		if (child) {
			cmDisableDls(child, depth + 1, mcount);
		}
	}
}

// MOD: detail levels - our distance nodes carry this after their own fields
// (the rodata is a whole union, so there's room), to be told from a model's
// own distance nodes
#define CM_LODNODE_MAGIC 0x4c4f444e // "LODN"

struct cmlodnodedata {
	struct modelrodata_distance distance;
	u32 magic;
	s32 level;                     // 0 full, 1.. reduced
	s32 lo, hi;                    // the levels it shows (a joint missing a level: the one before covers it)
};

// MOD: perf - our display list nodes say what they're for: CM_DL_HITONLY
// (a reduced level's per-joint list: hit tests and bruises, never drawn),
// CM_DL_RENDERONLY (a reduced level as one list: drawn, never hit-tested)
#define CM_DLNODE_MAGIC 0x444c4e44 // "DLND"

struct cmdlnodedata {
	struct modelrodata_dl dl;
	u32 magic;
	s32 kind;
};

s32 customModelDlKind(struct modelnode *node)
{
	struct cmdlnodedata *data;

	if (!node || (node->type & 0xff) != MODELNODETYPE_DL || !node->rodata) {
		return 0;
	}

	data = (struct cmdlnodedata *) node->rodata;

	return data->magic == CM_DLNODE_MAGIC ? data->kind : 0;
}

static struct modelnode *cmNewDlNode(struct cmpiece *piece, s32 mcount, struct modelnode *parent, s32 kind)
{
	size_t size = sizeof(union modelrodata) > sizeof(struct cmdlnodedata) ? sizeof(union modelrodata) : sizeof(struct cmdlnodedata);
	struct modelnode *node = mempAlloc(ALIGN16(sizeof(struct modelnode)), MEMPOOL_STAGE);
	struct modelrodata_dl *rodata = mempAlloc(ALIGN16(size), MEMPOOL_STAGE);

	if (!node || !rodata) {
		return NULL;
	}

	memset(node, 0, sizeof(*node));
	memset(rodata, 0, size);

	if (kind) {
		((struct cmdlnodedata *) rodata)->magic = CM_DLNODE_MAGIC;
		((struct cmdlnodedata *) rodata)->kind = kind;
	}

	rodata->colours = (Col *) piece->gdl;
	rodata->opagdl = SEGADDR(SPSEGMENT_MODEL_COL1 << 24);
	rodata->xlugdl = NULL;
	rodata->vertices = piece->vtx;
	rodata->numvertices = piece->numvtx;
	rodata->numcolours = piece->numvtx;
	rodata->mcount = mcount;

	node->type = MODELNODETYPE_DL;
	node->rodata = (union modelrodata *) rodata;
	node->parent = parent;
	node->child = NULL;

	return node;
}

// A distance node showing target between near and far (world units, cm; the
// game compares camera depth with these times the chr's own scale, about 0.1)
static struct modelnode *cmNewLodNode(s32 level, s32 hi, f32 near, f32 far, struct modelnode *target, struct modelnode *parent)
{
	struct modelnode *node = mempAlloc(ALIGN16(sizeof(struct modelnode)), MEMPOOL_STAGE);
	struct cmlodnodedata *rodata = mempAlloc(ALIGN16(sizeof(union modelrodata) > sizeof(struct cmlodnodedata)
				? sizeof(union modelrodata) : sizeof(struct cmlodnodedata)), MEMPOOL_STAGE);

	if (!node || !rodata) {
		return NULL;
	}

	memset(node, 0, sizeof(*node));
	memset(rodata, 0, sizeof(*rodata));

	rodata->distance.near = near / 0.1f;
	rodata->distance.far = far / 0.1f;
	rodata->distance.target = target;
	rodata->magic = CM_LODNODE_MAGIC;
	rodata->level = level;
	rodata->lo = level;
	rodata->hi = hi;

	node->type = MODELNODETYPE_DISTANCE;
	node->rodata = (union modelrodata *) rodata;
	node->parent = parent;
	node->child = target;
	target->parent = node;

	return node;
}

static struct cmpiece *cmLodPiece(struct cmmesh *mesh, s32 level, s32 mtx)
{
	s32 i;

	for (i = 0; i < mesh->lodnumpieces[level]; i++) {
		if (mesh->lodpieces[level][i].mtx == mtx) {
			return &mesh->lodpieces[level][i];
		}
	}

	return NULL;
}

static void cmAttach(struct cmmesh *mesh, struct modeldef *modeldef)
{
	struct cmjoint joints[CM_MAXJOINTS];
	s32 numjoints = cmCollectJoints(modeldef, joints);
	s32 mcount = -1;
	s32 levels = g_ModelLod ? mesh->lodlevels : 0;
	f32 dist[CM_LODS + 2];
	s32 i, l;

	cmApplyOverrides(mesh, joints, numjoints, true);

	cmDisableDls(modeldef->rootnode, 0, &mcount);

	if (mcount < 0) {
		mcount = 3;
	}

	// MOD: detail levels - the distance each level starts at
	dist[0] = 0;
	dist[1] = g_ModelLodNear > 0 ? g_ModelLodNear : 600;
	dist[2] = g_ModelLodFar > dist[1] ? g_ModelLodFar : dist[1] * 2.5f;

	for (i = 0; i < mesh->numpieces; i++) {
		struct cmpiece *piece = &mesh->pieces[i];
		struct cmjoint *joint = cmFindJoint(joints, numjoints, piece->mtx);
		struct modelnode *chain[CM_LODS + 1];
		s32 numchain = 0;

		if (!joint) {
			continue;
		}

		// The full list, then each reduced level, each under a distance node
		// (none with detail levels off: just the full list, as before). A
		// level this joint has nothing in is skipped, the one before it
		// reaching on to the next
		for (l = 0; l <= levels; l++) {
			struct cmpiece *src = l == 0 ? piece : cmLodPiece(mesh, l - 1, piece->mtx);
			struct modelnode *dl;
			struct modelnode *node;
			s32 next = l + 1;

			if (!src) {
				continue;
			}

			while (next <= levels && !cmLodPiece(mesh, next - 1, piece->mtx)) {
				next++;
			}

			// MOD: perf - a reduced level drawn as one list: its per-joint
			// lists are only for hit tests
			dl = cmNewDlNode(src, mcount, joint->node,
					l > 0 && mesh->lodhasmerged[l - 1] ? CM_DL_HITONLY : 0);

			if (!dl) {
				return;
			}

			if (levels == 0) {
				node = dl;
			} else {
				node = cmNewLodNode(l, next - 1, dist[l], next <= levels ? dist[next] : 1e9f, dl, joint->node);

				if (!node) {
					return;
				}
			}

			chain[numchain++] = node;
		}

		{
			// Hits: the game tests a display list's triangles under the hit
			// box (BBOX) seen just before it in the node walk
			// (func0f06bea0), so our nodes go straight after the joint's
			// own hit box; ahead of it, they were tested under whichever box
			// came before and most shots went through
			struct modelnode *bbox = joint->node->child;
			struct modelnode *after;
			s32 c;

			while (bbox && (bbox->type & 0xff) != MODELNODETYPE_BBOX) {
				bbox = bbox->next;
			}

			for (c = 0; c < numchain; c++) {
				struct modelnode *node = chain[c];

				after = c > 0 ? chain[c - 1] : bbox;

				if (after) {
					node->prev = after;
					node->next = after->next;

					if (after->next) {
						after->next->prev = node;
					}

					after->next = node;
				} else {
					node->prev = NULL;
					node->next = joint->node->child;

					if (joint->node->child) {
						joint->node->child->prev = node;
					}

					joint->node->child = node;
				}
			}
		}
	}

	// MOD: perf - each reduced level drawn as one list sorted by material,
	// under the root joint (first in the list: parents come first)
	if (levels > 0 && numjoints > 0) {
		struct modelnode *root = joints[0].node;

		for (l = levels; l >= 1; l--) {
			struct modelnode *dl;
			struct modelnode *node;

			if (!mesh->lodhasmerged[l - 1]) {
				continue;
			}

			dl = cmNewDlNode(&mesh->lodmerged[l - 1], mcount, root, CM_DL_RENDERONLY);
			node = dl ? cmNewLodNode(l, l, dist[l], l < levels ? dist[l + 1] : 1e9f, dl, root) : NULL;

			if (!node) {
				break;
			}

			node->prev = NULL;
			node->next = root->child;

			if (root->child) {
				root->child->prev = node;
			}

			root->child = node;
		}
	}

	modelAllocateRwData(modeldef);
}

s32 customModelLodLevel(struct modelnode *node)
{
	struct cmlodnodedata *data;

	if (!node || (node->type & 0xff) != MODELNODETYPE_DISTANCE || !node->rodata) {
		return -1;
	}

	data = (struct cmlodnodedata *) node->rodata;

	return data->magic == CM_LODNODE_MAGIC ? data->level : -1;
}

/**
 * The custom display list right after a hit box: our own list, or with detail
 * levels the one showing now (chrBruise starts its search from it). NULL when
 * the box isn't followed by ours.
 */
struct modelnode *customModelMeshAfterBbox(struct model *model, struct modelnode *bbox)
{
	struct modelnode *node = bbox ? bbox->next : NULL;

	if (!node) {
		return NULL;
	}

	if ((node->type & 0xff) == MODELNODETYPE_DL) {
		return node->rodata->dl.opagdl == SEGADDR(SPSEGMENT_MODEL_COL1 << 24) ? node : NULL;
	}

	for (; node && customModelLodLevel(node) >= 0; node = node->next) {
		struct modelrwdata_distance *rw = modelGetNodeRwData(model, node);

		if (rw && rw->visible) {
			return node->rodata->distance.target;
		}
	}

	return NULL;
}

/**
 * MOD: perf - one detail level for the whole chr, from its root joint's
 * distance (each joint's own distance node would let a limb nearer the
 * camera switch a frame apart from the rest, and the drawn single list
 * belongs to the root), or the full level (a chr with cut-off limbs: only
 * the full lists carry the cuts). Call after its matrices are set, before
 * it's drawn.
 */

/**
 * MOD: perf - stock (non-custom) bodies at distance.
 *
 * A stock body is ~15 display lists (one per joint), each switching texture
 * several times, so a dead guard costs ~28 draw calls. At distance we draw
 * the same commands regrouped by texture state across all of the body's
 * lists: every piece of geometry is replayed with the vertex loads it
 * depends on, after a canonical copy of the texture/render state it was
 * drawn with. Pieces with identical state end up in one draw call.
 * Hit tests, dismemberment and the node tree are untouched; up close the
 * stock lists are drawn as before. Turn off: StockMerge=0 under [Video] in pd.ini.
 */
s32 g_ModelStockMerge = 1;

#define CMS_MAXDEFS   96
#define CMS_MAXNODES  40
#define CMS_MAXLIVE   32
#define CMS_MAXSTATE  96

struct cmstockchunk {
	s16 node;
	s16 group;
	Gfx *cmds;
};

struct cmstockgroup {
	s16 mcount;
	Gfx *pre;
	s32 prelen;
};

struct cmstockdef {
	struct modeldef *def;
	bool ok;
	s32 numnodes;
	struct modelnode *nodes[CMS_MAXNODES];
	s32 numgroups;
	struct cmstockgroup *groups;
	s32 numchunks;
	struct cmstockchunk *chunks; // sorted by group
};

static struct cmstockdef g_CmStockDefs[CMS_MAXDEFS];
static u32 g_CmStockFailOp;
static s32 g_CmStockNumDefs;

struct cmstockseen {
	struct model *model;
	s32 frame;
	bool far;
	s8 level;
};

static struct cmstockseen g_CmStockSeen[512];

static void cmStockRecord(struct model *model, s32 level, bool forcefull)
{
	bool far = !forcefull; // MOD: grouped at any distance unless cut up
	u32 h = (u32)(((uintptr_t) model) >> 4) & 511;
	g_CmStockSeen[h].model = model;
	g_CmStockSeen[h].frame = g_Vars.lvframenum;
	g_CmStockSeen[h].far = far;
	g_CmStockSeen[h].level = level;
}

/** MOD: debug - the detail level this model was last drawn at (0 full, 1 medium, 2 low), or -1 */
s32 customModelShownLevel(struct model *model)
{
	u32 h = (u32)(((uintptr_t) model) >> 4) & 511;
	struct cmstockseen *s = &g_CmStockSeen[h];

	if (!model || s->model != model || g_Vars.lvframenum - s->frame > 1) {
		return -1;
	}

	return s->level;
}

static bool cmStockIsFar(struct model *model)
{
	u32 h = (u32)(((uintptr_t) model) >> 4) & 511;
	struct cmstockseen *s = &g_CmStockSeen[h];

	return s->model == model && s->far && g_Vars.lvframenum - s->frame <= 1;
}

// growable Gfx buffer
struct cmgfxbuf {
	Gfx *g;
	s32 len;
	s32 cap;
};

static void cmGfxPush(struct cmgfxbuf *b, const Gfx *cmd)
{
	if (b->len >= b->cap) {
		b->cap = b->cap ? b->cap * 2 : 64;
		b->g = realloc(b->g, b->cap * sizeof(Gfx));
	}

	b->g[b->len++] = *cmd;
}

static void cmGfxEnd(struct cmgfxbuf *b)
{
	Gfx end;
	end.words.w0 = (uintptr_t)(u8) G_ENDDL << 24;
	end.words.w1 = 0;
	cmGfxPush(b, &end);
}

#define CMS_OP(c) ((u32)((c)->words.w0 >> 24) & 0xff)

// canonical state while walking one display list
struct cmstate {
	Gfx othermode[16]; bool hasothermode[16]; // by opcode/shift
	u32 geoset, geoclear;
	Gfx misc[8]; bool hasmisc[8]; // bb fc fa fb f8 f9
	Gfx timg;   bool hastimg;
	Gfx tile[8]; bool hastile[8];
	Gfx tilesize[8]; bool hastilesize[8];
	struct { Gfx timg, tile, load; u32 tmem; bool hastile; } loads[8]; s32 numloads;
};

static s32 cmStockMiscSlot(u32 op)
{
	switch (op) {
	case (u8) G_TEXTURE: return 0;
	case G_SETCOMBINE:   return 1;
	case G_SETPRIMCOLOR: return 2;
	case G_SETENVCOLOR:  return 3;
	case G_SETFOGCOLOR:  return 4;
	case G_SETBLENDCOLOR: return 5;
	}
	return -1;
}

static void cmStockStatePre(struct cmstate *st, struct cmgfxbuf *b)
{
	Gfx c;
	s32 i;

	c.words.w0 = (uintptr_t) G_RDPPIPESYNC << 24; c.words.w1 = 0;
	cmGfxPush(b, &c);

	for (i = 0; i < 16; i++) if (st->hasothermode[i]) cmGfxPush(b, &st->othermode[i]);

	if (st->geoclear) {
		c.words.w0 = (uintptr_t)(u8) G_CLEARGEOMETRYMODE << 24; c.words.w1 = st->geoclear;
		cmGfxPush(b, &c);
	}
	if (st->geoset) {
		c.words.w0 = (uintptr_t)(u8) G_SETGEOMETRYMODE << 24; c.words.w1 = st->geoset;
		cmGfxPush(b, &c);
	}

	for (i = 0; i < 8; i++) if (st->hasmisc[i]) cmGfxPush(b, &st->misc[i]);

	for (i = 0; i < st->numloads; i++) {
		cmGfxPush(b, &st->loads[i].timg);
		if (st->loads[i].hastile) cmGfxPush(b, &st->loads[i].tile);
		cmGfxPush(b, &st->loads[i].load);
	}

	for (i = 0; i < 8; i++) if (st->hastile[i]) cmGfxPush(b, &st->tile[i]);
	for (i = 0; i < 8; i++) if (st->hastilesize[i]) cmGfxPush(b, &st->tilesize[i]);
	if (st->hastimg) cmGfxPush(b, &st->timg);

	cmGfxEnd(b);
}

struct cmlive {
	Gfx mtx, col, vtx;
	bool hasmtx, hascol;
	s32 v0, v1;
};

static void cmStockBuild(struct cmstockdef *sd, struct modeldef *def)
{
	struct modelnode *node = def->rootnode;
	struct cmgfxbuf pres[64];
	s16 premcount[64];
	s32 numpres = 0;
	struct cmgfxbuf chunkbufs[256];
	s16 chunknode[256];
	s16 chunkgroup[256];
	s32 numchunks = 0;
	s32 i, j, k;

	memset(pres, 0, sizeof(pres));
	memset(chunkbufs, 0, sizeof(chunkbufs));

	sd->def = def;
	sd->ok = false;
	sd->numnodes = 0;

	// collect the DL nodes, in render order; anything that can hide or swap
	// geometry at runtime makes the body ineligible
	while (node) {
		u32 type = node->type & 0xff;

		if (type == MODELNODETYPE_DISTANCE || type == MODELNODETYPE_TOGGLE
				|| type == MODELNODETYPE_REORDER || type == MODELNODETYPE_GUNDL
				|| type == MODELNODETYPE_STARGUNFIRE || type == MODELNODETYPE_CHRGUNFIRE) {
			goto fail;
		}

		if (customModelLodLevel(node) >= 0 || customModelDlKind(node) > 0) {
			goto fail;
		}

		if (type == MODELNODETYPE_DL) {
			struct modelrodata_dl *ro = &node->rodata->dl;

			if (ro->xlugdl || sd->numnodes >= CMS_MAXNODES) {
				goto fail;
			}

			if (ro->opagdl) {
				sd->nodes[sd->numnodes++] = node;
			}
		}

		if (type != MODELNODETYPE_HEADSPOT && node->child) {
			node = node->child;
		} else {
			while (node) {
				if (node->next) {
					node = node->next;
					break;
				}
				node = node->parent;
			}
		}
	}

	if (sd->numnodes < 2) {
		goto fail;
	}

	for (i = 0; i < sd->numnodes; i++) {
		struct modelrodata_dl *ro = &sd->nodes[i]->rodata->dl;
		Gfx *cmd = ro->opagdl;
		uintptr_t addr = (uintptr_t) ro->opagdl;

		// a stock list is addressed through the model file's segment
		// (the one modelRenderNodeDl points at the node's colours)
		if (addr & 1) {
			if (((addr >> 24) & 0xf) != SPSEGMENT_MODEL_COL1 || !ro->colours) {
				goto fail;
			}
			cmd = (Gfx *)((uintptr_t) ro->colours + (addr & 0x00fffffe));
		}
		struct cmstate st;
		struct cmlive live[CMS_MAXLIVE];
		s32 numlive = 0;
		Gfx curmtx, curcol;
		bool hasmtx = false, hascol = false;
		s32 cur = -1; // current chunk
		s32 guard = 0;

		memset(&st, 0, sizeof(st));

		for (;; cmd++) {
			u32 op = CMS_OP(cmd);

			if (++guard > 4000) {
				goto fail;
			}

			if (op == (u8) G_ENDDL) {
				break;
			}

			switch (op) {
			case G_NOOP:
			case G_RDPPIPESYNC:
			case G_RDPLOADSYNC:
			case G_RDPTILESYNC:
				continue;
			case G_MTX:
				curmtx = *cmd; hasmtx = true;
				if (cur >= 0) cmGfxPush(&chunkbufs[cur], cmd);
				continue;
			case G_COL:
				curcol = *cmd; hascol = true;
				if (cur >= 0) cmGfxPush(&chunkbufs[cur], cmd);
				continue;
			case G_VTX:
				{
					s32 n = (s32)(((u32) cmd->words.w0) & 0xffff) / (s32) sizeof(Vtx);
					s32 v0 = (s32)(((u32) cmd->words.w0 >> 16) & 0xf);
					s32 v1 = v0 + n;

					// drop loads this one fully overwrites, keeping the rest in
					// load order (a partly overwritten older load must be
					// replayed before the newer one that overwrote part of it)
					for (j = 0; j < numlive; ) {
						if (live[j].v0 >= v0 && live[j].v1 <= v1) {
							memmove(&live[j], &live[j + 1], (numlive - j - 1) * sizeof(live[0]));
							numlive--;
						} else {
							j++;
						}
					}

					if (numlive >= CMS_MAXLIVE) {
						goto fail;
					}

					live[numlive].mtx = curmtx; live[numlive].hasmtx = hasmtx;
					live[numlive].col = curcol; live[numlive].hascol = hascol;
					live[numlive].vtx = *cmd;
					live[numlive].v0 = v0; live[numlive].v1 = v1;
					numlive++;

					if (cur >= 0) cmGfxPush(&chunkbufs[cur], cmd);
				}
				continue;
			case (u8) G_TRI1:
			case (u8) G_TRI4:
				if (cur < 0) {
					// state is settled: find or make the group for it
					struct cmgfxbuf pre = {0};
					s32 g;

					cmStockStatePre(&st, &pre);

					for (g = 0; g < numpres; g++) {
						if (premcount[g] == ro->mcount && pres[g].len == pre.len
								&& memcmp(pres[g].g, pre.g, pre.len * sizeof(Gfx)) == 0) {
							break;
						}
					}

					if (g == numpres) {
						if (numpres >= 64) {
							free(pre.g);
							goto fail;
						}
						pres[numpres] = pre;
						premcount[numpres] = ro->mcount;
						numpres++;
					} else {
						free(pre.g);
					}

					if (numchunks >= 256) {
						goto fail;
					}

					cur = numchunks++;
					chunknode[cur] = i;
					chunkgroup[cur] = g;

					// replay the vertex loads this geometry can still use
					for (j = 0; j < numlive; j++) {
						if (live[j].hasmtx) cmGfxPush(&chunkbufs[cur], &live[j].mtx);
						if (live[j].hascol) cmGfxPush(&chunkbufs[cur], &live[j].col);
						cmGfxPush(&chunkbufs[cur], &live[j].vtx);
					}
					if (hasmtx) cmGfxPush(&chunkbufs[cur], &curmtx);
					if (hascol) cmGfxPush(&chunkbufs[cur], &curcol);
				}

				cmGfxPush(&chunkbufs[cur], cmd);
				continue;
			}

			// everything else is state: close the current chunk
			if (cur >= 0) {
				cmGfxEnd(&chunkbufs[cur]);
				cur = -1;
			}

			switch (op) {
			case (u8) G_SETOTHERMODE_H:
			case (u8) G_SETOTHERMODE_L:
				{
					u32 sh = ((u32) cmd->words.w0 >> 8) & 0xff;
					s32 slot = (op == (u8) G_SETOTHERMODE_H ? 8 : 0) + (sh >> 2) % 8;
					st.othermode[slot] = *cmd;
					st.hasothermode[slot] = true;
				}
				break;
			case (u8) G_SETGEOMETRYMODE:
				st.geoset |= cmd->words.w1;
				st.geoclear &= ~(u32) cmd->words.w1;
				break;
			case (u8) G_CLEARGEOMETRYMODE:
				st.geoclear |= cmd->words.w1;
				st.geoset &= ~(u32) cmd->words.w1;
				break;
			case G_SETTIMG:
				st.timg = *cmd; st.hastimg = true;
				break;
			case G_SETTILE:
				{
					s32 t = (cmd->words.w1 >> 24) & 7;
					st.tile[t] = *cmd; st.hastile[t] = true;
				}
				break;
			case G_SETTILESIZE:
				{
					s32 t = (cmd->words.w1 >> 24) & 7;
					st.tilesize[t] = *cmd; st.hastilesize[t] = true;
				}
				break;
			case G_LOADBLOCK:
			case G_LOADTILE:
			case G_LOADTLUT:
				{
					s32 t = (cmd->words.w1 >> 24) & 7;
					u32 tmem;

					if (!st.hastimg) {
						g_CmStockFailOp = 0x100 | op;
						goto fail;
					}

					// the load tile is often left as set before the list ran
					tmem = st.hastile[t] ? ((u32) st.tile[t].words.w0 & 0x1ff) : 0x1000 | t;

					for (j = 0; j < st.numloads; j++) {
						if (st.loads[j].tmem == tmem) {
							break;
						}
					}

					if (j == st.numloads) {
						if (st.numloads >= 8) {
							goto fail;
						}
						st.numloads++;
					}

					st.loads[j].timg = st.timg;
					st.loads[j].tile = st.tile[t];
					st.loads[j].hastile = st.hastile[t];
					st.loads[j].load = *cmd;
					st.loads[j].tmem = tmem;
				}
				break;
			default:
				k = cmStockMiscSlot(op);

				if (k < 0) {
					g_CmStockFailOp = op;
					goto fail; // something we don't model: leave this body alone
				}

				st.misc[k] = *cmd; st.hasmisc[k] = true;
				break;
			}
		}

		if (cur >= 0) {
			cmGfxEnd(&chunkbufs[cur]);
		}
	}

	if (numpres >= numchunks) {
		goto fail; // nothing to share
	}

	sd->numgroups = numpres;
	sd->groups = calloc(numpres, sizeof(struct cmstockgroup));
	sd->numchunks = numchunks;
	sd->chunks = calloc(numchunks, sizeof(struct cmstockchunk));

	for (i = 0; i < numpres; i++) {
		sd->groups[i].mcount = premcount[i];
		sd->groups[i].pre = pres[i].g;
		sd->groups[i].prelen = pres[i].len;
	}

	k = 0;

	for (i = 0; i < numpres; i++) {
		for (j = 0; j < numchunks; j++) {
			if (chunkgroup[j] == i) {
				sd->chunks[k].node = chunknode[j];
				sd->chunks[k].group = i;
				sd->chunks[k].cmds = chunkbufs[j].g;
				k++;
			}
		}
	}

	sd->ok = true;
	sysLogPrintf(LOG_NOTE, "MOD: stock body %p grouped: %d lists, %d pieces -> %d states",
			def, sd->numnodes, numchunks, numpres);
	return;

fail:
	sysLogPrintf(LOG_NOTE, "MOD: stock body %p left as is (%d lists, %d pieces, op %x)", def, sd->numnodes, numchunks, g_CmStockFailOp);
	for (i = 0; i < numpres; i++) free(pres[i].g);
	for (i = 0; i < numchunks; i++) free(chunkbufs[i].g);
	sd->ok = false;
}

static struct cmstockdef *cmStockGet(struct modeldef *def)
{
	s32 i;

	for (i = 0; i < g_CmStockNumDefs; i++) {
		if (g_CmStockDefs[i].def == def) {
			return g_CmStockDefs[i].ok ? &g_CmStockDefs[i] : NULL;
		}
	}

	if (g_CmStockNumDefs >= CMS_MAXDEFS) {
		return NULL;
	}

	cmStockBuild(&g_CmStockDefs[g_CmStockNumDefs], def);
	g_CmStockNumDefs++;

	return g_CmStockDefs[g_CmStockNumDefs - 1].ok ? &g_CmStockDefs[g_CmStockNumDefs - 1] : NULL;
}

/**
 * Called for each stock DL node while rendering the opaque pass.
 * Returns true if the node was handled (drawn as part of the grouped body,
 * or skipped because the first node already drew everything).
 */
static struct model *g_CmStockActiveModel;

/**
 * MOD: perf - bodies batched together. While the props of one room are drawn
 * (propsRender opens the batch), grouped stock bodies are not drawn on the
 * spot: they are queued, and when the room's props are done every queued body
 * of the same kind is drawn state by state - all their pieces for texture A,
 * then all for texture B... Vertices are transformed as they are loaded, so a
 * new body's joint matrices cost no draw call; only a texture change does.
 * A pile of 30 dead guards of one kind then costs about as many draw calls as
 * one guard. Bodies stay fully live (ragdolls, blasts, bruises, matrices are
 * read when the frame is drawn), so nothing has to be rebuilt when they move.
 */
#define CMS_MAXQUEUE 512

struct cmstockqueued {
	struct model *model;
	struct cmstockdef *sd;
	struct modelrenderdata rd;
	void (*applymode)(struct modelrenderdata *renderdata, s32 mcount);
};

static struct cmstockqueued g_CmStockQueue[CMS_MAXQUEUE];
static s32 g_CmStockQueueLen;
static bool g_CmStockBatchOpen;

static Gfx *cmStockEmitBody(Gfx *gdl, struct cmstockqueued *q, s32 group, bool setmtx)
{
	struct cmstockdef *sd = q->sd;
	struct model *model = q->model;
	s32 lastnode = -1;
	s32 i;

	q->rd.gdl = gdl;

	if (setmtx) {
		gSPSegment(q->rd.gdl++, SPSEGMENT_MODEL_MTX, osVirtualToPhysical(model->matrices));
	}

	for (i = 0; i < sd->numchunks; i++) {
		struct cmstockchunk *c = &sd->chunks[i];

		if (group >= 0 && c->group != group) {
			continue;
		}

		if (lastnode == -1 || sd->chunks[i - 1].group != c->group) {
			q->applymode(&q->rd, sd->groups[c->group].mcount);
			gSPDisplayList(q->rd.gdl++, sd->groups[c->group].pre);
			lastnode = -2;
		}

		if (c->node != lastnode) {
			struct modelnode *n = sd->nodes[c->node];
			union modelrwdata *rw = modelGetNodeRwData(model, n);

			gSPSegment(q->rd.gdl++, SPSEGMENT_MODEL_COL1, osVirtualToPhysical(n->rodata->dl.colours));
			gSPSegment(q->rd.gdl++, SPSEGMENT_MODEL_VTX, osVirtualToPhysical(rw->dl.vertices));
			gSPSegment(q->rd.gdl++, SPSEGMENT_MODEL_COL2, osVirtualToPhysical(rw->dl.colours));
			lastnode = c->node;
		}

		gSPDisplayList(q->rd.gdl++, c->cmds);
	}

	return q->rd.gdl;
}

void customModelStockBatchOpen(void)
{
	g_CmStockBatchOpen = g_ModelStockMerge != 0;
	g_CmStockQueueLen = 0;
}

Gfx *customModelStockBatchClose(Gfx *gdl)
{
	s32 i, j, g;

	g_CmStockBatchOpen = false;

	// one kind of body at a time, then state by state across all of that kind
	for (i = 0; i < g_CmStockQueueLen; i++) {
		struct cmstockdef *sd = g_CmStockQueue[i].sd;

		if (!sd) {
			continue;
		}

		for (g = 0; g < sd->numgroups; g++) {
			for (j = i; j < g_CmStockQueueLen; j++) {
				if (g_CmStockQueue[j].sd == sd) {
					gdl = cmStockEmitBody(gdl, &g_CmStockQueue[j], g, true);
				}
			}
		}

		for (j = i; j < g_CmStockQueueLen; j++) {
			if (g_CmStockQueue[j].sd == sd) {
				g_CmStockQueue[j].sd = NULL;
			}
		}
	}

	g_CmStockQueueLen = 0;
	g_CmStockActiveModel = NULL;

	return gdl;
}

bool customModelStockRender(struct modelrenderdata *renderdata, struct model *model, struct modelnode *node,
		void (*applymode)(struct modelrenderdata *renderdata, s32 mcount))
{
	struct cmstockdef *sd;
	s32 i;

	if (!g_ModelStockMerge || !g_ModelLod) {
		return false;
	}

	if (!cmStockIsFar(model)) {
		if (g_CmStockActiveModel == model) g_CmStockActiveModel = NULL;
		return false;
	}

	sd = cmStockGet(model->definition);

	if (!sd) {
		return false;
	}

	// only this body's own nodes (a head attached under it is drawn normally)
	for (i = 0; i < sd->numnodes; i++) {
		if (sd->nodes[i] == node) {
			break;
		}
	}

	if (i == sd->numnodes) {
		return false;
	}

	if (i != 0) {
		return g_CmStockActiveModel == model;
	}

	// first node: everything must be as the file has it
	g_CmStockActiveModel = NULL;

	for (i = 0; i < sd->numnodes; i++) {
		union modelrwdata *rw = modelGetNodeRwData(model, sd->nodes[i]);

		if (rw->dl.gdl != sd->nodes[i]->rodata->dl.opagdl) {
			return false;
		}
	}

	g_CmStockActiveModel = model;

	if (g_CmStockBatchOpen && g_CmStockQueueLen < CMS_MAXQUEUE) {
		struct cmstockqueued *q = &g_CmStockQueue[g_CmStockQueueLen++];

		q->model = model;
		q->sd = sd;
		q->rd = *renderdata;
		q->applymode = applymode;
	} else {
		struct cmstockqueued q;

		q.model = model;
		q.sd = sd;
		q.rd = *renderdata;
		q.applymode = applymode;
		renderdata->gdl = cmStockEmitBody(renderdata->gdl, &q, -1, false);
	}

	return true;
}

void customModelLodSync(struct model *model, bool forcefull)
{
	struct modelnode *node;
	s32 level = 0;

	if (!model || !g_ModelLod || !g_Vars.currentplayer) {
		return;
	}

	if (!forcefull) {
		Mtxf *mtx = modelFindNodeMtx(model, model->definition->rootnode, 0);
		f32 d = mtx ? -mtx->m[3][2] : 0; // MOD: plain depth - the FOV-scaled one made wide FOVs drop detail up close
		f32 scale = model->scale / 0.1f;

		if (d > g_ModelLodFar * scale) {
			level = 2;
		} else if (d > g_ModelLodNear * scale) {
			level = 1;
		}
	}

	cmStockRecord(model, level, forcefull); // MOD: perf - stock bodies drawn texture-grouped at distance

	node = model->definition->rootnode;

	while (node) {
		bool descend = true;

		if (customModelLodLevel(node) >= 0) {
			struct cmlodnodedata *data = (struct cmlodnodedata *) node->rodata;
			struct modelrwdata_distance *rw = modelGetNodeRwData(model, node);

			rw->visible = level >= data->lo && level <= data->hi;
			node->child = rw->visible ? node->rodata->distance.target : NULL;
		} else {
			switch (node->type & 0xff) {
			case MODELNODETYPE_DISTANCE:
				modelApplyDistanceRelations(model, node);
				break;
			case MODELNODETYPE_TOGGLE:
				modelApplyToggleRelations(model, node);
				break;
			case MODELNODETYPE_HEADSPOT:
				{
					struct modelrwdata_headspot *rw = modelGetNodeRwData(model, node);

					if (rw && rw->headmodeldef) {
						modelApplyHeadRelations(model, node);
					} else {
						descend = false;
					}
				}
				break;
			}
		}

		if (descend && node->child) {
			node = node->child;
		} else {
			while (node) {
				if (node->next) {
					node = node->next;
					break;
				}

				node = node->parent;
			}
		}
	}
}

void customModelForceFullDetail(struct model *model)
{
	bool saved = g_ModelLod;

	g_ModelLod = 1;
	customModelLodSync(model, true);
	g_ModelLod = saved;
}

/* ------------------------------------------------------------------- API */

static struct cmmesh *cmHeadBankMesh(s32 headnum)
{
	s32 slot = modHeadsSlotOf(headnum);
	return slot >= 0 ? &g_CmBankMeshes[slot] : NULL;
}

// Only stock, unnamed human outfits with a separate head socket.
// Keep order stable: these offsets are used by packed stage characters.
// -1 reserves retired slots so later uniforms retain their IDs.
static const s16 fitBodies[] = {
    BODY_AREA51GUARD, BODY_OVERALL, BODY_DDSHOCK, -1, BODY_STRIPES,
    BODY_OFFICEWORKER, BODY_OFFICEWORKER2, BODY_DD_LABTECH, BODY_DD_SECGUARD,
    BODY_DD_GUARD, BODY_DD_SHOCK_INF, BODY_BIOTECH, BODY_FBIGUY, BODY_CIAGUY,
    BODY_A51TROOPER, BODY_A51AIRMAN, -1, BODY_STEWARD, BODY_NSA_LACKEY,
    BODY_PRES_SECURITY, BODY_G5_GUARD, BODY_PELAGIC_GUARD, BODY_G5_SWAT_GUARD,
    BODY_ALASKAN_GUARD, BODY_DDSNIPER, BODY_PILOTAF1, -1, BODY_CISOLDIER
};
_Static_assert(GUARD_FIT_FIRST + ARRAYCOUNT(fitBodies) <= NUM_HEADSANDBODIES, "guard rows");

s32 guardFitBase(s32 body)
{
    u32 i = (u32)body - GUARD_FIT_FIRST;
    return i < ARRAYCOUNT(fitBodies) && fitBodies[i] >= 0 ? fitBodies[i] : body;
}

s32 guardFitVariant(s32 body)
{
    for (s32 i = 0; i < ARRAYCOUNT(fitBodies); i++) {
        if (body >= 0 && fitBodies[i] == body) return GUARD_FIT_FIRST + i;
    }
    return -1;
}

static bool alternateSkirt(int slot)
{
    return slot == 0 || slot == 5 || slot == 6 || slot == 7 || slot == 10 ||
        slot == 12 || slot == 17 || slot == 19 || slot == 23 || slot == 25;
}

static void fitInitRows(void)
{
    for (s32 i = 0; i < ARRAYCOUNT(fitBodies); i++) {
        if (fitBodies[i] < 0) continue;
        struct headorbody *row = &g_HeadsAndBodies[GUARD_FIT_FIRST + i];
        int base = (i == 5 || i == 7 || i == 18 || i == 19 || i == 25) ? BODY_DARK_AF1 :
            (i == 14 || i == 21) ? BODY_DARK_LEATHER :
            (i == 12 || i == 13) ? BODY_DARK_TRENCH : BODY_DARK_COMBAT;
        if (g_AlternateFemaleGuards)
            base = alternateSkirt(i) ? BODY_DARK_AF1 : BODY_DARK_LEATHER;
        *row = g_HeadsAndBodies[base];
        row->modeldef = NULL;
        row->ismale = false;
    }
}


// Preserve the female bind pose. Mark clothing in the model's own vertex
// stream so duplicate vertices at UV boundaries share one fabric projection.
// flags store a five-bit fitBodies index and panel group. The UV pair
// carries one RGB555 skin tone and either a torso offset or a joint index.
_Static_assert(ARRAYCOUNT(fitBodies) <= 32, "uniform slot field");
struct uniformctx {
    struct modeldef *modeldef;
    int slot;
};
static void fitDl(struct uniformctx *ctx, struct modelnode *node, Gfx *dl, Vtx *vs, int nv)
{
    float off[3];
    cmNodeRest(node, off);
    int part = -1;
    struct modelnode *joint = cmFindNodeByAnyMtx(ctx->modeldef->rootnode, cmNearestMtx(node), 0);
    for (int n = 0; n < 8192; n++, dl++) {
        s8 op = (s8)dl->dma.cmd;
        if (op == (s8)G_ENDDL || op == (s8)G_DL) break;
        if (op == (s8)G_MTX) {
            int idx = (UNSEGADDR(dl->words.w1) & 0xffffff) / sizeof(Mtxf);
            struct modelnode *m = cmFindNodeByAnyMtx(ctx->modeldef->rootnode, idx, 0);
            if (m) { joint = m; cmNodeRest(m, off); }
        }
        if (op != (s8)G_VTX) continue;
        if (!joint) continue;
        part = (joint->type & 0xff) == MODELNODETYPE_CHRINFO
            ? joint->rodata->chrinfo.animpart : joint->rodata->position.part;
        int start = (UNSEGADDR(dl->words.w1) & 0xffffff) / sizeof(Vtx);
        int count = (dl->bytes[GFX_W0_BYTE(1)] >> 4) + 1;
        for (int j = start; j < start + count && j < nv; j++) {
            Vtx *p = vs + j;

            if (part < 0 || part > 14) continue;
            // A shared point can occur in multiple display lists.
            // Use the same tag as the renderer so this also handles
            // shared vertices in alternate levels of detail.
            if (p->flags >= 128 && p->flags < 224 && p->t >= -29100 && p->t <= -28500) continue;
            int slot = ctx->slot;
            // Raise the security skirt's hem while keeping hip and knee anchors fixed.
            if ((g_AlternateFemaleGuards ? alternateSkirt(slot) : (slot == 18 || slot == 19))
                    && (part == 9 || part == 10)) {
                int d = abs(p->x);
                if (d > 80 && d < 440) {
                    float lift = d <= 279 ? (d - 80) / 199.f : (440 - d) / 161.f;
                    float shorten = 87.f;
                    if (g_AlternateFemaleGuards) {
                        // Match the hem distances in alternate_guard.inc.
                        shorten = slot == 19 || slot == 7 ? 72.f :
                            slot == 5 || slot == 23 || slot == 0 ? 102.f : 136.f;
                        if (slot == 25) shorten += (part == 9 ? 1 : -1) * 24.f;
                        if (slot == 6 || slot == 10 || slot == 23) {
                            p->y = lroundf(p->y * (1.f + .15f * lift));
                            p->z = lroundf(p->z * (1.f + .12f * lift));
                        }
                    }
                    p->x += (p->x < 0 ? 1 : -1) * (int)lroundf(shorten * lift);
                }
            }
            bool coat = !g_AlternateFemaleGuards && (slot == 12 || slot == 13);
            bool open = slot == 8 || slot == 9 || slot == 14 || slot == 18 || slot == 19 || slot == 20 || slot == 21;
            // Taper the flared trench at the knees, keeping the leg vertices.
            if (coat && (part == 11 || part == 12)) {
                if (abs(p->y)>80 || abs(p->z)>95 || (abs(p->x)>230 && abs(p->x)<335)) {
                    p->y = lroundf(.76f * p->y);
                    p->z = lroundf(.83f * p->z);
                    if (abs(p->x)>230) p->x = p->x>0 ? 162 : -162;
                }
            }
            if (!g_AlternateFemaleGuards && open && slot != 14 && slot != 21 && part == 1 && p->y+off[1]>420 && abs(p->x)<75) {
                // Flatten the raised combat collar around the neck joint.
                p->x = lroundf(.79f*p->x);
                p->z = lroundf(.77f*p->z);
                p->y = lroundf(424-off[1]+.32f*(p->y+off[1]-420));
            }
            // The neck shares the collar map, never the pelvis material.
            int panel = part == 1 || part == 2 ? 0 :
                    part >= 3 && part <= 8 ? 32 : 64;
            p->flags = 128 + panel + slot;
            p->s = (24 << 10) | (17 << 5) | 13;
            p->t = -29000 + (panel ? part : (int)lroundf(off[1]));
        }
    }
}

static void fitWalk(struct uniformctx *ctx, struct modelnode *node, s32 depth)
{
	for (; node && depth < 64; node = node->next) {
		struct modelnode *child;

		if ((node->type & 0xff) == MODELNODETYPE_DL) {
			struct modelrodata_dl *rodata = &node->rodata->dl;

			if (rodata->opagdl && rodata->vertices) {
				Gfx *gdl = (Gfx *)((uintptr_t) rodata->colours + ((uintptr_t) UNSEGADDR(rodata->opagdl) & 0xffffff));
				fitDl(ctx, node, gdl, rodata->vertices, rodata->numvertices);

				if (rodata->xlugdl) {
					gdl = (Gfx *)((uintptr_t) rodata->colours + ((uintptr_t) UNSEGADDR(rodata->xlugdl) & 0xffffff));
					fitDl(ctx, node, gdl, rodata->vertices, rodata->numvertices);
				}
			}
		}

		child = cmNodeChild(node, false);

		if (child) {
			fitWalk(ctx, child, depth + 1);
		}
	}
}

static void fitGuard(struct modeldef *def, int slot)
{
    struct uniformctx ctx = {0};
    ctx.modeldef = def;
    ctx.slot = slot;
    fitWalk(&ctx, def->rootnode, 0);
}

void customModelOnBodyLoaded(s32 bodynum, struct modeldef *modeldef)
{
	s32 i;

	if (!modeldef || bodynum < 0 || bodynum >= ARRAYCOUNT(g_HeadsAndBodies)) {
		return;
	}

	if (guardFitBase(bodynum) != bodynum && modeldef->skel == &g_SkelChr) fitGuard(modeldef, bodynum - GUARD_FIT_FIRST);

	if (sysArgCheck("--custommodel-dump") && bodynum < ARRAYCOUNT(g_CmDumped) && !g_CmDumped[bodynum]
			&& modeldef->skel == &g_SkelChr) {
		g_CmDumped[bodynum] = true;
		cmDump(bodynum, modeldef);
	}

	cmReadConfig();

	// MOD: perf - the first body loaded (at boot) makes every model's detail
	// levels, so none is worked out when a model first shows up in a mission
	{
		static bool prepared = false;

		if (!prepared) {
			prepared = true;
			customModelPrepareLods();
		}
	}

	for (i = 0; i < g_CmNumMeshes; i++) {
		struct cmmesh *mesh = &g_CmMeshes[i];

		if (mesh->bodynum != bodynum) {
			continue;
		}

		// "model <slot> <template> - head=<n> <name>": the template body as
		// it is (no mesh of our own), wearing a custom head
		if (strcmp(mesh->file, "models/-") == 0) {
			return;
		}

		if (!mesh->tried) {
			mesh->tried = true;
			mesh->ok = cmBuildMesh(mesh, modeldef);
		}

		if (mesh->ok) {
			cmAttach(mesh, modeldef);
		}

		return;
	}

	// A texture-bank entry can also supply a mesh without consuming a body slot.
	struct cmmesh *bank = cmHeadBankMesh(bodynum);
	if (bank) {
		if (!bank->tried) {
			bank->tried = true;
			bank->bodynum = bodynum;
			bank->ishead = true;
			bank->neckbody = -1;
			snprintf(bank->file, sizeof(bank->file), "models/heads/%02d.obj", bodynum - MODHEADS_FIRST);
			if (fsFileSize(bank->file) > 0) {
				bank->ok = cmBuildMesh(bank, modeldef);
			}
		}
		if (bank->ok) cmAttach(bank, modeldef);
	}
}

s32 customModelCount(void)
{
	s32 n = 0;
	s32 i;

	cmReadConfig();

	for (i = 0; i < g_CmNumMeshes; i++) {
		if (g_CmMeshes[i].slot >= 0 && !g_CmMeshes[i].ishead) {
			n++;
		}
	}

	return n;
}

s32 customModelSlotAt(s32 index)
{
	s32 slot;

	cmReadConfig();

	for (slot = 0; slot < CUSTOMMODEL_MAX; slot++) {
		if (customModelSlotIndex(slot) >= 0 && index-- == 0) {
			return slot;
		}
	}

	return -1;
}

s32 customModelSlotIndex(s32 slot)
{
	s32 index = 0;
	s32 s, i;

	cmReadConfig();

	for (s = 0; s < CUSTOMMODEL_MAX; s++) {
		bool defined = false;

		for (i = 0; i < g_CmNumMeshes; i++) {
			if (g_CmMeshes[i].slot == s && !g_CmMeshes[i].ishead) {
				defined = true;
			}
		}

		if (defined) {
			if (s == slot) {
				return index;
			}
			index++;
		}
	}

	return -1;
}

const char *customModelName(s32 slot)
{
	s32 i;

	cmReadConfig();

	for (i = 0; i < g_CmNumMeshes; i++) {
		if (g_CmMeshes[i].slot == slot) {
			return g_CmMeshes[i].name;
		}
	}

	return "";
}

s32 customModelHead(s32 slot)
{
	s32 i, k;

	cmReadConfig();

	for (i = 0; i < g_CmNumMeshes; i++) {
		if (g_CmMeshes[i].slot == slot && !g_CmMeshes[i].ishead && g_CmMeshes[i].headslot >= 0) {
			for (k = 0; k < g_CmNumMeshes; k++) {
				if (g_CmMeshes[k].ishead && g_CmMeshes[k].slot == g_CmMeshes[i].headslot) {
					return g_CmMeshes[k].bodynum;
				}
			}
		}
	}

	return -1;
}

s32 customModelBody(s32 slot)
{
	return customModelSlotIndex(slot) >= 0 ? CUSTOMMODEL_FIRST + slot : -1;
}

s32 customModelModHeadCount(void)
{
	s32 count = 0;
	cmReadConfig();
	if (g_CmConfigFromMod) {
		for (s32 i = 0; i < g_CmNumMeshes; i++) {
			if (g_CmMeshes[i].ishead) count++;
		}
	}
	return count;
}

s32 customModelModHeadAt(s32 index)
{
	cmReadConfig();
	if (g_CmConfigFromMod && index >= 0) {
		for (s32 i = 0; i < g_CmNumMeshes; i++) {
			if (g_CmMeshes[i].ishead && index-- == 0) return g_CmMeshes[i].bodynum;
		}
	}
	return -1;
}

s32 customModelNeckBody(s32 bodynum)
{
	s32 i;

	cmReadConfig();
	for (i = 0; i < g_CmNumMeshes; i++) {
		struct cmmesh *mesh = &g_CmMeshes[i];
		if (mesh->bodynum == bodynum && mesh->ok && mesh->neckbody >= 0) {
			return mesh->neckbody;
		}
	}
	return bodynum;
}

bool customModelMakeHeadVerticesWritable(s32 headnum, struct modelrodata_dl *rodata)
{
	struct cmmesh *mesh = cmHeadBankMesh(headnum);

	if (!mesh) {
		for (s32 i = 0; i < g_CmNumMeshes; i++) {
			if (g_CmMeshes[i].bodynum == headnum && g_CmMeshes[i].ishead) {
				mesh = &g_CmMeshes[i];
				break;
			}
		}
	}
	if (mesh && mesh->ok) {
		// MOD: detail levels - the reduced lists' pieces too (they follow the
		// full ones in this search)
		for (s32 j = 0; j < mesh->numpieces + CM_LODS * CM_MAXJOINTS + CM_LODS; j++) {
			struct cmpiece *piece;
			s32 lj = j - mesh->numpieces;

			if (j < mesh->numpieces) {
				piece = &mesh->pieces[j];
			} else if (lj >= CM_LODS * CM_MAXJOINTS) {
				if (!mesh->lodhasmerged[lj - CM_LODS * CM_MAXJOINTS]) {
					continue;
				}

				piece = &mesh->lodmerged[lj - CM_LODS * CM_MAXJOINTS];
			} else if (lj % CM_MAXJOINTS < mesh->lodnumpieces[lj / CM_MAXJOINTS]) {
				piece = &mesh->lodpieces[lj / CM_MAXJOINTS][lj % CM_MAXJOINTS];
			} else {
				continue;
			}

			if (rodata->vertices == piece->vtx) {
				size_t size = ((piece->numvtx * sizeof(Vtx) + 7) & ~(size_t)7)
						+ piece->numvtx * sizeof(Col);
				Vtx *vertices = mempAlloc(ALIGN16(size), MEMPOOL_STAGE);

				if (!vertices) {
					return false;
				}
				// Each fitted head needs its own vertices and adjacent colours.
				memcpy(vertices, piece->vtx, size);
				rodata->vertices = vertices;
				return true;
			}
		}
	}
	return true;
}

s32 customModelSpawnBody(s32 bodynum)
{
	s32 forced = sysArgGetInt("--custommodel-force", -1);

	cmReadConfig();

	if (forced >= 0 && forced < ARRAYCOUNT(g_HeadsAndBodies) - 1) {
		return forced;
	}

	return bodynum;
}

s32 customModelForcedHead(s32 headnum)
{
	// --custommodel-headslot <slot>: a custom head ("head" line in
	// models.txt) on the forced body
	s32 cslot = sysArgGetInt("--custommodel-headslot", -1);
	// --custommodel-head <bank slot>: a Perfect Random bank head on the
	// forced body, for testing heads made by the Model Maker
	s32 slot = sysArgGetInt("--custommodel-head", -1);

	cmReadConfig();

	if (cslot >= 0 && cslot < CUSTOMMODEL_HEAD_MAX && g_HeadsAndBodies[CUSTOMMODEL_FIRST + cslot].filenum) {
		return CUSTOMMODEL_FIRST + cslot;
	}

	if (modHeadsSlotActive(slot)) {
		modHeadsEnsureRows();
		return modHeadsHeadnum(slot);
	}

	return headnum;
}

bool customModelForcing(void)
{
	return sysArgGetInt("--custommodel-force", -1) >= 0;
}

/* ------------------------------------------------------------ screenshot */

// --custommodel-shot <prefix>: once the stage has run a moment, the nearest
// chr wearing a custom body is held in place in front of the player and
// photographed from the front, three-quarter, side and back
// (<prefix>-0.bmp .. -3.bmp), then the game exits.
extern void gfx_request_screenshot(const char *path);

#define CMSHOT_START  120
#define CMSHOT_GAP    25

static struct chrdata *g_CmShotChr = NULL;
static s32 g_CmShotStart = -1;  // frame the shots count from (after any intro cutscene)

static bool cmIsCustomBody(s32 bodynum)
{
	s32 i;

	// The forced body too, so an original body can be shot for comparison
	if (bodynum == sysArgGetInt("--custommodel-force", -1)) {
		return true;
	}

	for (i = 0; i < g_CmNumMeshes; i++) {
		if (g_CmMeshes[i].bodynum == bodynum && g_CmMeshes[i].ok) {
			return true;
		}
	}

	return false;
}

void customModelDumpHeadsTick(void);

void customModelShotTick(void)
{
	static const f32 turns[] = { 0.0f, 0.6f, 1.5707964f, 3.1415927f };
	const char *prefix = sysArgGetString("--custommodel-shot");
	bool preview = sysArgCheck("--custommodel-preview");
	s32 shotstart = preview ? 45 : CMSHOT_START;
	s32 shotgap = preview ? 12 : CMSHOT_GAP;
	struct player *player = g_Vars.currentplayer;
	s32 frame = g_Vars.lvframenum;
	s32 shot;

	customModelDumpHeadsTick();

	if ((!prefix && !preview) || !player || !player->prop) {
		return;
	}

	// Count from when the player has control (an intro cutscene plays first)
	if (g_CmShotStart < 0) {
		if (g_Vars.in_cutscene || frame < 30) {
			if (frame > 60 * 120) {
				sysLogPrintf(LOG_WARNING, "customModel: shot: still in a cutscene");
				exit(1);
			}
			return;
		}

		g_CmShotStart = frame;
	}

	frame = frame - g_CmShotStart + 30;

	if (frame < shotstart - 30) {
		return;
	}

	if (g_CmShotChr == NULL) {
		f32 best = 1e30f;
		s32 i;

		for (i = 0; i < g_NumChrSlots; i++) {
			struct chrdata *chr = &g_ChrSlots[i];

			if (chr->chrnum >= 0 && chr->prop && chr->prop != player->prop && chr->prop->type == PROPTYPE_CHR && chr->model && cmIsCustomBody(chr->bodynum)) {
				f32 dx = chr->prop->pos.x - player->prop->pos.x;
				f32 dz = chr->prop->pos.z - player->prop->pos.z;

				if (dx * dx + dz * dz < best) {
					best = dx * dx + dz * dz;
					g_CmShotChr = chr;
				}
			}
		}

		if (g_CmShotChr == NULL) {
			if (frame > shotstart + 200) {
				sysLogPrintf(LOG_WARNING, "customModel: shot: no chr with a custom body");
				exit(1);
			}
			return;
		}

		sysLogPrintf(LOG_NOTE, "customModel: shot: chr %d body 0x%02x scale %.5f (Jo %.5f)",
				g_CmShotChr->chrnum, g_CmShotChr->bodynum, g_CmShotChr->model->scale,
				g_HeadsAndBodies[BODY_DARK_COMBAT].scale * 0.10000001f);
	}

	shot = (frame - shotstart) / shotgap;

	if (prefix && shot >= (s32) ARRAYCOUNT(turns)) {
		sysLogPrintf(LOG_NOTE, "customModel: shot: done");
		exit(0);
	}

	{
		struct chrdata *chr = g_CmShotChr;
		struct coord look = player->cam_look;
		struct coord pos;
		f32 len = sqrtf(look.x * look.x + look.z * look.z);
		f32 face;

		if (len < 0.001f) {
			look.x = 0;
			look.z = 1;
			len = 1;
		}

		{
			// --custommodel-shot-dist: closer for heads
			f32 dist = (f32) sysArgGetInt("--custommodel-shot-dist", 230);
			pos.x = player->prop->pos.x + look.x / len * dist;
			pos.y = player->prop->pos.y;
			pos.z = player->prop->pos.z + look.z / len * dist;
		}

		face = atan2f(player->prop->pos.x - pos.x, player->prop->pos.z - pos.z);
		face += turns[!prefix || shot < 0 ? 0 : shot];

		if (face >= 6.2831855f) {
			face -= 6.2831855f;
		}

		chrStop(chr);
		chrMoveToCheckedPos(chr, &pos, player->prop->rooms, face);

		if (prefix && shot >= 0 && frame == shotstart + shot * shotgap + shotgap - 5) {
			char path[512];
			snprintf(path, sizeof(path), "%s-%d.bmp", prefix, shot);
			gfx_request_screenshot(path);
			sysLogPrintf(LOG_NOTE, "customModel: shot %s", path);

			if (sysArgCheck("--custommodel-hittest")) {
				// Run when the chr's matrices are fresh (customModelAfterMatrices)
				g_CmHitTestShot = shot;
			}
		}
	}
}

/* ------------------------------------------------------------- hit test */

// --custommodel-hittest (with --custommodel-shot): at each shot, a grid of
// shots from the camera at the chr, through the game's own tests: how many
// pass through a hit box (modelTestForHit), and how many of those count as
// a hit (func0f06bea0: the triangles under the hit box). Stock bodies hit
// nearly every time the box is hit.
static void cmHitTest(struct chrdata *chr, s32 shot)
{
	struct model *model = chr->model;
	Mtxf *root = modelGetRootMtx(model);
	f32 cx = root->m[3][0], cy = root->m[3][1], cz = root->m[3][2];
	s32 gx, gy;
	s32 boxes = 0, hits = 0, rays = 0;
	s32 parts[32] = { 0 };

	sysLogPrintf(LOG_NOTE, "customModel: hittest root (%.1f %.1f %.1f) scale %.3f mtx %p onscreen %d",
			cx, cy, cz, model->scale, model->matrices, (chr->prop->flags & PROPFLAG_ONTHISSCREENTHISTICK) != 0);

	for (gy = -19; gy <= 16; gy++) {
		for (gx = -7; gx <= 7; gx++) {
			struct coord pos = { 0, 0, 0 };
			struct coord dir = { cx + gx * 5.0f, cy + gy * 5.0f, cz };
			f32 len = sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
			struct modelnode *node = NULL;
			struct modelnode *node2 = NULL;
			struct modelnode *dlnode = NULL;
			struct hitthing thing;
			s32 hitpart = 0, mtxindex = 0;
			f32 dist;

			dir.x /= len;
			dir.y /= len;
			dir.z /= len;
			rays++;

			if (modelTestForHit(model, &pos, &dir, &node) <= 0) {
				continue;
			}

			boxes++;

			if (func0f06bea0(model, model->definition->rootnode, model->definition->rootnode, &pos, &dir,
						&thing.pos, &dist, &node2, &hitpart, &mtxindex, &dlnode)) {
				hits++;

				if (hitpart >= 0 && hitpart < 32) {
					parts[hitpart]++;
				}
			}
		}
	}

	sysLogPrintf(LOG_NOTE, "customModel: hittest shot %d body 0x%02x: %d rays, %d through a hit box, %d hits (%d%%)",
			shot, chr->bodynum, rays, boxes, hits, boxes ? hits * 100 / boxes : 0);
	{
		char line[256];
		s32 n = 0, i;

		for (i = 0; i < 32; i++) {
			if (parts[i]) {
				n += snprintf(line + n, sizeof(line) - n, " %d:%d", i, parts[i]);
			}
		}

		sysLogPrintf(LOG_NOTE, "customModel: hittest parts%s", n ? line : " none");
	}
}

void customModelAfterMatrices(struct chrdata *chr)
{
	if (g_CmHitTestShot >= 0 && chr == g_CmShotChr) {
		cmHitTest(chr, g_CmHitTestShot);
		g_CmHitTestShot = -1;
	}
}

/* ------------------------------------------------------------- head dump */

// --custommodel-dumpheads: for the Model Maker's head maker, writes each
// stock female head's textures to data/models/heads/head-XXXX/: the ROM's
// compressed data (tex-NNNN.bin, what a bank file replaces) and the decoded
// pixels (tex-NNNN.raw) with their layout in index.txt.
extern u8 EXT_SEG _texturesdataSegmentRomStart;

static const s32 g_CmDumpHeads[] = {
	HEAD_ANKA, HEAD_EILEEN_T, HEAD_EILEEN_H, HEAD_ALEX, HEAD_JULIANNE,
	HEAD_LAURA, HEAD_SECRETARY, HEAD_DARK_COMBAT, HEAD_DARK_FROCK,
	// MOD: heads to look at for the Gauntlet's roster (Griffey, Winner, the President, Jonathan)
	HEAD_GRIFFEY, HEAD_WINNER, HEAD_PRESIDENT, HEAD_JONATHAN,
};

static struct tex *cmFindTexByData(void *data)
{
	struct tex *cur = g_TexSharedPool.head;

	while (cur) {
		if ((void *) cur->data == data) {
			return cur;
		}
		if (!cur->next) {
			break;
		}
		cur = (struct tex *) PHYS_TO_K0(cur->next);
	}

	return NULL;
}

static void cmDumpHead(s32 headnum)
{
	struct modeldef *modeldef = modeldefLoadToNew(g_HeadsAndBodies[headnum].filenum);
	char dir[128], path[192];
	FILE *index;
	s32 i;

	if (!modeldef) {
		return;
	}

	fsCreateDir("models");
	fsCreateDir("models/heads");
	snprintf(dir, sizeof(dir), "models/heads/head-%04x", headnum);
	fsCreateDir(dir);
	snprintf(path, sizeof(path), "%s/index.txt", dir);
	index = fsFileOpenWrite(path);

	if (!index) {
		return;
	}

	fprintf(index, "# head 0x%04x file %d: tex <num> <w> <h> <gbifmt> <depth> <lutmode> <numcolours> <rawbytes> <binbytes>\n",
			headnum, g_HeadsAndBodies[headnum].filenum);

	for (i = 0; i < modeldef->numtexconfigs; i++) {
		struct textureconfig *cfg = &modeldef->texconfigs[i];
		struct tex *tex = cmFindTexByData(cfg->textureptr);
		s32 num, w, h, rawbytes, binbytes, ncol, rowbytes;
		FILE *f;

		if (!tex) {
			fprintf(index, "# config %d: not a pooled texture\n", i);
			continue;
		}

		num = tex->texturenum;
		w = tex->width;
		h = tex->height;
		ncol = tex->lutmodeindex ? tex->unk0a + 1 : 0;

		// Decoded bytes of the top image (rows padded as the decoder pads
		// them), then for paletted ones the palette
		if (tex->lutmodeindex) {
			rowbytes = tex->depth == G_IM_SIZ_4b ? ((w + 15) & ~15) / 2 : (w + 7) & ~7;
		} else if (tex->depth == G_IM_SIZ_32b) {
			rowbytes = ((w + 3) & ~3) * 4;
		} else if (tex->depth == G_IM_SIZ_16b) {
			rowbytes = ((w + 3) & ~3) * 2;
		} else if (tex->depth == G_IM_SIZ_8b) {
			rowbytes = (w + 7) & ~7;
		} else {
			rowbytes = ((w + 15) & ~15) / 2;
		}

		rawbytes = rowbytes * h;

		snprintf(path, sizeof(path), "%s/tex-%04x.raw", dir, num);
		f = fsFileOpenWrite(path);

		if (f) {
			fwrite(tex->data, 1, rawbytes, f);
			if (ncol) {
				// The palette follows the image and any LODs: find it after all
				// LOD images (sizes halve); write the whole tail to be safe
				s32 lodbytes = 0, lw = w, lh = h, l;
				for (l = 0; l < (tex->numlods ? tex->numlods : 1); l++) {
					s32 rb = tex->depth == G_IM_SIZ_4b ? ((lw + 15) & ~15) / 2 : (lw + 7) & ~7;
					lodbytes += (rb * lh + 7) & ~7;
					lw = (lw + 1) >> 1;
					lh = (lh + 1) >> 1;
				}
				fwrite(tex->data + lodbytes, 2, ncol, f);
			}
			fclose(f);
		}

		binbytes = g_Textures[num + 1].dataoffset - g_Textures[num].dataoffset;

		if (binbytes > 0 && binbytes <= 4096) {
			static u8 buf[4096 + 64] __attribute__((aligned(16)));
			u32 off = g_Textures[num].dataoffset;

			dmaExec(buf, (romptr_t) REF_SEG _texturesdataSegmentRomStart + (off & 0xfffffff8),
					((uintptr_t) binbytes + (off & 7) + 0x1f) >> 4 << 4);
			snprintf(path, sizeof(path), "%s/tex-%04x.bin", dir, num);
			f = fsFileOpenWrite(path);

			if (f) {
				fwrite(buf + (off & 7), 1, binbytes, f);
				fclose(f);
			}
		}

		fprintf(index, "tex %04x %d %d %d %d %d %d %d %d numlods %d\n", num, w, h, tex->gbiformat, tex->depth,
				tex->lutmodeindex, ncol, rawbytes, binbytes, tex->numlods);
	}

	fclose(index);

	snprintf(path, sizeof(path), "%s/head", dir);
	cmDumpAs(path, headnum, modeldef);

	sysLogPrintf(LOG_NOTE, "customModel: dumped head 0x%04x (%d textures)", headnum, modeldef->numtexconfigs);
}

void customModelDumpHeadsTick(void)
{
	static bool done = false;
	s32 i;

	if (done || !sysArgCheck("--custommodel-dumpheads") || g_Vars.lvframenum < 30) {
		return;
	}

	done = true;

	for (i = 0; i < (s32) ARRAYCOUNT(g_CmDumpHeads); i++) {
		cmDumpHead(g_CmDumpHeads[i]);
	}
}

/* -------------------------------------------------------------- skin tint */

// MOD: skin tint (ModelTest). A chr's body skin is tinted to match the skin
// of the head it wears: the skin triangles of the body are found by their
// colour (texture average times vertex colour), and the chr's own copy of
// the vertex colours under them is multiplied towards the head's skin. Only
// that chr changes; other chrs sharing the body keep theirs. --no-skintint
// turns it off.

#define CM_SKINCACHE 48

struct cmskinmodel {
	struct modeldef *modeldef;
	bool skinfound;
	bool hasmaskedtextures;
	f32 skin[3];                 // average skin colour, 0..1
	s32 numnodes;
	struct modelnode *nodes[CM_MAXJOINTS * 2];
	u8 *isskin[CM_MAXJOINTS * 2];   // per colour entry
	s32 numcols[CM_MAXJOINTS * 2];
};

static struct cmskinmodel g_CmSkinCache[CM_SKINCACHE];
static s32 g_CmSkinCacheNext = 0;

struct cmtexavg {
	void *data;
	f32 rgb[3];
	bool valid;
};

static struct cmtexavg g_CmTexAvg[256];
static s32 g_CmTexAvgCount = 0;

static void cmC5551(u16 v, f32 *rgb)
{
	rgb[0] = ((v >> 11) & 31) / 31.0f;
	rgb[1] = ((v >> 6) & 31) / 31.0f;
	rgb[2] = ((v >> 1) & 31) / 31.0f;
}

static bool cmIsSkin(const f32 *c);

static void cmAcc(const f32 *c, f32 *acc, s32 *n, f32 *sacc, s32 *sn)
{
	acc[0] += c[0]; acc[1] += c[1]; acc[2] += c[2];
	(*n)++;

	if (cmIsSkin(c)) {
		sacc[0] += c[0]; sacc[1] += c[1]; sacc[2] += c[2];
		(*sn)++;
	}
}

static void cmAccResult(f32 *rgb, f32 *acc, s32 n, f32 *sacc, s32 sn)
{
	// Mostly skin (a face, an arm): its skin texels; otherwise the average
	if (sn > 0 && sn * 4 >= n) {
		rgb[0] = sacc[0] / sn; rgb[1] = sacc[1] / sn; rgb[2] = sacc[2] / sn;
	} else if (n) {
		rgb[0] = acc[0] / n; rgb[1] = acc[1] / n; rgb[2] = acc[2] / n;
	}
}

static bool cmIsSkin(const f32 *c)
{
	f32 mx = c[0] > c[1] ? (c[0] > c[2] ? c[0] : c[2]) : (c[1] > c[2] ? c[1] : c[2]);
	f32 mn = c[0] < c[1] ? (c[0] < c[2] ? c[0] : c[2]) : (c[1] < c[2] ? c[1] : c[2]);
	f32 sat = mx > 0 ? (mx - mn) / mx : 0;

	// Skin: red leads, green sits well under red and nearer red than blue
	// does (khaki and olive cloth fail the last two)
	return c[0] >= c[1] && c[1] >= c[2] * 0.9f && c[0] > 0.22f && sat > 0.12f && sat < 0.70f
		&& (c[0] - c[1]) < 0.30f && (c[0] - c[2]) > 0.06f
		&& c[1] < c[0] * 0.87f && (c[0] - c[1]) > (c[0] - c[2]) * 0.35f;
}

/**
 * Average colour of the texture whose pixels start at data: a pooled game
 * texture, a custom model's texture, or the white texel. False if unknown.
 */
static bool cmTextureAverage(void *data, f32 *rgb)
{
	s32 i;
	struct tex *tex;
	struct cmtex *ct;

	for (i = 0; i < g_CmTexAvgCount; i++) {
		if (g_CmTexAvg[i].data == data) {
			rgb[0] = g_CmTexAvg[i].rgb[0];
			rgb[1] = g_CmTexAvg[i].rgb[1];
			rgb[2] = g_CmTexAvg[i].rgb[2];
			return g_CmTexAvg[i].valid;
		}
	}

	rgb[0] = rgb[1] = rgb[2] = 1.0f;

	if (data == g_CmWhiteTex) {
		goto store;
	}

	// A custom model's texture: RGBA16, big-endian
	ct = cmFindCustomTexture(data);
	if (ct) {
		f32 acc[3] = { 0, 0, 0 }, sacc[3] = { 0, 0, 0 };
		s32 n = 0, sn = 0, p;

		for (p = 0; p < ct->w * ct->h; p++) {
			u16 v = ((u8 *) ct->pixels)[p * 2] << 8 | ((u8 *) ct->pixels)[p * 2 + 1];
			f32 c[3];

			if (!(v & 1)) {
				continue;
			}

			cmC5551(v, c);
			cmAcc(c, acc, &n, sacc, &sn);
		}

		cmAccResult(rgb, acc, n, sacc, sn);
		goto store;
	}

	tex = cmFindTexByData(data);

	if (tex) {
		s32 w = tex->width, h = tex->height, x, y, n = 0, sn = 0;
		f32 acc[3] = { 0, 0, 0 }, sacc[3] = { 0, 0, 0 };
		u8 *px = tex->data;

		if (tex->lutmodeindex) {
			// Paletted: the palette follows the image and its LODs
			s32 lodbytes = 0, lw = w, lh = h, l;
			u16 *pal;

			for (l = 0; l < (tex->numlods ? tex->numlods : 1); l++) {
				s32 rb = tex->depth == G_IM_SIZ_4b ? ((lw + 15) & ~15) / 2 : (lw + 7) & ~7;
				lodbytes += (rb * lh + 7) & ~7;
				lw = (lw + 1) >> 1;
				lh = (lh + 1) >> 1;
			}

			pal = (u16 *) (px + lodbytes);

			for (y = 0; y < h; y++) {
				for (x = 0; x < w; x++) {
					s32 idx;
					f32 c[3];
					u16 v;

					if (tex->depth == G_IM_SIZ_4b) {
						u8 b = px[y * (((w + 15) & ~15) / 2) + x / 2];
						idx = (x & 1) ? (b & 15) : (b >> 4);
					} else {
						idx = px[y * ((w + 7) & ~7) + x];
					}

					v = ((u8 *) &pal[idx])[0] << 8 | ((u8 *) &pal[idx])[1];

					if (!(v & 1)) {
						continue;
					}

					cmC5551(v, c);
					cmAcc(c, acc, &n, sacc, &sn);
				}
			}
		} else if (tex->gbiformat == G_IM_FMT_RGBA && tex->depth == G_IM_SIZ_16b) {
			s32 stride = ((w + 3) & ~3) * 2;

			for (y = 0; y < h; y++) {
				for (x = 0; x < w; x++) {
					u16 v = px[y * stride + x * 2] << 8 | px[y * stride + x * 2 + 1];
					f32 c[3];

					if (!(v & 1)) {
						continue;
					}

					cmC5551(v, c);
					cmAcc(c, acc, &n, sacc, &sn);
				}
			}
		} else if (tex->gbiformat == G_IM_FMT_RGBA && tex->depth == G_IM_SIZ_32b) {
			s32 stride = ((w + 3) & ~3) * 4;

			for (y = 0; y < h; y++) {
				for (x = 0; x < w; x++) {
					u8 *p = &px[y * stride + x * 4];

					if (p[3] < 128) {
						continue;
					}

					{
						f32 c[3] = { p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f };
						cmAcc(c, acc, &n, sacc, &sn);
					}
				}
			}
		} else {
			// Grey formats: never skin
			rgb[0] = rgb[1] = rgb[2] = 0.5f;
			goto store;
		}

		cmAccResult(rgb, acc, n, sacc, sn);

		goto store;
	}

	if (g_CmTexAvgCount < (s32) ARRAYCOUNT(g_CmTexAvg)) {
		g_CmTexAvg[g_CmTexAvgCount].data = data;
		g_CmTexAvg[g_CmTexAvgCount].valid = false;
		g_CmTexAvgCount++;
	}

	return false;

store:
	if (g_CmTexAvgCount < (s32) ARRAYCOUNT(g_CmTexAvg)) {
		g_CmTexAvg[g_CmTexAvgCount].data = data;
		g_CmTexAvg[g_CmTexAvgCount].rgb[0] = rgb[0];
		g_CmTexAvg[g_CmTexAvgCount].rgb[1] = rgb[1];
		g_CmTexAvg[g_CmTexAvgCount].rgb[2] = rgb[2];
		g_CmTexAvg[g_CmTexAvgCount].valid = true;
		g_CmTexAvgCount++;
	}

	return true;
}

// These stock CI4 textures share a palette between exposed skin and
// clothing. The masks select only the skin shades in each ROM texture.
static const struct {
	s32 body;
	u16 texnum;
	u16 skinmask;
} g_CmSkinPalettes[] = {
	{ BODY_DARK_LEATHER, 0x0a82, (1 << 11) | (1 << 13) | (1 << 14) | (1 << 15) },
	{ BODY_DARK_LEATHER, 0x0a83, (1 << 11) | (1 << 13) | (1 << 14) | (1 << 15) },
	{ BODY_DARK_LEATHER, 0x0a84, (1 << 11) | (1 << 14) | (1 << 15) },
	{ BODY_DARK_LEATHER, 0x0a85, (1 << 13) | (1 << 14) | (1 << 15) },
	{ BODY_STEWARDESS, 0x0547, (1 << 3) | (1 << 8) | (1 << 9) }, // sleeve edges
	{ BODY_STEWARDESS, 0x0353, (1 << 0) | (1 << 3) }, // collar
	{ BODY_STEWARDESS, 0x054a, (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11) | (1 << 13) | (1 << 15) }, // shoe openings
	{ BODY_FEM_GUARD, 0x04a6, (1 << 9) | (1 << 12) | (1 << 14) },
	{ BODY_FEM_GUARD, 0x04ab, (1 << 10) | (1 << 13) },
	{ BODY_FEM_GUARD, 0x04ad, (1 << 9) | (1 << 13) },
	{ BODY_DD_GUARD, 0x0346, 0x7fdc },
	{ BODY_DD_GUARD, 0x0347, 0x7fec },
	{ BODY_DD_GUARD, 0x0348, 0xfff2 },
	{ BODY_DD_GUARD, 0x0349, 0xffd2 },
	{ BODY_DD_GUARD, 0x034a, 0xd750 },
	{ BODY_DD_GUARD, 0x034b, 0xd7a2 },
	{ BODY_DD_SECGUARD, 0x0346, 0x7fdc },
	{ BODY_DD_SECGUARD, 0x0347, 0x7fec },
	{ BODY_DD_SECGUARD, 0x0348, 0xfff2 },
	{ BODY_DD_SECGUARD, 0x0349, 0xffd2 },
	{ BODY_DD_SECGUARD, 0x034a, 0xd750 },
	{ BODY_DD_SECGUARD, 0x034b, 0xd7a2 },
};

static s32 cmSkinPaletteSlot(s32 bodynum, const struct tex *tex)
{
	s32 i;

	if (!tex || tex->srcmod || tex->lutmodeindex != (G_TT_RGBA16 >> G_MDSFT_TEXTLUT)
			|| tex->depth != G_IM_SIZ_4b || tex->unk0a != 15 || tex->hasloddata) {
		return -1;
	}

	for (i = 0; i < (s32) ARRAYCOUNT(g_CmSkinPalettes); i++) {
		if (g_CmSkinPalettes[i].body == bodynum && g_CmSkinPalettes[i].texnum == tex->texturenum) {
			return i;
		}
	}

	return -1;
}

/**
 * Walks one DL node's display list and marks the colour entries of its skin
 * triangles; adds their colour to acc.
 */
static void cmSkinScanDl(s32 palettebody, Gfx *gdl, Vtx *vertices, s32 numvertices, Col *cols, s32 numcols,
		u8 *isskin, f32 *acc, s32 *accn, bool *hasmaskedtextures)
{
	s32 slots[16];
	s32 colbase = 0;
	f32 texrgb[3] = { 1, 1, 1 };
	bool texknown = false;
	bool palettehand = false;
	s32 n, i;

	for (i = 0; i < 16; i++) {
		slots[i] = -1;
	}

	for (n = 0; n < 8192; n++, gdl++) {
		u8 cmd = (u8) (gdl->words.w0 >> 24);

		if (cmd == (u8) G_ENDDL) {
			break;
		}

		if (cmd == (u8) G_SETTIMG) {
			void *data = (void *) (uintptr_t) gdl->words.w1;
			struct cmtex *custom = cmFindCustomTexture(data);
			if (custom && custom->skinmask) {
				*hasmaskedtextures = true;
				texknown = false;
				palettehand = false;
				continue;
			}
			struct tex *tex = cmFindTexByData(data);
			s32 palette = palettebody < 0 ? -1 : cmSkinPaletteSlot(palettebody, tex);

			palettehand = palette >= 0 && tex->texturenum >= 0x0346 && tex->texturenum <= 0x034b;

			// These textures are tinted in their palettes. Exclude them from
			// vertex tinting so the same skin isn't tinted twice. Hand
			// textures still contribute to the body's reference skin tone.
			texknown = (palette < 0 || palettehand) && cmTextureAverage(data, texrgb);
		} else if (cmd == (u8) G_COL) {
			colbase = (s32) ((UNSEGADDR(gdl->words.w1) & 0xffffff) / sizeof(Col));
		} else if (cmd == (u8) G_VTX) {
			s32 start = (s32) ((UNSEGADDR(gdl->words.w1) & 0xffffff) / sizeof(Vtx));
			u32 b1 = gdl->bytes[GFX_W0_BYTE(1)];
			s32 count = (s32) (b1 >> 4) + 1;
			s32 v0 = (s32) (b1 & 0xf);
			s32 v;

			for (v = 0; v < count && v0 + v < 16; v++) {
				s32 vi = start + v;
				slots[v0 + v] = (vi >= 0 && vi < numvertices) ? colbase + vertices[vi].colour / 4 : -1;
			}
		} else if (cmd == (u8) G_TRI1 || cmd == (u8) G_TRI4) {
			s32 tris[4][3];
			s32 numtris, t;

			if (cmd == (u8) G_TRI1) {
				tris[0][0] = gdl->tri.tri.v[GFX_TRI_VTX(0)] / 10;
				tris[0][1] = gdl->tri.tri.v[GFX_TRI_VTX(1)] / 10;
				tris[0][2] = gdl->tri.tri.v[GFX_TRI_VTX(2)] / 10;
				numtris = 1;
			} else {
				tris[0][0] = gdl->tri4.x1; tris[0][1] = gdl->tri4.y1; tris[0][2] = gdl->tri4.z1;
				tris[1][0] = gdl->tri4.x2; tris[1][1] = gdl->tri4.y2; tris[1][2] = gdl->tri4.z2;
				tris[2][0] = gdl->tri4.x3; tris[2][1] = gdl->tri4.y3; tris[2][2] = gdl->tri4.z3;
				tris[3][0] = gdl->tri4.x4; tris[3][1] = gdl->tri4.y4; tris[3][2] = gdl->tri4.z4;
				numtris = 4;
			}

			for (t = 0; t < numtris; t++) {
				s32 e[3], k;
				f32 c[3] = { 0, 0, 0 };
				bool ok = true;

				if (cmd == (u8) G_TRI4 && !tris[t][0] && !tris[t][1] && !tris[t][2]) {
					continue;
				}

				for (k = 0; k < 3; k++) {
					s32 sl = tris[t][k];
					e[k] = (sl >= 0 && sl < 16) ? slots[sl] : -1;

					if (e[k] < 0 || e[k] >= numcols) {
						ok = false;
						break;
					}

					c[0] += cols[e[k]].r / 255.0f / 3;
					c[1] += cols[e[k]].g / 255.0f / 3;
					c[2] += cols[e[k]].b / 255.0f / 3;
				}

				if (!ok || !texknown) {
					continue;
				}

				c[0] *= texrgb[0];
				c[1] *= texrgb[1];
				c[2] *= texrgb[2];

				// Textured: the texture decides; untextured (white texel):
				// the vertex colour does
				if (cmIsSkin(texrgb[0] > 0.99f && texrgb[1] > 0.99f && texrgb[2] > 0.99f ? c : texrgb)) {
					if (!palettehand) {
						for (k = 0; k < 3; k++) {
							isskin[e[k]] = 1;
						}
					}

					acc[0] += c[0];
					acc[1] += c[1];
					acc[2] += c[2];
					(*accn)++;
				}
			}
		}
	}
}

static void cmSkinScanWalk(struct cmskinmodel *sm, struct modelnode *node, s32 depth, f32 *acc, s32 *accn, s32 palettebody)
{
	for (; node && depth < 64; node = node->next) {
		struct modelnode *child;

		// (MOD: perf - not hit-test-only lists: never drawn, no tint needed)
		if ((node->type & 0xff) == MODELNODETYPE_DL && sm->numnodes < (s32) ARRAYCOUNT(sm->nodes)
				&& customModelDlKind(node) != CM_DL_HITONLY) {
			struct modelrodata_dl *ro = &node->rodata->dl;
			Gfx *gdls[2] = { ro->opagdl, ro->xlugdl };
			s32 numcols = ro->numcolours;
			Col *cols = (Col *) (((uintptr_t) (ro->vertices + ro->numvertices) + 7) & ~7);
			u8 *isskin;
			s32 g;

			// Colour entries: the larger of numcolours and what the lists load
			for (g = 0; g < 2; g++) {
				if (gdls[g]) {
					Gfx *gdl = ((uintptr_t) gdls[g] & 1)
						? (Gfx *) ((uintptr_t) ro->colours + ((uintptr_t) UNSEGADDR(gdls[g]) & 0xffffff))
						: gdls[g];
					s32 n;

					for (n = 0; n < 8192; n++, gdl++) {
						u8 cmd = (u8) (gdl->words.w0 >> 24);

						if (cmd == (u8) G_ENDDL) {
							break;
						}

						if (cmd == (u8) G_COL) {
							s32 base = (s32) ((UNSEGADDR(gdl->words.w1) & 0xffffff) / sizeof(Col));
							s32 count = (s32) ((gdl->words.w0 & 0xffff) / sizeof(Col));

							if (base + count > numcols) {
								numcols = base + count;
							}
						}
					}
				}
			}

			if (ro->vertices && (gdls[0] || gdls[1]) && numcols > 0) {
				isskin = mempAlloc(ALIGN16(numcols), MEMPOOL_STAGE);

				if (isskin) {
					memset(isskin, 0, numcols);

					for (g = 0; g < 2; g++) {
						if (gdls[g]) {
							Gfx *gdl = ((uintptr_t) gdls[g] & 1)
								? (Gfx *) ((uintptr_t) ro->colours + ((uintptr_t) UNSEGADDR(gdls[g]) & 0xffffff))
								: gdls[g];
							cmSkinScanDl(ro->xlugdl ? -1 : palettebody, gdl, ro->vertices, ro->numvertices,
									cols, numcols, isskin, acc, accn, &sm->hasmaskedtextures);
						}
					}

					sm->nodes[sm->numnodes] = node;
					sm->isskin[sm->numnodes] = isskin;
					sm->numcols[sm->numnodes] = numcols;
					sm->numnodes++;
				}
			}
		}

		child = cmNodeChild(node, false);

		if (child) {
			cmSkinScanWalk(sm, child, depth + 1, acc, accn, palettebody);
		}
	}
}

static struct cmskinmodel *cmSkinOf(struct modeldef *modeldef, s32 palettebody)
{
	struct cmskinmodel *sm;
	f32 acc[3] = { 0, 0, 0 };
	s32 accn = 0;
	s32 i;

	for (i = 0; i < CM_SKINCACHE; i++) {
		if (g_CmSkinCache[i].modeldef == modeldef) {
			return &g_CmSkinCache[i];
		}
	}

	sm = &g_CmSkinCache[g_CmSkinCacheNext];
	g_CmSkinCacheNext = (g_CmSkinCacheNext + 1) % CM_SKINCACHE;
	memset(sm, 0, sizeof(*sm));
	sm->modeldef = modeldef;

	cmSkinScanWalk(sm, modeldef->rootnode, 0, acc, &accn, palettebody);

	if (accn > 0) {
		sm->skinfound = true;
		sm->skin[0] = acc[0] / accn;
		sm->skin[1] = acc[1] / accn;
		sm->skin[2] = acc[2] / accn;
	}

	return sm;
}

struct cmtintedtexture {
	const void *source;
	u32 tint;
	struct cmtintedtexture *next;
	u8 pixels[];
};

static struct cmtintedtexture *g_CmTintedTextures;

void customModelStageReset(void)
{
	fitInitRows();
	// Modeldefs and pooled textures are freed with the stage, and their
	// addresses come round again
	memset(g_CmSkinCache, 0, sizeof(g_CmSkinCache));
	g_CmSkinCacheNext = 0;
	g_CmTexAvgCount = 0;

	while (g_CmTintedTextures) {
		struct cmtintedtexture *texture = g_CmTintedTextures;
		g_CmTintedTextures = texture->next;
		videoFreeCachedTexture(texture->pixels);
		free(texture);
	}
}

static u8 *cmTintMaskedTexture(const struct cmtex *tex, const f32 *ratio)
{
	u32 tint = 0;
	f32 quantized[3];
	s32 ch, i;
	size_t bytes = (size_t) tex->w * tex->h * sizeof(u16);
	struct cmtintedtexture *entry;

	for (ch = 0; ch < 3; ch++) {
		u32 value = (u32) (ratio[ch] * 64 + .5f);
		tint = (tint << 8) | value;
		quantized[ch] = value / 64.0f;
	}
	for (entry = g_CmTintedTextures; entry; entry = entry->next) {
		if (entry->source == tex && entry->tint == tint) {
			return entry->pixels;
		}
	}

	// Share each atlas/tone pair across NPCs and keep its pointer stable until
	// stage reset. The display lists and renderer both refer to this address.
	entry = malloc(sizeof(*entry) + bytes + 16);
	if (!entry) {
		return NULL;
	}
	entry->source = tex;
	entry->tint = tint;
	memcpy(entry->pixels, tex->pixels, bytes + 16);
	for (i = 0; i < tex->w * tex->h; i++) {
		f32 skin = tex->skinmask[i] / 255.0f;
		if (skin > 0) {
			u16 original = entry->pixels[i * 2] << 8 | entry->pixels[i * 2 + 1];
			u16 color = original & 1;
			for (ch = 0; ch < 3; ch++) {
				s32 shift = 11 - ch * 5;
				f32 value = ((original >> shift) & 31) * (1 + skin * (quantized[ch] - 1));
				color |= (value >= 31 ? 31 : (u16) (value + .5f)) << shift;
			}
			entry->pixels[i * 2] = color >> 8;
			entry->pixels[i * 2 + 1] = color & 0xff;
		}
	}
	entry->next = g_CmTintedTextures;
	g_CmTintedTextures = entry;
	return entry->pixels;
}

static u8 *cmTintSkinPalette(const struct tex *tex, u16 mask, const f32 *ratio)
{
	s32 bytes = 0, w = tex->width, h = tex->height, lod, i;
	u8 *copy, *palette;

	// Indexed images and their mip levels precede the shared RGBA5551 palette.
	for (lod = 0; lod < (tex->numlods ? tex->numlods : 1); lod++) {
		s32 stride = ((w + 15) & ~15) / 2;
		bytes += ALIGN8(stride * h);
		w = (w + 1) >> 1;
		h = (h + 1) >> 1;
	}

	copy = mempAlloc(ALIGN16(bytes + 32), MEMPOOL_STAGE);
	if (!copy) {
		return NULL;
	}

	memcpy(copy, tex->data, bytes + 32);
	palette = copy + bytes;

	for (i = 0; i < 16; i++) {
		if (mask & (1 << i)) {
			u16 original = (palette[i * 2] << 8) | palette[i * 2 + 1];
			u16 tinted = original & 1;
			s32 channel;

			for (channel = 0; channel < 3; channel++) {
				s32 shift = 11 - channel * 5;
				f32 value = ((original >> shift) & 31) * ratio[channel];
				tinted |= (value >= 31 ? 31 : (u16) (value + 0.5f)) << shift;
			}

			palette[i * 2] = tinted >> 8;
			palette[i * 2 + 1] = tinted & 0xff;
		}
	}

	return copy;
}

// Stock fitted uniforms share hand and neck atlases. Isolate the skin
// palette entries, including highlights that are nearly neutral. Never
// infer exposed skin from the colour of a uniform (e.g. brown FBI suits).
static u8 *cmFitSkinTexture(const struct tex *tex, const f32 *target)
{
    if (!tex || tex->srcmod || tex->hasloddata
            || tex->lutmodeindex != (G_TT_RGBA16 >> G_MDSFT_TEXTLUT)) return NULL;

    static const f32 neck[] = {.64f, .50f, .43f};
    static const f32 hand[] = {.57f, .46f, .38f};
    static const f32 forearm[] = {.73f, .65f, .58f};
    static const f32 trooper[] = {.75f, .57f, .50f};
    static const f32 g5[] = {.87f, .58f, .45f};
    const f32 *base = neck;
    u16 mask = 0xffff;
    bool indexed8 = false;
    switch (tex->texturenum) {
    case 0x346: case 0x347: case 0x348: case 0x349: case 0x34a: case 0x34b: {
        int slot = cmSkinPaletteSlot(BODY_DD_GUARD, tex);
        if (slot < 0) return NULL;
        mask = g_CmSkinPalettes[slot].skinmask;
        base = hand;
        break;
    }
    case 0x513: mask = 0xfffe; base = hand; break;
    case 0x35e: base = forearm; break;
    case 0x519: mask = 0x0150; base = trooper; break; // exposed edge below the sleeve
    case 0x51a: base = trooper; break;
    case 0x307: base = g5; break;
    case 0x429: case 0x42e: case 0x52f: break;
    case 0x342: case 0x4ce: mask = 0xe000; break;
    case 0x35f: mask = 0x5650; break;
    case 0x360: mask = 0x0156; break;
    case 0x4c5: mask = 0x3fc0; break;
    case 0x4f5: mask = 0x3fff; break;
    case 0x5c9: mask = 0x0320; break;
    case 0x42d: case 0x4b8: case 0x4f7: case 0x50a: case 0x53f:
        indexed8 = true;
        break;
    default: return NULL;
    }
    if (tex->depth != (indexed8 ? G_IM_SIZ_8b : G_IM_SIZ_4b)) return NULL;

    u32 tint = 0;
    for (int c = 0; c < 3; c++) tint = (tint << 8) | (u32)(target[c]*255 + .5f);
    for (struct cmtintedtexture *e = g_CmTintedTextures; e; e = e->next)
        if (e->source == tex->data && e->tint == tint) return e->pixels;

    int bytes = 0, w = tex->width, h = tex->height;
    for (int lod = 0; lod < (tex->numlods ? tex->numlods : 1); lod++) {
        int stride = indexed8 ? ALIGN8(w) : ALIGN16(w)/2;
        bytes += ALIGN8(stride*h);
        w = (w+1)/2;
        h = (h+1)/2;
    }
    int count = tex->unk0a + 1;
    struct cmtintedtexture *entry = calloc(1, sizeof(*entry) + bytes + 2*count + 16);
    if (!entry) return NULL;
    entry->source = tex->data;
    entry->tint = tint;
    memcpy(entry->pixels, tex->data, bytes + 2*count);
    for (int i = 0; i < count; i++) {
        u8 *p = entry->pixels + bytes + 2*i;
        u16 old = p[0] << 8 | p[1], result = old & 1;
        if (indexed8) {
            // Mixed collar textures also contain neutral shirt and tie shades.
            int r = old >> 11, g = (old >> 6) & 31, b = (old >> 1) & 31;
            if (r <= g || g < b || r-b < 2) continue;
        } else if (i >= 16 || !(mask & (1u << i))) continue;
        for (int c = 0; c < 3; c++) {
            int shift = 11 - 5*c;
            float value = ((old >> shift) & 31) * target[c] / base[c];
            result |= (u16)fminf(31, value + .5f) << shift;
        }
        p[0] = result >> 8;
        p[1] = result;
    }
    entry->next = g_CmTintedTextures;
    g_CmTintedTextures = entry;
    return entry->pixels;
}

static void cmTintSkinTextures(struct model *model, s32 bodynum, bool haspalettes,
		const struct cmskinmodel *body, const f32 *ratio, const f32 *maskedratio, const f32 *fitTone)
{
	u8 *textures[ARRAYCOUNT(g_CmSkinPalettes)] = { 0 };
	s32 i;

	for (i = 0; i < body->numnodes; i++) {
		struct modelnode *node = body->nodes[i];
		union modelrwdata *rw = modelGetNodeRwData(model, node);
		Gfx *list, *copy = NULL;
		s32 count, n;

		if (!rw || !rw->dl.gdl || node->rodata->dl.xlugdl) {
			continue;
		}

		list = rw->dl.gdl;
		if ((uintptr_t) list & 1) {
			list = (Gfx *) ((uintptr_t) node->rodata->dl.colours + ((uintptr_t) UNSEGADDR(list) & 0xffffff));
		}

		for (count = 0; count < 8192; count++) {
			u8 op = list[count].words.w0 >> 24;
			if (op == (u8) G_ENDDL || op == (u8) G_DL) {
				break;
			}
		}

		if (count == 8192 || (u8) (list[count].words.w0 >> 24) != (u8) G_ENDDL) {
			continue;
		}

		for (n = 0; n < count; n++) {
			void *data;
			u8 *pixels;
			struct tex *tex;
			struct cmtex *custom;
			s32 slot;

			if ((u8) (list[n].words.w0 >> 24) != G_SETTIMG) {
				continue;
			}

			data = (void *) (uintptr_t) list[n].words.w1;
			custom = body->hasmaskedtextures ? cmFindCustomTexture(data) : NULL;
			if (custom && custom->skinmask) {
				pixels = cmTintMaskedTexture(custom, maskedratio);
			} else if (fitTone) {
                pixels = cmFitSkinTexture(cmFindTexByData(data), fitTone);
            } else if (haspalettes) {
				tex = cmFindTexByData(data);
				slot = cmSkinPaletteSlot(bodynum, tex);
				if (slot < 0) {
					continue;
				}
				if (!textures[slot]) {
					textures[slot] = cmTintSkinPalette(tex, g_CmSkinPalettes[slot].skinmask, ratio);
					if (textures[slot] && sysArgCheck("--custommodel-dump")) {
						sysLogPrintf(LOG_NOTE, "customModel: skin palette body %d texture %04x", bodynum, tex->texturenum);
					}
				}
				pixels = textures[slot];
			} else {
				continue;
			}
			if (!pixels) {
				continue;
			}

			if (!copy) {
				size_t bytes = (count + 1) * sizeof(*copy);
				copy = mempAlloc(ALIGN16(bytes), MEMPOOL_STAGE);
				if (!copy) {
					break;
				}
				memcpy(copy, list, bytes);
			}

			copy[n].words.w1 = osVirtualToPhysical(pixels);
		}

		// The individual display list also keeps the stock distance batcher
		// from replacing these texture pointers with the originals.
		if (copy) {
			rw->dl.gdl = copy;
		}
	}
}

void customModelTintSkin(struct model *model, s32 bodynum, s32 headnum, struct modeldef *bodydef, struct modeldef *headdef)
{
	struct cmskinmodel *body, *head;
	f32 ratio[3], maskedratio[3], target[3];
	static const f32 bakedskin[3] = { .80f * .74f, .60f * .74f, .47f * .74f };
	s32 i, k;
	int slot = bodynum - GUARD_FIT_FIRST;
    bool fitted = guardFitBase(bodynum) != bodynum;

	bodynum = guardFitBase(bodynum);
	bool hasPalettes = bodynum == BODY_DARK_LEATHER || bodynum == BODY_STEWARDESS
		|| bodynum == BODY_FEM_GUARD || bodynum == BODY_DD_GUARD || bodynum == BODY_DD_SECGUARD;

	if (!model || !bodydef || !headdef || sysArgCheck("--no-skintint")) {
		return;
	}

	// Both scans use the same rotating cache. Copy the head tone before
	// looking up the body, since the next lookup can evict the previous row.
	if (!modHeadsSkinTone(headnum, target)) {
		head = cmSkinOf(headdef, -1);
		if (!head->skinfound) return;
		memcpy(target, head->skin, sizeof(target));
	}

	body = cmSkinOf(bodydef, hasPalettes ? bodynum : -1);
	if (!fitted && !body->skinfound && !body->hasmaskedtextures) return;

	if (fitted) {

        // Keep necklines, exposed limbs and hosiery local
        // to this actor even when two guards share their model definition.
        int rgb = 0;
        for (k=0; k<3; k++) rgb = (rgb<<5) | (int)lroundf(fminf(1,fmaxf(0,target[k]))*31);
        for (i=0; i<body->numnodes; i++) {
            struct modelnode *node = body->nodes[i];
            union modelrwdata *rw = modelGetNodeRwData(model,node);
            int n = node->rodata->dl.numvertices;
            if (!rw || !rw->dl.vertices) continue;
            Vtx *src = rw->dl.vertices;
            for (int j=0; j<n; j++) {
                // The shader decides which areas are exposed. Never change
                // the colour data or UVs on an untagged vertex.
                if (src[j].flags < 128 || src[j].flags >= 224 || (src[j].flags & 31) != slot
                        || src[j].t < -29100 || src[j].t > -28500) continue;
                if (src == node->rodata->dl.vertices) {
                    Vtx *copy = mempAlloc(ALIGN16(n*sizeof(Vtx)), MEMPOOL_STAGE);
                    if (!copy) return;
                    memcpy(copy,src,n*sizeof(Vtx));
                    rw->dl.vertices = src = copy;
                }
                src[j].s = rgb;
            }
        }
        return;
    }

    for (k = 0; k < 3; k++) {
        ratio[k] = target[k] / (body->skin[k] > 0.02f ? body->skin[k] : 0.02f);
		ratio[k] = ratio[k] < 0.45f ? 0.45f : ratio[k] > 2.2f ? 2.2f : ratio[k];
		maskedratio[k] = target[k] / bakedskin[k];
		// Masked textures have a known bake reference. Use the full target
		// range instead of applying the stock palette's safety limits.
		maskedratio[k] = maskedratio[k] < 0.0f ? 0.0f : maskedratio[k] > 3.0f ? 3.0f : maskedratio[k];
	}

	if (!body->hasmaskedtextures && fabsf(ratio[0] - 1) < 0.04f
			&& fabsf(ratio[1] - 1) < 0.04f && fabsf(ratio[2] - 1) < 0.04f) {
		return;
	}

	if (hasPalettes || body->hasmaskedtextures) {
		cmTintSkinTextures(model, bodynum, hasPalettes, body, ratio, maskedratio, NULL);
	}

	for (i = 0; i < body->numnodes; i++) {
		struct modelnode *node = body->nodes[i];
		union modelrwdata *rwdata = modelGetNodeRwData(model, node);
		s32 n = body->numcols[i];
		Col *src, *dst;
		s32 e;
		bool any = false;

		for (e = 0; e < n; e++) {
			if (body->isskin[i][e]) {
				any = true;
				break;
			}
		}

		if (!any || !rwdata || !rwdata->dl.colours) {
			continue;
		}

		src = rwdata->dl.colours;
		dst = mempAlloc(ALIGN16(n * sizeof(Col)), MEMPOOL_STAGE);

		if (!dst) {
			return;
		}

		memcpy(dst, src, n * sizeof(Col));

		for (e = 0; e < n; e++) {
			if (body->isskin[i][e]) {
				f32 r = dst[e].r * ratio[0], g = dst[e].g * ratio[1], b = dst[e].b * ratio[2];
				dst[e].r = r > 255 ? 255 : (u8) r;
				dst[e].g = g > 255 ? 255 : (u8) g;
				dst[e].b = b > 255 ? 255 : (u8) b;
			}
		}

		rwdata->dl.colours = dst;
	}

	{
		static s32 logged = 0;

		if (logged++ < 12) {
			const f32 *reference = body->hasmaskedtextures ? bakedskin : body->skin;
			sysLogPrintf(LOG_NOTE, "customModel: %sskin tint body %d (%.2f %.2f %.2f) to head %d (%.2f %.2f %.2f)",
					body->hasmaskedtextures ? "masked " : "", bodynum,
					reference[0], reference[1], reference[2], headnum, target[0], target[1], target[2]);
		}
	}
}
