#!/usr/bin/env python3
"""melonDS's GamePad app's picture: the melon logo (res/melon384.png), 192 x 192 as on melonDS's own splash screen,
over black, in RGB565 -> melon_logo.h. Run it again if the logo changes."""
import os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
S = 192
logo = Image.open(os.path.join(HERE, "..", "res", "melon384.png")).convert("RGBA").resize((S, S), Image.LANCZOS)
bg = Image.new("RGBA", (S, S), (0, 0, 0, 255)); bg.alpha_composite(logo)
px = []
for r, g, b, a in bg.getdata(): px.append((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3))
out = ["/* melonDS's logo (res/melon384.png), %d x %d over black, RGB565: mkassets.py made it */" % (S, S),
       "#define MELON_LOGO_SIZE %d" % S, "static const unsigned short melon_logo[] = {"]
for i in range(0, len(px), 16): out.append("    " + ", ".join("0x%04x" % v for v in px[i:i + 16]) + ",")
out.append("};")
open(os.path.join(HERE, "melon_logo.h"), "w").write("\n".join(out) + "\n")
print("melon_logo.h: %d x %d" % (S, S))
