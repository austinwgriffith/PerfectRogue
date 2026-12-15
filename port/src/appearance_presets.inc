// Included by randommenu.c. Keep the model and head libraries independent.
#include "fs.h"
#include <stdlib.h>

enum { AP_MODELS, AP_HEADS, AP_SLOTS = 64 };
#define AP_DIR "$S/appearance-presets"
struct appearancepreset {
    char name[MPSETUP_MAXNAME + 1];
    s32 defaults[MOD_MODEL_ROLE_COUNT];
    char models[MOD_MODEL_ROLE_COUNT][MOD_RANDOM_MODEL_POOL_SIZE];
    char heads[2][MODHEADS_CHOICE_SIZE];
    s32 moddedOnly, femalePercent;
};

struct appearancebrowser {
    s32 kind, saving, count, slot;
    char names[AP_SLOTS][MPSETUP_MAXNAME + 1];
    s32 slots[AP_SLOTS];
    char name[MPSETUP_MAXNAME + 1];
    char message[64];
};
static struct appearancebrowser g_AppearanceBrowsers[MAX_PLAYERS];

static void appearancePath(char *path, s32 kind, s32 slot)
{
    snprintf(path, 80, AP_DIR "/%s-%02d.txt", kind == AP_HEADS ? "heads" : "models", slot);
}

static bool appearanceLine(FILE *f, char *out, s32 size)
{
    char buf[MODHEADS_CHOICE_SIZE + 3];
    if (!fgets(buf, sizeof(buf), f)) return false;
    size_t len = strcspn(buf, "\r\n");
    if (!buf[len] || len >= size) return false;
    memcpy(out, buf, len);
    out[len] = 0;
    return true;
}

static bool appearanceRead(FILE *f, s32 kind, struct appearancepreset *p, bool nameOnly)
{
    char line[64];
    if (!appearanceLine(f, line, sizeof(line)) || strcmp(line, kind == AP_HEADS ? "Heads 1" : "Models 1")
            || !appearanceLine(f, p->name, sizeof(p->name)) || !p->name[0]) return false;
    if (nameOnly) return true;
    if (kind == AP_HEADS) {
        if (!appearanceLine(f, line, sizeof(line)) || (strcmp(line, "0") && strcmp(line, "1"))) return false;
        p->moddedOnly = line[0] - '0';
        for (s32 i = 0; i < 2; ++i) {
            if (!appearanceLine(f, p->heads[i], sizeof(p->heads[i]))
                    || p->heads[i][strspn(p->heads[i], "01-")]) return false;
        }
    } else {
        for (s32 i = 0; i < MOD_MODEL_ROLE_COUNT; ++i) {
            if (!appearanceLine(f, line, sizeof(line)) || !line[0] || strlen(line) > 5
                    || line[strspn(line, "0123456789")]) return false;
            p->defaults[i] = atoi(line);
            if (p->defaults[i] >= modRandomModelMax() + (i >= MOD_MODEL_PARTNER)
                    || !appearanceLine(f, p->models[i], sizeof(p->models[i]))
                    || p->models[i][strspn(p->models[i], "01")]) return false;
        }
        // Older model presets end after the last pool. Keep the current ratio.
        p->femalePercent = g_FemaleGuardPercent;
        if (appearanceLine(f, line, sizeof(line))) {
            if (!line[0] || strlen(line) > 3 || line[strspn(line, "0123456789")]
                    || atoi(line) > 100) return false;
            p->femalePercent = atoi(line);
        }
    }
    return true;
}

static bool appearanceLoad(s32 kind, s32 slot, struct appearancepreset *p, bool nameOnly)
{
    char path[80];
    appearancePath(path, kind, slot);
    FILE *f = fsFileOpenRead(path);
    if (!f) return false;
    bool valid = appearanceRead(f, kind, p, nameOnly);
    fclose(f);
    return valid;
}

static s32 *appearanceDefault(s32 role)
{
    if (role < MOD_MODEL_PARTNER) return &g_RandomGuardModels[role];
    if (role == MOD_MODEL_PARTNER) return &g_RandomAllyModel;
    return &g_RandomExtraModels[role - MOD_MODEL_CIVILIAN];
}

