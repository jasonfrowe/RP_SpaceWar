#include <rp6502.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include "gen/assets.h"
#include "gen/sfx_ids.h"
#include "input.h"
#include "math_fixed.h"
#include "music.h"
#include "sfx.h"
#include "spacewar.h"
#include "video.h"

uint8_t g_frame = 0;

typedef enum {
    GM_TITLE = 0,
    GM_BATTLE
} game_mode_t;

static game_mode_t g_mode = GM_TITLE;
static uint8_t menu_sel = 0;
static uint16_t title_ticks = 0;

#define MENU_ROWS 6
#define ROW_QUIT  5
/* QUIT is there only if a launcher started us: without one, exit() stops a MiSTer, a Pocket, RetroArch or a web page for good */
static uint8_t menu_rows;

static const char *const grav_names[4] = {
    "PLANET+GRAV", "PLANET ONLY", "REPULSOR   ", "DEEP SPACE "
};

static void title_draw_row(uint8_t i)
{
    uint8_t r = (uint8_t)(12 + i * 2);
    bool sel = (i == menu_sel);
    uint8_t bg = sel ? C_FRAME : C_PANEL;
    txt_fill(4, r, 32, bg);
    txt_str(5, r, sel ? ">>" : "  ", C_GOLD, bg);

    if (i == 0) {
        txt_str(8, r, "PLAYERS: < ", C_GREY, bg);
        txt_str(19, r, g_cfg.mode ? "1P VS ROBOT" : "2P BATTLE  ", C_CYAN, bg);
        txt_str(30, r, " >", C_GREY, bg);
    } else if (i == 1) {
        txt_str(8, r, "GRAVITY: < ", C_GREY, bg);
        txt_str(19, r, grav_names[g_cfg.grav], g_cfg.grav == 2 ? C_MAGENTA : C_GOLD, bg);
        txt_str(30, r, " >", C_GREY, bg);
    } else if (i == 2) {
        txt_str(8, r, "BORDERS: < ", C_GREY, bg);
        txt_str(19, r, g_cfg.wrap ? "BOUNCE WALL" : "WRAP EDGES ", C_ORANGE, bg);
        txt_str(30, r, " >", C_GREY, bg);
    } else if (i == 3) {
        txt_str(8, r, "MUSIC  : < ", C_GREY, bg);
        txt_str(19, r, g_cfg.music ? "OPL2 FM ON " : "SFX ONLY   ", C_GREEN, bg);
        txt_str(30, r, " >", C_GREY, bg);
    } else if (i == ROW_QUIT) {
        txt_str(18, r, "QUIT", sel ? C_GOLD : C_GREY, bg);
    } else {
        txt_str(11, r, "PRESS [A] TO LAUNCH", sel ? C_GOLD : C_WHITE, bg);
    }
}

static void title_draw_full(void)
{
    txt_clear(C_TRANS);
    txt_box(4, 1, 30, 5, C_CYAN, C_PANEL);
    txt_center(2, "S  P  A  C  E  W  A  R  ", C_GOLD, C_PANEL);
    txt_center(4, "1985 B. SEILER - RP6502 ", C_CYAN, C_PANEL);

    /* Match Wins Tally next to Showcase Ships (row 8) */
    txt_str(8, 8, "NEEDLE =", C_CYAN, C_TRANS);
    txt_num(17, 8, g_stats.p1_total_wins, 2, C_WHITE, C_TRANS);
    txt_str(24, 8, "WEDGE =", C_ORANGE, C_TRANS);
    txt_num(32, 8, g_stats.p2_total_wins, 2, C_WHITE, C_TRANS);

    txt_box(3, 10, 34, 15, C_FRAME, C_PANEL);
    for (uint8_t i = 0; i < menu_rows; i++)
        title_draw_row(i);

    txt_center(26, "P1: WASD/PAD1  A:PHASER X:TORP B:HYPER", C_DIM, C_TRANS);
    txt_center(27, "P2: ARROWS/PAD2  J/,  K/.  L/SLASH    ", C_DIM, C_TRANS);
    txt_center(29, "PICOCOMPUTER 6502  -  OPL2 FM AUDIO", C_TEAL, C_TRANS);
}

