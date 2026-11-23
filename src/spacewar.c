#include <fcntl.h>
#include <rp6502.h>
#include <string.h>
#include <unistd.h>
#include "gen/assets.h"
#include "gen/sfx_ids.h"
#include "input.h"
#include "math_fixed.h"
#include "music.h"
#include "sfx.h"
#include "spacewar.h"
#include "video.h"

/* ------------------------------------------------------------------ */
/* Arena & Physics Constants (12.4 pos, 8.8 vel, 256-step angle)      */
/* ------------------------------------------------------------------ */

#define TO_FP(v)   ((int16_t)((int16_t)(v) << 4))
#define FROM_FP(v) ((int16_t)((v) >> 4))

#define X_MIN      8
#define X_MAX      312
#define Y_MIN      20
#define Y_MAX      232
#define SUN_X      160
#define SUN_Y      126
#define SUN_RAD    11

#define THRUST_ACC   12   /* 8.8 velocity per frame */
#define MAX_VEL      640  /* 2.5 px/frame */
#define ROT_SPEED    3    /* 256-step angle per frame (~1.4s / 360 deg) */
#define GRAV_K       17600u

#define MAX_TORPS    12   /* 0..5 = P1, 6..11 = P2 */
#define TORP_SPEED   360  /* ~1.4 px/frame + ship vel */
#define TORP_LIFE    180
#define TORP_ARM     164  /* self-armed after 16 frames */
#define PHASER_SPEED 1152 /* 4.5 px/frame */
#define PHASER_LIFE  36
#define MATCH_WINS   5

/* ------------------------------------------------------------------ */
/* Persistent All-Time Stats (SAVE:sw_stats.dat)                      */
/* ------------------------------------------------------------------ */

sw_config_t g_cfg = { 1, 0, 0, 1 };
sw_stats_t  g_stats = { 0, 0 };

#define STATS_MAGIC 0x53573236u
typedef struct {
    uint32_t magic;
    uint16_t p1_wins;
    uint16_t p2_wins;
} stats_disk_t;

void stats_load(void)
{
    int fd = open("SAVE:sw_stats.dat", O_RDONLY);
    if (fd < 0) return;
    stats_disk_t d;
    if (read(fd, &d, sizeof(d)) == (int)sizeof(d) && d.magic == STATS_MAGIC) {
        g_stats.p1_total_wins = d.p1_wins;
        g_stats.p2_total_wins = d.p2_wins;
    }
    close(fd);
}

void stats_save(void)
{
    int fd = open("SAVE:sw_stats.dat", O_WRONLY | O_CREAT | O_TRUNC);
    if (fd < 0) return;
    stats_disk_t d = { STATS_MAGIC, g_stats.p1_total_wins, g_stats.p2_total_wins };
    write(fd, &d, sizeof(d));
    close(fd);
}

/* ------------------------------------------------------------------ */
/* Battle State                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
    int16_t  x, y;     /* 12.4 fixed-point position */
    uint8_t  fx, fy;   /* 1/256 sub-pixel accumulator (0..15) */
    int16_t  vx, vy;   /* 8.8 signed velocity (256 = 1 px/frame) */
    uint8_t  ang;      /* 0=E, 64=S, 128=W, 192=N */
    uint8_t  energy;   /* 0..99 */
    uint8_t  shield;   /* 0..99 */
    uint8_t  cool;     /* weapon cooldown */
    uint8_t  hyper_cd; /* hyperspace cooldown */
    uint8_t  hyper_fx; /* warp arrival flash timer */
    uint8_t  thrust;   /* thrust flame timer */
    uint8_t  sh_glow;  /* shield aura timer */
    uint8_t  alive;
    uint8_t  score;    /* 0..MATCH_WINS */
    int16_t  ex, ey;   /* explosion screen coords */
    uint8_t  etimer;   /* 28..0 explosion timer */
} ship_t;

typedef struct {
    int16_t  x, y;
    uint8_t  fx, fy;
    int16_t  vx, vy;
    uint8_t  life;
    uint8_t  owner;
} torp_t;

typedef struct {
    int16_t  x, y;
    int16_t  vx, vy;
    uint8_t  life;
    uint8_t  ang;
} phaser_t;

static ship_t   ships[2];
static torp_t   torps[MAX_TORPS];
static phaser_t phasers[2];
static uint8_t  b_state;   /* 0 = Playing, 1 = Round Over, 2 = Match Over */
static uint8_t  b_timer;

