/* Runs the add-on against the game's own bytes of the frame loop and of the save function, with stand-ins for the
 * functions they call. Build with the image base 0x400000. Argument: the path of gta_sa.exe. */
#include <windows.h>
static DWORD g_now = 1000;
static DWORD test_ticks(void) { return g_now; }
static HWND test_window(void) { return NULL; }
static DWORD test_window_process(HWND w, DWORD *p) { (void)w; *p = GetCurrentProcessId(); return 1; }
#define GetTickCount test_ticks
#define GetForegroundWindow test_window
#define GetWindowThreadProcessId test_window_process
#include "save_anywhere.c"

static unsigned char g_space[0x900000];
static unsigned char g_ped[0x800];
static int g_slept, g_tidied, g_pickups, g_ropes, g_written, g_failures;
static WORD g_buttons;
static const char *g_message;
static DWORD WINAPI pad(DWORD i, PadState *s) { memset(s, 0, sizeof *s); s->buttons = g_buttons; return i ? 1167 : 0; }
static void nothing(void) {}
static void slept(void) { g_slept++; }
static void tidy(int a, int b) { g_tidied += a == 1 && b == 0; }
static void pickups(void) { g_pickups++; }
static void ropes(void) { g_ropes++; }
static int write_save(int unused) { (void)unused; g_written++; return 1; }
static void message(const char *t, int q, int p, int b) { (void)q; (void)p; (void)b; g_message = t; }
static void jump_to(uintptr_t at, void *f) { unsigned char *c = (unsigned char *)at; c[0] = 0xE9; *(int32_t *)(c + 1) = (int32_t)((unsigned char *)f - (c + 5)); }
static void frame(DWORD ms) { g_now += ms; ((void (*)(void))0x53E981)(); }
static int save(void) { int r; __asm__ volatile("pushl $5\n call *%1" : "=a"(r) : "r"(0x619060) : "ecx", "edx", "memory", "cc"); return r; }
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); g_failures += !ok; }
/* Hold both sticks for a second and return whether the menu was requested. */
static int hold(WORD buttons) {
    g_message = NULL; g_buttons = 0; frame(16); g_buttons = buttons;
    for (int i = 0; i < 60; i++) frame(16);
    g_buttons = 0; frame(16);
    int opened = BYTE_AT(OPEN_SAVE_MENU);
    BYTE_AT(OPEN_SAVE_MENU) = 0;
    return opened;
}
static void menu_session(void) { BYTE_AT(MENU_ACTIVE) = 1; frame(16); }
static void close_menu(void) { BYTE_AT(MENU_ACTIVE) = 0; frame(16); }
/* Three zones: two with gang members and one without. Run the game's own code that follows a load, and return how many
 * zones are coloured. */
