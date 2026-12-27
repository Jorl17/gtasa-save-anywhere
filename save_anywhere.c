/* AppRecipes.SaveAnywhere.asi: hold L3 and R3 to open the save menu of GTA San Andreas 1.0 US away from a safehouse.
 *
 * We open the menu with the flag that the scripts of the safehouses set. A save contains the exact position of CJ, so
 * the player comes back to the same place when loading it.
 *
 * Before the game writes a save, it lets six hours pass, refills the health and clears the wanted level, as if CJ had
 * slept. For a save opened with the buttons we do only the part that keeps the save clean.
 *
 * We also correct a mistake in the code that the game runs after it loads a save, which hides the colours of the gang
 * territories while gang wars are on. A mission brings them back. A safehouse save contains a running mission, so the
 * mistake is only visible after loading a save made elsewhere. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "plugin_log.h"
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define VERSION "1.1.0"

/* GTA SA 1.0 US. */
#define GAME_PROCESS_CALL 0x53E981u   /* in Idle: call CGame::Process */
#define BEFORE_SAVE_CALL 0x61907Au    /* call CGenericGameStorage::DoGameSpecificStuffBeforeSave */
#define COLOURS_AFTER_LOAD_CALL 0x618F3Bu /* call CTheZones::FillZonesWithGangColours, after a save is loaded */
#define ROPES_SHUTDOWN 0x556B10u      /* CRopes::Shutdown */
#define REMOVE_PICKUP_OBJECTS 0x455470u /* CPickups::RemovePickupObjects */
#define TIDY_UP_MEMORY 0x53C500u      /* CGame::TidyUpMemory(bool, bool), cdecl */
#define SET_HELP_MESSAGE 0x588BE0u    /* CHud::SetHelpMessage(text, quick, permanent, add to brief), cdecl */
#define OPEN_SAVE_MENU 0xBA67A7u      /* FrontEndMenuManager: the save menu opens in the next frame (bool) */
#define MENU_ACTIVE 0xBA67A4u         /* FrontEndMenuManager.m_bMenuActive (bool) */
#define USER_PAUSE 0xB7CB49u          /* CTimer::m_UserPause (bool) */
#define CODE_PAUSE 0xB7CB48u          /* CTimer::m_CodePause (bool) */
#define CUTSCENE_RUNNING 0xB5F851u    /* CCutsceneMgr::ms_running (bool) */
#define GANG_WAR_STATE 0x96AB64u      /* CGangWars::State, 0 when there is no war (int) */
#define GANG_WARS_ACTIVE 0x96AB90u    /* CGangWars::bGangWarsActive (bool) */
#define ZONE_INFO 0xBA1DF0u           /* CTheZones::ZoneInfoArray */
#define ZONE_INFO_COUNT 0xBA1DE8u     /* CTheZones::TotalNumberOfZoneInfos (unsigned short) */
#define ZONE_INFO_SIZE 17
#define ZONE_FLAGS 15                 /* CZoneInfo: flags (byte) */
#define ZONE_COLOURED 0x20            /* the colour of the zone is drawn on the radar and the map */
#define ON_MISSION_OFFSET 0xA476ACu   /* CTheScripts::OnAMissionFlag: offset in the script space (int) */
#define SCRIPT_SPACE 0xA49960u
#define SCRIPT_SPACE_SIZE 200000
#define PLAYER_PED 0xB6F5F0u          /* FindPlayerPed(0), NULL before a game is loaded */
#define PAD0 0xB73458u                /* CPad::Pads[0], which starts with the state of the buttons (shorts) */
#define PAD_L3 0x24
#define PAD_R3 0x26
#define PAD_DISABLE_CONTROLS 0x10E    /* CPad::DisablePlayerControls (short) */
#define PED_AREA 0x2F                 /* CEntity::m_nAreaCode, 0 outdoors (byte) */
#define PED_FLAGS 0x46C
#define PED_STANDING 0x001
#define PED_IN_VEHICLE 0x100
#define PED_HEALTH 0x540              /* float */
#define XINPUT_L3_R3 0x00C0

