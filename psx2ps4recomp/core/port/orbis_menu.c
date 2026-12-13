/* In-game menu (touch pad + L3). Implements the runtime's menu interface, so the
 * runtime pauses the game and the sound while it is open and feeds it the pad.
 * Replaces runtime/src/psx_runtime_menu.c in the PS4 build. */
#include <stdio.h>
#include <string.h>
#include <SDL.h>
#include "psx_runtime_menu.h"
#include "orbis_menu.h"

int sceSystemServiceLoadExec(const char *path, char *const argv[]);

#define CFG   ORBIS_DATA "/menu.cfg"
#define STATE ORBIS_DATA "/mods/state.toml"
#define MAX_GAME 24
#define W 480
#define H 270

enum { ROW_SAVE, ROW_FPS, ROW_GAME, ROW_RESTART, ROW_BACK };

static int s_open, s_cursor, s_fps, s_save_pending;   /* FPS off */
static int s_on[MAX_GAME], s_applied[MAX_GAME];

static int game_items(void)
{
    return orbis_menu_item_count < MAX_GAME ? orbis_menu_item_count : MAX_GAME;
}

static void load(void)
{
    static int loaded;
    if (loaded) return;
    loaded = 1;
    for (int i = 0; i < game_items(); i++)
        s_on[i] = orbis_menu_items[i].kind == ORBIS_MENU_MOD;   /* mods on, cheats off */
    FILE *f = fopen(CFG, "r");
    if (f) {
        char key[64];
        int value;
        while (fscanf(f, " %63[^= ] = %d", key, &value) == 2) {
            if (!strcmp(key, "show_fps")) s_fps = value != 0;
            for (int i = 0; i < game_items(); i++)
                if (!strcmp(key, orbis_menu_items[i].feature)) s_on[i] = value != 0;
        }
        fclose(f);
    }
    memcpy(s_applied, s_on, sizeof s_on);
}

/* menu.cfg is what the menu shows; state.toml is what the mod system reads at
 * the next start. */
static void save(void)
{
    FILE *f = fopen(CFG, "w");
    if (f) {
        fprintf(f, "show_fps=%d\n", s_fps);
        for (int i = 0; i < game_items(); i++)
            fprintf(f, "%s=%d\n", orbis_menu_items[i].feature, s_on[i]);
        fclose(f);
    }
    f = fopen(STATE, "w");
    if (!f) return;
    fprintf(f, "format_version = 2\n");
    for (int i = 0; i < game_items(); i++) {
        const OrbisMenuItem *m = &orbis_menu_items[i];
        if (m->kind != ORBIS_MENU_MOD) continue;
        fprintf(f, "\n[[feature]]\npackage_id = \"%s\"\nid = \"%s\"\nenabled = %s\n",
                m->package, m->feature, s_on[i] ? "true" : "false");
    }
    fclose(f);
}

int orbis_menu_show_fps(void) { load(); return s_fps; }

/* mod_runtime asks before it runs a vblank plugin (cheats are such plugins) */
int orbis_menu_plugin_allowed(const char *id)
{
    load();
    for (int i = 0; i < game_items(); i++)
        if (orbis_menu_items[i].kind == ORBIS_MENU_CHEAT && !strcmp(id, orbis_menu_items[i].plugin))
            return s_on[i];
    return 1;
}

int orbis_menu_savestate_pending(void) { return s_save_pending; }
void orbis_menu_savestate_done(void) { s_save_pending = 0; }

/* ---- rows ---------------------------------------------------------------- */
static int row_count(void) { return game_items() + 4; }

static int row_kind(int row, int *item)
{
    if (row == 0) return ROW_SAVE;
    if (row == 1) return ROW_FPS;
    if (row < 2 + game_items()) { *item = row - 2; return ROW_GAME; }
    return row == 2 + game_items() ? ROW_RESTART : ROW_BACK;
}

