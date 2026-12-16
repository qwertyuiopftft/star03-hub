// Illustration coordinates use the same transform as tablet() in art.h.
typedef struct {
  double x, y;
} Pt;
static Pt project(double u, double v) {
  return (Pt){207 + .8344 * (u + 22) + .4040 * v,
              311 - .2951 * (u + 22) + .6645 * v};
}
static int over_pad(int x, int y) {
  double a = x - 207, b = y - 311;
  double u = (.6645 * a - .4040 * b) / .6737 - 22,
         v = (.2951 * a + .8344 * b) / .6737;
  return fabs(u) < 130 && fabs(v) < 79;
}
static double replay = 1, nibX, nibY;
static Pt sketch[512];
static int points;
static void sketch_point(int x, int y) {
  if (!over_pad(x, y))
    return;
  if (points &&
      fabs(sketch[points - 1].x - x) + fabs(sketch[points - 1].y - y) < 1)
    return;
  if (points == 512) {
    for (int i = 0; i < 256; i++)
      sketch[i] = sketch[i * 2];
    points = 256;
  }
  sketch[points++] = (Pt){x, y};
}
static Pt sample(double t) {
  static const Pt curves[2][10] = {{{-97, 43},
                                    {-90, -62},
                                    {73, -79},
                                    {-2, -34},
                                    {-100, 17},
                                    {-51, 90},
                                    {29, 20},
                                    {107, -47},
                                    {38, 66},
                                    {89, 20}},
                                   {{-103, 22},
                                    {-38, 30},
                                    {-19, -80},
                                    {5, -60},
                                    {28, -41},
                                    {-72, 65},
                                    {-28, 54},
                                    {28, 42},
                                    {98, -69},
                                    {95, -1}}};
  double s = 3 * unit(t);
  int i = s >= 3 ? 2 : (int)s;
  double u = s - i, b = 1 - u;
  const Pt *p = &curves[slot][i * 3];
  return project(b * b * b * p[0].x + 3 * b * b * u * p[1].x +
                     3 * b * u * u * p[2].x + u * u * u * p[3].x,
                 b * b * b * p[0].y + 3 * b * b * u * p[1].y +
                     3 * b * u * u * p[2].y + u * u * u * p[3].y);
}
static void stylus(Pt at, double lift) {
  int x = (int)round(at.x) - 20, y = (int)round(at.y - lift) - 210;
  for (int j = 0; j < 224; j++)
    for (int i = 0; i < 100; i++) {
      if ((unsigned)(x + i) >= 416 || (unsigned)(y + j) >= H)
        continue;
      uint32_t v;
      memcpy(&v, stylusBmp + 54 + 4 * (100 * j + i), 4);
      unsigned alpha = v >> 24;
      if (!alpha)
        continue;
      uint32_t *dst = &frame[y + j][x + i];
      *dst = (v & 0xffffff) + blend(*dst, 0, alpha + (alpha >> 7));
    }
}
static void scene(void) {
  for (int j = 0; j < H; j++)
    memcpy(frame[j], tabletBmp + 54 + j * 416 * 4, 416 * 4);
  double amount = state == WRITE   ? unit(shown / 100.)
                  : state == READY ? smooth(replay)
                                   : 1.;
  Pt tip = sample(0);
  if (state == READY && points) {
    tip = sketch[0];
    circle(tip.x, tip.y, 2.5, ACC);
    for (int i = 1; i < points; i++) {
      Pt p = sketch[i];
      line(tip.x, tip.y, p.x, p.y, 5, ACC);
      tip = p;
    }
  } else {
    for (int i = 1; i <= 240; i++) {
      double t = fmin(i / 240., amount);
      Pt p = sample(t);
      double width =
          (1 + 8 * pow(fabs(sin(t * 8.9 + .15)), 1.7)) * pow(1 - t * .88, .4);
      line(tip.x, tip.y, p.x, p.y, width, ACC);
      tip = p;
      if (t >= amount)
        break;
    }
  }
  double lift = 8 * smooth((amount - .95) / .05);
  if (state == READY && (hover == PAD || pressed == PAD)) {
    tip = (Pt){nibX, nibY};
    lift = pressed == PAD ? 0 : 5;
  }
  stylus(tip, lift);
  if (state == READY) {
    Color k = tint(INK, 0x55418d, hot[REPLAY]);
    arc(362, 47, 9, 3.58, 5.12, 2, k);
    line(354, 36, 354, 43, 2, k);
    line(354, 43, 361, 43, 2, k);
    if (hover == PAD && pressed != PAD)
      label(280, 549, 16, 700, INK, "Drag to draw");
    if (hover == REPLAY)
      label(294, 38, 16, 700, INK, "Replay");
  }
  // The device indicator follows the enumerated USB mode.
  int active = linkMode == 1 || linkMode == 2;
  Color light = active ? ACC : 0xa098b0;
  if (state == CHECK || state == WRITE)
    light = tint(light, 0xffffff, .5 + .5 * sin(phase));
  line(70, 359, 90, 352, 2.3, light);
  circle(42, 560, 9, INK);
  circle(42, 560, 5, light);
  const char *mode = linkMode == 1   ? "Connected via USB"
                     : linkMode == 2 ? "Bootloader connected"
                     : linkMode == 3 ? "Multiple tablets detected"
                     : linkMode < 0  ? "Detecting tablet"
                     : state == CHECK || state == WRITE ? "Reconnecting"
                                                        : "Waiting for USB";
  label(61, 548, 19, 700, INK, mode);
}
