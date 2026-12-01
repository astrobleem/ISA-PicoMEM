/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
void pmr_usb_mouse_mount(uint8_t dev, uint8_t instance);
void pmr_usb_mouse_unmount(uint8_t dev, uint8_t instance);
void pmr_usb_mouse_report(uint8_t dev, uint8_t instance, int8_t x, int8_t y,
                          int8_t wheel, uint8_t buttons);
#ifdef __cplusplus
}

#include "pmr_mouse.h"
namespace pmr_wheel {
enum { request = 2, active = 3, presence = 64 };

struct Input {
    struct Report { int16_t x, y, z; uint8_t b; };
    Report queue[8];
    uint8_t head = 0, tail = 0, buttons = 0, sent = 0;
    bool lost = false;

    void reset()
    {
        head = tail = 0;
        lost = false;
    }

    void report(bool leased, int x, int y, int z, uint8_t b)
    {
        b &= 7;
        if (leased && (x || y || z || buttons != b)) {
            const unsigned last = (head - 1) & 7;
            const unsigned next = (head + 1) & 7;
            if (head != tail && queue[last].b == b) {
                auto &q = queue[last];
                q.x = pmr_mouse::clamp(q.x+x, -32768, 32767);
                q.y = pmr_mouse::clamp(q.y+y, -32768, 32767);
                q.z = pmr_mouse::clamp(q.z+z, -32768, 32767);
            } else if (next != tail) {
                queue[head] = {(int16_t)x, (int16_t)y, (int16_t)z, b};
                head = next;
            } else {
                lost = true;
            }
        }
        buttons = b;
    }
};

inline bool valid(volatile uint8_t *r, uint8_t boot)
{
    return r[0] == 'P' && r[1] == 'M' && r[2] == 'R' && r[3] == 1 &&
           r[pmr_mouse::epoch] == boot;
}

inline void publish_presence(volatile uint8_t *r, uint8_t boot, bool present)
{
    const uint8_t flags = present ? 0x81 : 0x80;
    /* E60h is intentionally outside the original producer/descriptor. */
    if (r[presence] == 'M' && r[presence+1] == 'P' &&
        r[presence+2] == boot && r[presence+3] == flags) return;
    r[presence] = 0;
    r[presence+1] = 'P';
    r[presence+2] = boot;
    r[presence+3] = flags;
    pmr_mouse::publish_barrier();
    r[presence] = 'M';
}

template<class Mouse>
inline bool tick(volatile uint8_t *r, uint8_t boot, volatile Mouse &mouse,
                 Input &input, bool present)
{
    using namespace pmr_mouse;
    if (!valid(r, boot)) {
        input.reset();
        const bool accepted = pmr_mouse::tick(r, boot, mouse);
        if (valid(r, boot)) publish_presence(r, boot, present);
        return accepted;
    }
    publish_presence(r, boot, present);
    if (r[pmr_mouse::request] != request) {
        input.reset();
        /* Do not silently switch a live lease between packet formats. */
        if (r[state] == active && r[pmr_mouse::request] != 0) return true;
        return pmr_mouse::tick(r, boot, mouse);
    }
    if (!present) input.report(true, 0, 0, 0, 0);
    const unsigned h = r[head], t = r[tail];
    if (h > mask || t > mask) {
        r[state] = 0;
        return true;
    }
    if (r[state] == idle && h == t && present) {
        reset_pending(r);
        r[overflow] = 0;
        post(r, h, 0, 0, input.buttons);
        input.sent = input.buttons;
        pmr_mouse::publish_barrier();
        r[state] = active;
    } else if (r[state] == active) {
        mouse.event = false;
        if (input.lost) r[overflow] = 1;
        if (((h + 1) & mask) == t) return true;
        if (input.head != input.tail) {
            auto &q = input.queue[input.tail];
            const int x = clamp(q.x, -128, 127), y = clamp(q.y, -128, 127);
            const int z = clamp(q.z, -8, 7);
            q.x -= x; q.y -= y; q.z -= z;
            post(r, h, x, y, q.b | (((uint8_t)z & 15) << 4));
            input.sent = q.b;
            if (!q.x && !q.y && !q.z) input.tail = (input.tail + 1) & 7;
        } else if (input.sent != input.buttons) {
            post(r, h, 0, 0, input.buttons);
            input.sent = input.buttons;
        }
    } else if (r[state] != idle) {
        r[state] = 0;
    }
    /* Discard the duplicate legacy copy only while the wheel lease owns it. */
    if (r[state] == active) mouse.event = false;
    return true;
}
}
#endif
