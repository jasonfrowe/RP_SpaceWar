#ifndef SPACEWAR_H
#define SPACEWAR_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SW_STAY = 0,
    SW_QUIT_TITLE,
    SW_QUIT_GAME
} sw_action_t;

typedef struct {
    uint8_t mode;   /* 0 = 2P Battle, 1 = 1P vs Robot */
    uint8_t grav;   /* 0 = Planet+Grav, 1 = Planet Only, 2 = Repulsor, 3 = Deep Space */
    uint8_t wrap;   /* 0 = Wrap Edges, 1 = Bounce Wall */
    uint8_t music;  /* 1 = On, 0 = Off */
} sw_config_t;

typedef struct {
    uint16_t p1_total_wins;
    uint16_t p2_total_wins;
} sw_stats_t;

extern sw_config_t g_cfg;
extern sw_stats_t  g_stats;
extern uint8_t     g_frame;

void        stats_load(void);
void        stats_save(void);

void        battle_enter(void);
sw_action_t battle_update(void);

#endif /* SPACEWAR_H */
