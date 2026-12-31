#include <rp6502.h>
#include "hidkeys.h"
#include "input.h"
#include "xram.h"

uint16_t in_held[2];
uint16_t in_pressed[2];

static keyboard_t kb;
static uint16_t swallowed[2];

static uint16_t read_pad(uint8_t player_idx)
{
    uint8_t pad[4];
    xram0_read(pad, (uint16_t)(XRAM_GAMEPAD + (uint16_t)player_idx * sizeof(gamepad_player_t)), 4);
    if (!(pad[0] & GAMEPAD_FEAT_CONNECTED))
        return 0;
    uint16_t h = (uint16_t)((pad[0] | pad[1]) & 0x0Fu);
    if (pad[2] & GAMEPAD_BTN0_A) h |= IN_PHASER;
    if (pad[2] & GAMEPAD_BTN0_X) h |= IN_TORP;
    if (pad[2] & GAMEPAD_BTN0_B) h |= IN_BACK;
    if (pad[2] & (GAMEPAD_BTN0_B | GAMEPAD_BTN0_L1 | GAMEPAD_BTN0_R1))
        h |= IN_HYPER;
    if (pad[3] & GAMEPAD_BTN1_START)
        h |= IN_START;
    return h;
}

void input_init(void)
{
    xreg_ria_keyboard(XRAM_KEYBOARD);
    xreg_ria_gamepad(XRAM_GAMEPAD);
    in_held[0] = in_held[1] = 0;
    in_pressed[0] = in_pressed[1] = 0;
}

void input_swallow(void)
{
    swallowed[0] |= in_held[0];
    swallowed[1] |= in_held[1];
}

void input_update(bool two_player)
{
    uint16_t h0 = read_pad(0);
    uint16_t h1 = read_pad(1);

    xram0_read(&kb, XRAM_KEYBOARD, sizeof(kb));
    if (!KEYBOARD_PRESSED(kb.keys, KEYBOARD_NO_KEY)) {
        /* Player 1 keyboard: WASD + Z/Space/Enter (Phaser), X (Torp), C/Q/E (Hyper), P (Start), Esc */
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_W)) h0 |= IN_UP;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_S)) h0 |= IN_DOWN;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_A)) h0 |= IN_LEFT;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_D)) h0 |= IN_RIGHT;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_Z) || KEYBOARD_PRESSED(kb.keys, HID_KEY_SPACE) ||
            KEYBOARD_PRESSED(kb.keys, HID_KEY_ENTER)) h0 |= IN_PHASER;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_X)) h0 |= IN_TORP;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_C) || KEYBOARD_PRESSED(kb.keys, HID_KEY_Q) ||
            KEYBOARD_PRESSED(kb.keys, HID_KEY_E)) h0 |= IN_HYPER;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_P)) h0 |= IN_START;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_ESCAPE)) h0 |= IN_ESC;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_BACKSPACE)) h0 |= IN_BACK;

        /* Arrow keys + J/K/L or ,/./slash -> P2 in 2P mode, or mirror to P1 in 1P/Menu mode */
        uint16_t aux = 0;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_ARROW_UP))    aux |= IN_UP;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_ARROW_DOWN))  aux |= IN_DOWN;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_ARROW_LEFT))  aux |= IN_LEFT;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_ARROW_RIGHT)) aux |= IN_RIGHT;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_J) || KEYBOARD_PRESSED(kb.keys, HID_KEY_COMMA))
            aux |= IN_PHASER;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_K) || KEYBOARD_PRESSED(kb.keys, HID_KEY_PERIOD))
            aux |= IN_TORP;
        if (KEYBOARD_PRESSED(kb.keys, HID_KEY_L) || KEYBOARD_PRESSED(kb.keys, HID_KEY_SLASH))
            aux |= IN_HYPER;

        if (two_player)
            h1 |= aux;
        else
            h0 |= aux;
    }

    swallowed[0] &= h0;
    swallowed[1] &= h1;
    h0 &= (uint16_t)~swallowed[0];
    h1 &= (uint16_t)~swallowed[1];

    in_pressed[0] = (uint16_t)(h0 & ~in_held[0]);
    in_pressed[1] = (uint16_t)(h1 & ~in_held[1]);
    in_held[0] = h0;
    in_held[1] = h1;
}
