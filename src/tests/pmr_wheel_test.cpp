/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../pm_libs/inputs/pmr_wheel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct Mouse { bool event; int8_t x, y; uint8_t buttons; };
static volatile Mouse mouse;
static uint8_t ram[PMR_MOUSE_SIZE + 8], *r = ram + 1, boot = 21;
static pmr_wheel::Input input;

static bool tick(bool attached = true)
{
    return pmr_wheel::tick(r, boot, mouse, input, attached);
}
static void packet(int x, int y, unsigned b)
{
    assert(r[5] != r[6]);
    const unsigned p = 8 + 3*r[6];
    assert((int8_t)r[p] == x && (int8_t)r[p+1] == y && r[p+2] == b);
    r[6] = (r[6] + 1) & 15;
}
int main()
{
    r[-1] = r[68] = 0x55;
    assert(!tick(false));
    assert(memcmp(r+64, "MP", 2) == 0 && r[66] == boot && r[67] == 0x80);
    assert(!tick() && r[67] == 0x81);
    r[7] = 1;
    mouse.buttons = 2;
    mouse.x = -22; mouse.y = 12; mouse.event = true;
    assert(tick() && r[4] == 2);
    packet(0, 0, 2);
    assert(tick() && !mouse.event);
    packet(-22, 12, 2);
    r[7] = 0;
    assert(!tick() && r[4] == 1);

    input.report(false, 0, 0, 7, 0);
    r[7] = 2;
    assert(tick() && r[4] == 3);
    packet(0, 0, 0);
    input.report(true, -18, 23, +1, 1);
    input.report(true, 12, -25, -1, 2);
    input.report(true, 0, 0, 0, 4);
    input.report(true, 0, 0, 0, 0);
    assert(tick()); packet(-18,23,0x11);
    assert(tick()); packet(12,-25,0xf2);
    assert(tick()); packet(0,0,4);
    assert(tick()); packet(0,0,0);
    assert(tick() && r[5] == r[6]);

    input.report(true,255,-256,+15,0);
    assert(tick()); packet(127,-128,0x70);
    assert(tick()); packet(127,-128,0x70);
    assert(tick()); packet(1,0,0x10);
    input.report(true,0,0,-19,0);
    assert(tick()); packet(0,0,0x80);
    assert(tick()); packet(0,0,0x80);
    assert(tick()); packet(0,0,0xd0);
    assert(tick() && r[5] == r[6]);

    input.report(true,0,0,0,1);
    assert(tick()); packet(0,0,1);
    assert(tick(false)); packet(0,0,0);
    assert(r[67] == 0x80 && r[4] == 3);
    r[7] = 0;
    assert(!tick(false) && r[4] == 1 && r[5] == 0 && r[6] == 0);
    r[7] = 2;
    assert(tick(false) && r[4] == 1 && r[5] == r[6]);
    ++boot;
    assert(!tick() && r[4] == 1 && r[7] == 0 && r[66] == boot);
    assert(r[-1] == 0x55 && r[68] == 0x55);
    puts("PMR wheel: legacy/1 wheel/2 leases, signed wheel splits, buttons, unplug, epoch and bounds passed");
}
