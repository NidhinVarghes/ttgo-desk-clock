// Display themes for the desk clock.
//
// A theme is a set of colours plus a little picture drawn with simple shapes. The pictures use only
// the drawing calls listed below, so the same code runs on the clock (TFT_eSPI) and on a PC
// (tools/preview), where you can look at a theme without any hardware.
//
// Allowed calls: fillRect, drawRect, fillCircle, drawCircle, fillTriangle, drawLine,
//                drawFastHLine, drawFastVLine, fillRoundRect, drawPixel
//
// Where a picture may draw (screen is 240 x 135, the rest belongs to the time, date and status text):
//   top band   x 0..239, y 0..26
//   left side  x 0..46,  y 28..82
//   right side x 194..239, y 28..82
//
// To add a theme: add a line to THEMES, write an art_<name>() function, add it to themeArt().
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

#define C565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

struct Theme {
  const char *id;      // stored in the clock's settings, never change an existing one
  const char *label;   // shown on the setup page
  uint16_t bg, time, date, dim, title;   // background, time digits, date line, status line, notification title
};

static const Theme THEMES[] = {
  { "crown",    "Crown (classic)",      C565(0, 0, 0),       C565(255, 255, 255), C565(255, 215, 0),   C565(123, 125, 123), C565(255, 255, 0)   },
  { "rock80s",  "80s rock band",        C565(18, 6, 30),     C565(255, 60, 200),  C565(40, 230, 255),  C565(150, 110, 190), C565(255, 230, 0)   },
  { "rosegold", "Floral on rose gold",  C565(183, 110, 121), C565(255, 246, 235), C565(90, 20, 40),    C565(110, 50, 62),   C565(90, 20, 40)    },
  { "chemist",  "Cool chemist",         C565(6, 20, 34),     C565(255, 255, 255), C565(80, 255, 170),  C565(90, 120, 140),  C565(80, 255, 170)  },
  { "safety",   "Lab safety",           C565(16, 16, 16),    C565(255, 210, 0),   C565(255, 255, 255), C565(140, 140, 140), C565(255, 210, 0)   },
  { "shakti",   "Shakti",               C565(74, 6, 22),     C565(255, 200, 60),  C565(255, 235, 220), C565(190, 120, 120), C565(255, 200, 60)  },
  { "engineer", "Engineer's blueprint", C565(10, 30, 60),    C565(255, 255, 255), C565(255, 180, 40),  C565(120, 150, 190), C565(255, 180, 40)  },
  { "emotions", "Emotions",             C565(20, 14, 50),    C565(255, 255, 255), C565(255, 214, 60),  C565(150, 140, 200), C565(255, 214, 60)  },
  { "sunrise",  "Sunrise",              C565(12, 22, 50),    C565(255, 255, 255), C565(255, 170, 70),  C565(120, 140, 180), C565(255, 170, 70)  },
};
static const int THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);

static inline int themeIndex(const char *id) {
  for (int i = 0; i < THEME_COUNT; i++) if (strcmp(THEMES[i].id, id) == 0) return i;
  return 0;
}

// ---------- shared shapes ----------

template <class G> void thickLine(G &g, int x0, int y0, int x1, int y1, int w, uint16_t c) {
  for (int d = -(w / 2); d <= w / 2; d++) { g.drawLine(x0 + d, y0, x1 + d, y1, c); g.drawLine(x0, y0 + d, x1, y1 + d, c); }
}

template <class G> void flower(G &g, int cx, int cy, int r, uint16_t petal, uint16_t centre) {
  for (int i = 0; i < 5; i++) {
    float a = i * 1.2566f - 1.5708f;
    g.fillCircle(cx + (int)lroundf(r * cosf(a)), cy + (int)lroundf(r * sinf(a)), (r * 5 + 4) / 8, petal);
  }
  g.fillCircle(cx, cy, (r * 4 + 4) / 9, centre);
}

template <class G> void orb(G &g, int cx, int cy, int r, uint16_t rim, uint16_t body, uint16_t shine) {
  g.fillCircle(cx, cy, r, rim);
  g.fillCircle(cx, cy, r - 2, body);
  g.fillCircle(cx - r / 3, cy - r / 3, r > 6 ? 2 : 1, shine);
}

