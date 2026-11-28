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

// where the bottom screen is on the GamePad, and how big: twice (alone), two and a half (alone, filling the
// GamePad's height: 640 x 480, its shape kept), or one and a half (beside the top one)
struct Place { int x, y, num, den; };
Place bottomPlace(int layout)
{
    if (layout == WupPad::Layout_Both) return {(854 - 2 * 384) / 2 + 384, (480 - 288) / 2, 3, 2};
    if (layout == WupPad::Layout_Fill) return {(854 - 640) / 2, 0, 5, 2};
    return {(854 - 512) / 2, (480 - 384) / 2, 2, 1};
}

// a touch on the GamePad, in the bottom screen's pixels; false: outside it (a touch elsewhere is not the stylus)
bool dsTouch(const wupstream_input_t& in, int layout, u16& x, u16& y)
{
    if (!in.touched) return false;
    Place p = bottomPlace(layout);
    int px = (in.tx - p.x) * p.den, py = (in.ty - p.y) * p.den;
    if (px < 0 || py < 0 || px >= 256 * p.num || py >= 192 * p.num) return false;
    x = (u16)(px / p.num);
    y = (u16)(py / p.num);
    return true;
}

inline u32 mix(u32 a, u32 b)                    // (the average of two pixels, each channel)
{
    return ((a & 0xFEFEFEFEu) >> 1) + ((b & 0xFEFEFEFEu) >> 1) + (a & b & 0x01010101u);
}

// a 256 x 192 screen at twice its size
void put2x(u32* canvas, const u32* src, int ox, int oy)
{
    for (int y = 0; y < 192; y++)
    {
        u32* row = &canvas[(oy + y * 2) * WUPSTREAM_W + ox];
        const u32* s = &src[y * 256];
        for (int x = 0; x < 256; x++)
            row[x * 2] = row[x * 2 + 1] = s[x];
        memcpy(row + WUPSTREAM_W, row, 512 * sizeof(u32));
    }
}

// a 256 x 192 screen at two and a half times its size (640 x 480): every two pixels become five, the middle one
// their average; the same down the rows
void put2_5x(u32* canvas, const u32* src, int ox, int oy)
{
    u32 line[2][640];
    for (int y = 0; y < 192; y += 2)
    {
        for (int r = 0; r < 2; r++)
        {
            const u32* s = &src[(y + r) * 256];
            u32* d = line[r];
            for (int x = 0; x < 256; x += 2)
            {
                u32 a = s[x], b = s[x + 1];
                d[0] = d[1] = a; d[2] = mix(a, b); d[3] = d[4] = b;
                d += 5;
            }
        }
        u32* out = &canvas[(oy + (y / 2) * 5) * WUPSTREAM_W + ox];
        memcpy(out, line[0], sizeof line[0]);
        memcpy(out + WUPSTREAM_W, line[0], sizeof line[0]);
        for (int x = 0; x < 640; x++)
            out[2 * WUPSTREAM_W + x] = mix(line[0][x], line[1][x]);
        memcpy(out + 3 * WUPSTREAM_W, line[1], sizeof line[1]);
        memcpy(out + 4 * WUPSTREAM_W, line[1], sizeof line[1]);
    }
}