/* ------------------------------------------------------------------ */
/* Fixed-Point Motion & Newtonian 1/r^2 Gravity                       */
/* ------------------------------------------------------------------ */

static int16_t clamp_vel(int16_t v)
{
    if (v > MAX_VEL)  return MAX_VEL;
    if (v < -MAX_VEL) return -MAX_VEL;
    return v;
}

static void apply_gravity(int16_t px_fp, int16_t py_fp, int16_t *vx, int16_t *vy)
{
    if (g_cfg.grav != 0 && g_cfg.grav != 2) return;
    int16_t dx = SUN_X - FROM_FP(px_fp);
    int16_t dy = SUN_Y - FROM_FP(py_fp);
    uint16_t r = hypot_u16((uint16_t)(dx < 0 ? -dx : dx), (uint16_t)(dy < 0 ? -dy : dy));
    if (r < 14u) r = 14u;
    uint16_t r2 = (uint16_t)(r * r);
    /* Acceleration magnitude in 8.8 velocity units */
    uint16_t mag = (r2 > 0) ? (uint16_t)(GRAV_K / r2) : 0;
    if (mag > 42u) mag = 42u;
    int16_t ax = (int16_t)(((int32_t)dx * (int32_t)mag) / (int32_t)r);
    int16_t ay = (int16_t)(((int32_t)dy * (int32_t)mag) / (int32_t)r);
    if (g_cfg.grav == 2) {
        /* Repulsor anti-gravity */
        *vx = clamp_vel((int16_t)(*vx - ax));
        *vy = clamp_vel((int16_t)(*vy - ay));
    } else {
        *vx = clamp_vel((int16_t)(*vx + ax));
        *vy = clamp_vel((int16_t)(*vy + ay));
    }
}

static void step_pos(int16_t *x, int16_t *y, uint8_t *fx, uint8_t *fy,
                     int16_t *vx, int16_t *vy, bool bounce)
{
    int16_t sx = (int16_t)*fx + *vx;
    *x = (int16_t)(*x + (sx >> 4));
    *fx = (uint8_t)(sx & 15);

    int16_t sy = (int16_t)*fy + *vy;
    *y = (int16_t)(*y + (sy >> 4));
    *fy = (uint8_t)(sy & 15);

    if (bounce) {
        if (*x < TO_FP(X_MIN)) { *x = TO_FP(X_MIN); if (*vx < 0) *vx = (int16_t)(-(*vx)); }
        if (*x > TO_FP(X_MAX)) { *x = TO_FP(X_MAX); if (*vx > 0) *vx = (int16_t)(-(*vx)); }
        if (*y < TO_FP(Y_MIN)) { *y = TO_FP(Y_MIN); if (*vy < 0) *vy = (int16_t)(-(*vy)); }
        if (*y > TO_FP(Y_MAX)) { *y = TO_FP(Y_MAX); if (*vy > 0) *vy = (int16_t)(-(*vy)); }
    } else {
        if (*x < TO_FP(X_MIN))      *x = TO_FP(X_MAX);
        else if (*x > TO_FP(X_MAX)) *x = TO_FP(X_MIN);
        if (*y < TO_FP(Y_MIN))      *y = TO_FP(Y_MAX);
        else if (*y > TO_FP(Y_MAX)) *y = TO_FP(Y_MIN);
    }
}

/* ------------------------------------------------------------------ */
/* Combat Actions & Damage                                            */
/* ------------------------------------------------------------------ */

static void destroy_ship(uint8_t i)
{
    ship_t *s = &ships[i];
    if (!s->alive) return;
    s->alive = 0;
    s->shield = 0;
    s->ex = FROM_FP(s->x);
    s->ey = FROM_FP(s->y);
    s->etimer = 28;
    sfx_enemy(SFX_BOOM, SFX_PRI_TOP);
}

static void apply_damage(uint8_t i, uint8_t dmg)
{
    ship_t *s = &ships[i];
    if (!s->alive) return;
    if (s->shield <= dmg) {
        destroy_ship(i);
    } else {
        s->shield = (uint8_t)(s->shield - dmg);
        s->sh_glow = 10;
        sfx_enemy(SFX_HIT, SFX_PRI_HIT);
    }
}

