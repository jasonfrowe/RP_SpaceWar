/* RP6502 XRAM Layout for RP_SpaceWar */

#ifndef XRAM_H
#define XRAM_H

#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "gen/assets.h"

#define SCREEN_W 320
#define SCREEN_H 240

#define KEYBOARD_NO_KEY 0
#define KEYBOARD_PRESSED(keys, code) ((keys)[(code) >> 3] & (1 << ((code) & 7)))
#define xreg_ria_keyboard(...) xreg(0, 0, 0, __VA_ARGS__)

typedef struct {
    uint8_t keys[32];
} keyboard_t;

#define GAMEPAD_PLAYERS 4
#define GAMEPAD_DPAD_UP    0x01
#define GAMEPAD_DPAD_DOWN  0x02
#define GAMEPAD_DPAD_LEFT  0x04
#define GAMEPAD_DPAD_RIGHT 0x08
#define GAMEPAD_FEAT_CONNECTED 0x80

#define GAMEPAD_BTN0_A  0x01
#define GAMEPAD_BTN0_B  0x02
#define GAMEPAD_BTN0_C  0x04
#define GAMEPAD_BTN0_X  0x08
#define GAMEPAD_BTN0_Y  0x10
#define GAMEPAD_BTN0_Z  0x20
#define GAMEPAD_BTN0_L1 0x40
#define GAMEPAD_BTN0_R1 0x80

#define GAMEPAD_BTN1_SELECT 0x04
#define GAMEPAD_BTN1_START  0x08

#define xreg_ria_gamepad(...) xreg(0, 0, 2, __VA_ARGS__)

typedef struct {
    uint8_t dpad;
    uint8_t sticks;
    uint8_t btn0;
    uint8_t btn1;
    int8_t lx, ly, rx, ry;
    uint8_t l2, r2;
} gamepad_player_t;

typedef struct {
    gamepad_player_t player[GAMEPAD_PLAYERS];
} gamepad_t;

#define xreg_ria_opl(...) xreg(0, 1, 1, __VA_ARGS__)

typedef struct {
    uint8_t reg[256];
} opl_t;

#define xreg_vga_canvas(...) xreg(1, 0, 0, __VA_ARGS__)
#define CANVAS_320X240 1

#define xreg_vga_mode1(...) xreg(1, 0, 1, 1, __VA_ARGS__)
#define MODE1_4BPP 0x02
#define MODE1_8X8  0x00

typedef struct {
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_chars;
    int16_t height_chars;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_font_ptr;
} mode1_config_t;

typedef struct {
    uint8_t glyph_code;
    uint8_t bg_fg_index;
} mode1_4bpp_data_t;

#define xreg_vga_mode2(...) xreg(1, 0, 1, 2, __VA_ARGS__)
#define MODE2_4BPP 0x02
#define MODE2_8X8  0x00

typedef struct {
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_tiles;
    int16_t height_tiles;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_tile_ptr;
} mode2_config_t;

#define xreg_vga_mode5(...) xreg(1, 0, 1, 5, __VA_ARGS__)
#define MODE5_4BPP   0x02
#define MODE5_CUSTOM 0x38
#define MODE5_HFLIP  0x10
#define MODE5_VFLIP  0x20
#define MODE5_SIZE(w, h) (uint8_t)(((((h) / 4) - 1) << 4) | (((w) / 4) - 1))

typedef struct {
    int16_t x_pos_px;
    int16_t y_pos_px;
    uint16_t xram_sprite_ptr;
    uint16_t palette_ptr;
    uint8_t width_height;
    uint8_t options;
} mode5_csprite_t;

#define SPR_TOTAL_COUNT 32
#define TXT_COLS        40
#define TXT_ROWS        30
#define HUD_TOP_ROWS    2
#define MSG_ROWS        4
#define MSG_Y           96
#define SPACE_MAP_COLS  40
#define SPACE_MAP_ROWS  30
#define SFX_DATA_MAX    2048

typedef struct {
    uint16_t c[16];
} palette_t;

