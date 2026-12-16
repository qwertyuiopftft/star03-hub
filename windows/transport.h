// Only STATUS probes can switch routes. Never replay an erase or data write.
static int viaControl;
static unsigned commandNumber;
static int failedCommand, destructive;
static int transfer_error(const char *step, DWORD error) {
  snprintf(usbError, sizeof usbError, "%s error %lu  /  command %d", step,
           error, failedCommand);
  report("%s (request %u)\n", usbError, commandNumber);
  return -1;
}

static int finish_io(OVERLAPPED *op, ULONG *count, const char *step) {
  DWORD wait = WaitForSingleObject(op->hEvent, 16000);
  if (wait != WAIT_OBJECT_0) {
    CancelIoEx(handle, op);
    WinUsb_GetOverlappedResult(usb, op, count, TRUE);
    return transfer_error(step, ERROR_TIMEOUT);
  }
  if (!WinUsb_GetOverlappedResult(usb, op, count, FALSE))
    return transfer_error(step, GetLastError());
  return 0;
}

static int exchange64(int cmd, uint8_t *data, uint8_t *reply) {
  OVERLAPPED in = {0}, out = {0};
  BOOL reading = FALSE, started;
  ULONG n = 0, received = 0;
  int result = -1;
  failedCommand = cmd;
  commandNumber++;
  out.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
  if (!out.hEvent)
    return transfer_error("OUT event", GetLastError());
  if (cmd != 5) {
    in.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!in.hEvent) {
      transfer_error("IN event", GetLastError());
      goto done;
    }
    // Keep an IN request ready before handing the command to the controller.
    BOOL ready = WinUsb_ReadPipe(usb, 0x81, reply, 64, &received, &in);
    if (ready || GetLastError() != ERROR_IO_PENDING) {
      if (ready) {
        snprintf(usbError, sizeof usbError,
                 "Unexpected queued reply before command %d", cmd);
        report("%s\n", usbError);
      } else
        transfer_error("IN", GetLastError());
      goto done;
    }
    reading = TRUE;
  }
  if (cmd == 2)
    destructive = 1;
  if (viaControl) {
    // HID SET_REPORT(Output, ID 0) on interface zero, no report ID in data.
    WINUSB_SETUP_PACKET request = {0x21, 9, 0x0200, 0, 64};
    started = WinUsb_ControlTransfer(usb, request, data, 64, &n, &out);
  } else {
    started = WinUsb_WritePipe(usb, 1, data, 64, &n, &out);
  }
  if (!started) {
    DWORD error = GetLastError();
    const char *step = viaControl ? "SET_REPORT" : "OUT";
    if (error != ERROR_IO_PENDING) {
      transfer_error(step, error);
      goto done;
    }
    if (finish_io(&out, &n, step) < 0)
      goto done;
  }
  if (n != 64) {
    snprintf(usbError, sizeof usbError, "Short write (%lu/64) on command %d", n,
             cmd);
    report("%s\n", usbError);
    goto done;
  }
  if (cmd == 5) {
    result = 0;
    goto done;
  }
  int status = finish_io(&in, &received, "IN");
  reading = FALSE;
  if (status < 0)
    goto done;
  if (!received || received > 64) {
    transfer_error("IN length", ERROR_INVALID_DATA);
    goto done;
  }
  result = (int)received;
  usbError[0] = 0;
done:
  if (reading) {
    CancelIoEx(handle, &in);
    WinUsb_GetOverlappedResult(usb, &in, &received, TRUE);
  }
  if (in.hEvent)
    CloseHandle(in.hEvent);
  CloseHandle(out.hEvent);
  return result;
}

static int stable_status(void) {
  for (int i = 0; i < 3; i++) {
    uint8_t reply[64];
    int size = transaction(1, NULL, 0, reply);
    if (size != 2 || reply[0] != 1 || reply[1] != 2) {
      report("STATUS failed at probe %d (reply length %d)\n", i + 1, size);
      return 0;
    }
    report("STATUS %d/3 OK\n", i + 1);
    Sleep(80);
  }
  return 1;
}

static int probe_route(void) {
  for (int i = 0; i < 3; i++) {
    viaControl = (i == 2);
    report("Probing %s\n", viaControl ? "HID SET_REPORT" : "interrupt OUT");
    if (i) {
      WinUsb_ResetPipe(usb, 1);
      WinUsb_ResetPipe(usb, 0x81);
      Sleep(600);
      WinUsb_FlushPipe(usb, 0x81);
    }
    if (stable_status())
      return 1;
  }
  return 0;
}
