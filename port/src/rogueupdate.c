#include <ultra64.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "constants.h"
#include "game/menu.h"
#include "lang.h"
#include "types.h"
#include "versioninfo.h"

#define ROGUE_RELEASES_URL "https://github.com/austinwgriffith/PerfectRouge/releases"

#ifdef PLATFORM_WIN32
#include <windows.h>
#include <wchar.h>

enum updateaction { UPDATE_IDLE, UPDATE_CHECK, UPDATE_DOWNLOAD };
static enum updateaction g_UpdateAction;
static HANDLE g_UpdateProcess;
static int g_UpdateBuild;
static bool g_UpdatePackage;
static bool g_UpdateReady;
static wchar_t g_UpdateWork[1024];
static const char *g_UpdateMessage = "Check GitHub for a release.";
#endif

static char *updateInstalledText(struct menuitem *item)
{
	static char text[64];
#if PD_ROGUE_RELEASE_BUILD > 0
	snprintf(text, sizeof(text), "Installed: build-%d\n", PD_ROGUE_RELEASE_BUILD);
#else
	snprintf(text, sizeof(text), "Installed: local build %.16s\n", VERSION_HASH);
#endif
	return text;
}

#ifdef PLATFORM_WIN32
static bool updateWorkDirectory(void)
{
	wchar_t temp[768];
	const DWORD len = GetTempPathW(ARRAYCOUNT(temp), temp);
	if (g_UpdateWork[0]) return true;
	if (!len || len >= ARRAYCOUNT(temp)) return false;

	swprintf(g_UpdateWork, ARRAYCOUNT(g_UpdateWork), L"%lsPerfectRogue-%lu-%llu",
			temp, (unsigned long)GetCurrentProcessId(), (unsigned long long)GetTickCount64());
	if (CreateDirectoryW(g_UpdateWork, NULL)) return true;
	g_UpdateWork[0] = 0;
	return false;
}

static HANDLE updateStart(const wchar_t *action)
{
	wchar_t game[1024], script[1024], powershell[1024], cmd[4096], scratch[1024];
	const DWORD gameLen = GetModuleFileNameW(NULL, game, ARRAYCOUNT(game));
	const UINT sysLen = GetSystemDirectoryW(powershell, ARRAYCOUNT(powershell));
	if (!gameLen || gameLen >= ARRAYCOUNT(game) || !sysLen || sysLen >= ARRAYCOUNT(powershell) - 50) return NULL;
	wcscat(powershell, L"\\WindowsPowerShell\\v1.0\\powershell.exe");

	const wchar_t *base = wcsrchr(game, L'\\');
	if (!base || swprintf(script, ARRAYCOUNT(script), L"%.*ls\\PerfectRogueUpdate.ps1", (int)(base - game), game) < 0
			|| GetFileAttributesW(script) == INVALID_FILE_ATTRIBUTES || !updateWorkDirectory()) return NULL;

	if (swprintf(scratch, ARRAYCOUNT(scratch), L"%ls\\result.txt", g_UpdateWork) < 0) return NULL;
	DeleteFileW(scratch);

	if (wcscmp(action, L"Install") == 0) {
		// Preserve the exact original argument tail and inherited working directory.
		const wchar_t *args = GetCommandLineW();
		const bool quoted = *args == L'"';
		if (quoted) args++;
		while (*args && (quoted ? *args != L'"' : *args != L' ' && *args != L'\t')) args++;
		if (quoted && *args) args++;
		while (*args == L' ' || *args == L'\t') args++;

		if (swprintf(scratch, ARRAYCOUNT(scratch), L"%ls\\arguments.txt", g_UpdateWork) < 0) return NULL;
		FILE *file = _wfopen(scratch, L"wb");
		if (!file) return NULL;
		const size_t len = wcslen(args);
		const size_t written = fwrite(args, sizeof(*args), len, file);
		if (fclose(file) || written != len) return NULL;
	}

	if (swprintf(cmd, ARRAYCOUNT(cmd),
			L"\"%ls\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"%ls\" -Action %ls -Work \"%ls\" -Game \"%ls\" -GamePid %lu -Build %d",
			powershell, script, action, g_UpdateWork, game, (unsigned long)GetCurrentProcessId(), g_UpdateBuild) < 0) return NULL;

	STARTUPINFOW startup = {0};
	PROCESS_INFORMATION process = {0};
	startup.cb = sizeof(startup);
	if (!CreateProcessW(powershell, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &startup, &process)) return NULL;
	CloseHandle(process.hThread);
	return process.hProcess;
}

