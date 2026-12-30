#include <rp6502.h>
#include <string.h>
#include "gen/assets.h"
#include "video.h"

#define SPR_HIDDEN_Y (-64)

mode5_csprite_t spr[SPR_TOTAL_COUNT];
static bool spr_dirty;
static mode2_config_t bg0_cfg, hud_top_bg_cfg;
static mode1_4bpp_data_t txt_row_tmp[TXT_COLS];

static void put_cell(mode1_4bpp_data_t *c, uint8_t ch, uint8_t fg, uint8_t bg)
{
    c->glyph_code = ch;
    c->bg_fg_index = (uint8_t)(((bg & 0x0Fu) << 4) | (fg & 0x0Fu));
}

static void write_mode1_cfg(uint16_t addr, int16_t y, int16_t w, int16_t h, uint16_t data)
{
    mode1_config_t cfg = {
        .x_wrap = false,
        .y_wrap = false,
        .x_pos_px = 0,
        .y_pos_px = y,
        .width_chars = w,
        .height_chars = h,
        .xram_data_ptr = data,
        .xram_palette_ptr = PAL_ADDR(PAL_HUD),
        .xram_font_ptr = 0xFFFFu,
    };
    xram0_write(addr, &cfg, sizeof(cfg));
}

static void init_starfield_map(void)
{
    uint8_t *row = (uint8_t *)txt_row_tmp;
    uint16_t s = 0x4C19u;
    for (uint8_t r = 0; r < SPACE_MAP_ROWS; r++) {
        for (uint8_t c = 0; c < SPACE_MAP_COLS; c++) {
            s ^= s << 7;
            s ^= s >> 9;
            s ^= s << 8;
            uint8_t v = (uint8_t)(s & 0x1Fu);
            if (v >= 1 && v <= 6) row[c] = v;
            else if (v == 7 && ((r + c) & 3) == 0) row[c] = 7;
            else row[c] = 0;
        }
        xram0_write((uint16_t)(XRAM_MAP_SPACE + (uint16_t)r * SPACE_MAP_COLS), row, SPACE_MAP_COLS);
    }
}

void video_init(void)
{
    xreg_vga_canvas(CANVAS_320X240);
    init_starfield_map();

    write_mode1_cfg(XRAM_TXT_CONFIG, 0, TXT_COLS, TXT_ROWS, XRAM_TXT);
    write_mode1_cfg(XRAM_HUD_TOP_CONFIG, 0, TXT_COLS, HUD_TOP_ROWS, XRAM_HUD_TOP);
    write_mode1_cfg(XRAM_MSG_CONFIG, MSG_Y, TXT_COLS, MSG_ROWS, XRAM_MSG);

    hud_top_bg_cfg.x_wrap = false;
    hud_top_bg_cfg.y_wrap = false;
    hud_top_bg_cfg.x_pos_px = 0;
    hud_top_bg_cfg.y_pos_px = 0;
    hud_top_bg_cfg.width_tiles = TXT_COLS;
    hud_top_bg_cfg.height_tiles = HUD_TOP_ROWS;
    hud_top_bg_cfg.xram_data_ptr = XRAM_MAP_HUD_TOP;
    hud_top_bg_cfg.xram_palette_ptr = PAL_ADDR(PAL_HUD);
    hud_top_bg_cfg.xram_tile_ptr = XRAM_TILES_HUD;
    xram0_write(XRAM_HUD_TOP_BG_CFG, &hud_top_bg_cfg, sizeof(hud_top_bg_cfg));

    bg0_cfg.x_wrap = true;
    bg0_cfg.y_wrap = false;
    bg0_cfg.x_pos_px = 0;
    bg0_cfg.y_pos_px = 0;
    bg0_cfg.width_tiles = SPACE_MAP_COLS;
    bg0_cfg.height_tiles = SPACE_MAP_ROWS;
    bg0_cfg.xram_data_ptr = XRAM_MAP_SPACE;
    bg0_cfg.xram_palette_ptr = PAL_ADDR(PAL_SPACE_BG);
    bg0_cfg.xram_tile_ptr = XRAM_TILES_SPACE;
    xram0_write(XRAM_BG0_CONFIG, &bg0_cfg, sizeof(bg0_cfg));

    spr_hide_all();
    txt_clear(C_TRANS);
    hud_top_clear();
    msg_clear();
    video_commit();
}