static bool appearanceSave(s32 kind, s32 slot, const char *name)
{
    char path[80], temp[88];
    fsCreateDir(AP_DIR);
    appearancePath(path, kind, slot);
    snprintf(temp, sizeof(temp), "%s.tmp", path);
    FILE *f = fsFileOpenWrite(temp);
    if (!f) return false;
    fprintf(f, "%s 1\n%s\n", kind == AP_HEADS ? "Heads" : "Models", name);
    if (kind == AP_HEADS) {
        fprintf(f, "%d\n%s\n%s\n", !!g_ModHeadsOnly, g_ModHeadChoices[0], g_ModHeadChoices[1]);
    } else {
        for (s32 i = 0; i < MOD_MODEL_ROLE_COUNT; ++i)
            fprintf(f, "%d\n%s\n", *appearanceDefault(i), g_RandomModelPools[i]);
        fprintf(f, "%d\n", g_FemaleGuardPercent);
    }
    bool ok = !ferror(f);
    if (fclose(f) || !ok) return false;
    return fsReplaceFile(temp, path);
}

static void appearanceApply(s32 kind, const struct appearancepreset *p)
{
    if (kind == AP_HEADS) {
        memcpy(g_ModHeadChoices, p->heads, sizeof(p->heads));
        g_ModHeadsOnly = p->moddedOnly;
    } else {
        for (s32 i = 0; i < MOD_MODEL_ROLE_COUNT; ++i) *appearanceDefault(i) = p->defaults[i];
        g_FemaleGuardPercent = p->femalePercent;
        memcpy(g_RandomModelPools, p->models, sizeof(p->models));
    }
}

static char *appearanceMessage(struct menuitem *item)
{
    return g_AppearanceBrowsers[g_MpPlayerNum].message;
}

static struct menuitem g_AppearanceResultItems[] = {
    {MENUITEMTYPE_LABEL, 0, 0, (uintptr_t)appearanceMessage, 0, NULL},
    {MENUITEMTYPE_SELECTABLE, 0, MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_SELECTABLE_CLOSESDIALOG, (uintptr_t)"OK\n", 0, NULL},
    {MENUITEMTYPE_END},
};
static struct menudialogdef g_AppearanceResult = {
    MENUDIALOGTYPE_DEFAULT, (uintptr_t)"Presets", g_AppearanceResultItems, NULL, MENUDIALOGFLAG_LITERAL_TEXT, NULL,
};

static void appearanceResult(const char *message, const char *name)
{
    struct appearancebrowser *b = &g_AppearanceBrowsers[g_MpPlayerNum];
    snprintf(b->message, sizeof(b->message), "%s%s\n", message, name);
    menuPushDialog(&g_AppearanceResult);
}

static MenuItemHandlerResult appearanceKeyboard(s32 op, struct menuitem *item, union handlerdata *data)
{
    struct appearancebrowser *b = &g_AppearanceBrowsers[g_MpPlayerNum];
    if (op == MENUOP_GETTEXT) {
        strcpy(data->keyboard.string, b->name);
    } else if (op == MENUOP_SETTEXT) {
        const char *s = data->keyboard.string;
        while (*s == ' ') ++s;
        snprintf(b->name, sizeof(b->name), "%s", s);
        size_t len = strlen(b->name);
        while (len && b->name[len-1] == ' ') b->name[--len] = 0;
    } else if (op == MENUOP_SET) {
        if (!b->name[0] || strpbrk(b->name, "\r\n")) {
            appearanceResult("Enter a preset name.", "");
            return 0;
        }
        for (s32 i = 0; i < b->count; ++i) {
            if (b->slots[i] != b->slot && !strcasecmp(b->names[i], b->name)) {
                appearanceResult("Name already used: ", b->name);
                return 0;
            }
        }
        bool ok = appearanceSave(b->kind, b->slot, b->name);
        appearanceResult(ok ? "Saved: " : "Save failed: ", b->name);
    }
    return 0;
}
static struct menuitem g_AppearanceNameItems[] = {
    {MENUITEMTYPE_KEYBOARD, MPSETUP_MAXNAME, 0, 0, 0, appearanceKeyboard},
    {MENUITEMTYPE_END},
};
static struct menudialogdef g_AppearanceName = {
    MENUDIALOGTYPE_DEFAULT, (uintptr_t)"Name Preset", g_AppearanceNameItems, NULL,
    MENUDIALOGFLAG_LITERAL_TEXT | MENUDIALOGFLAG_DISABLEBANNER, NULL,
};
static struct menudialogdef g_AppearanceOverwrite = {
    MENUDIALOGTYPE_DEFAULT, (uintptr_t)"Overwrite Preset?", g_AppearanceNameItems, NULL,
    MENUDIALOGFLAG_LITERAL_TEXT | MENUDIALOGFLAG_DISABLEBANNER, NULL,
};

