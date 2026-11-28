/*
    Copyright 2026 ravensclawx (melonDS-wup)

    This file is part of melonDS.

    melonDS is free software: you can redistribute it and/or modify it under
    the terms of the GNU General Public License as published by the Free
    Software Foundation, either version 3 of the License, or (at your option)
    any later version.

    melonDS is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
    FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with melonDS. If not, see http://www.gnu.org/licenses/.
*/

#include <cstring>
#include <vector>

#include "WupPad.h"
#include "wupstream/wupstream.h"

using namespace melonDS;

namespace
{
// the DS's keys, as bits of its key mask (NDS::SetKeyMask: a bit clear for each key held)
enum { DS_A = 0, DS_B, DS_Select, DS_Start, DS_Right, DS_Left, DS_Up, DS_Down, DS_R, DS_L, DS_X, DS_Y };

struct Map { u32 pad; int ds; };
const Map buttonMap[] = {
    {WUPSTREAM_A, DS_A}, {WUPSTREAM_B, DS_B}, {WUPSTREAM_X, DS_X}, {WUPSTREAM_Y, DS_Y},
    {WUPSTREAM_L, DS_L}, {WUPSTREAM_R, DS_R}, {WUPSTREAM_ZL, DS_L}, {WUPSTREAM_ZR, DS_R},
    {WUPSTREAM_PLUS, DS_Start}, {WUPSTREAM_MINUS, DS_Select},
    {WUPSTREAM_UP, DS_Up}, {WUPSTREAM_DOWN, DS_Down}, {WUPSTREAM_LEFT, DS_Left}, {WUPSTREAM_RIGHT, DS_Right},
};
const int StickPress = 550;                     // (the left stick as the D-pad: about half way, of +-1100)

u32 dsKeys(const wupstream_input_t& in)
{
    u32 held = 0;
    for (const Map& m : buttonMap)
        if (in.buttons & m.pad) held |= 1u << m.ds;
    if (in.lx > StickPress) held |= 1u << DS_Right;
    if (in.lx < -StickPress) held |= 1u << DS_Left;
    if (in.ly > StickPress) held |= 1u << DS_Up;
    if (in.ly < -StickPress) held |= 1u << DS_Down;
    return ~held & 0xFFF;
}

// a touch on the GamePad, in the bottom screen's pixels; false: outside it (a touch on the border is not the stylus)
bool dsTouch(const wupstream_input_t& in, u16& x, u16& y)
{
    if (!in.touched) return false;
    int px = in.tx - WupPad::OutX, py = in.ty - WupPad::OutY;
    if (px < 0 || py < 0 || px >= 256 * WupPad::Scale || py >= 192 * WupPad::Scale) return false;
    x = (u16)(px / WupPad::Scale);
    y = (u16)(py / WupPad::Scale);
    return true;
}
}

WupPad::WupPad()
{
    worker = std::thread([this] { run(); });
}

WupPad::~WupPad()
{
    quit = true;
    frameReady.notify_all();
    if (worker.joinable()) worker.join();
}

void WupPad::pushFrame(const void* bottom)
{
    if (!paired || !bottom) return;
    {
        std::lock_guard<std::mutex> lock(frameLock);
        memcpy(frame, bottom, sizeof frame);
        fresh = true;
    }
    frameReady.notify_one();
}

u32 WupPad::keyMask() const
{
    return keys.load();
}

bool WupPad::touch(u16& x, u16& y) const
{
    u32 s = stylus.load();
    if (!(s & 0x80000000u)) return false;
    x = (u16)(s & 0xFFFF);
    y = (u16)((s >> 16) & 0x7FFF);
    return true;
}

void WupPad::run()
{
    std::vector<u32> canvas(WUPSTREAM_W * WUPSTREAM_H);
    std::vector<u32> bottom(256 * 192);

    while (!quit)
    {
        // the melonDS app on a GamePad on this network, announcing itself ("MLDS"): looked for a second at a time
        wupstream* pad = wupstream_open_app(nullptr, 1000, "MLDS");
        if (!pad) continue;

        std::fill(canvas.begin(), canvas.end(), 0xFF000000u);
        paired = true;
        // a first picture at once (black): the GamePad leaves its waiting screen as soon as it is paired, with or
        // without a game running
        if (wupstream_frame(pad, canvas.data(), WUPSTREAM_W * 4, WUPSTREAM_BGRA) != 0) { paired = false; wupstream_close(pad); continue; }

        while (!quit)
        {
            wupstream_input_t in;
            if (wupstream_input(pad, &in) != 0) break;          // the GamePad has gone (or left the app)

            keys = dsKeys(in);
            u16 tx, ty;
            stylus = dsTouch(in, tx, ty) ? (0x80000000u | (u32)ty << 16 | tx) : 0;

            // the next bottom screen; while there is none (paused, a menu open) the GamePad keeps the last one
            {
                std::unique_lock<std::mutex> lock(frameLock);
                frameReady.wait_for(lock, std::chrono::milliseconds(16), [this] { return fresh || quit.load(); });
                if (!fresh) continue;
                memcpy(bottom.data(), frame, sizeof frame);
                fresh = false;
            }

            // twice as big, each row made once and copied to the row below it
            for (int y = 0; y < 192; y++)
            {
                u32* row = &canvas[(OutY + y * Scale) * WUPSTREAM_W + OutX];
                const u32* src = &bottom[y * 256];
                for (int x = 0; x < 256; x++)
                    row[x * 2] = row[x * 2 + 1] = src[x];
                memcpy(row + WUPSTREAM_W, row, 256 * Scale * sizeof(u32));
            }
            if (wupstream_frame(pad, canvas.data(), WUPSTREAM_W * 4, WUPSTREAM_BGRA) != 0) break;
        }

        paired = false;
        keys = 0xFFF;
        stylus = 0;
        wupstream_close(pad);
    }
}
