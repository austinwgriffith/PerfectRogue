#include <ultra64.h>
#include "constants.h"
#include "prcompat.h"
#include "bss.h"
#include "data.h"
#include "game/modheads.h"
#include "game/modoptions.h"
#include "game/mplayer/mplayer.h"
#include <string.h>
#include "game/modcustommodel.h"
#include "game/body.h"
#ifndef PLATFORM_N64
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs.h"
#include "system.h"
#endif
#include "types.h"

/**
 * Perfect Random's head bank - see modheads.h. Loaded once, the first time
 * anything asks; modHeadsReload() reads heads.txt again.
 */

struct modhead {
	s16 base;
	bool hasSkinTone;
	f32 skinTone[3];
	s16 neckOffset;
	s16 neckDepth;
	char name[24];
	char label[40];
};

static struct modhead g_ModHeads[MODHEADS_MAX];
static s32 g_ModHeadsCount = -1;
static s32 g_ModHeadsActive;
// A nonnegative value maps a bank slot to its shipped texture-file prefix.
static s32 g_ModHeadsBuiltin[MODHEADS_MAX];
static s32 g_ModHeadsLoadingSlot = -1;
static s32 g_ModHeadsTexHit[MODHEADS_MAX];
static s32 g_ModHeadsTexMiss[MODHEADS_MAX];
s32 g_ModHeadsOnly = 0;

static bool modHeadsBaseIsUsable(s32 base)
{
	return base > 0 && base < 151
		&& g_HeadsAndBodies[base].filenum != 0
		&& !g_HeadsAndBodies[base].ismale;
}

char g_ModHeadChoices[2][MODHEADS_CHOICE_SIZE];

static s32 modHeadsStockCount(bool female)
{
	return female ? modRandomStockFemaleHeadCount() : mpGetMaleHeadCount();
}

// Fill one catalogue in stock, bank, then mod order. The same list serves
// the preview and the mission picker.
static s32 modHeadsCatalogue(bool female, s32 heads[MODHEADS_CHOICE_SIZE])
{
	const s32 stock = modHeadsStockCount(female);
	s32 count = stock;

	for (s32 i = 0; i < stock; i++) {
		heads[i] = female ? modRandomStockFemaleHeadAt(i) : mpGetMaleHeadId(i);
	}

	modHeadsEnsureRows();
	for (s32 slot = 0; slot < MODHEADS_MAX; slot++) {
		if (modHeadsSlotActive(slot)) {
			const s32 head = modHeadsHeadnum(slot);
			if (g_HeadsAndBodies[head].ismale != female) heads[count++] = head;
		}
	}

	const s32 modCount = customModelModHeadCount();
	for (s32 i = 0; i < modCount; i++) {
		const s32 head = customModelModHeadAt(i);
		if (head >= 0 && head < NUM_HEADSANDBODIES && g_HeadsAndBodies[head].ismale != female) heads[count++] = head;
	}

	return count;
}

s32 modHeadsChoiceCount(bool female)
{
	s32 heads[MODHEADS_CHOICE_SIZE];
	return modHeadsCatalogue(female, heads);
}

s32 modHeadsChoiceAt(bool female, s32 index)
{
	s32 heads[MODHEADS_CHOICE_SIZE];
	const s32 count = modHeadsCatalogue(female, heads);
	return index >= 0 && index < count ? heads[index] : -1;
}

static bool modHeadsChoiceEnabledAt(bool female, s32 head, bool hasCustom)
{
	const char setting = g_ModHeadChoices[female][head];
	if (setting == '0' || setting == '1') return setting == '1';
	if (g_ModHeadsOnly && female && hasCustom) {
		for (s32 i = 0; i < modHeadsStockCount(female); i++) {
			if (head == modRandomStockFemaleHeadAt(i)) return false;
		}
	}
	return true;
}

bool modHeadsChoiceEnabled(bool female, s32 head)
{
	return head >= 0 && head < MODHEADS_CHOICE_SIZE - 1
		&& modHeadsChoiceEnabledAt(female, head, modHeadsChoiceCount(female) > modHeadsStockCount(female));
}