static void ship_thrust(uint8_t i)
{
    ship_t *s = &ships[i];
    if (!s->alive || s->energy == 0) return;
    if ((g_frame & 3u) == 0) s->energy--;
    s->thrust = 3;
    int16_t ax = (int16_t)((cos256(s->ang) * THRUST_ACC) >> 8);
    int16_t ay = (int16_t)((sin256(s->ang) * THRUST_ACC) >> 8);
    s->vx = clamp_vel((int16_t)(s->vx + ax));
    s->vy = clamp_vel((int16_t)(s->vy + ay));
    if ((g_frame & 7u) == 0)
        sfx_enemy(SFX_THRUST, SFX_PRI_LOW);
}

static void ship_fire_phaser(uint8_t i)
{
    ship_t *s = &ships[i];
    if (!s->alive || s->cool > 0 || s->energy < 8u || phasers[i].life > 0) return;
    s->energy = (uint8_t)(s->energy - 8u);
    s->cool = 14;
    phaser_t *p = &phasers[i];
    int16_t dx = (int16_t)((cos256(s->ang) * 10) >> 8);
    int16_t dy = (int16_t)((sin256(s->ang) * 10) >> 8);
    p->x = (int16_t)(s->x + TO_FP(dx));
    p->y = (int16_t)(s->y + TO_FP(dy));
    p->vx = (int16_t)((cos256(s->ang) * PHASER_SPEED) >> 8);
    p->vy = (int16_t)((sin256(s->ang) * PHASER_SPEED) >> 8);
    p->life = PHASER_LIFE;
    p->ang = s->ang;
    sfx_player(SFX_PHASER, SFX_PRI_SHOT);
}

static void ship_fire_torp(uint8_t i)
{
    ship_t *s = &ships[i];
    if (!s->alive || s->cool > 0 || s->energy < 6u) return;
    uint8_t base = (uint8_t)(i * 6u);
    for (uint8_t k = 0; k < 6; k++) {
        torp_t *t = &torps[base + k];
        if (t->life == 0) {
            s->energy = (uint8_t)(s->energy - 6u);
            s->cool = 14;
            int16_t ox = (int16_t)((cos256(s->ang) * 10) >> 8);
            int16_t oy = (int16_t)((sin256(s->ang) * 10) >> 8);
            t->x = (int16_t)(s->x + TO_FP(ox));
            t->y = (int16_t)(s->y + TO_FP(oy));
            t->fx = 0; t->fy = 0;
            t->vx = clamp_vel((int16_t)(s->vx + ((cos256(s->ang) * TORP_SPEED) >> 8)));
            t->vy = clamp_vel((int16_t)(s->vy + ((sin256(s->ang) * TORP_SPEED) >> 8)));
            t->life = TORP_LIFE;
            t->owner = i;
            sfx_player(SFX_TORP, SFX_PRI_SHOT);
            return;
        }
    }
}

static void ship_hyperspace(uint8_t i)
{
    ship_t *s = &ships[i];
    if (!s->alive || s->hyper_cd > 0 || s->energy < 15u) return;
    s->energy = (uint8_t)(s->energy - 15u);
    s->hyper_cd = 50;
    s->hyper_fx = 14;
    /* Pick a safe position away from the Sun */
    for (uint8_t tries = 0; tries < 8; tries++) {
        int16_t nx = (int16_t)(28 + (rng_u16() % 264u));
        int16_t ny = (int16_t)(34 + (rng_u16() % 184u));
        int16_t dx = nx - SUN_X, dy = ny - SUN_Y;
        if (g_cfg.grav == 3 || hypot_u16((uint16_t)(dx < 0 ? -dx : dx), (uint16_t)(dy < 0 ? -dy : dy)) > 36u) {
            s->x = TO_FP(nx);
            s->y = TO_FP(ny);
            break;
        }
    }
    s->vx = (int16_t)(s->vx >> 1);
    s->vy = (int16_t)(s->vy >> 1);
    sfx_player(SFX_HYPER, SFX_PRI_EVENT);
}

/* ------------------------------------------------------------------ */
/* Smart Autopilot AI (Controls Ship 1 in 1P vs Robot mode)           */
/* ------------------------------------------------------------------ */

