// Host dock interface. Render the same Cairo canvas as the floating window.
namespace docker {
enum Message : unsigned {
  Destroy = 2,
  Size = 5,
  PaintMsg = 15,
  CloseMsg = 16,
  KeyDown = 0x100,
  MouseMove = 0x200,
  LeftDown,
  LeftUp,
  LeftDouble,
  RightDown,
  RightUp,
  RightDouble,
  MiddleDown,
  MiddleUp,
  MiddleDouble,
  Wheel,
  CaptureChanged = 0x215
};
void *memory = nullptr;
int stride = 0, lines = 0;
void clearBuffer() {
  if (memory)
    SWELL_DeleteGfxContext(memory);
  memory = nullptr;
}
void paintView(HWND h) {
  Paint ps{};
  auto dc = BeginPaint(h, &ps);
  measure(h);
  if (dc && width < 16384 && height < 16384 && width * height < 33554432) {
    // A multiple of sixteen pixels avoids any line padding in the host bitmap.
    int pitch = (width + 15) & ~15;
    if (!memory || pitch != stride || height != lines) {
      clearBuffer();
      stride = pitch;
      lines = height;
      memory = SWELL_CreateMemContext(nullptr, stride, lines);
    }
    if (auto *data = memory ? SWELL_GetCtxFrameBuffer(memory) : nullptr) {
      auto *buf = cairo_image_surface_create_for_data(static_cast<unsigned char *>(data),
                                                      CAIRO_FORMAT_ARGB32, width, height, stride * 4);
      auto *ctx = cairo_create(buf);
      draw(nullptr, ctx, nullptr);
      cairo_destroy(ctx);
      cairo_surface_flush(buf);
      cairo_surface_destroy(buf);
      BitBlt(dc, 0, 0, width, height, memory, 0, 0, 0);
    }
  }
  EndPaint(h, &ps);
}
intptr_t procedure(HWND h, unsigned msg, uintptr_t wp, intptr_t lp) {
  if (h != view)
    return DefWindowProc(h, msg, wp, lp);
  auto *event = SWELL_GetOSEvent("GdkEvent");
  GdkModifierType state{};
  if (event)
    gdk_event_get_state(event, &state);
  Point pt{int(int16_t(lp)), int(int16_t(lp >> 16))};
  if (dialog && gtk_window_get_modal(GTK_WINDOW(dialog)) && msg >= LeftDown && msg <= Wheel) {
    gtk_window_present(GTK_WINDOW(dialog));
    return 0;
  }
  switch (msg) {
  case Destroy:
    if (GetCapture() == h)
      ReleaseCapture();
    view = nullptr;
    clearBuffer();
    endDrag();
    closeDialog();
    RefreshToolbar2(0, commandId);
    return 0;
  case 0x24: { // WM_GETMINMAXINFO, allow narrow side docks
    struct Limits {
      Point reserved, maximum, position, minTrack, maxTrack;
    };
    if (auto *limits = reinterpret_cast<Limits *>(lp))
      limits->minTrack = {270, 74};
    return 0;
  }
  case 0x111:
    if ((wp & 65535) == 2) {
      request = Close;
      return 0;
    }
    break;
  case CloseMsg:
    request = Close;
    return 0;
  case Size:
    measure(h);
    redraw();
    return 0;
  case PaintMsg:
    paintView(h);
    return 0;
  case LeftDown:
  case LeftDouble:
  case RightDown:
  case RightDouble:
  case MiddleDown:
  case MiddleDouble: {
    SetFocus(h);
    GdkEventButton e{};
    e.type = GDK_BUTTON_PRESS;
    e.state = state;
    e.x = pt.x;
    e.y = pt.y;
    e.button = (msg == LeftDown || msg == LeftDouble)     ? 1
               : (msg == RightDown || msg == RightDouble) ? 3
                                                          : 2;
    press(nullptr, &e, nullptr);
    if (drag != Idle && view == h)
      SetCapture(h);
    return 0;
  }
  case LeftUp:
  case RightUp:
  case MiddleUp:
    if (GetCapture() == h)
      ReleaseCapture();
    endDrag();
    return 0;
  case CaptureChanged:
    if (drag != Idle)
      endDrag();
    return 0;
  case MouseMove: {
    GdkEventMotion e{};
    e.state = state | (GetCapture() == h ? GDK_BUTTON1_MASK : 0);
    e.x = pt.x;
    e.y = pt.y;
    motion(nullptr, &e, nullptr);
    return 0;
  }
  case Wheel: {
    ScreenToClient(h, &pt);
    GdkEventScroll e{};
    e.state = state;
    e.x = pt.x;
    e.y = pt.y;
    e.direction = int16_t(wp >> 16) > 0 ? GDK_SCROLL_UP : GDK_SCROLL_DOWN;
    wheel(nullptr, &e, nullptr);
    return 0;
  }
  case KeyDown:
    if (event && event->type == GDK_KEY_PRESS && key(nullptr, &event->key, nullptr))
      return 1;
    break;
  }
  return DefWindowProc(h, msg, wp, lp);
}
void remove() {
  if (!view)
    return;
  endDrag();
  closeDialog();
  opt.save();
  auto h = view;
  if (GetCapture() == h)
    ReleaseCapture();
  DockWindowRemove(h);
  if (view == h)
    DestroyWindow(h);
  view = nullptr;
  clearBuffer();
  RefreshToolbar2(0, commandId);
}
bool add() {
  if (!view) {
    if (!load())
      return false;
    view = SWELL_CreateDialog(nullptr, nullptr, nullptr, procedure, 0);
    if (!view)
      return false;
    SetDlgItemText(view, 0, "Sower");
    DockWindowAddEx(view, "Sower", "SowerLinux", true);
    if (!view || DockIsChildOfDock(view, nullptr) < 0) {
      remove();
      return false;
    }
  }
  DockWindowActivate(view);
  measure(view);
  redraw();
  return true;
}
struct MessageHead {
  HWND hwnd;
  unsigned message;
  uintptr_t wp;
  intptr_t lp;
};
struct Keys {
  int (*translate)(MessageHead *, Keys *);
  bool local;
  void *user;
};
int translate(MessageHead *m, Keys *) {
  if (!view || !m || m->hwnd != view || m->message != KeyDown)
    return 0;
  if (dialog && gtk_window_get_modal(GTK_WINDOW(dialog)))
    return 1;
  auto *ev = SWELL_GetOSEvent("GdkEvent");
  if (ev && ev->type == GDK_KEY_PRESS && key(nullptr, &ev->key, nullptr))
    return 1;
  return 0;
}
Keys keys{translate, true, nullptr};
} // namespace docker