// a 256 x 192 screen at one and a half times its size (384 x 288): every two pixels become three, the middle one
// their average; the same down the rows
void put1_5x(u32* canvas, const u32* src, int ox, int oy)
{
    u32 line[2][384];
    for (int y = 0; y < 192; y += 2)
    {
        for (int r = 0; r < 2; r++)
        {
            const u32* s = &src[(y + r) * 256];
            u32* d = line[r];
            for (int x = 0; x < 256; x += 2)
            {
                d[0] = s[x]; d[1] = mix(s[x], s[x + 1]); d[2] = s[x + 1];
                d += 3;
            }
        }
        u32* out = &canvas[(oy + (y / 2) * 3) * WUPSTREAM_W + ox];
        memcpy(out, line[0], sizeof line[0]);
        for (int x = 0; x < 384; x++)
            out[WUPSTREAM_W + x] = mix(line[0][x], line[1][x]);
        memcpy(out + 2 * WUPSTREAM_W, line[1], sizeof line[1]);
    }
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

void WupPad::pushFrame(const void* top, const void* bottom)
{
    if (!paired || !bottom) return;
    {
        std::lock_guard<std::mutex> lock(frameLock);
        if (top) memcpy(frame[0], top, sizeof frame[0]);
        memcpy(frame[1], bottom, sizeof frame[1]);
        fresh = true;
    }
    frameReady.notify_one();
}

void WupPad::pushAudio(const s16* lr, int frames, int rate)
{
    if (!soundHere() || frames <= 0 || rate <= 0) return;
    std::lock_guard<std::mutex> lock(audioLock);
    if (audio.size() > 48000 / 4 * 2) audio.clear();      // (more than a quarter of a second behind: dropped)
    if (rate == 48000)
    {
        audio.insert(audio.end(), lr, lr + frames * 2);
        return;
    }
    // to 48 kHz, linearly: the GamePad's rate
    double step = (double)rate / 48000.0;
    for (; audioPos < frames; audioPos += step)
    {
        int i = (int)audioPos;
        double f = audioPos - i;
        for (int c = 0; c < 2; c++)
        {
            s16 a = i == 0 ? audioLast[c] : lr[(i - 1) * 2 + c], b = lr[i * 2 + c];
            audio.push_back((s16)(a + (b - a) * f));
        }
    }
    audioPos -= frames;
    audioLast[0] = lr[(frames - 1) * 2];
    audioLast[1] = lr[(frames - 1) * 2 + 1];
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

void WupPad::compose(std::vector<u32>& canvas, const u32* top, const u32* bottom, int lay)
{
    if (lay == Layout_Both)
    {
        Place b = bottomPlace(lay);
        put1_5x(canvas.data(), top, b.x - 384, b.y);
        put1_5x(canvas.data(), bottom, b.x, b.y);
    }
    else if (lay == Layout_Fill)
    {
        Place b = bottomPlace(lay);
        put2_5x(canvas.data(), bottom, b.x, b.y);
    }
    else
    {
        Place b = bottomPlace(lay);
        put2x(canvas.data(), bottom, b.x, b.y);
    }
}

void WupPad::run()
{
    std::vector<u32> canvas(WUPSTREAM_W * WUPSTREAM_H);
    std::vector<u32> screens(2 * 256 * 192);
    std::vector<s16> out, mic(4096);

    while (!quit)
    {
        // the melonDS app on a GamePad on this network, announcing itself ("MLDS"): looked for a second at a time
        wupstream* pad = wupstream_open_app(nullptr, 1000, "MLDS");
        if (!pad) continue;

        int shownLayout = layout;
        std::fill(canvas.begin(), canvas.end(), 0xFF000000u);
        {
            std::lock_guard<std::mutex> lock(audioLock);
            audio.clear(); audioPos = 0; audioLast[0] = audioLast[1] = 0;
        }
        paired = true;
        // a first picture at once (black): the GamePad leaves its waiting screen as soon as it is paired, with or
        // without a game running
        if (wupstream_frame(pad, canvas.data(), WUPSTREAM_W * 4, WUPSTREAM_BGRA) != 0) { paired = false; wupstream_close(pad); continue; }

        bool rumbling = false, listening = false;
        while (!quit)
        {
            wupstream_input_t in;
            if (wupstream_input(pad, &in) != 0) break;          // the GamePad has gone (or left the app)

            int lay = layout;
            keys = dsKeys(in);
            home = (in.buttons & WUPSTREAM_HOME) != 0;
            u16 tx, ty;
            stylus = dsTouch(in, lay, tx, ty) ? (0x80000000u | (u32)ty << 16 | tx) : 0;

            if (rumbleOn != rumbling) { rumbling = rumbleOn; wupstream_rumble(pad, rumbling); }

            // the microphone, while the game listens (the GamePad starts sending it at the first call)
            if (micOn && micWanted)
            {
                listening = true;
                int n = wupstream_mic(pad, mic.data(), (int)mic.size());
                if (n > 0 && micSink) micSink(mic.data(), n);
            }
            else if (listening)
            {
                listening = false;
                while (wupstream_mic(pad, mic.data(), (int)mic.size()) > 0) {}   // (what was left: dropped)
            }

            // the sound waiting, to the GamePad's speakers
            {
                std::lock_guard<std::mutex> lock(audioLock);
                out.swap(audio);
                audio.clear();
            }
            if (!out.empty()) wupstream_audio(pad, out.data(), (int)out.size() / 2);

            // the next screens; while there are none (paused, a menu open) the GamePad keeps the last ones
            {
                std::unique_lock<std::mutex> lock(frameLock);
                frameReady.wait_for(lock, std::chrono::milliseconds(8), [this] { return fresh || quit.load(); });
                if (!fresh) continue;
                memcpy(screens.data(), frame, sizeof frame);
                fresh = false;
            }

            if (lay != shownLayout) { std::fill(canvas.begin(), canvas.end(), 0xFF000000u); shownLayout = lay; }
            compose(canvas, &screens[0], &screens[256 * 192], lay);
            if (wupstream_frame(pad, canvas.data(), WUPSTREAM_W * 4, WUPSTREAM_BGRA) != 0) break;
        }

        if (rumbling) wupstream_rumble(pad, 0);
        paired = false;
        home = false;
        keys = 0xFFF;
        stylus = 0;
        wupstream_close(pad);
    }
}
