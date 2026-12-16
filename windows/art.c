// Rebuild the two illustration layers on Linux with Cairo and Fira Sans.
// cc art.c -o /tmp/star03-art $(pkg-config --cflags --libs cairo) -lm
#include "art.h"

// A top-down BGRA bitmap. The pen layer keeps Cairo's premultiplied alpha.
static void save_layer(cairo_surface_t *src, const char *path, int w, int h) {
  cairo_surface_t *dst = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
  cairo_t *out = cairo_create(dst);
  cairo_scale(out, .25, .25);
  cairo_set_source_surface(out, src, 0, 0);
  cairo_pattern_set_filter(cairo_get_source(out), CAIRO_FILTER_BEST);
  cairo_paint(out);
  cairo_surface_flush(dst);
  FILE *file = fopen(path, "wb");
  uint32_t header[] = {54 + w * h * 4, 0,    54,   40, w, -h, 0x200001, 0,
                       w * h * 4,      3780, 3780, 0,  0};
  if (!file || fwrite("BM", 1, 2, file) != 2 ||
      fwrite(header, sizeof header, 1, file) != 1 ||
      fwrite(cairo_image_surface_get_data(dst), 4, w * h, file) != w * h ||
      fclose(file))
    exit(1);
  cairo_destroy(out);
  cairo_surface_destroy(dst);
  cairo_destroy(c);
  cairo_surface_destroy(src);
}
static cairo_surface_t *layer(int w, int h) {
  cairo_surface_t *s =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 4 * w, 4 * h);
  c = cairo_create(s);
  cairo_scale(c, 4, 4);
  return s;
}
int main(void) {
  cairo_surface_t *base = layer(416, 608);
  box(0, 0, 416, 608, 0, LILAC, 1);
  for (int i = 0; i < 15; ++i)
    for (int j = 0; j < 15; ++j)
      box(12 + 28 * i, 88 + 27 * j, 1.2, 1.2, .6, 0x392691, .32);
  star(48, 46, 16, 0, INK);
  txt(74, 54, 23, INK, 1, "Star03 HUB");
  cairo_save(c);
  cairo_translate(c, 192, 299);
  cairo_rotate(c, -.42);
  cairo_scale(c, 3.7, 3.9);
  ink(1, 0xa38aed, 1.2);
  cairo_restore(c);
  tablet(207, 311, .885, -.34, .86, -1, 0, 0);
  txt(30, 530, 38, INK, 2, "Star 03 V2");
  save_layer(base, "tablet.bmp", 416, 608);
  cairo_surface_t *tool = layer(100, 224);
  cairo_translate(c, 20, 210);
  cairo_scale(c, .885, .885);
  pen(0, 0, .29, 0);
  save_layer(tool, "stylus.bmp", 100, 224);
}
