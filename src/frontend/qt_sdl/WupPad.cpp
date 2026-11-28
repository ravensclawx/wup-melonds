/*
    Copyright 2026 ravensclawx (wup-melonds)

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

#include <algorithm>
#include <cmath>
#include <cstring>

#include <QImage>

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

// where the screens are on the GamePad: the bottom one alone (Bottom only), or both side by side (Horizontal: the
// top one on the left), each as large as fits, or (integer scaling) the largest whole multiple of its size
struct Rect { int x, y, w, h; };
void placeScreens(int layout, bool integer, Rect& top, Rect& bottom)
{
    bool both = layout == WupPad::Layout_Horizontal;
    double s = std::min((both ? WUPSTREAM_W / 2.0 : WUPSTREAM_W) / 256.0, WUPSTREAM_H / 192.0);
    if (integer) s = std::max(1.0, std::floor(s));
    int w = (int)(256 * s + 0.5), h = (int)(192 * s + 0.5);
    int x = (WUPSTREAM_W - (both ? 2 * w : w)) / 2, y = (WUPSTREAM_H - h) / 2;
    top = {x, y, w, h};
    bottom = {both ? x + w : x, y, w, h};
}

// a touch on the GamePad, in the bottom screen's pixels; false: outside it (a touch elsewhere is not the stylus)
bool dsTouch(const wupstream_input_t& in, const Rect& r, u16& x, u16& y)
{
    if (!in.touched) return false;
    int px = in.tx - r.x, py = in.ty - r.y;
    if (px < 0 || py < 0 || px >= r.w || py >= r.h) return false;
    x = (u16)(px * 256 / r.w);
    y = (u16)(py * 192 / r.h);
    return true;
}

inline u32 lerp(u32 a, u32 b, u32 w)            // (between two pixels, w of 256 towards b, each channel)
{
    u32 rb = (((a & 0xFF00FFu) * (256 - w) + (b & 0xFF00FFu) * w) >> 8) & 0xFF00FFu;
    u32 g  = (((a & 0x00FF00u) * (256 - w) + (b & 0x00FF00u) * w) >> 8) & 0x00FF00u;
    return 0xFF000000u | rb | g;
}

// a 256 x 192 screen into r on the GamePad: each pixel the nearest one of the screen's (sharp), or (filtered)
// between the four nearest. Each source column and row worked out once per frame
void scaleScreen(u32* canvas, const u32* src, const Rect& r, bool smooth)
{
    static thread_local std::vector<int> sx, sy;
    static thread_local std::vector<u32> wx, wy;
    sx.resize(r.w); wx.resize(r.w); sy.resize(r.h); wy.resize(r.h);
    auto axis = [smooth](int n, int size, std::vector<int>& at, std::vector<u32>& wt)
    {
        for (int i = 0; i < n; i++)
        {
            if (!smooth) { at[i] = i * size / n; wt[i] = 0; continue; }
            int f = (int)(((i + 0.5) * size / n - 0.5) * 256);   // (the pixel centres, 8 bits of fraction)
            if (f < 0) f = 0;
            if (f > (size - 1) * 256) f = (size - 1) * 256;
            at[i] = f >> 8; wt[i] = (u32)(f & 255);
        }
    };
    axis(r.w, 256, sx, wx);
    axis(r.h, 192, sy, wy);
    for (int y = 0; y < r.h; y++)
    {
        u32* out = &canvas[(r.y + y) * WUPSTREAM_W + r.x];
        const u32* a = &src[sy[y] * 256];
        if (!smooth)
        {
            if (y && sy[y] == sy[y - 1]) { memcpy(out, out - WUPSTREAM_W, r.w * sizeof(u32)); continue; }   // (a row again)
            for (int x = 0; x < r.w; x++) out[x] = a[sx[x]];
            continue;
        }
        const u32* b = &src[std::min(sy[y] + 1, 191) * 256];
        for (int x = 0; x < r.w; x++)
        {
            int i = sx[x], j = std::min(i + 1, 255);
            out[x] = lerp(lerp(a[i], a[j], wx[x]), lerp(b[i], b[j], wx[x]), wy[y]);
        }
    }
}
}

extern unsigned short font[];                   // melonDS's pixel font (font.h, Screen.cpp's)

namespace
{
// melonDS's splash, as its window draws it with no game (Screen.cpp: osdRainbowColor, osdRenderItem): its pixel font,
// a rainbow from glyph to glyph, a dark outline; twice the size on the GamePad, under the melon logo
u32 rainbow(int inc)
{
    if      (inc < 100) return 0xFFFF9B9Bu + ((u32)inc << 8);
    else if (inc < 200) return 0xFFFFFF9Bu - ((u32)(inc - 100) << 16);
    else if (inc < 300) return 0xFF9BFF9Bu + (u32)(inc - 200);
    else if (inc < 400) return 0xFF9BFFFFu - ((u32)(inc - 300) << 8);
    else if (inc < 500) return 0xFF9B9BFFu + ((u32)(inc - 400) << 16);
    else                return 0xFFFF9BFFu - (u32)(inc - 500);
}
const unsigned short* glyph(char c)
{
    unsigned ch = (unsigned char)c;
    if (ch < 0x10 || ch > 0x7E) ch = 0x7F;
    return &font[(ch - 0x10) << 4];
}
void splashText(u32* canvas, int cx, int y, const char* s, int scale, int& inc)
{
    int w = 0;
    for (const char* p = s; *p; p++) { const unsigned short* g = glyph(*p); w += (*p == ' ' || !g[0]) ? 6 : g[0] + 2; }
    std::vector<u32> line(14 * w, 0);
    int x = 0;
    for (const char* p = s; *p; p++)
    {
        const unsigned short* g = glyph(*p);
        if (*p == ' ' || !g[0]) { x += 6; continue; }
        x++;
        u32 col = rainbow(inc); inc = (inc + 30) % 600;
        for (int gy = 0; gy < 12; gy++)
            for (int gx = 0; gx < g[0]; gx++)
                if (g[4 + gy] >> gx & 1) line[(1 + gy) * w + x + gx] = col;
        x += g[0] + 1;
    }
    for (int ly = 0; ly < 14; ly++)
        for (int lx = 0; lx < w; lx++)
        {
            u32 c = line[ly * w + lx];
            if (!c)
            {
                for (int dy = -1; dy <= 1 && !c; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                    {
                        int yy = ly + dy, xx = lx + dx;
                        if (yy >= 0 && yy < 14 && xx >= 0 && xx < w && line[yy * w + xx]) { c = 0xFF000000u; break; }
                    }
                if (!c) continue;
            }
            int ox = cx - w * scale / 2 + lx * scale, oy = y + ly * scale;
            for (int sy = 0; sy < scale; sy++)
                for (int sx = 0; sx < scale; sx++)
                    if (ox + sx >= 0 && ox + sx < WUPSTREAM_W && oy + sy >= 0 && oy + sy < WUPSTREAM_H)
                        canvas[(oy + sy) * WUPSTREAM_W + ox + sx] = c;
        }
}
}

void WupPad::splash(std::vector<u32>& canvas)
{
    // the logo and the two lines under it, centred together (the GamePad app's waiting screen is laid out the same)
    const int logoSize = 192, gap = 28, lineH = 14 * 2;
    int top = (WUPSTREAM_H - (logoSize + gap + 2 * lineH + 4)) / 2;
    std::fill(canvas.begin(), canvas.end(), 0xFF000000u);
    QImage logo = QImage(":/melon-logo").scaled(logoSize, logoSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                      .convertToFormat(QImage::Format_ARGB32);
    int lx = (WUPSTREAM_W - logo.width()) / 2;
    for (int y = 0; y < logo.height(); y++)
    {
        const u32* row = (const u32*)logo.constScanLine(y);
        for (int x = 0; x < logo.width(); x++)
        {
            u32 p = row[x], a = p >> 24;                   // (over black)
            u32 r = ((p >> 16) & 255) * a / 255, g = ((p >> 8) & 255) * a / 255, b = (p & 255) * a / 255;
            canvas[(top + y) * WUPSTREAM_W + lx + x] = 0xFF000000u | r << 16 | g << 8 | b;
        }
    }
    int inc = (int)(std::chrono::steady_clock::now().time_since_epoch().count() / 1000000 % 600);
    splashText(canvas.data(), WUPSTREAM_W / 2, top + logoSize + gap, "File->Open ROM...", 2, inc);
    splashText(canvas.data(), WUPSTREAM_W / 2, top + logoSize + gap + lineH + 4, "to get started", 2, inc);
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
    Rect t, b;
    placeScreens(lay, integer, t, b);
    bool smooth = filter && !integer;           // (whole multiples: every pixel exactly its own)
    if (lay == Layout_Horizontal) scaleScreen(canvas.data(), top, t, smooth);
    scaleScreen(canvas.data(), bottom, b, smooth);
}

void WupPad::run()
{
    std::vector<u32> canvas(WUPSTREAM_W * WUPSTREAM_H);
    std::vector<u32> screens(2 * 256 * 192);
    std::vector<s16> out, mic(4096);

    while (!quit)
    {
        // the melonDS app on a GamePad on this network, announcing itself ("MLDS"): looked for two seconds at a time (it announces itself once a second, and pairing
        // takes ~0.4 s more: with one second, attempts often ran out mid-pairing)
        wupstream* pad = wupstream_open_app(nullptr, 2000, "MLDS");
        if (!pad) continue;

        int shownLayout = -1;
        std::fill(canvas.begin(), canvas.end(), 0xFF000000u);
        {
            std::lock_guard<std::mutex> lock(audioLock);
            audio.clear(); audioPos = 0; audioLast[0] = audioLast[1] = 0;
        }
        paired = true;
        // a first picture at once: the GamePad leaves its waiting screen as soon as it is paired (melonDS's splash
        // while no game runs)
        bool splashShown = !gameActive;
        if (splashShown) splash(canvas);
        if (wupstream_frame(pad, canvas.data(), WUPSTREAM_W * 4, WUPSTREAM_BGRA) != 0) { paired = false; wupstream_close(pad); continue; }

        bool rumbling = false, listening = false;
        while (!quit)
        {
            wupstream_input_t in;
            if (wupstream_input(pad, &in) != 0) break;          // the GamePad has gone (or left the app)

            int lay = layout;
            Rect topAt, bottomAt;
            placeScreens(lay, integer, topAt, bottomAt);
            keys = dsKeys(in);
            home = (in.buttons & WUPSTREAM_HOME) != 0;
            u16 tx, ty;
            stylus = dsTouch(in, bottomAt, tx, ty) ? (0x80000000u | (u32)ty << 16 | tx) : 0;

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

            // no game: melonDS's splash, drawn once (the GamePad keeps it)
            if (!gameActive)
            {
                if (!splashShown)
                {
                    splash(canvas); splashShown = true; shownLayout = -1;
                    if (wupstream_frame(pad, canvas.data(), WUPSTREAM_W * 4, WUPSTREAM_BGRA) != 0) break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(8));
                continue;
            }
            if (splashShown) { splashShown = false; shownLayout = -1; }

            // the next screens; while there are none (paused, a menu open) the GamePad keeps the last ones
            {
                std::unique_lock<std::mutex> lock(frameLock);
                frameReady.wait_for(lock, std::chrono::milliseconds(8), [this] { return fresh || quit.load(); });
                if (!fresh) continue;
                memcpy(screens.data(), frame, sizeof frame);
                fresh = false;
            }

            int look = lay | (integer ? 2 : 0) | (filter ? 4 : 0);   // (a new look: the old one's edges cleared)
            if (look != shownLayout) { std::fill(canvas.begin(), canvas.end(), 0xFF000000u); shownLayout = look; }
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