static int coloured_after_load(int active) {
    unsigned char *zones = (unsigned char *)ZONE_INFO;
    int n = 0;
    memset(zones, 0, 3 * ZONE_INFO_SIZE);
    *(unsigned short *)ZONE_INFO_COUNT = 3;
    zones[0] = 20; zones[ZONE_INFO_SIZE + 1] = 30;
    zones[ZONE_FLAGS] = zones[ZONE_INFO_SIZE + ZONE_FLAGS] = ZONE_COLOURED;
    BYTE_AT(GANG_WARS_ACTIVE) = (unsigned char)active;
    ((void (*)(void))0x618F2B)();
    for (int i = 0; i < 3; i++) n += (zones[i * ZONE_INFO_SIZE + ZONE_FLAGS] & ZONE_COLOURED) != 0;
    return n;
}
static int can_fight_here(void *zone) { (void)zone; return 1; }
static void read_code(FILE *f, uintptr_t at, size_t n) { fseek(f, (long)(at - 0x400C00), SEEK_SET); if (fread((void *)at, 1, n, f) != n) exit(2); }
int main(int argc, char **argv) {
    uintptr_t from = (uintptr_t)g_space, to = from + sizeof g_space;
    if (argc < 2 || from > 0x455000 || to < 0xC17040) { printf("bad layout %p\n", (void *)from); return 2; }
    DWORD old;
    VirtualProtect(g_space, sizeof g_space, PAGE_EXECUTE_READWRITE, &old);
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    read_code(f, 0x53E981, 5); read_code(f, 0x619060, 0x40);
    read_code(f, 0x618F2B, 0x15); read_code(f, 0x572440, 0x150);
    fclose(f);
    /* The code that we run ends with "add esp, 0xc" for two calls that we skip, so we replace that with "add esp, 4". */
    memcpy((void *)0x618F40, "\x83\xC4\x04\xC3", 4);
    jump_to(0x443F80, can_fight_here);
    check("without the add-on, loading hides the colours while gang wars are on", coloured_after_load(1) == 0);
    *(unsigned char *)0x53E986 = 0xC3;
    jump_to(0x53BEE0, nothing); jump_to(0x5D0E90, nothing); jump_to(0x744FB0, nothing); jump_to(0x618F50, slept);
    jump_to(0x5D13E0, write_save); jump_to(ROPES_SHUTDOWN, ropes); jump_to(REMOVE_PICKUP_OBJECTS, pickups);
    jump_to(TIDY_UP_MEMORY, tidy); jump_to(SET_HELP_MESSAGE, message);
    install(GetModuleHandleA(NULL));
    check("loading keeps the colours while gang wars are on", coloured_after_load(1) == 2);
    check("loading hides the colours while gang wars are off", coloured_after_load(0) == 0);
    g_get_state = pad;
    unsigned *flags = (unsigned *)(g_ped + PED_FLAGS);
    check("nothing before a game is loaded", !hold(0xC0));
    *(void **)PLAYER_PED = g_ped; *flags = PED_STANDING; *(float *)(g_ped + PED_HEALTH) = 100;
    *(int *)ON_MISSION_OFFSET = 400;
    check("L3 alone does nothing", !hold(0x40) && !g_message);
    check("R3 alone does nothing", !hold(0x80) && !g_message);
    g_buttons = 0xC0; frame(16); frame(200); g_buttons = 0; frame(16);
    check("a short press does nothing", !BYTE_AT(OPEN_SAVE_MENU));
    *(int *)(SCRIPT_SPACE + 400) = 1; check("refused on a mission", !hold(0xC0) && g_message); *(int *)(SCRIPT_SPACE + 400) = 0;
    *(int *)GANG_WAR_STATE = 1; check("refused in a gang war", !hold(0xC0) && g_message); *(int *)GANG_WAR_STATE = 0;
    *flags |= PED_IN_VEHICLE; check("refused in a vehicle", !hold(0xC0) && g_message); *flags = PED_STANDING;
    *flags = 0; check("refused in the air", !hold(0xC0) && g_message); *flags = PED_STANDING;
    g_ped[PED_AREA] = 3; check("refused indoors", !hold(0xC0) && g_message); g_ped[PED_AREA] = 0;
    BYTE_AT(CUTSCENE_RUNNING) = 1; check("refused in a cutscene", !hold(0xC0) && g_message); BYTE_AT(CUTSCENE_RUNNING) = 0;
    BYTE_AT(CODE_PAUSE) = 1; check("nothing while the game is frozen", !hold(0xC0) && !g_message); BYTE_AT(CODE_PAUSE) = 0;
    save(); check("a safehouse save sleeps as before", g_slept == 1 && !g_tidied && g_written == 1);
    check("holding both opens the save menu", hold(0xC0) && !g_message);
    menu_session(); save();
    check("that save does not sleep, and is cleaned up", g_slept == 1 && g_tidied == 1 && g_pickups == 1 && g_ropes == 1 && g_written == 2);
    close_menu(); save(); check("the next safehouse save sleeps again", g_slept == 2 && g_written == 3);
    hold(0xC0); menu_session(); close_menu(); save(); check("closing the menu without saving changes nothing later", g_slept == 3);
    g_get_state = NULL; *(short *)(PAD0 + PAD_L3) = *(short *)(PAD0 + PAD_R3) = 255;
    check("works through the game's own pad without XInput", hold(0));
    printf("%d failures\n", g_failures);
    return g_failures != 0;
}