void video_set_mode(vid_mode_t mode)
{
    xreg_vga_canvas(CANVAS_320X240);
    spr_hide_all();
    msg_clear();

    if (mode == VID_MODE_MENU) {
        xreg_vga_mode2(MODE2_4BPP | MODE2_8X8, XRAM_BG0_CONFIG, 0, 0, SCREEN_H);
        xreg_vga_mode5(MODE5_CUSTOM, XRAM_SPR, SPR_TOTAL_COUNT, 1, 0, SCREEN_H);
        xreg_vga_mode1(MODE1_4BPP | MODE1_8X8, XRAM_TXT_CONFIG, 2, 0, SCREEN_H);
    } else if (mode == VID_MODE_BATTLE) {
        xreg_vga_mode2(MODE2_4BPP | MODE2_8X8, XRAM_HUD_TOP_BG_CFG, 0, 0, 16);
        xreg_vga_mode2(MODE2_4BPP | MODE2_8X8, XRAM_BG0_CONFIG, 0, 16, SCREEN_H);
        xreg_vga_mode5(MODE5_CUSTOM, XRAM_SPR, SPR_TOTAL_COUNT, 1, 16, SCREEN_H);
        xreg_vga_mode1(MODE1_4BPP | MODE1_8X8, XRAM_HUD_TOP_CONFIG, 2, 0, 16);
        xreg_vga_mode1(MODE1_4BPP | MODE1_8X8, XRAM_MSG_CONFIG, 2, MSG_Y, MSG_Y + MSG_ROWS * 8);
    }
    video_commit();
}

void video_twinkle_stars(uint8_t frame)
{
    if ((frame & 7u) != 0) return;
    static const uint16_t tw[4] = { 0xFEBFu, 0x798Fu, 0x4A7Fu, 0x3926u };
    uint8_t p = (frame >> 3) & 3u;
    uint16_t c[4];
    for (uint8_t i = 0; i < 4; i++)
        c[i] = tw[(i + p) & 3u];
    xram0_write((uint16_t)(PAL_ADDR(PAL_SPACE_BG) + 9u * 2u), c, sizeof(c));
}

void video_commit(void)
{
    if (spr_dirty) {
        xram0_write(XRAM_SPR, spr, sizeof(spr));
        spr_dirty = false;
    }
}

void spr_hide_all(void)
{
    for (uint8_t i = 0; i < SPR_TOTAL_COUNT; i++) {
        spr[i].x_pos_px = 0;
        spr[i].y_pos_px = SPR_HIDDEN_Y;
        spr[i].xram_sprite_ptr = XRAM_IMG_PHASER;
        spr[i].palette_ptr = PAL_ADDR(PAL_SUN);
        spr[i].width_height = MODE5_SIZE(8, 8);
        spr[i].options = MODE5_4BPP;
    }
    spr_dirty = true;
}

void spr_place(uint8_t idx, uint16_t img_addr, uint8_t pal, uint8_t wh,
               uint8_t opt, int16_t x, int16_t y)
{
    if (idx >= SPR_TOTAL_COUNT) return;
    mode5_csprite_t *s = &spr[idx];
    if (x <= -32 || x >= SCREEN_W || y <= -32 || y >= SCREEN_H) {
        s->y_pos_px = SPR_HIDDEN_Y;
    } else {
        s->x_pos_px = x;
        s->y_pos_px = y;
        s->xram_sprite_ptr = img_addr;
        s->palette_ptr = PAL_ADDR(pal);
        s->width_height = wh;
        s->options = opt;
    }
    spr_dirty = true;
}

static void fmt_u32(char *buf, uint32_t val, uint8_t width)
{
    buf[width] = '\0';
    for (int8_t i = (int8_t)width - 1; i >= 0; i--) {
        buf[i] = (char)('0' + (val % 10u));
        val /= 10u;
    }
}

void txt_fill(uint8_t col, uint8_t row, uint8_t w, uint8_t bg)
{
    if (row >= TXT_ROWS || col >= TXT_COLS) return;
    if ((uint8_t)(col + w) > TXT_COLS) w = (uint8_t)(TXT_COLS - col);
    for (uint8_t i = 0; i < w; i++)
        put_cell(&txt_row_tmp[i], ' ', C_WHITE, bg);
    xram0_write((uint16_t)(XRAM_TXT + ((uint16_t)row * TXT_COLS + col) * 2u), txt_row_tmp, (uint16_t)w * 2u);
}

