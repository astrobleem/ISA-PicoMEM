/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <stdint.h>
#define PMR_GAMEPAD_OFFSET 0xe70
#define PMR_GAMEPAD_SIZE 16

#ifdef __cplusplus
extern "C" {
#endif
void pmr_gamepad_report(uint8_t dev, uint8_t instance, uint8_t x, uint8_t y,
                        uint8_t buttons);
#ifdef __cplusplus
}

#include "pmr_mouse.h"
namespace pmr_gamepad {
/* Separate from the mouse ring; firmware writes only, PC reads only.
 * A lease is deliberately unnecessary: only explicit guest selection
 * translates this snapshot into mouse events. */
struct Input {
    uint8_t dev = 0, instance = 0, x = 127, y = 127, buttons = 0;
};

inline void publish(volatile uint8_t *r, uint8_t epoch, Input pad,
                    uint8_t dev, uint8_t instance)
{
    const uint8_t present = dev && dev != 255 && pad.dev == dev &&
                            pad.instance == instance;
    const uint8_t x = present ? pad.x : 127;
    const uint8_t y = present ? pad.y : 127;
    const uint8_t b = present ? pad.buttons & 3 : 0;
    const bool known = r[0] == 'G' && r[1] == 'P' &&
                       r[2] == 'A' && r[3] == 1;
    /* The firmware RAM is zero initially; the BIOS reserves it with 55h. */
    if (!known && !(r[0] == 0 && r[1] == 0 && r[2] == 0 && r[3] == 0) &&
        !(r[0] == 0x55 && r[1] == 0x55 && r[2] == 0x55 && r[3] == 0x55))
        return;
    if (known && !(r[5] & 1) && r[4] == epoch && r[6] == present &&
        r[7] == x && r[8] == y && r[9] == b)
        return;
    const uint8_t seq = known ? r[5] | 1 : 1;
    r[5] = seq;
    pmr_mouse::publish_barrier();
    r[4] = epoch; r[6] = present; r[7] = x; r[8] = y; r[9] = b;
    if (!known) {
        r[0] = 'G'; r[1] = 'P'; r[2] = 'A'; r[3] = 1;
    }
    pmr_mouse::publish_barrier();
    r[5] = seq + 1;
}
}
#endif
