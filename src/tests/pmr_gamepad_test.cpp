/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../pm_libs/inputs/pmr_gamepad.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main()
{
    uint8_t ram[PMR_GAMEPAD_SIZE+2], *r = ram+1;
    memset(ram, 0x55, sizeof ram);
    pmr_gamepad::Input p;
    p.dev = 9; p.instance = 1; p.x = 24; p.y = 203; p.buttons = 0xf3;
    pmr_gamepad::publish(r, 4, p, 0, 0);
    assert(!memcmp(r, "GPA\1", 4) && r[4] == 4 && r[5] == 2);
    assert(!r[6] && r[7] == 127 && r[8] == 127 && !r[9]);
    pmr_gamepad::publish(r, 4, p, 9, 1);
    assert(r[5] == 4 && r[6] == 1 && r[7] == 24 && r[8] == 203 && r[9] == 3);
    pmr_gamepad::publish(r, 4, p, 9, 1);
    assert(r[5] == 4);
    pmr_gamepad::publish(r, 4, p, 9, 2);
    assert(r[5] == 6 && !r[6] && r[7] == 127 && !r[9]);
    r[5] = 254;
    pmr_gamepad::publish(r, 5, p, 9, 1);
    assert(r[4] == 5 && !r[5] && r[6] && r[9] == 3);
    r[0] = 'Z';
    pmr_gamepad::publish(r, 6, p, 0, 0);
    assert(r[0] == 'Z' && r[4] == 5 && r[6] == 1);
    assert(ram[0] == 0x55 && ram[sizeof ram-1] == 0x55);
    puts("GPA1 snapshot: presence, detach, epoch, sequence wrap and ownership passed");
}