static void ai_step(void)
{
    ship_t *ai = &ships[1];
    ship_t *p1 = &ships[0];
    if (!ai->alive || !p1->alive) return;

    /* 1. Automatic tactical shield recharge */
    if ((g_frame & 3u) == 0 && ai->shield < 85 && ai->energy >= 45) {
        ai->energy--;
        ai->shield++;
        ai->sh_glow = 4;
    }

    /* 2. 32-frame look-ahead Sun avoidance (unless Deep Space mode) */
    if (g_cfg.grav != 3) {
        int16_t ax = FROM_FP(ai->x), ay = FROM_FP(ai->y);
        int16_t dx = SUN_X - ax, dy = SUN_Y - ay;
        uint16_t dist = hypot_u16((uint16_t)(dx < 0 ? -dx : dx), (uint16_t)(dy < 0 ? -dy : dy));
        uint8_t sun_ang = atan2_u8(dx, dy);

        /* Predicted position 32 frames ahead */
        int16_t px = (int16_t)(ax + (ai->vx >> 3));
        int16_t py = (int16_t)(ay + (ai->vy >> 3));
        int16_t pdx = SUN_X - px, pdy = SUN_Y - py;
        uint16_t pdist = hypot_u16((uint16_t)(pdx < 0 ? -pdx : pdx), (uint16_t)(pdy < 0 ? -pdy : pdy));

        uint16_t spd = hypot_u16((uint16_t)(ai->vx < 0 ? -ai->vx : ai->vx),
                                 (uint16_t)(ai->vy < 0 ? -ai->vy : ai->vy));
        bool stall = (g_cfg.grav == 0 && spd < 110u && dist < 110u);

        if (dist < 42u || pdist < 36u || stall) {
            /* Monotonic tangential escape heading */
            uint8_t esc = (uint8_t)(sun_ang + 116u);
            int8_t diff = (int8_t)(esc - ai->ang);
            if (diff > 6)       ai->ang = (uint8_t)(ai->ang + ROT_SPEED * 2);
            else if (diff < -6) ai->ang = (uint8_t)(ai->ang - ROT_SPEED * 2);
            int8_t away = (int8_t)(ai->ang - sun_ang);
            if (away > 60 || away < -60)
                ship_thrust(1);
            return;
        }
    }

    /* 3. 14-frame relative velocity lead-target aiming against Player 1 */
    int16_t rdx = (int16_t)(FROM_FP(p1->x) - FROM_FP(ai->x) + (((p1->vx - ai->vx) * 14) >> 8));
    int16_t rdy = (int16_t)(FROM_FP(p1->y) - FROM_FP(ai->y) + (((p1->vy - ai->vy) * 14) >> 8));
    uint16_t tdist = hypot_u16((uint16_t)(rdx < 0 ? -rdx : rdx), (uint16_t)(rdy < 0 ? -rdy : rdy));
    uint8_t aim = atan2_u8(rdx, rdy);
    int8_t adiff = (int8_t)(aim - ai->ang);

    if (adiff > 4)       ai->ang = (uint8_t)(ai->ang + ROT_SPEED);
    else if (adiff < -4) ai->ang = (uint8_t)(ai->ang - ROT_SPEED);

    /* Close distance if far away and roughly facing target */
    if (tdist > 130u && adiff > -28 && adiff < 28 && ai->energy > 30u && (g_frame & 1u) == 0)
        ship_thrust(1);

    /* Fire when lined up! */
    if (adiff > -14 && adiff < 14 && ai->cool == 0) {
        if (tdist < 110u && ai->energy >= 24u)
            ship_fire_phaser(1);
        else if (ai->energy >= 18u)
            ship_fire_torp(1);
    }
}

/* ------------------------------------------------------------------ */
/* HUD (Initialized Once, Updated In-Place — Zero Flicker)            */
/* ------------------------------------------------------------------ */

static void hud_init_static(void)
{
    hud_top_clear();
    hud_top_str(0, 0, "P1", C_CYAN);
    hud_top_str(3, 0, "E", C_GREY);
    hud_top_str(12, 0, "W:", C_GREY);
    hud_top_str(3, 1, "S", C_GREY);

    hud_top_tile(19, 0, HT_DIV);
    hud_top_tile(20, 0, HT_DIV);

    hud_top_str(22, 0, g_cfg.mode ? "AI" : "P2", C_ORANGE);
    hud_top_str(25, 0, "E", C_GREY);
    hud_top_str(34, 0, "W:", C_GREY);
    hud_top_str(25, 1, "S", C_GREY);
}