static s32 modHeadsEnabledList(bool female, s32 heads[MODHEADS_CHOICE_SIZE])
{
	const s32 count = modHeadsCatalogue(female, heads);
	const bool hasCustom = count > modHeadsStockCount(female);
	s32 enabled = 0;
	for (s32 i = 0; i < count; i++) {
		if (modHeadsChoiceEnabledAt(female, heads[i], hasCustom)) heads[enabled++] = heads[i];
	}
	return enabled;
}

bool modHeadsSetChoice(bool female, s32 head, bool enabled)
{
	if (head < 0 || head >= MODHEADS_CHOICE_SIZE - 1 || modHeadsChoiceEnabled(female, head) == enabled) return false;

	s32 heads[MODHEADS_CHOICE_SIZE];
	if (!enabled && modHeadsEnabledList(female, heads) <= 1) return false;

	char *choices = g_ModHeadChoices[female];
	// Fill gaps with the default marker so the settings stay a single string.
	const size_t length = strlen(choices);
	if (length <= head) {
		memset(choices + length, '-', head + 1 - length);
		choices[head + 1] = '\0';
	}
	choices[head] = enabled ? '1' : '0';
	return true;
}

s32 modHeadsConfiguredCount(bool female)
{
	if (!g_ModHeadChoices[female][0]) return 0;
	s32 heads[MODHEADS_CHOICE_SIZE];
	return modHeadsEnabledList(female, heads);
}

s32 modHeadsChooseConfigured(bool female, u32 roll)
{
	if (!g_ModHeadChoices[female][0]) return -1;
	s32 heads[MODHEADS_CHOICE_SIZE];
	const s32 count = modHeadsEnabledList(female, heads);
	return count > 0 ? heads[roll % count] : -1;
}

