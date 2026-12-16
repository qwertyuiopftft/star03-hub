// Native, top-down 32-bit backing store. The same renderer drives captures.
#include <math.h>
#define BG 0x15141b
#define FG 0xf9f8fd
#define DIM 0xbebcc9
#define ACC 0xd6ff58
#define LAV 0xc1afff
#define RULE 0x373640
#define WARN 0xffb87c
#define INK 0x16141f
#define TAU 6.28318530718
typedef unsigned Color;
static uint32_t frame[H][W];
static double unit(double t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static double smooth(double t) {
  t = unit(t);
  return t * t * (3 - 2 * t);
}
static Color blend(Color bg, Color fg, unsigned a) {
  unsigned b = 256 - a;
  return (((bg & 0xff00ff) * b + (fg & 0xff00ff) * a) >> 8 & 0xff00ff) |
         (((bg & 0xff00) * b + (fg & 0xff00) * a) >> 8 & 0xff00);
}
static Color tint(Color a, Color b, double f) {
  return blend(a, b, (unsigned)(unit(f) * 256 + .5));
}
static void dot(int x, int y, Color k, double opacity) {
  if ((unsigned)x < W && (unsigned)y < H && opacity > 0)
    frame[y][x] = tint(frame[y][x], k, opacity);
}
static void box(int x, int y, int w, int h, Color k, int r) {
  for (int j = 0; j < h; j++) {
    int z = j < h / 2 ? j : h - 1 - j;
    double dy = r - z - .5;
    double cut = z < r ? r - sqrt(r * r - dy * dy) : 0;
    int pad = (int)ceil(cut);
    for (int i = pad; i < w - pad; i++)
      frame[y + j][x + i] = k;
    if (pad > 0) {
      dot(x + pad - 1, y + j, k, pad - cut);
      dot(x + w - pad, y + j, k, pad - cut);
    }
  }
}
static void line(double x, double y, double X, double Y, double width,
                 Color k) {
  double dx = X - x, dy = Y - y, r = width * .5 + .5,
         inv = 1. / (dx * dx + dy * dy + 1e-8);
  int right = (int)(fmax(x, X) + r), bottom = (int)(fmax(y, Y) + r);
  for (int j = (int)(fmin(y, Y) - r); j <= bottom; j++)
    for (int i = (int)(fmin(x, X) - r); i <= right; i++) {
      double u = unit(((i - x) * dx + (j - y) * dy) * inv);
      double a = i - x - u * dx, b = j - y - u * dy;
      dot(i, j, k, r - sqrt(a * a + b * b));
    }
}
static void circle(int x, int y, double r, Color k) {
  line(x, y, x, y, 2 * r, k);
}
static void arc(int x, int y, double r, double start, double sweep,
                double width, Color k) {
  double a = x + cos(start) * r, b = y + sin(start) * r;
  for (int i = 1; i <= 36; i++) {
    double t = start + sweep * i / 36., u = x + cos(t) * r, v = y + sin(t) * r;
    line(a, b, u, v, width, k);
    a = u;
    b = v;
  }
}
// Cache coverage rather than painted text so hover fades stay crisp even with
// system font smoothing off. Only new text touches GDI.
typedef struct {
  char text[160];
  int sz, weight, w, h;
  unsigned char *mask;
} Glyphs;
static Glyphs cache[72];
static Glyphs *glyphs(const char *s, int sz, int weight) {
  static unsigned next;
  for (int i = 0; i < 72; i++)
    if (cache[i].sz == sz && cache[i].weight == weight &&
        !strcmp(s, cache[i].text))
      return &cache[i];
  Glyphs *g = &cache[next++ % 72];
  free(g->mask);
  *g = (Glyphs){0};
  enum { scale = 3 };
  HDC dc = CreateCompatibleDC(NULL);
  HFONT f = CreateFontA(-sz * scale, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
                        0, 0, NONANTIALIASED_QUALITY, 0, "Calibri");
  HGDIOBJ old = SelectObject(dc, f);
  SIZEL size = {0};
  int len = (int)strlen(s);
  GetTextExtentPoint32A(dc, s, len, &size);
  int w = (size.cx + scale - 1) / scale, h = (size.cy + scale - 1) / scale;
  BITMAPINFO bi = {.bmiHeader = {.biSize = 40,
                                 .biWidth = w * scale,
                                 .biHeight = -h * scale,
                                 .biPlanes = 1,
                                 .biBitCount = 32}};
  uint32_t *pixels = NULL;
  HBITMAP bmp =
      CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
  if (bmp && (g->mask = malloc((size_t)w * h))) {
    HGDIOBJ prev = SelectObject(dc, bmp);
    SetTextColor(dc, 0xffffff);
    SetBkColor(dc, 0);
    RECT r = {0, 0, w * scale, h * scale};
    ExtTextOutA(dc, 0, 0, ETO_OPAQUE, &r, s, len, NULL);
    GdiFlush();
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++) {
        unsigned sum = 4;
        for (int v = 0; v < scale; v++)
          for (int u = 0; u < scale; u++)
            sum += pixels[(j * scale + v) * w * scale + i * scale + u] & 255;
        g->mask[j * w + i] = sum / 9;
      }
    snprintf(g->text, sizeof g->text, "%s", s);
    g->w = w;
    g->h = h;
    g->sz = sz;
    g->weight = weight;
    SelectObject(dc, prev);
  }
  if (bmp)
    DeleteObject(bmp);
  SelectObject(dc, old);
  DeleteObject(f);
  DeleteDC(dc);
  return g;
}
static void label(int x, int y, int sz, int weight, Color k, const char *s) {
  Glyphs *g = glyphs(s, sz, weight);
  for (int j = 0; j < g->h && y + j < H; j++)
    for (int i = 0; i < g->w && x + i < W; i++) {
      unsigned a = g->mask[j * g->w + i];
      if (a && x + i >= 0 && y + j >= 0)
        frame[y + j][x + i] = blend(frame[y + j][x + i], k, a + (a >> 7));
    }
}
static void centered(int x, int y, int sz, int weight, Color k, const char *s) {
  label(x - glyphs(s, sz, weight)->w / 2, y, sz, weight, k, s);
}
static void present(HDC c) {
  BITMAPINFO bi = {.bmiHeader = {.biSize = 40,
                                 .biWidth = W,
                                 .biHeight = -H,
                                 .biPlanes = 1,
                                 .biBitCount = 32}};
  SetDIBitsToDevice(c, 0, 0, W, H, 0, 0, 0, H, frame, &bi, DIB_RGB_COLORS);
}