/* ---- the runtime's menu interface ---------------------------------------- */
void psx_runtime_menu_init(void) { load(); }
int psx_runtime_menu_open(void) { load(); s_open = 1; s_cursor = 0; return 1; }
void psx_runtime_menu_close(void) { s_open = 0; }
int psx_runtime_menu_is_open(void) { return s_open; }

void psx_runtime_menu_input(int input, int repeat)
{
    (void)repeat;
    if (!s_open) return;
    int item = 0, kind = row_kind(s_cursor, &item);
    int accept = input == PSX_MENU_ACCEPT;
    int change = accept || input == PSX_MENU_LEFT || input == PSX_MENU_RIGHT;
    if (input == PSX_MENU_BACK || input == PSX_MENU_TOGGLE) s_open = 0;
    else if (input == PSX_MENU_UP) s_cursor = (s_cursor + row_count() - 1) % row_count();
    else if (input == PSX_MENU_DOWN) s_cursor = (s_cursor + 1) % row_count();
    else if (kind == ROW_FPS && change) { s_fps = !s_fps; save(); }
    else if (kind == ROW_GAME && change) { s_on[item] = !s_on[item]; save(); }
    else if (kind == ROW_SAVE && accept) { s_save_pending = 1; s_open = 0; }
    else if (kind == ROW_BACK && accept) s_open = 0;
    else if (kind == ROW_RESTART && accept) sceSystemServiceLoadExec("/app0/eboot.bin", NULL);
}

int psx_runtime_menu_selected_disc(void) { return 0; }
int psx_runtime_menu_select_disc(int disc) { (void)disc; return 0; }
int psx_runtime_menu_insert(void) { return 0; }
struct RecompRuntimeUi *psx_runtime_menu_model(void) { return NULL; }
void psx_runtime_menu_set_fallback_enabled(int enabled) { (void)enabled; }
void psx_runtime_menu_set_host(const PsxRuntimeMenuHost *host) { (void)host; }
int psx_runtime_menu_overlay_image(const uint32_t **pixels, int *w, int *h)
{
    (void)pixels; (void)w; (void)h;
    return 0;
}

/* ---- drawing ------------------------------------------------------------- */
/* 5x7 font, one byte per row, bit 4 = left pixel */
static const struct { char c; unsigned char row[7]; } FONT[] = {
    {'A',{14,17,17,31,17,17,17}}, {'B',{30,17,17,30,17,17,30}}, {'C',{14,17,16,16,16,17,14}},
    {'D',{30,17,17,17,17,17,30}}, {'E',{31,16,16,30,16,16,31}}, {'F',{31,16,16,30,16,16,16}},
    {'G',{14,17,16,23,17,17,14}}, {'H',{17,17,17,31,17,17,17}}, {'I',{14,4,4,4,4,4,14}},
    {'J',{7,2,2,2,2,18,12}},      {'K',{17,18,20,24,20,18,17}}, {'L',{16,16,16,16,16,16,31}},
    {'M',{17,27,21,21,17,17,17}}, {'N',{17,25,21,19,17,17,17}}, {'O',{14,17,17,17,17,17,14}},
    {'P',{30,17,17,30,16,16,16}}, {'Q',{14,17,17,17,21,18,13}}, {'R',{30,17,17,30,20,18,17}},
    {'S',{15,16,16,14,1,1,30}},   {'T',{31,4,4,4,4,4,4}},       {'U',{17,17,17,17,17,17,14}},
    {'V',{17,17,17,17,17,10,4}},  {'W',{17,17,17,21,21,21,10}}, {'X',{17,17,10,4,10,17,17}},
    {'Y',{17,17,10,4,4,4,4}},     {'Z',{31,1,2,4,8,16,31}},
    {'0',{14,17,19,21,25,17,14}}, {'1',{4,12,4,4,4,4,14}},      {'2',{14,17,1,2,4,8,31}},
    {'3',{31,2,4,2,1,17,14}},     {'4',{2,6,10,18,31,2,2}},     {'5',{31,16,30,1,1,17,14}},
    {'6',{6,8,16,30,17,17,14}},   {'7',{31,1,2,4,8,8,8}},       {'8',{14,17,17,14,17,17,14}},
    {'9',{14,17,17,15,1,2,12}},
    {'/',{1,1,2,4,8,16,16}},      {'-',{0,0,0,31,0,0,0}},       {':',{0,4,0,0,0,4,0}},
    {'*',{0,21,14,31,14,21,0}},   {'>',{8,4,2,1,2,4,8}},        {'+',{0,4,4,31,4,4,0}},
};