void modHeadsLoad(void)
{
#ifndef PLATFORM_N64
	u32 size = 0;
	char *text;
	char *line;
	s32 lineno = 0;
#endif

	if (g_ModHeadsCount >= 0) {
		return;
	}

#ifndef PLATFORM_N64
	// The config is registered before the exe's folder is known, and "$E"
	// then stays unexpanded: ask again later rather than keep an empty bank
	if (fsFullPath(MODHEADS_DIR "/heads.txt")[0] == '$') {
		return;
	}
#endif

	g_ModHeadsCount = 0;
	g_ModHeadsActive = 0;
	memset(g_ModHeads, 0, sizeof(g_ModHeads));
	for (s32 i = 0; i < MODHEADS_MAX; i++) g_ModHeadsBuiltin[i] = -1;

#ifndef PLATFORM_N64
	text = fsFileLoadPadded(MODHEADS_DIR "/heads.txt", &size, 1);

	if (!text) {
		sysLogPrintf(LOG_NOTE, "modheads: no custom head bank at %s/heads.txt", MODHEADS_DIR);
		goto builtin_heads;
	}

	line = text;

	while (line && *line && g_ModHeadsCount < MODHEADS_MAX) {
		char *next = strpbrk(line, "\r\n");
		char name[64];
		s32 base;

		if (next) {
			*next++ = '\0';
		}

		lineno++;

		while (*line == ' ' || *line == '\t') {
			line++;
		}

		if (*line && *line != '#') {
			name[0] = '\0';

			if (line[0] == '-' && (line[1] == '\0' || line[1] == ' ' || line[1] == '\t')) {
				memset(&g_ModHeads[g_ModHeadsCount++], 0, sizeof(g_ModHeads[0]));
			} else if (sscanf(line, "%i %63[^\r\n]", &base, name) == 2 && modHeadsBaseIsUsable(base)) {
				struct modhead *head = &g_ModHeads[g_ModHeadsCount];
				const char *label = name;

				head->base = base;
				head->hasSkinTone = false;
				head->neckOffset = 0;
				head->neckDepth = 0;
				while (*label) {
					const char *end;
					if (strncmp(label, "skin=", 5) == 0
							&& strspn(label + 5, "0123456789abcdefABCDEF") == 6
							&& (label[11] == ' ' || label[11] == '\t')) {
						unsigned long rgb = strtoul(label + 5, NULL, 16);
						end = label + 11;
						head->skinTone[0] = ((rgb >> 16) & 255) / 255.0f;
						head->skinTone[1] = ((rgb >> 8) & 255) / 255.0f;
						head->skinTone[2] = (rgb & 255) / 255.0f;
						head->hasSkinTone = true;
					} else if (strncmp(label, "fit=", 4) == 0) {
						char *tail;
						long fit = strtol(label + 4, &tail, 10);
						long depth = 0;
						if (tail == label + 4 || fit < -100 || fit > 100) {
							break;
						}
						if (*tail == ',') {
							const char *value = tail + 1;
							depth = strtol(value, &tail, 10);
							if (tail == value || depth < -100 || depth > 100) break;
						}
						if (*tail != ' ' && *tail != '\t') break;
						head->neckOffset = fit;
						head->neckDepth = depth;
						end = tail;
					} else {
						break;
					}
					label = end + strspn(end, " \t");
				}
				snprintf(head->name, sizeof(head->name), "%.23s", label);
				snprintf(head->label, sizeof(head->label), "%.23s: Full Dress", label);
				g_ModHeadsCount++;
				g_ModHeadsActive++;
			} else {
				// A bad line still takes its slot, so the slots after it keep
				// their texture files; it is a copy of Anka until fixed
				struct modhead *head = &g_ModHeads[g_ModHeadsCount];

				sysLogPrintf(LOG_WARNING, "modheads: heads.txt line %d is not \"<female head number> <name>\": %s", lineno, line);
				head->base = HEAD_ANKA;
				head->hasSkinTone = false;
				head->neckOffset = 0;
				head->neckDepth = 0;
				snprintf(head->name, sizeof(head->name), "Head %d", g_ModHeadsCount);
				snprintf(head->label, sizeof(head->label), "%s: Full Dress", head->name);
				g_ModHeadsCount++;
				g_ModHeadsActive++;
			}
		}

		line = next;
	}

	sysMemFree(text);

builtin_heads:
	{
		static const struct {
			const char *name;
			s16 base, prefix, vertical, depth;
		} builtin[] = {
			{ "Rowan", 0x20, 11, 0, 0 },
			{ "Imani", 0x47, 12, -43, -24 },
			{ "Mira",  0x24, 13, 0, 0 },
		};
		const s32 customslots = g_ModHeadsCount;
		for (s32 i = 0; i < ARRAYCOUNT(builtin); i++) {
			bool present = false;
			char path[256];
			s32 slot = MODHEADS_MAX - ARRAYCOUNT(builtin) + i;
			for (s32 j = 0; j < customslots; j++) {
				if (g_ModHeads[j].base && strcmp(g_ModHeads[j].name, builtin[i].name) == 0) {
					present = true;
					break;
				}
			}
			if (present) continue;
			// Reserve existing custom slots, including deliberately empty ones.
			if (slot < customslots || g_ModHeads[slot].base) {
				for (slot = customslots; slot < MODHEADS_MAX && g_ModHeads[slot].base; slot++);
			}
			if (slot >= MODHEADS_MAX) {
				sysLogPrintf(LOG_WARNING, "modheads: no free slot for built-in %s", builtin[i].name);
				continue;
			}
			// Do not add an invisible entry when the optional game data is missing.
			snprintf(path, sizeof(path), MODHEADS_BUILTIN_DIR "/%02d_%04x.bin", builtin[i].prefix,
					builtin[i].prefix == 12 ? 0x0d3f : builtin[i].prefix == 13 ? 0x05ec : 0x05a9);
			if (fsFileSize(path) <= 0) continue;
			memset(&g_ModHeads[slot], 0, sizeof(g_ModHeads[slot]));
			g_ModHeads[slot].base = builtin[i].base;
			g_ModHeads[slot].neckOffset = builtin[i].vertical;
			g_ModHeads[slot].neckDepth = builtin[i].depth;
			snprintf(g_ModHeads[slot].name, sizeof(g_ModHeads[slot].name), "%s", builtin[i].name);
			snprintf(g_ModHeads[slot].label, sizeof(g_ModHeads[slot].label), "%s: Full Dress", builtin[i].name);
			g_ModHeadsBuiltin[slot] = builtin[i].prefix;
			if (g_ModHeadsCount <= slot) g_ModHeadsCount = slot + 1;
			g_ModHeadsActive++;
		}
	}
	sysLogPrintf(LOG_NOTE, "modheads: %d head(s) in the bank", g_ModHeadsActive);
#endif
}