static void hud_update(void)
{
    bool blink = (g_frame & 8u) != 0;

    /* P1 Energy & Shield bars + numbers */
    hud_top_bar(4, 0, 5, ships[0].energy, 99, HT_BAR_CYAN);
    hud_top_num(9, 0, ships[0].energy, 2, C_WHITE);
    hud_top_num(14, 0, ships[0].score, 1, C_CYAN);

    uint8_t s0_bar = (ships[0].shield < 25) ? HT_BAR_RED : (ships[0].shield < 50 ? HT_BAR_GOLD : HT_BAR_GREEN);
    hud_top_bar(4, 1, 5, ships[0].shield, 99, s0_bar);
    if (ships[0].shield >= 25 || blink)
        hud_top_num(9, 1, ships[0].shield, 2, ships[0].shield < 25 ? C_RED : C_GREEN);
    else
        hud_top_str(9, 1, "  ", C_RED);

    /* P2 / AI Energy & Shield bars + numbers */
    hud_top_bar(26, 0, 5, ships[1].energy, 99, HT_BAR_ORG);
    hud_top_num(31, 0, ships[1].energy, 2, C_WHITE);
    hud_top_num(36, 0, ships[1].score, 1, C_ORANGE);

    uint8_t s1_bar = (ships[1].shield < 25) ? HT_BAR_RED : (ships[1].shield < 50 ? HT_BAR_GOLD : HT_BAR_GREEN);
    hud_top_bar(26, 1, 5, ships[1].shield, 99, s1_bar);
    if (ships[1].shield >= 25 || blink)
        hud_top_num(31, 1, ships[1].shield, 2, ships[1].shield < 25 ? C_RED : C_GREEN);
    else
        hud_top_str(31, 1, "  ", C_RED);
}

/* ------------------------------------------------------------------ */
/* Round Initialization & Main Battle Update                          */
/* ------------------------------------------------------------------ */

static void round_init(void)
{
    memset(torps, 0, sizeof(torps));
    memset(phasers, 0, sizeof(phasers));
    msg_clear();

    bool grav_on = (g_cfg.grav == 0 || g_cfg.grav == 2);

    /* P1 (Needle) on Left, orbiting downward */
    ships[0].x = TO_FP(64);  ships[0].y = TO_FP(SUN_Y);
    ships[0].fx = 0;         ships[0].fy = 0;
    ships[0].vx = 0;         ships[0].vy = grav_on ? 218 : 0;
    ships[0].ang = 64;       /* South */
    ships[0].energy = 99;    ships[0].shield = 99;
    ships[0].cool = 18;      ships[0].hyper_cd = 0;
    ships[0].hyper_fx = 0;   ships[0].thrust = 0;
    ships[0].sh_glow = 0;    ships[0].alive = 1;
    ships[0].etimer = 0;

    /* P2 / AI (Wedge) on Right, orbiting upward */
    ships[1].x = TO_FP(256); ships[1].y = TO_FP(SUN_Y);
    ships[1].fx = 0;         ships[1].fy = 0;
    ships[1].vx = 0;         ships[1].vy = grav_on ? -218 : 0;
    ships[1].ang = 192;      /* North */
    ships[1].energy = 99;    ships[1].shield = 99;
    ships[1].cool = 30;      ships[1].hyper_cd = 0;
    ships[1].hyper_fx = 0;   ships[1].thrust = 0;
    ships[1].sh_glow = 0;    ships[1].alive = 1;
    ships[1].etimer = 0;

    /* In zero-G vs Robot, give AI a random opening drift while facing P1 */
    if (!grav_on && g_cfg.mode == 1) {
        uint8_t oa = rng_u8();
        ships[1].vx = (int16_t)((cos256(oa) * 140) >> 8);
        ships[1].vy = (int16_t)((sin256(oa) * 140) >> 8);
        ships[1].ang = (uint8_t)(104u + (oa & 47u));
    }

    b_state = 0;
    b_timer = 0;
}

void battle_enter(void)
{
    ships[0].score = 0;
    ships[1].score = 0;
    video_set_mode(VID_MODE_BATTLE);
    hud_init_static();
    round_init();
    hud_update();
    if (g_cfg.music)
        music_play("ROM:Battle.vgm");
    else
        music_stop();
}

