#include <math.h>
#define BG RGB(20, 19, 26)
#define FG RGB(249, 248, 253)
#define DIM RGB(188, 186, 200)
#define ACC RGB(214, 255, 88)
#define LAV RGB(192, 173, 255)
#define RULE RGB(57, 55, 67)
#define WARN RGB(255, 184, 124)
static void box(HDC c, int x, int y, int w, int h, COLORREF color, int radius) {
  HBRUSH b = CreateSolidBrush(color);
  HGDIOBJ old = SelectObject(c, b),
          pen = SelectObject(c, GetStockObject(NULL_PEN));
  RoundRect(c, x, y, x + w + 1, y + h + 1, radius * 2, radius * 2);
  SelectObject(c, old);
  SelectObject(c, pen);
  DeleteObject(b);
}
// Render glyphs at triple size and average coverage, including on systems
// where GDI font smoothing is disabled. Each label sits on a flat fill.
static void label(HDC c, int x, int y, int sz, int weight, COLORREF ink,
                  const char *s) {
  enum { scale = 3 };
  HDC dc = CreateCompatibleDC(c);
  HFONT f = CreateFontA(-sz * scale, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
                        0, 0, NONANTIALIASED_QUALITY, 0, "Segoe UI");
  HGDIOBJ old = SelectObject(dc, f);
  SIZEL size = {0};
  int len = (int)strlen(s);
  GetTextExtentPoint32A(dc, s, len, &size);
  int w = (size.cx + scale - 1) / scale, h = (size.cy + scale - 1) / scale;
  BITMAPINFO bi = {0};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = w * scale;
  bi.bmiHeader.biHeight = -h * scale;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  uint32_t *pixels = NULL;
  HBITMAP bmp =
      CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
  if (bmp) {
    HGDIOBJ prev = SelectObject(dc, bmp);
    COLORREF bg = GetPixel(c, x, y);
    SetTextColor(dc, ink);
    SetBkColor(dc, bg);
    RECT r = {0, 0, w * scale, h * scale};
    ExtTextOutA(dc, 0, 0, ETO_OPAQUE, &r, s, len, NULL);
    GdiFlush();
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++) {
        unsigned red = 4, green = 4, blue = 4;
        for (int row = 0; row < scale; row++)
          for (int col = 0; col < scale; col++) {
            uint32_t v =
                pixels[(j * scale + row) * w * scale + i * scale + col];
            red += (v >> 16) & 255;
            green += (v >> 8) & 255;
            blue += v & 255;
          }
        pixels[j * w + i] = (red / 9 << 16) | (green / 9 << 8) | (blue / 9);
      }
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    SetDIBitsToDevice(c, x, y, w, h, 0, 0, 0, h, pixels, &bi, DIB_RGB_COLORS);
    SelectObject(dc, prev);
    DeleteObject(bmp);
  }
  SelectObject(dc, old);
  DeleteObject(f);
  DeleteDC(dc);
}
// Sample the edges of a continuous rounded track at subpixel positions.
static void meter(HDC c, int x, int y, double value) {
  enum { width = 448, height = 10 };
  uint32_t pixels[height][width];
  for (int j = 0; j < height; j++) {
    double dy = j + 0.5 - height / 2.;
    double edge = height / 2. - sqrt(25. - dy * dy);
    for (int i = 0; i < width; i++) {
      double cover = fmin(1., fmax(0., fmin(i + 1. - edge, width - i - edge)));
      double fill = fmin(1., fmax(0., width * value / 100. - i));
      double rest = cover * (1. - fill), active = cover * fill,
             base = 1. - cover;
      unsigned r = 20 * base + 57 * rest + 214 * active;
      unsigned g = 19 * base + 55 * rest + 255 * active;
      unsigned b = 26 * base + 67 * rest + 88 * active;
      pixels[j][i] = (r << 16) | (g << 8) | b;
    }
  }
  BITMAPINFO bi = {0};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = width;
  bi.bmiHeader.biHeight = -height;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  SetDIBitsToDevice(c, x, y, width, height, 0, 0, 0, height, pixels, &bi,
                    DIB_RGB_COLORS);
}
static void caption(HDC c) {
  if (hover == 7)
    box(c, 849, 7, 40, 34, RULE, 7);
  if (hover == 8)
    box(c, 891, 7, 43, 34, RGB(159, 52, 73), 7);
  box(c, 863, 24, 12, 2, hover == 7 ? FG : DIM, 0);
  for (int i = 0; i < 12; i++) {
    box(c, 906 + i, 18 + i, 2, 2, hover == 8 ? FG : DIM, 0);
    box(c, 917 - i, 18 + i, 2, 2, hover == 8 ? FG : DIM, 0);
  }
}
static void draw(HDC c) {
  char s[128];
  SetBkMode(c, TRANSPARENT);
  box(c, 416, 0, W - 416, H, BG, 0);
  BITMAPINFO bi = {0};
  bi.bmiHeader.biSize = 40;
  bi.bmiHeader.biWidth = 416;
  bi.bmiHeader.biHeight = -608;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 24;
  SetDIBitsToDevice(c, 0, 0, 416, 608, 0, 0, 0, 608, art_raw, &bi,
                    DIB_RGB_COLORS);
  caption(c);
  const int x = 456, w = 448;
  if (state == READY) {
    label(c, x, 30, 32, 700, FG, "Choose firmware");
    label(c, x, 84, 16, 500, DIM, "XP-Pen Star 03 V2    /    UG901_BPU1006_V11");
    box(c, x, 115, w, 1, RULE, 0);
    for (int i = 0; i < (int)NIMAGES; i++) {
      int y = ROW_TOP + i * ROW_HEIGHT, sel = slot == i;
      COLORREF fill = sel ? RGB(47, 43, 63) : hover == i ? RGB(35, 33, 45) : BG;
      box(c, x - 9, y, w + 18, ROW_HEIGHT - 6, fill, 9);
      box(c, x + 6, y + 30, 20, 20, sel ? LAV : DIM, 10);
      box(c, x + 8, y + 32, 16, 16, fill, 8);
      if (sel)
        box(c, x + 11, y + 35, 10, 10, LAV, 5);
      label(c, x + 42, y + 14, 20, 700, sel ? LAV : FG, profiles[i].name);
      label(c, x + 42, y + 43, 15, 400, DIM, desc[i]);
      snprintf(s, sizeof s, "0x%04X", profiles[i].crc);
      label(c, x + 368, y + 30, 15, 500, DIM, s);
    }
    box(c, x, 318, w, 1, RULE, 0);
    label(c, x, 344, 18, 600, FG, "Before you start");
    label(c, x, 378, 15, 400, DIM, "Connect one tablet. Use WinUSB only on the");
    label(c, x, 401, 15, 400, DIM, "bootloader interface 28BD:1227 MI_00.");
    label(c, x, 444, 16, 600, FG,
          "Close tablet drivers and lift the pen at least 5 cm.");
    label(c, x, 469, 15, 400, DIM,
          "The check restarts your tablet in bootloader mode.");
  } else {
    const char *title = state == CHECK    ? "Checking tablet"
                        : state == REVIEW ? "Ready to install"
                        : state == WRITE  ? "Installing firmware"
                        : state == DONE   ? "All done"
                        : state == LINK   ? "Waiting for USB"
                                          : "Update stopped";
    label(c, x, 34, 34, 700, FG, title);
    snprintf(s, sizeof s, "%s    /    Image CRC 0x%04X", selected()->name,
             selected()->crc);
    label(c, x, 96, 17, 600, LAV, s);
    box(c, x, 139, w, 1, RULE, 0);
    if (state == WRITE || state == DONE) {
      int p = state == DONE ? 100 : pct;
      snprintf(s, sizeof s, "%d%%", p);
      label(c, x, 161, 86, 700, ACC, s);
      meter(c, x, 301, state == DONE ? 100 : shown);
      label(c, x, 376, 19, 600, FG,
            state == DONE ? "CRC verified. Tablet reconnected."
            : pct < 2     ? "Preparing flash memory"
            : pct < 97    ? "Writing firmware"
            : pct < 99    ? "Verifying the device CRC"
                          : "Waiting for USB");
      label(c, x, 414, 16, 400, DIM,
            state == DONE ? "Restart your driver and test the pen."
                          : "Leave the pen aside and keep USB connected.");
    } else if (state == REVIEW) {
      label(c, x, 175, 17, 500, DIM, "Verified chip ID");
      label(c, x + 266, 175, 18, 600, ACC, "0x26A02053");
      label(c, x, 227, 17, 500, DIM, "Current CRC");
      snprintf(s, sizeof s, "0x%04X", oldcrc);
      label(c, x + 266, 227, 18, 600, FG, s);
      label(c, x, 279, 17, 500, DIM, "Interface");
      label(c, x + 266, 279, 18, 600, FG, "WinUSB");
      box(c, x, 333, w, 1, RULE, 0);
      label(c, x, 363, 17, 600, WARN,
            "This will replace your current firmware.");
      label(c, x, 402, 15, 400, DIM,
            "Keep USB connected and leave the pen aside.");
      label(c, x, 427, 15, 400, DIM,
            "Closing now leaves the tablet in DFU mode.");
    } else {
      label(c, x, 203, 17, 600, state == ERR ? WARN : FG,
            state == CHECK  ? "Opening the bootloader and verifying the chip."
            : state == LINK ? "CRC matched. The tablet has not reconnected."
                            : errorText);
      label(c, x, 250, 16, 400, DIM,
            state == CHECK ? "The tablet will restart. Keep the pen away."
            : state == ERR ? "Copy the log below for troubleshooting."
                           : "Keep USB connected. Check the tablet driver.");
      if (state == ERR)
        label(c, x, 352, 16, 600, destructive ? WARN : LAV,
              destructive ? "Erase requested. Keep USB connected for recovery."
                          : "No erase sent.");
      if (state == ERR && usbError[0])
        label(c, x, 297, 16, 600, WARN, usbError);
    }
  }
  int busy = state == CHECK || state == WRITE;
  box(c, x, 515, w, 51, busy ? RULE : hover == 4 ? RGB(232, 255, 156) : ACC, 8);
  const char *action = state == READY    ? "Check tablet"
                       : state == REVIEW ? "Install firmware"
                       : busy            ? "Please wait"
                                         : "Close";
  label(c,
        x + (state == READY    ? 156
             : state == REVIEW ? 148
             : busy            ? 171
                               : 202),
        529, 18, 700, busy ? DIM : BG, action);
  if (state == READY || state == REVIEW) {
    box(c, x + 286, 540, 18, 2, BG, 0);
    for (int j = 0; j < 8; j++) {
      box(c, x + 295 + j, 533 + j, 2, 2, BG, 0);
      box(c, x + 295 + j, 547 - j, 2, 2, BG, 0);
    }
  }
  if (state == DONE || state == LINK || state == ERR || state == REVIEW)
    label(c, x + 361, 576, 15, 600, hover == 9 ? FG : LAV,
          copied ? "Copied" : "Copy log");
  label(c, x, 578, 13, 400, DIM, "WinUSB beta    /    DFU interface MI_00");
}