void modHeadsReload(void)
{
	s32 i;

	for (i = 0; i < MODHEADS_MAX; i++) {
		g_HeadsAndBodies[MODHEADS_FIRST + i].filenum = 0;
		g_HeadsAndBodies[MODHEADS_FIRST + i].modeldef = NULL;
	}

	g_ModHeadsCount = -1;
	modHeadsLoad();
}

s32 modHeadsCount(void)
{
	modHeadsLoad();

	return g_ModHeadsActive;
}

bool modHeadsSlotActive(s32 slot)
{
	modHeadsLoad();
	return slot >= 0 && slot < g_ModHeadsCount && g_ModHeads[slot].base != 0;
}

s32 modHeadsSlotAt(s32 index)
{
	modHeadsLoad();
	for (s32 slot = 0; index >= 0 && slot < g_ModHeadsCount; slot++) {
		if (g_ModHeads[slot].base && index-- == 0) return slot;
	}
	return -1;
}

s32 modHeadsIndexOf(s32 slot)
{
	s32 index = 0;
	if (!modHeadsSlotActive(slot)) return -1;
	for (s32 i = 0; i < slot; i++) index += g_ModHeads[i].base != 0;
	return index;
}

s32 modHeadsHeadnum(s32 slot)
{
	return MODHEADS_FIRST + slot;
}

s32 modHeadsSlotOf(s32 headnum)
{
	const s32 slot = headnum - MODHEADS_FIRST;

	return modHeadsSlotActive(slot) ? slot : -1;
}

bool modHeadsIsCustom(s32 headnum)
{
	return modHeadsSlotOf(headnum) >= 0;
}

bool modHeadsSkinTone(s32 headnum, f32 tone[3])
{
	s32 slot = modHeadsSlotOf(headnum);

	if (slot < 0 || !g_ModHeads[slot].hasSkinTone) {
		return false;
	}

	for (s32 channel = 0; channel < 3; channel++) {
		tone[channel] = g_ModHeads[slot].skinTone[channel];
	}
	return true;
}

bool modHeadsGetFit(s32 headnum, s32 *vertical, s32 *depth)
{
	s32 slot = modHeadsSlotOf(headnum);
	if (slot < 0 || (!g_ModHeads[slot].neckOffset && !g_ModHeads[slot].neckDepth)) {
		return false;
	}
	if (vertical) *vertical = g_ModHeads[slot].neckOffset;
	if (depth) *depth = g_ModHeads[slot].neckDepth;
	return true;
}

s32 modHeadsPoolCount(void)
{
	return modHeadsCount() + customModelModHeadCount();
}

s32 modHeadsPoolAt(s32 index)
{
	s32 bank = modHeadsCount();
	if (index >= 0 && index < bank) {
		modHeadsEnsureRows();
		return modHeadsHeadnum(modHeadsSlotAt(index));
	}
	return customModelModHeadAt(index - bank);
}

/**
 * The mod heads (the bank's, then the mods folder's) that fit a body's gender.
 * The bank is female faces, but a mods-folder head can be either, so the pool
 * is filtered by the head row's own gender, the way the picker's catalogue is
 * (modHeadsCatalogue()). Without this a male body could be handed a female
 * face (and a female body a male one) whenever the modded-faces-only pool was
 * drawn from.
 */
static bool modHeadsPoolFits(s32 head, bool male)
{
	return head >= 0 && head < NUM_HEADSANDBODIES && g_HeadsAndBodies[head].ismale == male;
}

s32 modHeadsPoolCountFor(bool male)
{
	const s32 total = modHeadsPoolCount();
	s32 count = 0;

	for (s32 i = 0; i < total; i++) {
		if (modHeadsPoolFits(modHeadsPoolAt(i), male)) count++;
	}

	return count;
}