static uint32_t s_image[W * H];

static void rect(int x, int y, int w, int h, uint32_t color)
{
    for (int j = y; j < y + h && j < H; j++)
        for (int i = x; i < x + w && i < W; i++) s_image[j * W + i] = color;
}

static void text(int x, int y, const char *s, uint32_t color)
{
    for (; *s; s++, x += 6)
        for (size_t g = 0; g < sizeof FONT / sizeof FONT[0]; g++) {
            if (FONT[g].c != *s) continue;
            for (int j = 0; j < 7; j++)
                for (int i = 0; i < 5; i++)
                    if (FONT[g].row[j] & (16 >> i)) s_image[(y + j) * W + x + i] = color;
            break;
        }
}

static void paint(void)
{
    const uint32_t panel = 0xFF10151C, edge = 0xFF5A6B80, white = 0xFFE8E8E8,
                   grey = 0xFF8A94A0, yellow = 0xFFFFD84A, bar = 0xFF2C3A4D;
    int rows = row_count(), pitch = 13, height = rows * pitch + 56;
    int top = (H - height) / 2, left = 90, width = 300;
    memset(s_image, 0, sizeof s_image);
    rect(left - 2, top - 2, width + 4, height + 4, edge);
    rect(left, top, width, height, panel);
    text(left + 12, top + 9, "MENUE", yellow);
    int restart = 0;
    for (int row = 0; row < rows; row++) {
        int y = top + 28 + row * pitch, item = 0, kind = row_kind(row, &item);
        const char *label = "", *value = "";
        if (kind == ROW_SAVE) label = "SPEICHERN / LADEN";
        else if (kind == ROW_FPS) { label = "FPS-ANZEIGE"; value = s_fps ? "AN" : "AUS"; }
        else if (kind == ROW_GAME) {
            label = orbis_menu_items[item].label;
            value = s_on[item] ? "AN" : "AUS";
            if (s_on[item] != s_applied[item] && orbis_menu_items[item].kind == ORBIS_MENU_MOD) {
                value = s_on[item] ? "AN *" : "AUS *";
                restart = 1;
            }
        }
        else if (kind == ROW_RESTART) label = "SPIEL NEU STARTEN";
        else label = "ZURUECK";
        if (row == s_cursor) rect(left + 6, y - 3, width - 12, pitch, bar);
        text(left + 12, y, label, row == s_cursor ? yellow : white);
        text(left + width - 12 - (int)strlen(value) * 6, y, value, value[0] == 'A' && value[1] == 'N' ? white : grey);
    }
    text(left + 12, top + height - 17,
         restart ? "* GILT NACH NEUSTART - VORHER SPEICHERN" : "KREUZ: WAEHLEN   KREIS: ZURUECK",
         restart ? yellow : grey);
}

/* called while the game is paused, after the held frame has been drawn */
void orbis_menu_draw(SDL_Renderer *r)
{
    static SDL_Texture *texture;
    if (!s_open) return;
    if (!texture) {
        texture = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, H);
        if (!texture) return;
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    }
    paint();
    SDL_UpdateTexture(texture, NULL, s_image, W * 4);
    int lw = 0, lh = 0;
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    if (lw) SDL_RenderSetLogicalSize(r, 0, 0);
    SDL_RenderCopy(r, texture, NULL, NULL);
    if (lw) SDL_RenderSetLogicalSize(r, lw, lh);
}