void txt_clear(uint8_t bg)
{
    for (uint8_t c = 0; c < TXT_COLS; c++)
        put_cell(&txt_row_tmp[c], ' ', C_WHITE, bg);
    for (uint8_t r = 0; r < TXT_ROWS; r++)
        xram0_write((uint16_t)(XRAM_TXT + (uint16_t)r * TXT_COLS * 2u), txt_row_tmp, sizeof(txt_row_tmp));
}

void txt_put(uint8_t col, uint8_t row, uint8_t ch, uint8_t fg, uint8_t bg)
{
    if (col < TXT_COLS && row < TXT_ROWS) {
        mode1_4bpp_data_t cell;
        put_cell(&cell, ch, fg, bg);
        xram0_write((uint16_t)(XRAM_TXT + ((uint16_t)row * TXT_COLS + col) * 2u), &cell, 2);
    }
}

void txt_str(uint8_t col, uint8_t row, const char *s, uint8_t fg, uint8_t bg)
{
    if (row >= TXT_ROWS || col >= TXT_COLS) return;
    uint8_t n = 0;
    while (*s && (uint8_t)(col + n) < TXT_COLS)
        put_cell(&txt_row_tmp[n++], (uint8_t)*s++, fg, bg);
    if (n)
        xram0_write((uint16_t)(XRAM_TXT + ((uint16_t)row * TXT_COLS + col) * 2u), txt_row_tmp, (uint16_t)n * 2u);
}

void txt_center(uint8_t row, const char *s, uint8_t fg, uint8_t bg)
{
    uint8_t len = (uint8_t)strlen(s);
    uint8_t col = (len < TXT_COLS) ? (uint8_t)((TXT_COLS - len) / 2u) : 0;
    txt_str(col, row, s, fg, bg);
}

void txt_num(uint8_t col, uint8_t row, uint32_t val, uint8_t width, uint8_t fg, uint8_t bg)
{
    char buf[12];
    fmt_u32(buf, val, width);
    txt_str(col, row, buf, fg, bg);
}

void txt_box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t fg, uint8_t bg)
{
    if (w < 2 || h < 2) return;
    txt_put(x, y, 218, fg, bg);
    txt_put(x + w - 1, y, 191, fg, bg);
    txt_put(x, y + h - 1, 192, fg, bg);
    txt_put(x + w - 1, y + h - 1, 217, fg, bg);
    for (uint8_t c = 1; c < w - 1; c++) {
        txt_put(x + c, y, 196, fg, bg);
        txt_put(x + c, y + h - 1, 196, fg, bg);
    }
    for (uint8_t r = 1; r < h - 1; r++) {
        txt_put(x, y + r, 179, fg, bg);
        txt_put(x + w - 1, y + r, 179, fg, bg);
        txt_fill(x + 1, y + r, (uint8_t)(w - 2u), bg);
    }
}

void hud_top_clear(void)
{
    uint8_t *row = (uint8_t *)txt_row_tmp;
    memset(row, HT_PANEL, TXT_COLS);
    xram0_write(XRAM_MAP_HUD_TOP, row, TXT_COLS);
    memset(row, HT_TOP_RIM, TXT_COLS);
    xram0_write((uint16_t)(XRAM_MAP_HUD_TOP + TXT_COLS), row, TXT_COLS);
    for (uint8_t c = 0; c < TXT_COLS; c++)
        put_cell(&txt_row_tmp[c], ' ', C_WHITE, C_TRANS);
    xram0_write(XRAM_HUD_TOP, txt_row_tmp, sizeof(txt_row_tmp));
    xram0_write((uint16_t)(XRAM_HUD_TOP + TXT_COLS * 2u), txt_row_tmp, sizeof(txt_row_tmp));
}

void hud_top_tile(uint8_t col, uint8_t row, uint8_t tile)
{
    if (col < TXT_COLS && row < HUD_TOP_ROWS)
        xram0_poke8((uint16_t)(XRAM_MAP_HUD_TOP + (uint16_t)row * TXT_COLS + col), tile);
}