static void render_battle(void)
{
    uint8_t idx = 0;
    spr_hide_all();

    /* Central Sun or Repulsor Star (unless Deep Space) */
    if (g_cfg.grav != 3) {
        uint8_t sf = (g_frame >> 3) & 3u;
        uint8_t spal = (g_cfg.grav == 2) ? PAL_REPULSOR : PAL_SUN;
        spr_place(idx++, (uint16_t)(XRAM_IMG_SUN + sf * SUN_FRAME_BYTES), spal,
                  MODE5_SIZE(SUN_W, SUN_H), MODE5_4BPP, SUN_X - 12, SUN_Y - 12);
    }

    /* Ships, Thrust Flames, Shield Auras & Explosions */
    for (uint8_t i = 0; i < 2; i++) {
        ship_t *s = &ships[i];
        uint8_t pal = (i == 0) ? PAL_NEEDLE : PAL_WEDGE;
        if (s->alive) {
            int16_t sx = FROM_FP(s->x), sy = FROM_FP(s->y);
            uint8_t h16 = (uint8_t)(((s->ang + 8u) >> 4) & 15u);

            if (s->thrust > 0 && idx < SPR_TOTAL_COUNT) {
                int16_t fx = sx - ((cos256(s->ang) * 9) >> 8) - 4;
                int16_t fy = sy - ((sin256(s->ang) * 9) >> 8) - 4;
                uint8_t ff = (g_frame >> 1) & 1u;
                spr_place(idx++, (uint16_t)(XRAM_IMG_FLAME + ff * FLAME_FRAME_BYTES), pal,
                          MODE5_SIZE(FLAME_W, FLAME_H), MODE5_4BPP, fx, fy);
            }

            if ((s->hyper_fx == 0 || (s->hyper_fx & 2u)) && idx < SPR_TOTAL_COUNT) {
                uint16_t base = (i == 0) ? XRAM_IMG_NEEDLE : XRAM_IMG_WEDGE;
                spr_place(idx++, (uint16_t)(base + (uint16_t)h16 * NEEDLE_FRAME_BYTES), pal,
                          MODE5_SIZE(NEEDLE_W, NEEDLE_H), MODE5_4BPP, sx - 8, sy - 8);
            }

            if (s->sh_glow > 0 && idx < SPR_TOTAL_COUNT) {
                uint8_t shf = (g_frame >> 1) & 1u;
                spr_place(idx++, (uint16_t)(XRAM_IMG_SHIELD + shf * SHIELD_FRAME_BYTES), pal,
                          MODE5_SIZE(SHIELD_W, SHIELD_H), MODE5_4BPP, sx - 12, sy - 12);
            }
        }
        if (s->etimer > 0 && idx < SPR_TOTAL_COUNT) {
            uint8_t ef = (uint8_t)((28u - s->etimer) / 7u);
            if (ef > 3) ef = 3;
            spr_place(idx++, (uint16_t)(XRAM_IMG_BOOM + ef * BOOM_FRAME_BYTES), PAL_SUN,
                      MODE5_SIZE(BOOM_W, BOOM_H), MODE5_4BPP, s->ex - 12, s->ey - 12);
        }
    }

    /* Photon Torpedoes (12 slots) */
    for (uint8_t k = 0; k < MAX_TORPS && idx < SPR_TOTAL_COUNT; k++) {
        if (torps[k].life == 0) continue;
        uint8_t tf = (uint8_t)(((g_frame >> 2) + k) & 3u);
        spr_place(idx++, (uint16_t)(XRAM_IMG_TORP + tf * TORP_FRAME_BYTES), PAL_SUN,
                  MODE5_SIZE(TORP_W, TORP_H), MODE5_4BPP, FROM_FP(torps[k].x) - 4, FROM_FP(torps[k].y) - 4);
    }

    /* Phaser Bolts (2 slots) */
    for (uint8_t i = 0; i < 2 && idx < SPR_TOTAL_COUNT; i++) {
        if (phasers[i].life == 0) continue;
        uint8_t oct = (uint8_t)(((phasers[i].ang + 16u) >> 5) & 3u);
        /* 0=H, 1=DR, 2=V, 3=DL -> match phaser.png frames 0=H, 1=V, 2=DR, 3=DL */
        static const uint8_t pf_tbl[4] = { 0, 2, 1, 3 };
        spr_place(idx++, (uint16_t)(XRAM_IMG_PHASER + pf_tbl[oct] * PHASER_FRAME_BYTES), PAL_SUN,
                  MODE5_SIZE(PHASER_W, PHASER_H), MODE5_4BPP, FROM_FP(phasers[i].x) - 4, FROM_FP(phasers[i].y) - 4);
    }
}