static MenuItemHandlerResult appearanceList(s32 op, struct menuitem *item, union handlerdata *data)
{
    struct appearancebrowser *b = &g_AppearanceBrowsers[g_MpPlayerNum];
    s32 extra = b->saving && b->count < AP_SLOTS;
    if (op == MENUOP_GETOPTIONCOUNT) data->list.value = b->count + extra;
    else if (op == MENUOP_GETSELECTEDINDEX) data->list.value = 0x000fffff;
    else if (op == MENUOP_GETOPTIONTEXT || op == MENUOP_SET) {
        s32 i = (s32)data->list.value - extra;
        if (i < -extra || i >= b->count) return 0;
        if (op == MENUOP_GETOPTIONTEXT) return (intptr_t)(i < 0 ? "+ New preset" : b->names[i]);
        if (data->list.unk04) return 0;
        menuPopDialog();
        if (b->saving) {
            if (i >= 0) b->slot = b->slots[i];
            strcpy(b->name, i < 0 ? "" : b->names[i]);
            menuPushDialog(i < 0 ? &g_AppearanceName : &g_AppearanceOverwrite);
        } else {
            struct appearancepreset p = {0};
            if (!appearanceLoad(b->kind, b->slots[i], &p, false)) {
                appearanceResult("Load failed: ", b->names[i]);
            } else {
                appearanceApply(b->kind, &p);
                appearanceResult(configSave(CONFIG_PATH) ? "Loaded: " : "Loaded for this session: ", p.name);
            }
        }
    }
    return 0;
}
static struct menuitem g_AppearanceListItems[] = {
    {MENUITEMTYPE_LIST, 0, 0, 0xb4, 0x70, appearanceList},
    {MENUITEMTYPE_SELECTABLE, 0, MENUITEMFLAG_SELECTABLE_CLOSESDIALOG, L_OPTIONS_213, 0, NULL},
    {MENUITEMTYPE_END},
};
static struct menudialogdef g_AppearanceSave = {
    MENUDIALOGTYPE_DEFAULT, (uintptr_t)"Save Preset", g_AppearanceListItems, NULL, MENUDIALOGFLAG_LITERAL_TEXT, NULL,
};
static struct menudialogdef g_AppearanceLoad = {
    MENUDIALOGTYPE_DEFAULT, (uintptr_t)"Load Preset", g_AppearanceListItems, NULL, MENUDIALOGFLAG_LITERAL_TEXT, NULL,
};
static MenuItemHandlerResult appearanceOpen(s32 op, struct menuitem *item, union handlerdata *data)
{
    if (op != MENUOP_SET) return 0;
    struct appearancebrowser *b = &g_AppearanceBrowsers[g_MpPlayerNum];
    struct appearancepreset p = {0};
    b->kind = item->param / 2;
    b->saving = item->param % 2;
    b->count = 0;
    b->slot = -1;
    for (s32 slot = 0; slot < AP_SLOTS; ++slot) {
        if (appearanceLoad(b->kind, slot, &p, true)) {
            strcpy(b->names[b->count], p.name);
            b->slots[b->count++] = slot;
        } else if (b->slot < 0) b->slot = slot;
    }
    if (!b->saving && !b->count) appearanceResult("No saved presets yet.", "");
    else menuPushDialog(b->saving ? &g_AppearanceSave : &g_AppearanceLoad);
    return 0;
}

#define APPEARANCE_ACTIONS(kind) \
    {MENUITEMTYPE_SELECTABLE, (kind)*2+1, MENUITEMFLAG_LITERAL_TEXT, (uintptr_t)"Save Preset\n", 0, appearanceOpen}, \
    {MENUITEMTYPE_SELECTABLE, (kind)*2, MENUITEMFLAG_LITERAL_TEXT, (uintptr_t)"Load Preset\n", 0, appearanceOpen}
