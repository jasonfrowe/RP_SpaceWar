#ifndef VIDEO_H
#define VIDEO_H

#include <stdbool.h>
#include <stdint.h>
#include "xram.h"

typedef enum {
    VID_MODE_NONE = 0,
    VID_MODE_MENU,   /* Plane 0 starfield + Plane 1 sprites + Plane 2 40x30 text */
    VID_MODE_BATTLE  /* Plane 0 starfield & 4bpp top HUD + Plane 1 sprites + Plane 2 HUD text & banner */
} vid_mode_t;

/* Custom 4bpp HUD Tile IDs (matching tools/gen_art.py make_hud_tiles) */
#define HT_PANEL     0u
#define HT_TOP_RIM   1u
#define HT_DIV       2u
#define HT_BAR_EMPTY 3u
#define HT_BAR_CYAN  4u   /* 4..7   */
#define HT_BAR_ORG   8u   /* 8..11  */
#define HT_BAR_GREEN 12u  /* 12..15 */
#define HT_BAR_GOLD  16u  /* 16..19 */
#define HT_BAR_RED   20u  /* 20..23 */

extern mode5_csprite_t spr[SPR_TOTAL_COUNT];

void video_init(void);
void video_set_mode(vid_mode_t mode);
void video_commit(void);
void video_twinkle_stars(uint8_t frame);

void spr_hide_all(void);
void spr_place(uint8_t idx, uint16_t img_addr, uint8_t pal, uint8_t wh,
               uint8_t opt, int16_t x, int16_t y);

void txt_clear(uint8_t bg);
void txt_fill(uint8_t col, uint8_t row, uint8_t w, uint8_t bg);
void txt_put(uint8_t col, uint8_t row, uint8_t ch, uint8_t fg, uint8_t bg);
void txt_str(uint8_t col, uint8_t row, const char *s, uint8_t fg, uint8_t bg);
void txt_center(uint8_t row, const char *s, uint8_t fg, uint8_t bg);
void txt_num(uint8_t col, uint8_t row, uint32_t val, uint8_t width, uint8_t fg, uint8_t bg);
void txt_box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t fg, uint8_t bg);

void hud_top_clear(void);
void hud_top_tile(uint8_t col, uint8_t row, uint8_t tile);
void hud_top_str(uint8_t col, uint8_t row, const char *s, uint8_t fg);
void hud_top_num(uint8_t col, uint8_t row, uint32_t val, uint8_t width, uint8_t fg);
void hud_top_bar(uint8_t col, uint8_t row, uint8_t cells, uint8_t val, uint8_t maxv, uint8_t base_tile);

void msg_clear(void);
void msg_center(uint8_t row, const char *s, uint8_t fg);
/* A line of a menu: w characters wide, in the middle */
void msg_line(uint8_t row, const char *s, uint8_t w, uint8_t fg, uint8_t bg);

#endif /* VIDEO_H */