template <class G> void bolt(G &g, int x, int y, int dir, uint16_t c) {   // lightning, 24 wide, 54 high; dir = 1 or -1
  g.fillTriangle(x + dir * 8, y, x - dir * 10, y + 30, x + dir * 2, y + 30, c);
  g.fillTriangle(x - dir * 2, y + 24, x + dir * 10, y + 24, x - dir * 8, y + 54, c);
}

// ---------- the pictures ----------

template <class G> void art_rock80s(G &g, const Theme &t) {
  const uint16_t pink = C565(255, 60, 200), cyan = C565(40, 230, 255), yel = C565(255, 230, 0), org = C565(255, 120, 40);
  g.fillCircle(120, 21, 19, org);                         // retro sun, striped, cut off at the horizon
  g.fillCircle(120, 21, 19 - 6, yel);
  g.fillRect(96, 22, 50, 20, t.bg);
  g.fillRect(100, 9, 42, 1, t.bg);
  g.fillRect(100, 13, 42, 2, t.bg);
  g.fillRect(100, 18, 42, 2, t.bg);
  g.fillRect(0, 22, 240, 2, pink);                        // neon horizon
  g.fillRect(0, 25, 240, 1, cyan);
  for (int i = 0; i < 4; i++) {                           // stars
    const int sx[] = { 30, 62, 180, 212 }, sy[] = { 8, 14, 12, 7 };
    g.drawFastHLine(sx[i] - 3, sy[i], 7, i % 2 ? cyan : pink);
    g.drawFastVLine(sx[i], sy[i] - 3, 7, i % 2 ? cyan : pink);
  }
  bolt(g, 23, 29, 1, yel);                                // left: lightning
  g.fillCircle(209, 71, 10, pink);                        // right: electric guitar
  g.fillCircle(215, 59, 7, pink);
  g.fillCircle(203, 63, 4, t.bg);                         // cutaway
  thickLine(g, 217, 56, 232, 33, 3, C565(235, 235, 235)); // neck
  g.fillRect(229, 28, 8, 7, cyan);                        // headstock
  g.fillRect(206, 66, 8, 2, t.bg);                        // pickups
  g.fillRect(207, 71, 8, 2, t.bg);
  g.drawLine(210, 76, 231, 34, yel);                      // string
}

template <class G> void art_rosegold(G &g, const Theme &t) {
  const uint16_t cream = C565(255, 246, 235), gold = C565(240, 190, 90), deep = C565(140, 45, 70),
                 white = C565(255, 255, 255), leaf = C565(96, 125, 90);
  (void)t;
  for (int x = 44; x <= 196; x += 4)                      // garland along the top
    g.fillRect(x, 13 + (int)lroundf(4 * sinf((x - 44) * 0.0826f)), 4, 1, leaf);
  for (int i = 0; i < 5; i++) {
    int x = 48 + i * 36, y = 13 + (int)lroundf(4 * sinf((x - 44) * 0.0826f));
    g.fillTriangle(x + 6, y, x + 13, y - 3, x + 13, y + 3, leaf);
    flower(g, x, y, 5, i % 2 ? deep : cream, gold);
  }
  for (int s = 0; s < 2; s++) {                           // a posy on each side
    int m = s ? 239 : 0, d = s ? -1 : 1;
    g.fillTriangle(m + d * 22, 62, m + d * 40, 54, m + d * 38, 64, leaf);
    g.fillTriangle(m + d * 18, 60, m + d * 4, 80, m + d * 12, 82, leaf);
    g.fillTriangle(m + d * 24, 30, m + d * 34, 22, m + d * 36, 32, leaf);
    flower(g, m + d * 22, 46, 11, cream, gold);
    flower(g, m + d * 35, 72, 6, deep, cream);
    flower(g, m + d * 10, 70, 5, white, gold);
    flower(g, m + d * 9, 12, 6, deep, cream);
  }
}

