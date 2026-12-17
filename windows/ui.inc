#include "paint.h"
enum {
  ACTION = 4,
  MINI = 7,
  EXIT_APP = 8,
  COPY = 9,
  PAD = 10,
  REPLAY = 11,
  HELP = 12,
  RESTORE_LINK = 13,
  CONTROLS
};
enum { FRAME_TICK = 1, USB_REFRESH, COPY_TIMEOUT };
static double hot[CONTROLS], pick, phase;
static int linkMode = -1, checkStep, help, animate = 1;
static ULONGLONG lastTick;
#include "scene.h"

static int busy(void) { return state == CHECK || state == WRITE; }
static void repaint(void) {
  if (!win)
    return;
  // A burst of progress messages must not keep deferring the next tick.
  if (!lastTick) {
    lastTick = GetTickCount64();
    SetTimer(win, FRAME_TICK, 16, NULL);
  }
  InvalidateRect(win, NULL, FALSE);
}
static void restart_ink(void) {
  points = 0;
  replay = animate ? 0 : 1;
  repaint();
}
static double chase(double now, double goal, double rate) {
  double d = goal - now;
  return fabs(d) <= rate ? goal : now + (d < 0 ? -rate : rate);
}
static void tick(void) {
  ULONGLONG now = GetTickCount64();
  double dt = fmin((now - lastTick) / 1000., .08);
  lastTick = now;
  int more = busy() && animate;
  if (animate)
    phase = fmod(phase + dt * 5, TAU);
  for (int i = 0; i < CONTROLS; i++) {
    double target = hover == i;
    hot[i] = chase(hot[i], target, animate ? dt * 8 : 1);
    more |= hot[i] != target;
  }
  pick = chase(pick, slot, animate ? dt * 6.5 : 1);
  if (state == READY)
    replay = unit(replay + dt / (slot ? .78 : 1.18));
  if (state == WRITE) {
    shown = animate ? shown + (pct - shown) * fmin(1., dt * 16) : pct;
    if (fabs(shown - pct) < .05)
      shown = pct;
  }
  more |= pick != slot || (state == READY && replay < 1.) ||
          (state == WRITE && shown != pct);
  if (!more) {
    KillTimer(win, FRAME_TICK);
    lastTick = 0;
  }
  if (!IsIconic(win))
    InvalidateRect(win, NULL, FALSE);
}
static void checkmark(int x, int y, Color k) {
  line(x - 4.7, y, x - 1.3, y + 3.4, 2, k);
  line(x - 1.3, y + 3.4, x + 5.2, y - 3.8, 2, k);
}
static void fitted(int x, int y, int maxw, int sz, int weight, Color k,
                   const char *s) {
  char text[160];
  snprintf(text, sizeof text, "%s", s ? s : "");
  while (sz > 13 && glyphs(text, sz, weight)->w > maxw)
    sz--;
  if (glyphs(text, sz, weight)->w <= maxw) {
    label(x, y, sz, weight, k, text);
    return;
  }
  size_t n = strlen(text);
  while (n > 3) {
    char cut[160];
    snprintf(cut, sizeof cut, "%.*s...", (int)(n - 1), text);
    if (glyphs(cut, sz, weight)->w <= maxw) {
      label(x, y, sz, weight, k, cut);
      return;
    }
    n--;
  }
  label(x, y, sz, weight, k, text);
}
static void caption(void) {
  box(849, 7, 40, 34, tint(BG, RULE, hot[MINI]), 6);
  box(891, 7, 43, 34, tint(BG, 0xb73350, hot[EXIT_APP]), 6);
  line(863, 24, 875, 24, 1.6, DIM);
  Color cross = busy() ? 0x666371 : FG;
  line(906, 18, 918, 30, 1.7, cross);
  line(906, 30, 918, 18, 1.7, cross);
}
static void steps(void) {
  const char *names[] = {"Profile", "Check", "Install"};
  int selected = state == READY                      ? 0
                 : state == CHECK || state == REVIEW ? 1
                 : state == ERR && !destructive      ? 1
                                                     : 2;
  for (int i = 0; i < 3; i++) {
    int x = 465 + 115 * i, done = i < selected || state == DONE;
    Color k = done ? ACC : i == selected ? LAV : DIM;
    if (done)
      checkmark(x, 31, k);
    else {
      circle(x, 31, 9.5, i == selected ? LAV : RULE);
      centered(x, 22, 14, 700, i == selected ? INK : FG,
               i == 0   ? "1"
               : i == 1 ? "2"
                        : "3");
    }
    label(x + 16, 21, 16, 700, k, names[i]);
    if (i < 2)
      line(x + 73, 31, x + 93, 31, 1.4, RULE);
  }
}
static void restore_card(void) {
  box(456, 130, 448, 160, RULE, 9);
  box(457, 131, 446, 158, 0x23222c, 8);
  label(476, 146, 15, 700, LAV, "Selected HEX backup");
  fitted(476, 169, 408, 20, 700, FG, restoreName);
  char crc[32];
  snprintf(crc, sizeof crc, "CRC 0x%04X", restoreImage.crc);
  label(476, 199, 18, 700, ACC, crc);
  label(476, 231, 16, 400, DIM,
        "Connect the tablet in normal mode.");
  label(476, 254, 16, 400, DIM,
        "Use only a backup from this tablet.");
}
static void choices(void) {
  label(456, 69, 35, 700, FG,
        restoreSelected ? "Restore from backup" : "Choose firmware");
  if (restoreSelected)
    restore_card();
  else
  for (int i = 0; i < 2; i++) {
    int y = ROW_TOP + i * ROW_HEIGHT;
    double weight = smooth(i ? pick : 1 - pick);
    Color fill = tint(tint(BG, 0x23222c, hot[i]),
                      tint(0x302b41, 0x3a3451, hot[i]), weight);
    if (pressed == i)
      fill = tint(fill, LAV, .13);
    Color edge = tint(tint(RULE, 0x777386, hot[i]), LAV, weight);
    box(456, y, 448, 76, edge, 9);
    box(457, y + 1, 446, 74, fill, 8);
    circle(483, y + 38, 10.5, tint(DIM, LAV, weight));
    circle(483, y + 38, 8.8, tint(fill, LAV, weight));
    if (weight > 0)
      checkmark(483, y + 38, tint(tint(fill, LAV, weight), INK, weight));
    label(508, y + 11, 22, 700, tint(FG, LAV, weight), profiles[i].name);
    label(508, y + 40, 17, 400, DIM, desc[i]);
    char code[16];
    snprintf(code, sizeof code, "0x%04X", profiles[i].crc);
    label(825, y + 27, 16, 400, DIM, code);
  }
  box(456, 318, 448, 1, RULE, 0);
  if (help) {
    label(456, 338, 21, 700, FG, "WinUSB setup");
    label(456, 373, 17, 400, DIM,
          "In Zadig, choose Options > List All Devices.");
    label(456, 400, 17, 400, DIM,
          "Select the bootloader with USB ID 28BD 1227,");
    label(456, 427, 17, 400, DIM, "interface 0 (MI_00). Choose WinUSB.");
    label(456, 458, 17, 700, WARN,
          "Leave 28BD 0907 and other interfaces alone.");
  } else {
    label(456, 338, 21, 700, FG, "Before you start");
    label(456, 373, 18, 400, DIM,
          "Close tablet drivers and move the pen 5 cm away.");
    label(456, 400, 18, 400, DIM,
          "Checking restarts the tablet in bootloader mode.");
    const char *hint =
        linkMode == 3 ? "Disconnect extra tablets to continue."
        : linkMode == 0 || linkMode == -1
            ? "Connect one Star 03 V2 or M708 V2."
        : linkMode == 2 ? "Reconnect in normal pen mode."
            : "WinUSB is required on 28BD:1227 MI_00.";
    label(456, 440, 17, 700,
          linkMode == 3 || (linkMode == 2) ? WARN : FG,
          hint);
    label(456, 465, 16, 400, DIM, "Supported revision   /   UG901_BPU1006_V11");
  }
}
static void task(int y, const char *text, int mode) {
  Color k = mode < 0 ? ACC : mode == 0 ? LAV : RULE;
  if (mode < 0) {
    circle(469, y, 10, k);
    checkmark(469, y, INK);
  } else if (mode == 0)
    arc(469, y, 9, phase, TAU * .73, 2.4, k);
  else {
    circle(469, y, 9, k);
    circle(469, y, 7, BG);
  }
  label(497, y - 12, 19, mode == 0 ? 700 : 400, mode == 0 ? FG : DIM, text);
}
static void details(void) {
  char text[128];
  const char *heading = state == CHECK && backupProgress >= 0
                            ? "Saving a backup"
                        : state == CHECK
                            ? "Checking tablet"
                        : state == REVIEW
                            ? (restoreSelected ? "Ready to restore"
                                               : "Ready to install")
                        : state == WRITE
                            ? (restoreSelected ? "Restoring backup"
                                               : "Installing firmware")
                        : state == DONE
                            ? (restoreSelected ? "Backup restored"
                                               : "Firmware installed")
                        : state == LINK ? "Waiting for USB"
                        : restoreSelected ? "Restore stopped"
                                          : "Update stopped";
  label(456, 69, 35, 700, FG, heading);
  if (restoreSelected) {
    snprintf(text, sizeof text, "%s  /  CRC 0x%04X", restoreName,
             selected()->crc);
    fitted(456, 121, 448, 18, 700, LAV, text);
  } else {
    snprintf(text, sizeof text, "%s    /    CRC 0x%04X", selected()->name,
             selected()->crc);
    label(456, 121, 18, 700, LAV, text);
  }
  box(456, 161, 448, 1, RULE, 0);
  if (state == CHECK && backupProgress >= 0) {
    snprintf(text, sizeof text, "%d%%", 100 * backupProgress / SIZE);
    label(454, 178, 60, 700, ACC, text);
    box(456, 266, 448, 8, RULE, 4);
    int edge = 448 * backupProgress / SIZE;
    if (edge)
      box(456, 266, edge, 8, ACC, edge < 8 ? edge / 2 : 4);
    label(456, 310, 19, 700, FG, "Reading the current firmware");
    label(456, 348, 17, 400, DIM,
          "Keep USB connected until the check finishes.");
    label(456, 376, 17, 400, DIM, "D265 uses fast copy. Other images use a full read.");
    label(456, 426, 17, 700, LAV, "Documents / Star03 Backups");
  } else if (state == CHECK) {
    const char *names[] = {"Open the bootloader", "Verify the chip",
                           "Read the current firmware CRC",
                           "Reconnect for installation"};
    for (int i = 0; i < 4; i++)
      task(207 + 51 * i, names[i], i - checkStep);
    label(456, 434, 18, 400, DIM,
          "Keep USB connected while the tablet restarts.");
  } else if (state == REVIEW) {
    const char *names[] = {"Chip ID", "Current CRC", "Interface"};
    snprintf(text, sizeof text, "0x%04X", oldcrc);
    for (int i = 0; i < 3; i++) {
      label(456, 190 + 49 * i, 18, 400, DIM, names[i]);
      label(676, 190 + 49 * i, 18, 700, FG,
            i == 0   ? "0x26A02053"
            : i == 1 ? text
                     : "WinUSB");
      checkmark(888, 202 + 49 * i, ACC);
    }
    if (backupState == 2)
      label(456, 321, 16, 700, ACC, "HEX saved in Documents / Star03 Backups");
    box(456, 348, 448, 1, RULE, 0);
    label(456, 367, 19, 700, WARN,
          oldcrc == selected()->crc
              ? (restoreSelected ? "This backup is already installed."
                                 : "This version is already installed.")
              : "This will replace your current firmware.");
    label(456, 404, 18, 400, DIM, "Keep USB connected and the pen away.");
    label(456, 431, 18, 400, DIM,
          "Closing now leaves the tablet in bootloader mode.");
  } else if (state == WRITE || state == DONE) {
    int done = state == DONE;
    snprintf(text, sizeof text, "%d%%", done ? 100 : pct);
    label(454, 172, 71, 700, ACC, text);
    box(456, 272, 448, 8, RULE, 4);
    int edge = (int)(448 * (done ? 1 : unit(shown / 100.)));
    if (edge >= 1)
      box(456, 272, edge, 8, ACC, edge < 8 ? edge / 2 : 4);
    int stage = done ? 3 : pct < 97 ? 0 : pct < 99 ? 1 : 2;
    task(324, pct < 2 && !done ? "Prepare flash memory" : "Write firmware",
         0 - stage);
    task(368, "Verify CRC", 1 - stage);
    task(412, "Reconnect tablet", 2 - stage);
    label(456, 459, 18, 400, DIM,
          done ? "Restart your driver and test the pen."
               : "Keep USB connected and the pen away.");
  } else {
    label(456, 201, 18, 700, state == ERR ? WARN : FG,
          state == ERR ? errorText : "CRC matched. Waiting for the tablet.");
    if (state == ERR && *usbError) {
      int sz = 17;
      while (sz > 12 && glyphs(usbError, sz, 400)->w > 448)
        sz--;
      label(456, 246, sz, 400, WARN, usbError);
    }
    label(456, 298, 18, 400, DIM,
          state == ERR ? "Copy the log for troubleshooting."
                       : "Check the tablet driver and USB cable.");
    if (state == ERR)
      label(456, 358, 17, 700, destructive ? WARN : LAV,
            destructive ? "Erase requested. Keep USB connected for recovery."
                        : "No erase sent.");
  }
}
static void draw(void) {
  scene();
  box(416, 0, W - 416, H, BG, 0);
  caption();
  steps();
  if (state == READY)
    choices();
  else
    details();
  int waiting =
      state == READY &&
      (linkMode == 0 || linkMode == 3 || linkMode == -1 ||
       (linkMode == 2));
  int saving = state == CHECK && backupProgress >= 0;
  int off = (busy() && !saving) || waiting;
  Color fill = off                 ? RULE
               : pressed == ACTION ? 0xb2d946
                                   : tint(ACC, 0xe8ff9c, hot[ACTION]);
  box(456, 515, 448, 51, fill, 8);
  const char *action =
      saving   ? (cancelBackup ? "Cancelling..." : "Cancel backup")
      : waiting
          ? (linkMode == 2 ? "Normal mode required"
                                              : "Waiting for one tablet")
      : state == READY
          ? (restoreSelected ? "Restore backup" : "Check tablet")
      : state == REVIEW
          ? (restoreSelected
                 ? "Restore backup"
                 : (oldcrc == selected()->crc ? "Reinstall firmware"
                                              : "Install firmware"))
      : state == CHECK
          ? (restoreSelected ? "Checking backup" : "Checking tablet")
      : state == WRITE
          ? (restoreSelected ? "Restoring backup" : "Installing firmware")
          : "Close";
  int arrow = !off && (state == READY || state == REVIEW);
  int width = glyphs(action, 20, 700)->w;
  int x = 680 - (width + (arrow ? 32 : 0)) / 2;
  label(x, 528, 20, 700, off ? DIM : INK, action);
  if (arrow) {
    int end = x + width + 31;
    line(end - 15, 540, end, 540, 2, INK);
    line(end - 6, 534, end, 540, 2, INK);
    line(end - 6, 546, end, 540, 2, INK);
  }
  if (state == READY) {
    label(456, 575, 16, 700, tint(LAV, FG, hot[HELP]),
          help ? "Back to instructions" : "WinUSB setup");
    const char *link = restoreSelected ? "Choose firmware" : "Restore backup...";
    int lw = glyphs(link, 16, 700)->w;
    label(904 - lw, 575, 16, 700, tint(LAV, FG, hot[RESTORE_LINK]), link);
  } else if (!busy())
    label(810, 575, 16, 700, tint(LAV, FG, hot[COPY]),
          copied ? "Copied" : "Copy log");
}