static void enter_title(void)
{
    g_mode = GM_TITLE;
    title_ticks = 0;
    video_set_mode(VID_MODE_MENU);
    title_draw_full();
    if (g_cfg.music)
        music_play("ROM:Title.vgm");
    else
        music_stop();
}

static void quit(void)
{
    music_stop();
    exit(0);
}

static void title_choose(uint8_t row)
{
    uint8_t old = menu_sel;
    menu_sel = row;
    sfx_player(SFX_BLIP, SFX_PRI_LOW);
    title_draw_row(old);
    title_draw_row(menu_sel);
}

static void title_update(void)
{
    title_ticks++;
    video_twinkle_stars(g_frame);

    /* Showcase sprites: rotating Needle (left), rotating Wedge (right), pulsing Sun (top-right) */
    uint8_t h1 = (uint8_t)((title_ticks >> 3) & 15u);
    uint8_t h2 = (uint8_t)((8u - (title_ticks >> 3)) & 15u);
    uint8_t sf = (uint8_t)((title_ticks >> 3) & 3u);
    spr_place(0, (uint16_t)(XRAM_IMG_NEEDLE + (uint16_t)h1 * NEEDLE_FRAME_BYTES), PAL_NEEDLE,
              MODE5_SIZE(NEEDLE_W, NEEDLE_H), MODE5_4BPP, 40, 60);
    spr_place(1, (uint16_t)(XRAM_IMG_WEDGE + (uint16_t)h2 * WEDGE_FRAME_BYTES), PAL_WEDGE,
              MODE5_SIZE(WEDGE_W, WEDGE_H), MODE5_4BPP, 168, 60);
    spr_place(2, (uint16_t)(XRAM_IMG_SUN + (uint16_t)sf * SUN_FRAME_BYTES),
              g_cfg.grav == 2 ? PAL_REPULSOR : PAL_SUN,
              MODE5_SIZE(SUN_W, SUN_H), MODE5_4BPP, 286, 16);

    uint16_t p = in_pressed[0];
    if (p & IN_UP) {
        title_choose((menu_sel == 0) ? (uint8_t)(menu_rows - 1) : (uint8_t)(menu_sel - 1));
    } else if (p & IN_DOWN) {
        title_choose((uint8_t)((menu_sel + 1) % menu_rows));
    } else if (p & (IN_ESC | IN_BACK)) {
        if (menu_rows > ROW_QUIT) title_choose(ROW_QUIT);
    } else if (p & (IN_LEFT | IN_RIGHT)) {
        int8_t d = (p & IN_RIGHT) ? 1 : -1;
        if (menu_sel == 0)      g_cfg.mode ^= 1u;
        else if (menu_sel == 1) g_cfg.grav = (uint8_t)((g_cfg.grav + 4 + d) & 3u);
        else if (menu_sel == 2) g_cfg.wrap ^= 1u;
        else if (menu_sel == 3) {
            g_cfg.music ^= 1u;
            if (g_cfg.music) music_play("ROM:Title.vgm");
            else music_stop();
        }
        sfx_player(SFX_BLIP, SFX_PRI_LOW);
        title_draw_row(menu_sel);
    } else if (p & (IN_PHASER | IN_START)) {
        if (menu_sel == ROW_QUIT) quit();
        sfx_player(SFX_ROUND, SFX_PRI_EVENT);
        g_mode = GM_BATTLE;
        battle_enter();
    }
}

int main(void)
{
    menu_rows = ria_attr_get(RIA_ATTR_LAUNCHER) > 0 ? MENU_ROWS : ROW_QUIT;
    video_init();
    input_init();
    music_init();
    sfx_init();
    rng_seed(0x53576502u ^ (uint32_t)ria_vsync());
    stats_load();
    enter_title();

    uint8_t vs = ria_vsync();
    while (1) {
        uint8_t now;
        while ((now = ria_vsync()) == vs)
            ;
        vs = now;

        video_commit();
        music_update();
        sfx_update();
        input_update(g_mode == GM_BATTLE && g_cfg.mode == 0);
        g_frame++;

        if (g_mode == GM_TITLE) {
            title_update();
        } else {
            sw_action_t act = battle_update();
            if (act == SW_QUIT_TITLE)
                enter_title();
            else if (act == SW_QUIT_GAME)
                quit();
        }
    }
    return 0;
}