template <class G> void art_chemist(G &g, const Theme &t) {
  const uint16_t glass = C565(225, 240, 250), liq = C565(60, 235, 150), dark = C565(10, 10, 14), white = C565(255, 255, 255);
  g.fillTriangle(23, 40, 3, 82, 43, 82, glass);           // left: flask ...
  g.fillTriangle(23, 46, 7, 80, 39, 80, t.bg);
  g.fillRect(18, 28, 10, 18, glass);
  g.fillRect(20, 28, 6, 20, t.bg);
  g.fillRect(16, 27, 14, 2, glass);
  for (int y = 58; y <= 80; y++) { int h = ((y - 46) * 16) / 34; g.drawFastHLine(23 - h, y, 2 * h + 1, liq); }
  g.fillRoundRect(11, 63, 10, 7, 2, dark);                // ... wearing sunglasses
  g.fillRoundRect(25, 63, 10, 7, 2, dark);
  g.drawFastHLine(21, 65, 4, dark);
  g.drawFastHLine(8, 64, 3, dark);
  g.drawFastHLine(35, 64, 3, dark);
  g.drawPixel(13, 65, white); g.drawPixel(27, 65, white);
  g.drawLine(18, 75, 22, 77, dark); g.drawLine(22, 77, 28, 75, dark);   // grin
  g.drawCircle(27, 20, 2, liq); g.drawCircle(21, 12, 3, liq); g.drawCircle(30, 6, 2, liq);   // bubbles
  const int cx = 217, cy = 55, r = 20;                    // right: benzene ring
  int px = 0, py = 0;
  for (int i = 0; i <= 6; i++) {
    float a = i * 1.0472f - 1.5708f;
    int x = cx + (int)lroundf(r * cosf(a)), y = cy + (int)lroundf(r * sinf(a));
    if (i) thickLine(g, px, py, x, y, 2, glass);
    px = x; py = y;
  }
  g.drawCircle(cx, cy, 11, liq); g.drawCircle(cx, cy, 12, liq);
  int qx = 64, qy = 18;                                   // top: a carbon chain
  for (int i = 1; i <= 8; i++) {
    int x = 64 + i * 14, y = (i % 2) ? 8 : 18;
    g.drawLine(qx, qy, x, y, t.dim);
    if (i == 3 || i == 6) g.drawLine(qx + 2, qy + 2, x + 2, y + 2, t.dim);   // double bonds
    qx = x; qy = y;
  }
  for (int i = 0; i <= 8; i++) g.fillCircle(64 + i * 14, (i % 2) ? 8 : 18, 2, i % 3 ? glass : liq);
}

template <class G> void art_safety(G &g, const Theme &t) {
  const uint16_t yel = C565(255, 210, 0), black = C565(0, 0, 0), red = C565(225, 30, 35), white = C565(255, 255, 255),
                 shade = C565(205, 160, 0);
  g.fillRect(0, 0, 240, 13, yel);                         // hazard tape
  for (int x = -14; x < 240; x += 18) {
    g.fillTriangle(x, 12, x + 8, 12, x + 20, 0, black);
    g.fillTriangle(x, 12, x + 20, 0, x + 12, 0, black);
  }
  g.fillRect(0, 13, 240, 1, black);
  const int cx = 23, cy = 55;                             // left: warning diamond
  g.fillTriangle(cx - 22, cy, cx + 22, cy, cx, cy - 22, red);
  g.fillTriangle(cx - 22, cy, cx + 22, cy, cx, cy + 22, red);
  g.fillTriangle(cx - 17, cy, cx + 17, cy, cx, cy - 17, white);
  g.fillTriangle(cx - 17, cy, cx + 17, cy, cx, cy + 17, white);
  g.fillRoundRect(cx - 2, cy - 11, 5, 14, 2, black);
  g.fillCircle(cx, cy + 8, 2, black);
  g.fillCircle(217, 52, 17, yel);                         // right: hard hat ...
  g.fillRect(198, 53, 40, 18, t.bg);
  g.fillRect(215, 35, 5, 18, shade);
  g.fillRoundRect(196, 52, 43, 5, 2, yel);
  g.fillRoundRect(203, 63, 12, 10, 4, white);             // ... and goggles
  g.fillRoundRect(220, 63, 12, 10, 4, white);
  g.fillRoundRect(205, 65, 8, 6, 2, C565(120, 200, 230));
  g.fillRoundRect(222, 65, 8, 6, 2, C565(120, 200, 230));
  g.fillRect(215, 66, 5, 3, white);
  g.drawFastHLine(197, 67, 6, t.dim); g.drawFastHLine(232, 67, 6, t.dim);
}

