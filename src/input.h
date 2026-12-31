#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>

#define IN_UP     0x0001u
#define IN_DOWN   0x0002u
#define IN_LEFT   0x0004u
#define IN_RIGHT  0x0008u
#define IN_PHASER 0x0010u /* Gamepad A: chooses, too */
#define IN_TORP   0x0020u /* Gamepad X           */
#define IN_HYPER  0x0040u /* Gamepad B/L1/R1     */
#define IN_START  0x0080u /* Gamepad START / P   */
#define IN_ESC    0x0100u /* Esc                 */
#define IN_BACK   0x0200u /* Gamepad B, Backspace: back, on the menus */

extern uint16_t in_held[2];
extern uint16_t in_pressed[2];

void input_init(void);
void input_update(bool two_player);
/* What is held now does not count until it has been let go */
void input_swallow(void);

#endif /* INPUT_H */