sw_action_t battle_update(void)
{
    video_twinkle_stars(g_frame);

    if (in_pressed[0] & IN_START) {
        sfx_player(SFX_BLIP, SFX_PRI_LOW);
        return SW_QUIT_TITLE;
    }

    /* Round Over / Match Over transition */
    if (b_state > 0) {
        for (uint8_t i = 0; i < 2; i++)
            if (ships[i].etimer > 0) ships[i].etimer--;
        if (b_timer > 0) b_timer--;
        if (b_state == 1 && b_timer == 0) {
            round_init();
        } else if (b_state == 2 && b_timer == 0) {
            if (in_pressed[0] & (IN_PHASER | IN_TORP)) {
                sfx_player(SFX_BLIP, SFX_PRI_LOW);
                return SW_QUIT_TITLE;
            }
        }
        render_battle();
        return SW_STAY;
    }

    /* Handle Player 1 & Player 2 / AI inputs */
    for (uint8_t i = 0; i < 2; i++) {
        ship_t *s = &ships[i];
        if (s->cool > 0) s->cool--;
        if (s->hyper_cd > 0) s->hyper_cd--;
        if (s->hyper_fx > 0) s->hyper_fx--;
        if (s->thrust > 0) s->thrust--;
        if (s->sh_glow > 0) s->sh_glow--;
        if (s->etimer > 0) s->etimer--;
        if (!s->alive) continue;

        /* Passive reactor energy regen */
        if ((g_frame & 15u) == 0 && s->energy < 99) s->energy++;

        if (i == 1 && g_cfg.mode == 1) {
            ai_step();
        } else {
            uint16_t h = in_held[i];
            uint16_t p = in_pressed[i];
            if (h & IN_LEFT)  s->ang = (uint8_t)(s->ang - ROT_SPEED);
            if (h & IN_RIGHT) s->ang = (uint8_t)(s->ang + ROT_SPEED);
            if (h & IN_UP)    ship_thrust(i);
            if ((h & IN_DOWN) && s->energy >= 2u && s->shield < 99) {
                s->energy--;
                s->shield++;
                s->sh_glow = 4;
                if ((g_frame & 7u) == 0) sfx_enemy(SFX_SHIELD, SFX_PRI_LOW);
            }
            if (h & IN_PHASER) ship_fire_phaser(i);
            if (h & IN_TORP)   ship_fire_torp(i);
            if (p & IN_HYPER)  ship_hyperspace(i);
        }
    }

    /* Step Ships: Gravity, Motion & Sun Collision */
    bool bounce = (g_cfg.wrap != 0);
    for (uint8_t i = 0; i < 2; i++) {
        ship_t *s = &ships[i];
        if (!s->alive) continue;
        apply_gravity(s->x, s->y, &s->vx, &s->vy);
        step_pos(&s->x, &s->y, &s->fx, &s->fy, &s->vx, &s->vy, bounce);
        if (g_cfg.grav != 3) {
            int16_t dx = FROM_FP(s->x) - SUN_X, dy = FROM_FP(s->y) - SUN_Y;
            if (hypot_u16((uint16_t)(dx < 0 ? -dx : dx), (uint16_t)(dy < 0 ? -dy : dy)) <= SUN_RAD)
                destroy_ship(i);
        }
    }

    /* Ship-to-Ship Collision */
    if (ships[0].alive && ships[1].alive) {
        int16_t dx = FROM_FP(ships[0].x) - FROM_FP(ships[1].x);
        int16_t dy = FROM_FP(ships[0].y) - FROM_FP(ships[1].y);
        if (dx > -12 && dx < 12 && dy > -12 && dy < 12) {
            destroy_ship(0);
            destroy_ship(1);
        }
    }

    /* Step Photon Torpedoes (affected by Sun gravity!) */
    for (uint8_t k = 0; k < MAX_TORPS; k++) {
        torp_t *t = &torps[k];
        if (t->life == 0) continue;
        t->life--;
        apply_gravity(t->x, t->y, &t->vx, &t->vy);
        step_pos(&t->x, &t->y, &t->fx, &t->fy, &t->vx, &t->vy, bounce);

        int16_t tx = FROM_FP(t->x), ty = FROM_FP(t->y);
        if (g_cfg.grav != 3) {
            int16_t dx = tx - SUN_X, dy = ty - SUN_Y;
            if (hypot_u16((uint16_t)(dx < 0 ? -dx : dx), (uint16_t)(dy < 0 ? -dy : dy)) <= SUN_RAD) {
                t->life = 0;
                continue;
            }
        }
        for (uint8_t i = 0; i < 2; i++) {
            if (!ships[i].alive) continue;
            if (i == t->owner && t->life > TORP_ARM) continue;
            int16_t dx = tx - FROM_FP(ships[i].x);
            int16_t dy = ty - FROM_FP(ships[i].y);
            if (dx > -9 && dx < 9 && dy > -9 && dy < 9) {
                t->life = 0;
                apply_damage(i, 35);
                break;
            }
        }
    }

    /* Step Phasers (fast straight-line bolts) */
    for (uint8_t i = 0; i < 2; i++) {
        phaser_t *p = &phasers[i];
        if (p->life == 0) continue;
        p->life--;
        p->x = (int16_t)(p->x + (p->vx >> 4));
        p->y = (int16_t)(p->y + (p->vy >> 4));
        int16_t px = FROM_FP(p->x), py = FROM_FP(p->y);
        if (px < X_MIN || px > X_MAX || py < Y_MIN || py > Y_MAX) {
            p->life = 0;
            continue;
        }
        if (g_cfg.grav != 3) {
            int16_t dx = px - SUN_X, dy = py - SUN_Y;
            if (hypot_u16((uint16_t)(dx < 0 ? -dx : dx), (uint16_t)(dy < 0 ? -dy : dy)) <= SUN_RAD) {
                p->life = 0;
                continue;
            }
        }
        uint8_t tgt = i ^ 1u;
        if (ships[tgt].alive) {
            int16_t dx = px - FROM_FP(ships[tgt].x);
            int16_t dy = py - FROM_FP(ships[tgt].y);
            if (dx > -9 && dx < 9 && dy > -9 && dy < 9) {
                p->life = 0;
                apply_damage(tgt, 20);
            }
        }
    }

    /* Check Round End */
    if (!ships[0].alive || !ships[1].alive) {
        if (!ships[0].alive && !ships[1].alive) {
            msg_center(1, "DOUBLE DESTRUCTION!", C_GOLD);
            sfx_player(SFX_ROUND, SFX_PRI_EVENT);
        } else if (ships[0].alive) {
            ships[0].score++;
            if (ships[0].score >= MATCH_WINS) {
                g_stats.p1_total_wins++;
                stats_save();
                b_state = 2;
                b_timer = 45;
                msg_center(1, "NEEDLE (P1) WINS MATCH!", C_CYAN);
                msg_center(2, "PRESS [A] FOR TITLE", C_GOLD);
                sfx_player(SFX_FANFARE, SFX_PRI_TOP);
            } else {
                msg_center(1, "NEEDLE (P1) WINS ROUND!", C_CYAN);
                sfx_player(SFX_ROUND, SFX_PRI_EVENT);
            }
        } else {
            ships[1].score++;
            if (ships[1].score >= MATCH_WINS) {
                g_stats.p2_total_wins++;
                stats_save();
                b_state = 2;
                b_timer = 45;
                msg_center(1, g_cfg.mode ? "ROBOT (WEDGE) WINS MATCH!" : "WEDGE (P2) WINS MATCH!", C_ORANGE);
                msg_center(2, "PRESS [A] FOR TITLE", C_GOLD);
                sfx_player(SFX_FANFARE, SFX_PRI_TOP);
            } else {
                msg_center(1, g_cfg.mode ? "ROBOT (WEDGE) WINS ROUND!" : "WEDGE (P2) WINS ROUND!", C_ORANGE);
                sfx_player(SFX_ROUND, SFX_PRI_EVENT);
            }
        }
        if (b_state == 0) {
            b_state = 1;
            b_timer = 110;
        }
        hud_update();
    } else if ((g_frame & 3u) == 0) {
        hud_update();
    }

    render_battle();
    return SW_STAY;
}
