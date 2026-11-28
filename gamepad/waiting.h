/* melonDS's GamePad app: its waiting screen, as melonDS's own (src/frontend/qt_sdl/Screen.cpp, its splash): black,
 * the melon logo in the middle, and above it, in melonDS's pixel font (font.h) and its rainbow colours with the
 * dark outline, what to do. main.c draws it (app_draw_waiting) while no computer streams. */
#include "../src/frontend/qt_sdl/font.h"
#include "melon_logo.h"

/* melonDS's osdRainbowColor, as RGB565 */
static px_t mds_rainbow(int inc) {
    unsigned v;
    if      (inc < 100) v = 0xFF9B9Bu + ((unsigned)inc << 8);
    else if (inc < 200) v = 0xFFFF9Bu - ((unsigned)(inc - 100) << 16);
    else if (inc < 300) v = 0x9BFF9Bu + (unsigned)(inc - 200);
    else if (inc < 400) v = 0x9BFFFFu - ((unsigned)(inc - 300) << 8);
    else if (inc < 500) v = 0x9B9BFFu + ((unsigned)(inc - 400) << 16);
    else                v = 0xFF9BFFu - (unsigned)(inc - 500);
    return RGB(v >> 16 & 255, v >> 8 & 255, v & 255);
}
static const unsigned short *mds_glyph(char c) {
    unsigned ch = (unsigned char)c;
    if (ch < 0x10 || ch > 0x7E) ch = 0x7F;
    return &font[(ch - 0x10) << 4];
}
static int mds_width(const char *s) {                 /* (melonDS's osdLayoutText: a pixel each side of a glyph) */
    int w = 0;
    for (; *s; s++) { const unsigned short *g = mds_glyph(*s); w += (*s == ' ' || !g[0]) ? 6 : g[0] + 2; }
    return w;
}
/* a line of text, centred on cx, its top at y, each pixel scale x scale; its colours from *inc on (melonDS's
   osdRenderItem: +30 a glyph), then its outline: black where a pixel touches the text */
#define MDS_MAXW 400
static void mds_text(px_t *scr, int cx, int y, const char *s, int scale, int *inc) {
    static px_t line[14][MDS_MAXW];
    static unsigned char on[14][MDS_MAXW];
    int w = mds_width(s);
    if (w > MDS_MAXW) w = MDS_MAXW;
    memset(on, 0, sizeof on);
    int x = 0;
    for (; *s; s++) {
        const unsigned short *g = mds_glyph(*s);
        if (*s == ' ' || !g[0]) { x += 6; continue; }
        x++;
        px_t col = mds_rainbow(*inc); *inc = (*inc + 30) % 600;
        for (int gy = 0; gy < 12; gy++)
            for (int gx = 0; gx < g[0]; gx++)
                if ((g[4 + gy] >> gx & 1) && x + gx < w) { line[1 + gy][x + gx] = col; on[1 + gy][x + gx] = 1; }
        x += g[0] + 1;
    }
    for (int ly = 0; ly < 14; ly++)
        for (int lx = 0; lx < w; lx++) {
            px_t c; int draw = 0;
            if (on[ly][lx] == 1) { c = line[ly][lx]; draw = 1; }
            else {
                for (int dy = -1; dy <= 1 && !draw; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int yy = ly + dy, xx = lx + dx;
                        if (yy >= 0 && yy < 14 && xx >= 0 && xx < w && on[yy][xx] == 1) { draw = 1; break; }
                    }
                c = RGB(0, 0, 0);
            }
            if (!draw) continue;
            int ox = cx - w * scale / 2 + lx * scale, oy = y + ly * scale;
            for (int sy = 0; sy < scale; sy++)
                for (int sx = 0; sx < scale; sx++)
                    if (ox + sx >= 0 && ox + sx < GFX_W && oy + sy >= 0 && oy + sy < GFX_H) scr[(oy + sy) * GFX_W + ox + sx] = c;
        }
}
static void app_draw_waiting(int wifi) {
    px_t *scr = wup_screen();
    gfx_fill(0, 0, GFX_W, GFX_H, RGB(0, 0, 0));
    /* the logo and the two lines under it, centred together (wup-melonds's splash on the GamePad is laid out the same:
       WupPad.cpp) */
    const int gap = 28, line = 14 * 2;
    int top = (GFX_H - (MELON_LOGO_SIZE + gap + 2 * line + 4)) / 2, lx = (GFX_W - MELON_LOGO_SIZE) / 2;
    for (int y = 0; y < MELON_LOGO_SIZE; y++)
        memcpy(&scr[(top + y) * GFX_W + lx], &melon_logo[y * MELON_LOGO_SIZE], MELON_LOGO_SIZE * sizeof(px_t));
    int inc = (int)(CLOCK / 1000u % 600u);             /* (melonDS starts its rainbow at the time: each start differs) */
    const char *a = wifi ? "Start melonDS on your computer" : "Connect to Wi-Fi in the Homebrew Menu";
    mds_text(scr, GFX_W / 2, top + MELON_LOGO_SIZE + gap, a, 2, &inc);
    mds_text(scr, GFX_W / 2, top + MELON_LOGO_SIZE + gap + line + 4, "to get started", 2, &inc);
    gfx_present_all();
}
