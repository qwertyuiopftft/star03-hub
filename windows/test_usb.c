// Windows-only, in-memory WinUSB failure cases. No tablet access.
#define WIN32_LEAN_AND_MEAN
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <windows.h>
#include <winusb.h>
static char usbError[96];
static int writes, failures, cancels, syncWrite, shortWrite;
static OVERLAPPED *pending;
static uint8_t *input;
static BOOL post_read(OVERLAPPED *op, uint8_t *data) {
  assert(!pending);
  pending = op;
  input = data;
  SetLastError(ERROR_IO_PENDING);
  return FALSE;
}
static BOOL write_report(OVERLAPPED *op, ULONG *n) {
  writes++;
  assert(pending);
  if (failures > 0) {
    --failures;
    SetLastError(ERROR_GEN_FAILURE);
    return FALSE;
  }
  uint8_t status[] = {1, 16, 1, 16, 1, 2, 67, 36, 4};
  memcpy(input, status, sizeof status);
  SetEvent(pending->hEvent);
  if (syncWrite) {
    *n = shortWrite ? 63 : 64;
    return TRUE;
  }
  SetEvent(op->hEvent);
  SetLastError(ERROR_IO_PENDING);
  return FALSE;
}
static BOOL complete(OVERLAPPED *op, ULONG *n) {
  if (op == pending)
    pending = NULL;
  *n = 64;
  return TRUE;
}
#define report(...) ((void)0)
#define Sleep(ms) ((void)0)
#define WinUsb_ReadPipe(u, i, b, n, c, op) post_read(op, b)
#define WinUsb_WritePipe(u, i, b, n, c, op) write_report(op, c)
#define WinUsb_ControlTransfer(u, r, b, n, c, op) write_report(op, c)
#define WinUsb_GetOverlappedResult(u, op, n, w) complete(op, n)
#define CancelIoEx(h, op) (++cancels)
#define WinUsb_ResetPipe(u, i) ((void)0)
#define WinUsb_FlushPipe(u, i) ((void)0)
static int exchange64(int, uint8_t *, uint8_t *);
#define STAR03_EXCHANGE exchange64
#include "protocol.h"
#include "transport.h"
int main(void) {
  for (int i = 0; i <= 3; i++) {
    failures = i;
    writes = cancels = 0;
    assert(probe_route() == (i < 3));
    assert(writes == (i < 3 ? i + 3 : 3) && cancels == i && !pending);
    assert(viaControl == (i >= 2));
    assert(!destructive);
  }
  assert(strstr(usbError, "error 31"));
  syncWrite = 1;
  assert(probe_route() && !pending);
  uint8_t reply[64] = {0};
  for (int cmd = 2; cmd <= 3; cmd++) {
    failures = 1;
    int count = writes;
    assert(transaction(cmd, NULL, 0, reply) < 0);
    assert(writes == count + 1 && !pending && destructive);
    assert(strstr(usbError, "OUT error 31"));
  }
  shortWrite = 1;
  assert(transaction(3, NULL, 0, reply) < 0 && !pending);
  assert(strstr(usbError, "63/64"));
  puts("PASS: STATUS retry limits, error 31, short output, no destructive "
       "retries");
}