s32 modHeadsPoolAtFor(bool male, s32 index)
{
	const s32 total = modHeadsPoolCount();

	for (s32 i = 0; i < total; i++) {
		const s32 head = modHeadsPoolAt(i);

		if (modHeadsPoolFits(head, male) && index-- == 0) return head;
	}

	return -1;
}

s32 modHeadsFilterNpc(s32 body, s32 head, u32 key)
{
	s32 count;
	if (g_Vars.mplayerisrunning || g_Vars.normmplayerisrunning
			|| body < 0 || body >= NUM_HEADSANDBODIES || head == 0
			|| g_HeadsAndBodies[body].unk00_01
			|| g_HeadsAndBodies[body].type == HEADBODYTYPE_MAIAN
			|| bodyGetRace(body) != RACE_HUMAN) {
		return head;
	}

	// Pick independently of gameplay RNG, including for scripted stock heads.
	key ^= (u32)body * 0x9e3779b9u;
	key ^= key >> 16;
	key *= 0x7feb352du;
	key ^= key >> 15;

	if (g_ModHeadChoices[!g_HeadsAndBodies[body].ismale][0]) {
		const s32 selected = modHeadsChooseConfigured(!g_HeadsAndBodies[body].ismale, key);
		return selected >= 0 ? selected : head;
	}
	if (!g_ModHeadsOnly || modHeadsIsCustom(head)) return head;

	for (s32 i = 0; i < customModelModHeadCount(); i++) {
		if (head == customModelModHeadAt(i)) return head;
	}
	// only heads of the body's own gender; with none, the head it had stays
	count = modHeadsPoolCountFor(g_HeadsAndBodies[body].ismale);
	if (!count) return head;

	return modHeadsPoolAtFor(g_HeadsAndBodies[body].ismale, key % count);
}

const char *modHeadsLabel(s32 slot)
{
	return modHeadsSlotActive(slot) ? g_ModHeads[slot].label : "";
}

/**
 * Each bank head's row is its base head's, made when first wanted; the
 * modeldef is its own, since its textures are.
 */
void modHeadsEnsureRows(void)
{
	modHeadsLoad();
	s32 i;

	for (i = 0; i < g_ModHeadsCount; i++) {
		struct headorbody *row = &g_HeadsAndBodies[MODHEADS_FIRST + i];

		if (g_ModHeads[i].base && row->filenum == 0) {
			*row = g_HeadsAndBodies[g_ModHeads[i].base];
			row->modeldef = NULL;
		}
	}
}

#define CUSTOM_HEAD_PACKED_BASE (-48)
#define EXTRA_CUSTOM_HEAD_PACKED_BASE (-32)
#define ORIGINAL_CUSTOM_HEAD_SLOTS 16
#define HIGH_BANK_HEAD_PACKED_BASE (-64)
#define LOW_BANK_HEAD_COUNT (128 + MODHEADS_PACKED_BASE + 1)

s32 modHeadsPack(s32 headnum)
{
	const s32 slot = modHeadsSlotOf(headnum);

	if (headnum >= CUSTOMMODEL_FIRST && headnum < CUSTOMMODEL_FIRST + CUSTOMMODEL_HEAD_MAX) {
		s32 customslot = headnum - CUSTOMMODEL_FIRST;
		return customslot < ORIGINAL_CUSTOM_HEAD_SLOTS
			? CUSTOM_HEAD_PACKED_BASE - customslot
			: EXTRA_CUSTOM_HEAD_PACKED_BASE - (customslot - ORIGINAL_CUSTOM_HEAD_SLOTS);
	}
	if (slot >= LOW_BANK_HEAD_COUNT) {
		return HIGH_BANK_HEAD_PACKED_BASE - (slot - LOW_BANK_HEAD_COUNT);
	}
	return slot >= 0 ? MODHEADS_PACKED_BASE - slot : headnum;
}

/**
 * The head a packed setup record's number stands for, or the number itself
 * when it is not a bank head's.
 */