static void updatePoll(void)
{
	if (!g_UpdateProcess || WaitForSingleObject(g_UpdateProcess, 0) == WAIT_TIMEOUT) return;

	DWORD code = 1;
	GetExitCodeProcess(g_UpdateProcess, &code);
	CloseHandle(g_UpdateProcess);
	g_UpdateProcess = NULL;
	wchar_t path[1024];
	swprintf(path, ARRAYCOUNT(path), L"%ls\\result.txt", g_UpdateWork);
	FILE *file = code == 0 ? _wfopen(path, L"rb") : NULL;
	char result[64] = {0};
	if (file) {
		fgets(result, sizeof(result), file);
		fclose(file);
	}

	if (g_UpdateAction == UPDATE_CHECK) {
		int build, package;
		if (sscanf(result, "%d %d", &build, &package) == 2 && build > 0) {
			g_UpdateBuild = build;
			g_UpdatePackage = package == 1;
			if (build <= PD_ROGUE_RELEASE_BUILD) {
				g_UpdateMessage = "You are up to date.";
			} else {
				g_UpdateMessage = g_UpdatePackage ? "Release ready to download." : "No Windows package available.";
			}
		} else {
			g_UpdateMessage = "Could not check GitHub.";
		}
	} else if (strcmp(result, "ready") == 0) {
		g_UpdateReady = true;
		g_UpdateMessage = "Verified. Ready to restart.";
	} else {
		g_UpdateMessage = "Download or verification failed.";
	}
	g_UpdateAction = UPDATE_IDLE;
}

static char *updateAvailableText(struct menuitem *item)
{
	static char text[48];
	if (g_UpdateBuild > 0) {
		snprintf(text, sizeof(text), "Available: build-%d\n", g_UpdateBuild);
	} else {
		snprintf(text, sizeof(text), "Available: %s\n", g_UpdateAction == UPDATE_CHECK ? "checking..." : "unknown");
	}
	return text;
}

static char *updateStatusText(struct menuitem *item)
{
	static char text[64];
	snprintf(text, sizeof(text), "%s\n", g_UpdateMessage);
	return text;
}

static MenuItemHandlerResult updateCheck(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKDISABLED) return g_UpdateAction != UPDATE_IDLE;
	if (operation == MENUOP_SET && g_UpdateAction == UPDATE_IDLE) {
		g_UpdateBuild = 0;
		g_UpdatePackage = g_UpdateReady = false;
		g_UpdateProcess = updateStart(L"Check");
		g_UpdateAction = g_UpdateProcess ? UPDATE_CHECK : UPDATE_IDLE;
		g_UpdateMessage = g_UpdateProcess ? "Checking GitHub..." : "Could not start the updater.";
	}
	return 0;
}

static MenuItemHandlerResult updateDownload(s32 operation, struct menuitem *item, union handlerdata *data)
{
	const bool enabled = g_UpdateAction == UPDATE_IDLE && g_UpdateBuild > PD_ROGUE_RELEASE_BUILD && g_UpdatePackage && !g_UpdateReady;
	if (operation == MENUOP_CHECKDISABLED) return !enabled;
	if (operation == MENUOP_SET && enabled) {
		g_UpdateProcess = updateStart(L"Download");
		g_UpdateAction = g_UpdateProcess ? UPDATE_DOWNLOAD : UPDATE_IDLE;
		g_UpdateMessage = g_UpdateProcess ? "Downloading and verifying..." : "Could not start the updater.";
	}
	return 0;
}

static MenuItemHandlerResult updateInstall(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKDISABLED) return !g_UpdateReady;
	if (operation == MENUOP_SET && g_UpdateReady) {
		HANDLE installer = updateStart(L"Install");
		if (installer) {
			CloseHandle(installer);
			exit(0);
		}
		g_UpdateMessage = "Could not start the installer.";
	}
	return 0;
}

static MenuDialogHandlerResult updateDialogTick(s32 operation, struct menudialogdef *dialog, union handlerdata *data)
{
	if (operation == MENUOP_TICK || operation == MENUOP_OPEN) updatePoll();
	return 0;
}
#endif

static MenuItemHandlerResult updateOpenReleases(s32 operation, struct menuitem *item, union handlerdata *data)
{
#if SDL_VERSION_ATLEAST(2, 0, 14)
	if (operation == MENUOP_SET) SDL_OpenURL(ROGUE_RELEASES_URL);
#endif
	return 0;
}

#define UPDATE_LABEL(text) { MENUITEMTYPE_LABEL, 0, 0, (uintptr_t)(text), 0, NULL }
#define UPDATE_ACTION(text, handler) { MENUITEMTYPE_SELECTABLE, 0, MENUITEMFLAG_LITERAL_TEXT, (uintptr_t)(text), 0, handler }

static struct menuitem g_RogueUpdateItems[] = {
	UPDATE_LABEL(updateInstalledText),
#ifdef PLATFORM_WIN32
	UPDATE_LABEL(updateAvailableText),
	UPDATE_LABEL(updateStatusText),
	UPDATE_ACTION("Check GitHub\n", updateCheck),
	UPDATE_ACTION("Download update\n", updateDownload),
	UPDATE_ACTION("Restart and install\n", updateInstall),
#endif
	UPDATE_ACTION("Open GitHub Releases\n", updateOpenReleases),
	{ MENUITEMTYPE_SELECTABLE, 0, MENUITEMFLAG_SELECTABLE_CLOSESDIALOG, L_OPTIONS_213, 0, NULL },
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_RogueUpdateDialog = {
	MENUDIALOGTYPE_DEFAULT, (uintptr_t)"Check for updates", g_RogueUpdateItems,
#ifdef PLATFORM_WIN32
	updateDialogTick,
#else
	NULL,
#endif
	MENUDIALOGFLAG_LITERAL_TEXT | MENUDIALOGFLAG_STARTSELECTS, NULL,
};