void hud_top_str(uint8_t col, uint8_t row, const char *s, uint8_t fg)
{
    if (row >= HUD_TOP_ROWS || col >= TXT_COLS) return;
    uint8_t n = 0;
    while (*s && (uint8_t)(col + n) < TXT_COLS)
        put_cell(&txt_row_tmp[n++], (uint8_t)*s++, fg, C_TRANS);
    if (n)
        xram0_write((uint16_t)(XRAM_HUD_TOP + ((uint16_t)row * TXT_COLS + col) * 2u), txt_row_tmp, (uint16_t)n * 2u);
}

void hud_top_num(uint8_t col, uint8_t row, uint32_t val, uint8_t width, uint8_t fg)
{
    char buf[12];
    fmt_u32(buf, val, width);
    hud_top_str(col, row, buf, fg);
}

void hud_top_bar(uint8_t col, uint8_t row, uint8_t cells, uint8_t val, uint8_t maxv, uint8_t base_tile)
{
    if (row >= HUD_TOP_ROWS || col >= TXT_COLS) return;
    if (maxv == 0) maxv = 1;
    uint16_t steps = (uint16_t)val * cells * 4u / maxv;
    uint8_t *tiles = (uint8_t *)txt_row_tmp;
    uint8_t n = 0;
    for (uint8_t i = 0; i < cells && (uint8_t)(col + i) < TXT_COLS; i++) {
        if (steps >= 4) {
            tiles[n++] = (uint8_t)(base_tile + 3u);
            steps -= 4;
        } else if (steps > 0) {
            tiles[n++] = (uint8_t)(base_tile + steps - 1u);
            steps = 0;
        } else {
            tiles[n++] = HT_BAR_EMPTY;
        }
    }
    if (n)
        xram0_write((uint16_t)(XRAM_MAP_HUD_TOP + (uint16_t)row * TXT_COLS + col), tiles, n);
}

void msg_clear(void)
{
    for (uint8_t c = 0; c < TXT_COLS; c++)
        put_cell(&txt_row_tmp[c], ' ', C_WHITE, C_TRANS);
    for (uint8_t r = 0; r < MSG_ROWS; r++)
        xram0_write((uint16_t)(XRAM_MSG + (uint16_t)r * TXT_COLS * 2u), txt_row_tmp, sizeof(txt_row_tmp));
}

void msg_center(uint8_t row, const char *s, uint8_t fg)
{
    if (row >= MSG_ROWS) return;
    for (uint8_t c = 0; c < TXT_COLS; c++)
        put_cell(&txt_row_tmp[c], ' ', C_WHITE, C_TRANS);
    uint8_t len = (uint8_t)strlen(s);
    if (len > 0) {
        uint8_t pad_len = (uint8_t)(len + 4u);
        uint8_t col = (pad_len < TXT_COLS) ? (uint8_t)((TXT_COLS - pad_len) / 2u) : 0;
        if (pad_len < TXT_COLS) {
            put_cell(&txt_row_tmp[col], 17, C_CYAN, C_FRAME);
            put_cell(&txt_row_tmp[col + 1], ' ', fg, C_PANEL);
            for (uint8_t i = 0; i < len; i++)
                put_cell(&txt_row_tmp[col + 2 + i], (uint8_t)s[i], fg, C_PANEL);
            put_cell(&txt_row_tmp[col + 2 + len], ' ', fg, C_PANEL);
            put_cell(&txt_row_tmp[col + 3 + len], 16, C_CYAN, C_FRAME);
        } else {
            for (uint8_t i = 0; i < len && i < TXT_COLS; i++)
                put_cell(&txt_row_tmp[i], (uint8_t)s[i], fg, C_PANEL);
        }
    }
    xram0_write((uint16_t)(XRAM_MSG + (uint16_t)row * TXT_COLS * 2u), txt_row_tmp, sizeof(txt_row_tmp));
}

void msg_line(uint8_t row, const char *s, uint8_t w, uint8_t fg, uint8_t bg)
{
    if (row >= MSG_ROWS) return;
    for (uint8_t c = 0; c < w; c++)
        put_cell(&txt_row_tmp[c], *s ? (uint8_t)*s++ : ' ', fg, bg);
    xram0_write((uint16_t)(XRAM_MSG + ((uint16_t)row * TXT_COLS + (TXT_COLS - w) / 2u) * 2u), txt_row_tmp, (uint16_t)w * 2u);
}