s32 modHeadsUnpack(s32 packed)
{
	if (packed <= EXTRA_CUSTOM_HEAD_PACKED_BASE && packed > CUSTOM_HEAD_PACKED_BASE) {
		s32 head = CUSTOMMODEL_FIRST + ORIGINAL_CUSTOM_HEAD_SLOTS + (EXTRA_CUSTOM_HEAD_PACKED_BASE - packed);
		return g_HeadsAndBodies[head].filenum ? head : packed;
	}
	if (packed <= CUSTOM_HEAD_PACKED_BASE && packed > CUSTOM_HEAD_PACKED_BASE - ORIGINAL_CUSTOM_HEAD_SLOTS) {
		s32 head = CUSTOMMODEL_FIRST + (CUSTOM_HEAD_PACKED_BASE - packed);
		return g_HeadsAndBodies[head].filenum ? head : packed;
	}
	if (packed <= HIGH_BANK_HEAD_PACKED_BASE && packed > MODHEADS_PACKED_BASE) {
		s32 slot = LOW_BANK_HEAD_COUNT + HIGH_BANK_HEAD_PACKED_BASE - packed;
		if (modHeadsSlotActive(slot)) {
			modHeadsEnsureRows();
			return MODHEADS_FIRST + slot;
		}
	}
	if (packed <= MODHEADS_PACKED_BASE && modHeadsSlotActive(MODHEADS_PACKED_BASE - packed)) {
		modHeadsEnsureRows();
		return MODHEADS_FIRST + (MODHEADS_PACKED_BASE - packed);
	}

	return packed;
}

void modHeadsLogLoad(s32 headnum)
{
#ifndef PLATFORM_N64
	const s32 slot = modHeadsSlotOf(headnum);

	if (slot >= 0) {
		sysLogPrintf(g_ModHeadsTexMiss[slot] ? LOG_WARNING : LOG_NOTE,
				"modheads: head %d (%s, base file %d) loaded: %d texture file(s) from the bank, %d missing",
				slot, g_ModHeads[slot].name, g_HeadsAndBodies[headnum].filenum,
				g_ModHeadsTexHit[slot], g_ModHeadsTexMiss[slot]);
		g_ModHeadsTexHit[slot] = 0;
		g_ModHeadsTexMiss[slot] = 0;
	}
#endif
}

s32 modHeadsBeginLoad(s32 headnum)
{
	const s32 prev = g_ModHeadsLoadingSlot;

	g_ModHeadsLoadingSlot = modHeadsSlotOf(headnum);

	if (g_ModHeadsLoadingSlot >= 0) {
		modHeadsEnsureRows();
	}

	return prev;
}

void modHeadsEndLoad(s32 prev)
{
	g_ModHeadsLoadingSlot = prev;
}

s32 modHeadsLoadingSlot(void)
{
	return g_ModHeadsLoadingSlot;
}

bool modHeadsIsTextureSource(u32 srcmod)
{
	return srcmod >= MODHEADS_SRCMOD_BASE && srcmod < MODHEADS_SRCMOD_BASE + MODHEADS_MAX;
}

/**
 * The loading head's own copy of texture num, or -1 to have the base head's
 * from the ROM.
 */
s32 modHeadsTextureLoad(u16 num, void *dst, u32 dstSize)
{
#ifndef PLATFORM_N64
	char path[256];
	s32 ret;

	if (g_ModHeadsLoadingSlot < 0) {
		return -1;
	}

	if (g_ModHeadsBuiltin[g_ModHeadsLoadingSlot] >= 0) {
		snprintf(path, sizeof(path), MODHEADS_BUILTIN_DIR "/%02d_%04x.bin", g_ModHeadsBuiltin[g_ModHeadsLoadingSlot], num);
	} else {
		snprintf(path, sizeof(path), MODHEADS_DIR "/textures/%02d_%04x.bin", g_ModHeadsLoadingSlot, num);
	}
	ret = fsFileLoadTo(path, dst, dstSize);

	if (ret > 0) {
		g_ModHeadsTexHit[g_ModHeadsLoadingSlot]++;
	} else {
		g_ModHeadsTexMiss[g_ModHeadsLoadingSlot]++;
		sysLogPrintf(LOG_WARNING, "modheads: no %s", path);
	}

	return ret > 0 ? ret : -1;
#else
	return -1;
#endif
}
