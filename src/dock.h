#pragma once
// Linux ABI definitions adapted from the Cockos SWELL API. See NOTICE.md.
// Native REAPER Linux window callbacks and drawing surface. All functions are
// resolved through the host's own SWELL table, never a second event loop.
namespace docker {
struct Rect {
  int left, top, right, bottom;
};
struct Point {
  int x, y;
};
struct Paint {
  void *dc;
  int erase;
  Rect rect;
};
using Handler = intptr_t (*)(HWND, unsigned, uintptr_t, intptr_t);
HWND (*SWELL_CreateDialog)(void *, const char *, HWND, Handler, intptr_t);
void (*DestroyWindow)(HWND);
int (*SetDlgItemText)(HWND, int, const char *);
intptr_t (*DefWindowProc)(HWND, unsigned, uintptr_t, intptr_t);
void (*GetClientRect)(HWND, Rect *);
void (*ScreenToClient)(HWND, Point *);
void (*SetFocus)(HWND);
HWND (*SetCapture)(HWND);
HWND (*GetCapture)();
void (*ReleaseCapture)();
int (*InvalidateRect)(HWND, const Rect *, int);
void *(*BeginPaint)(HWND, Paint *);
int (*EndPaint)(HWND, Paint *);
void *(*SWELL_CreateMemContext)(void *, int, int);
void *(*SWELL_GetCtxFrameBuffer)(void *);
void (*SWELL_DeleteGfxContext)(void *);
void (*BitBlt)(void *, int, int, int, int, void *, int, int, int);
GdkEvent *(*SWELL_GetOSEvent)(const char *);
bool load() {
#define BIND(x)                                                                                          \
  if (!(x = reinterpret_cast<decltype(x)>(swell(#x))))                                                   \
    return false;
  if (!swell)
    return false;
  BIND(SWELL_CreateDialog)
  BIND(DestroyWindow) BIND(SetDlgItemText) BIND(DefWindowProc) BIND(GetClientRect) BIND(ScreenToClient)
      BIND(SetFocus) BIND(SetCapture) BIND(GetCapture) BIND(ReleaseCapture) BIND(InvalidateRect)
          BIND(BeginPaint) BIND(EndPaint) BIND(SWELL_CreateMemContext) BIND(SWELL_GetCtxFrameBuffer)
              BIND(SWELL_DeleteGfxContext) BIND(BitBlt) BIND(SWELL_GetOSEvent)
#undef BIND
                  return true;
}
HWND view = nullptr;
int width = 0, height = 0;
bool preferred = false;
int command = 0;
Action action{};
enum Request { None, Close, Float, Dock };
Request request = None;
void remove();
bool add();
void measure(HWND h) {
  Rect r{};
  GetClientRect(h, &r);
  width = max(1, r.right - r.left);
  height = max(1, r.bottom - r.top);
}
} // namespace docker