typedef void (*Function)(void);
typedef void (*FillZonesWithGangColours)(int hide);
typedef void (*TidyUpMemory)(int, int);
typedef void (*SetHelpMessage)(const char *, int, int, int);

typedef struct {
    DWORD packet;
    WORD buttons;
    BYTE triggers[2];
    SHORT sticks[4];
} PadState;
typedef DWORD(WINAPI *XInputGetState)(DWORD, PadState *);

static Function g_game_process, g_before_save;
static FillZonesWithGangColours g_fill_zones;
static XInputGetState g_get_state;
static DWORD g_hold_ms;
static int g_held;             /* both buttons were down in the last frame */
static int g_answered;         /* we already reacted to this press */
static DWORD g_held_since;
static int g_opened_by_us;     /* the save menu was opened with the buttons and is not closed yet */
static int g_menu_seen;        /* that menu was open in some frame */
static char g_log[MAX_PATH];

#define BYTE_AT(address) (*(volatile unsigned char *)(uintptr_t)(address))

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

/* Replace the target of the call instruction at `at`. Returns the old target, or NULL if there is no call there. */
static void *replace_call(uintptr_t at, void *target) {
    unsigned char *code = (unsigned char *)at;
    if (code[0] != 0xE8) return NULL;
    int32_t *offset = (int32_t *)(code + 1);
    void *old_target = code + 5 + *offset;
    DWORD protection;
    if (!VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection)) return NULL;
    *offset = (int32_t)((unsigned char *)target - (code + 5));
    VirtualProtect(code, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
    return old_target;
}