template <class G> void art_shakti(G &g, const Theme &t) {
  const uint16_t gold = C565(255, 200, 60), pale = C565(255, 232, 150), red = C565(230, 40, 50), pink = C565(240, 120, 150);
  g.fillRect(22, 38, 3, 44, gold);                        // left: trident
  g.fillTriangle(23, 27, 18, 40, 28, 40, gold);
  g.fillRect(9, 46, 29, 3, gold);
  g.fillRect(9, 37, 3, 10, gold); g.fillTriangle(10, 29, 6, 39, 14, 39, gold);
  g.fillRect(35, 37, 3, 10, gold); g.fillTriangle(36, 29, 32, 39, 40, 39, gold);
  g.fillRect(19, 58, 9, 2, pale); g.fillRect(19, 62, 9, 2, pale);
  g.fillCircle(217, 47, 19, gold);                        // right: Venus sign with a raised fist
  g.fillCircle(217, 47, 15, t.bg);
  g.fillRect(215, 66, 4, 16, gold);
  g.fillRect(209, 72, 16, 4, gold);
  g.fillRoundRect(210, 38, 15, 12, 3, pale);              // fist
  g.drawFastVLine(213, 38, 6, t.bg); g.drawFastVLine(217, 38, 6, t.bg); g.drawFastVLine(221, 38, 6, t.bg);
  g.fillRoundRect(208, 45, 11, 5, 2, gold);               // thumb
  g.fillRect(213, 50, 9, 9, pale);                        // wrist
  for (int i = -2; i <= 2; i++) {                         // top: lotus
    int bx = 120 + i * 9, tx = 120 + i * 17, ty = 6 + (i < 0 ? -i : i) * 5;
    g.fillTriangle(bx - 6, 24, bx + 6, 24, tx, ty, i % 2 ? pink : pale);
  }
  g.fillTriangle(113, 24, 127, 24, 120, 3, red);
  g.fillRect(70, 24, 100, 2, gold);
  g.fillCircle(60, 14, 2, red); g.fillCircle(180, 14, 2, red);
}

template <class G> void art_engineer(G &g, const Theme &t) {
  const uint16_t grid = C565(26, 54, 96), amber = C565(255, 180, 40), steel = C565(200, 210, 220), white = C565(255, 255, 255);
  for (int x = 0; x < 240; x += 8) g.drawFastVLine(x, 0, 27, grid);    // top: drawing grid with a resistor
  for (int y = 2; y < 27; y += 8) g.drawFastHLine(0, y, 240, grid);
  g.drawFastHLine(60, 13, 36, white); g.drawFastHLine(144, 13, 36, white);
  int px = 96, py = 13;
  for (int i = 1; i <= 8; i++) {
    int x = 96 + i * 6, y = (i == 8) ? 13 : ((i % 2) ? 6 : 20);
    thickLine(g, px, py, x, y, 2, white);
    px = x; py = y;
  }
  g.fillCircle(60, 13, 2, amber); g.fillCircle(180, 13, 2, amber);
  const int cx = 23, cy = 55;                                          // left: gear
  for (int i = 0; i < 8; i++) {
    float a = i * 0.7854f, c = cosf(a), s = sinf(a);
    int x1 = cx + (int)lroundf(13 * c - 4 * s), y1 = cy + (int)lroundf(13 * s + 4 * c);
    int x2 = cx + (int)lroundf(13 * c + 4 * s), y2 = cy + (int)lroundf(13 * s - 4 * c);
    int x3 = cx + (int)lroundf(21 * c + 3 * s), y3 = cy + (int)lroundf(21 * s - 3 * c);
    int x4 = cx + (int)lroundf(21 * c - 3 * s), y4 = cy + (int)lroundf(21 * s + 3 * c);
    g.fillTriangle(x1, y1, x2, y2, x3, y3, amber);
    g.fillTriangle(x1, y1, x3, y3, x4, y4, amber);
  }
  g.fillCircle(cx, cy, 16, amber);
  g.fillCircle(cx, cy, 10, t.bg);
  g.fillCircle(cx, cy, 5, amber);
  g.fillCircle(cx, cy, 2, t.bg);
  thickLine(g, 206, 72, 225, 43, 5, steel);                            // right: spanner
  g.fillCircle(227, 39, 9, steel);
  g.fillTriangle(227, 39, 239, 30, 233, 24, t.bg);
  g.fillCircle(204, 75, 7, steel);
  g.fillCircle(204, 75, 3, t.bg);
}