typedef struct {
    opl_t opl;
    keyboard_t keyboard;
    gamepad_t gamepad;

    mode2_config_t bg0_config;
    mode2_config_t hud_top_bg_config;
    mode1_config_t txt_config;
    mode1_config_t hud_top_config;
    mode1_config_t msg_config;

    mode5_csprite_t spr[SPR_TOTAL_COUNT];
    palette_t palettes[PAL_COUNT];

    mode1_4bpp_data_t txt[TXT_ROWS][TXT_COLS];
    mode1_4bpp_data_t hud_top[HUD_TOP_ROWS][TXT_COLS];
    mode1_4bpp_data_t msg[MSG_ROWS][TXT_COLS];

    uint8_t img_needle[NEEDLE_TOTAL_BYTES];
    uint8_t img_wedge[WEDGE_TOTAL_BYTES];
    uint8_t img_sun[SUN_TOTAL_BYTES];
    uint8_t img_phaser[PHASER_TOTAL_BYTES];
    uint8_t img_torp[TORP_TOTAL_BYTES];
    uint8_t img_flame[FLAME_TOTAL_BYTES];
    uint8_t img_shield[SHIELD_TOTAL_BYTES];
    uint8_t img_boom[BOOM_TOTAL_BYTES];
    uint8_t tiles_space[TILES_SPACE_TOTAL_BYTES];
    uint8_t tiles_hud[TILES_HUD_TOTAL_BYTES];

    uint8_t map_space[SPACE_MAP_ROWS][SPACE_MAP_COLS];
    uint8_t map_hud_top[HUD_TOP_ROWS][TXT_COLS];
    uint8_t sfx_data[SFX_DATA_MAX];
} xram_layout_t;

#define XRAM_OPL            offsetof(xram_layout_t, opl)
_Static_assert((XRAM_OPL & 0xFF) == 0, "OPL2 must be on a page boundary");

#define XRAM_KEYBOARD       offsetof(xram_layout_t, keyboard)
#define XRAM_GAMEPAD        offsetof(xram_layout_t, gamepad)
#define XRAM_BG0_CONFIG     offsetof(xram_layout_t, bg0_config)
#define XRAM_HUD_TOP_BG_CFG offsetof(xram_layout_t, hud_top_bg_config)
#define XRAM_TXT_CONFIG     offsetof(xram_layout_t, txt_config)
#define XRAM_HUD_TOP_CONFIG offsetof(xram_layout_t, hud_top_config)
#define XRAM_MSG_CONFIG     offsetof(xram_layout_t, msg_config)
#define XRAM_SPR            offsetof(xram_layout_t, spr)
#define XRAM_PALETTES       offsetof(xram_layout_t, palettes)
#define XRAM_TXT            offsetof(xram_layout_t, txt)
#define XRAM_HUD_TOP        offsetof(xram_layout_t, hud_top)
#define XRAM_MSG            offsetof(xram_layout_t, msg)

#define XRAM_IMG_NEEDLE     offsetof(xram_layout_t, img_needle)
#define XRAM_IMG_WEDGE      offsetof(xram_layout_t, img_wedge)
#define XRAM_IMG_SUN        offsetof(xram_layout_t, img_sun)
#define XRAM_IMG_PHASER     offsetof(xram_layout_t, img_phaser)
#define XRAM_IMG_TORP       offsetof(xram_layout_t, img_torp)
#define XRAM_IMG_FLAME      offsetof(xram_layout_t, img_flame)
#define XRAM_IMG_SHIELD     offsetof(xram_layout_t, img_shield)
#define XRAM_IMG_BOOM       offsetof(xram_layout_t, img_boom)
#define XRAM_TILES_SPACE    offsetof(xram_layout_t, tiles_space)
#define XRAM_TILES_HUD      offsetof(xram_layout_t, tiles_hud)
#define XRAM_MAP_SPACE      offsetof(xram_layout_t, map_space)
#define XRAM_MAP_HUD_TOP    offsetof(xram_layout_t, map_hud_top)
#define XRAM_SFX_DATA       offsetof(xram_layout_t, sfx_data)

#define PAL_ADDR(p) (uint16_t)(XRAM_PALETTES + (uint16_t)(p) * sizeof(palette_t))

_Static_assert(sizeof(xram_layout_t) <= 0xFF00u, "xram_layout_t exceeds XRAM budget");

#endif /* XRAM_H */