static int game_has_focus(void) {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

/* We read XInput first, because GInput can assign the buttons to other actions of the game. */
static int buttons_down(void) {
    static DWORD next_try;
    PadState state;
    if (!game_has_focus()) return 0;
    if (g_get_state && (int)(GetTickCount() - next_try) >= 0) {
        if (g_get_state(0, &state) == ERROR_SUCCESS) return (state.buttons & XINPUT_L3_R3) == XINPUT_L3_R3;
        next_try = GetTickCount() + 2000; /* the call is slow when no controller is connected */
    }
    return *(volatile short *)(PAD0 + PAD_L3) && *(volatile short *)(PAD0 + PAD_R3);
}

/* Returns why the player cannot save now, or NULL. */
static const char *refusal(const unsigned char *ped) {
    int mission = *(volatile int *)ON_MISSION_OFFSET;
    if (mission > 0 && mission <= SCRIPT_SPACE_SIZE - 4 && *(volatile int *)(uintptr_t)(SCRIPT_SPACE + mission))
        return "You can't save during a mission.";
    if (*(volatile int *)GANG_WAR_STATE) return "You can't save during a gang war.";
    unsigned flags = *(const volatile unsigned *)(ped + PED_FLAGS);
    if (flags & PED_IN_VEHICLE) return "Get out of the vehicle to save.";
    if (ped[PED_AREA]) return "Go outside to save here.";
    if (BYTE_AT(CUTSCENE_RUNNING) || *(volatile short *)(PAD0 + PAD_DISABLE_CONTROLS) || !(flags & PED_STANDING) ||
        *(const volatile float *)(ped + PED_HEALTH) < 1.0f)
        return "You can't save right now.";
    return NULL;
}

/* The game passes "gang wars are active" as `hide` here. Everywhere else it hides the colours when they are not. */
static void colours_after_load_hook(int unused) {
    (void)unused;
    int active = BYTE_AT(GANG_WARS_ACTIVE), coloured = 0;
    g_fill_zones(!active);
    for (int i = 0; i < *(volatile unsigned short *)ZONE_INFO_COUNT; i++)
        coloured += (BYTE_AT(ZONE_INFO + i * ZONE_INFO_SIZE + ZONE_FLAGS) & ZONE_COLOURED) != 0;
    log_line("Save loaded: gang wars %s, %d territories coloured.", active ? "on" : "off", coloured);
}

static void before_save_hook(void) {
    if (!g_opened_by_us) {
        g_before_save();
        return;
    }
    ((Function)ROPES_SHUTDOWN)();
    ((Function)REMOVE_PICKUP_OBJECTS)();
    ((TidyUpMemory)TIDY_UP_MEMORY)(1, 0);
    log_line("Saving, without the six hours of sleep.");
}

static void check_buttons(void) {
    const unsigned char *ped = *(const unsigned char *volatile *)PLAYER_PED;
    int menu = BYTE_AT(MENU_ACTIVE);
    if (g_opened_by_us) {
        if (menu) g_menu_seen = 1;
        else if (g_menu_seen) g_opened_by_us = 0;
    }
    if (!ped || menu || BYTE_AT(OPEN_SAVE_MENU) || BYTE_AT(CODE_PAUSE) || BYTE_AT(USER_PAUSE) || !buttons_down()) {
        g_held = 0;
        return;
    }
    if (!g_held) {
        g_held = 1;
        g_answered = 0;
        g_held_since = GetTickCount();
    }
    if (g_answered || GetTickCount() - g_held_since < g_hold_ms) return;
    g_answered = 1;
    const char *reason = refusal(ped);
    if (reason) {
        ((SetHelpMessage)SET_HELP_MESSAGE)(reason, 1, 0, 0);
        log_line("Not opened: %s", reason);
        return;
    }
    const float *matrix = *(const float *const *)(ped + 0x14);
    if (matrix) log_line("Save menu opened at %.1f %.1f %.1f.", matrix[12], matrix[13], matrix[14]);
    g_opened_by_us = 1;
    g_menu_seen = 0;
    BYTE_AT(OPEN_SAVE_MENU) = 1;
}

static void game_process_hook(void) {
    /* We replace the second call on the first frame, when the other mods have placed their own hooks. */
    static int tried;
    if (!tried) {
        tried = 1;
        g_before_save = (Function)replace_call(BEFORE_SAVE_CALL, (void *)before_save_hook);
        log_line(g_before_save ? VERSION " on." : "The code that prepares a save is not where we expect it: off.");
    }
    g_game_process();
    if (g_before_save) check_buttons();
}

static void install(HINSTANCE self) {
    char ini[MAX_PATH], path[MAX_PATH];
    DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
    while (n > 0 && path[n - 1] != '\\') n--;
    path[n] = 0;
    snprintf(g_log, sizeof g_log, "%sAppRecipes.SaveAnywhere.log", path);
    snprintf(ini, sizeof ini, "%sAppRecipes.SaveAnywhere.ini", path);
    g_hold_ms = GetPrivateProfileIntA("SaveAnywhere", "HoldMilliseconds", 500, ini);
    g_game_process = (Function)replace_call(GAME_PROCESS_CALL, (void *)game_process_hook);
    if (!g_game_process) log_line("The call to CGame::Process is not where we expect it: off.");
    /* A save is loaded before the first frame, so we replace this call now. */
    g_fill_zones = (FillZonesWithGangColours)replace_call(COLOURS_AFTER_LOAD_CALL, (void *)colours_after_load_hook);
    if (!g_fill_zones) log_line("The call that colours the gang territories is not where we expect it: not corrected.");
}

static DWORD WINAPI load_xinput(LPVOID unused) {
    (void)unused;
    HMODULE xinput = LoadLibraryA("xinput1_4.dll");
    if (!xinput) xinput = LoadLibraryA("xinput1_3.dll");
    if (xinput) g_get_state = (XInputGetState)(void *)GetProcAddress(xinput, "XInputGetState");
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        install(self);
        /* A library must not be loaded inside DllMain, so we do it in a thread, which starts after DllMain returns. */
        HANDLE thread = CreateThread(NULL, 0, load_xinput, NULL, 0, NULL);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