template <class G> void art_emotions(G &g, const Theme &t) {
  const uint16_t body[5] = { C565(255, 214, 60), C565(60, 130, 255), C565(235, 60, 50), C565(90, 200, 80), C565(170, 100, 220) };
  const uint16_t rim[5]  = { C565(190, 150, 20), C565(30, 80, 190), C565(160, 30, 30), C565(40, 130, 50), C565(110, 60, 160) };
  const uint16_t white = C565(255, 255, 255);
  for (int i = 0; i < 9; i++) orb(g, 60 + i * 15, 12, 5, rim[i % 5], body[i % 5], white);   // top: a shelf of memories
  g.fillRect(48, 20, 144, 2, t.dim);
  g.fillRect(48, 24, 144, 1, C565(70, 60, 120));
  orb(g, 23, 41, 12, rim[0], body[0], white);             // left
  orb(g, 12, 67, 9, rim[1], body[1], white);
  orb(g, 34, 70, 10, rim[2], body[2], white);
  orb(g, 217, 41, 12, rim[3], body[3], white);            // right
  orb(g, 228, 68, 9, rim[4], body[4], white);
  orb(g, 206, 70, 10, rim[0], body[0], white);
}

template <class G> void art_sunrise(G &g, const Theme &t) {
  const uint16_t sun = C565(255, 200, 60), glow = C565(255, 140, 50), rose = C565(200, 80, 90), green = C565(110, 200, 90),
                 white = C565(235, 240, 255);
  for (int i = 0; i < 9; i++) {                           // top: sun coming up over the horizon
    float a = 3.4f + i * 0.33f;
    g.drawLine(120 + (int)lroundf(21 * cosf(a)), 25 + (int)lroundf(21 * sinf(a)),
               120 + (int)lroundf(34 * cosf(a)), 25 + (int)lroundf(34 * sinf(a)), glow);
  }
  g.fillCircle(120, 25, 17, glow);
  g.fillCircle(120, 25, 14, sun);
  g.fillRect(84, 25, 72, 19, t.bg);
  g.fillRect(0, 25, 240, 1, rose);
  g.fillRect(30, 26, 180, 1, glow);
  g.fillRect(22, 50, 3, 32, green);                       // left: a seedling
  g.fillTriangle(23, 56, 6, 40, 10, 58, green);
  g.fillTriangle(24, 50, 42, 32, 38, 52, green);
  g.fillRect(8, 81, 32, 2, C565(120, 90, 60));
  const int bx[] = { 206, 224, 214 }, by[] = { 40, 52, 68 };           // right: birds
  for (int i = 0; i < 3; i++) {
    thickLine(g, bx[i] - 7, by[i] - 4, bx[i], by[i], 2, white);
    thickLine(g, bx[i], by[i], bx[i] + 7, by[i] - 4, 2, white);
  }
}

// Draws the picture of a theme on a screen already filled with the theme's background.
template <class G> void themeArt(G &g, int idx) {
  const Theme &t = THEMES[idx];
  if      (!strcmp(t.id, "rock80s"))  art_rock80s(g, t);
  else if (!strcmp(t.id, "rosegold")) art_rosegold(g, t);
  else if (!strcmp(t.id, "chemist"))  art_chemist(g, t);
  else if (!strcmp(t.id, "safety"))   art_safety(g, t);
  else if (!strcmp(t.id, "shakti"))   art_shakti(g, t);
  else if (!strcmp(t.id, "engineer")) art_engineer(g, t);
  else if (!strcmp(t.id, "emotions")) art_emotions(g, t);
  else if (!strcmp(t.id, "sunrise"))  art_sunrise(g, t);
}
