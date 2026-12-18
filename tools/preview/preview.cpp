// Renders every theme's picture on a PC, with the same code the clock runs.
// Build and run:  python tools/preview/preview.py   (needs g++ and Pillow)
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include "../../firmware/ttgo_desk_clock_setup/themes.h"

struct Canvas {                      // the few TFT_eSPI calls that themes may use
  static const int W = 240, H = 135;
  std::vector<uint16_t> px = std::vector<uint16_t>(W * H, 0);
  void drawPixel(int x, int y, uint16_t c) { if (x >= 0 && x < W && y >= 0 && y < H) px[y * W + x] = c; }
  void drawFastHLine(int x, int y, int w, uint16_t c) { for (int i = 0; i < w; i++) drawPixel(x + i, y, c); }
  void drawFastVLine(int x, int y, int h, uint16_t c) { for (int i = 0; i < h; i++) drawPixel(x, y + i, c); }
  void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) drawFastHLine(x, y + j, w, c); }
  void drawRect(int x, int y, int w, int h, uint16_t c) {
    drawFastHLine(x, y, w, c); drawFastHLine(x, y + h - 1, w, c); drawFastVLine(x, y, h, c); drawFastVLine(x + w - 1, y, h, c);
  }
  void drawLine(int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) { drawPixel(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
  }
  void fillCircle(int cx, int cy, int r, uint16_t c) {
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r + r / 2) drawPixel(cx + x, cy + y, c);
  }
  void drawCircle(int cx, int cy, int r, uint16_t c) {
    for (int y = -r - 1; y <= r + 1; y++) for (int x = -r - 1; x <= r + 1; x++) {
      int d = x * x + y * y; if (d <= r * r + r && d > (r - 1) * (r - 1) + r - 1) drawPixel(cx + x, cy + y, c);
    }
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    int ymin = std::min({y0, y1, y2}), ymax = std::max({y0, y1, y2}), xmin = std::min({x0, x1, x2}), xmax = std::max({x0, x1, x2});
    auto edge = [](long ax, long ay, long bx, long by, long px, long py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); };
    for (int y = ymin; y <= ymax; y++) for (int x = xmin; x <= xmax; x++) {
      long a = edge(x0, y0, x1, y1, x, y), b = edge(x1, y1, x2, y2, x, y), d = edge(x2, y2, x0, y0, x, y);
      if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) drawPixel(x, y, c);
    }
  }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
    fillRect(x + r, y, w - 2 * r, h, c); fillRect(x, y + r, w, h - 2 * r, c);
    fillCircle(x + r, y + r, r, c); fillCircle(x + w - r - 1, y + r, r, c);
    fillCircle(x + r, y + h - r - 1, r, c); fillCircle(x + w - r - 1, y + h - r - 1, r, c);
  }
};

static void rgb(uint16_t c, int &r, int &g, int &b) { r = ((c >> 11) & 31) * 255 / 31; g = ((c >> 5) & 63) * 255 / 63; b = (c & 31) * 255 / 31; }

int main(int argc, char **argv) {
  const char *out = argc > 1 ? argv[1] : ".";
  printf("[");
  for (int i = 0; i < THEME_COUNT; i++) {
    Canvas cv;
    cv.fillRect(0, 0, Canvas::W, Canvas::H, THEMES[i].bg);
    themeArt(cv, i);
    char name[512]; snprintf(name, sizeof name, "%s/%s.ppm", out, THEMES[i].id);
    FILE *f = fopen(name, "wb"); if (!f) return 1;
    fprintf(f, "P6\n%d %d\n255\n", Canvas::W, Canvas::H);
    for (uint16_t p : cv.px) { int r, g, b; rgb(p, r, g, b); fputc(r, f); fputc(g, f); fputc(b, f); }
    fclose(f);
    int c[5][3]; const uint16_t cols[5] = { THEMES[i].bg, THEMES[i].time, THEMES[i].date, THEMES[i].dim, THEMES[i].title };
    for (int k = 0; k < 5; k++) rgb(cols[k], c[k][0], c[k][1], c[k][2]);
    printf("%s{\"id\":\"%s\",\"label\":\"%s\",\"bg\":[%d,%d,%d],\"time\":[%d,%d,%d],\"date\":[%d,%d,%d],\"dim\":[%d,%d,%d],\"title\":[%d,%d,%d]}",
           i ? "," : "", THEMES[i].id, THEMES[i].label, c[0][0], c[0][1], c[0][2], c[1][0], c[1][1], c[1][2], c[2][0], c[2][1], c[2][2],
           c[3][0], c[3][1], c[3][2], c[4][0], c[4][1], c[4][2]);
  }
  printf("]\n");
  return 0;
}
