#include "midi.h"
#include <gtk/gtk.h>
#include <functional>
#include <cstring>
#include <array>
#define EXPORT extern "C" __attribute__((visibility("default")))

Host *host;
int commandId;
Action action;
void *(*swell)(const char *) = nullptr;
EXPORT int SWELL_dllMain(void *, unsigned mode, void *func) {
  if (mode == 1)
    swell = reinterpret_cast<decltype(swell)>(func);
  return 1;
}
#include "dock.h"
GtkWidget *window = nullptr, *area = nullptr, *dialog = nullptr, *popup = nullptr;
int playCol = -1, hoverRow = -1, hoverCol = -1, hot = -1;
const int top = 30, left = 184, rh = 30, sb = 12;
int W, H, cw, visible, shown, bottom, ph;
double scale() {
  if (docker::view)
    return min(opt.zoom * .01, max(.55, min(docker::width / 490., docker::height / 72.)));
  return opt.zoom * .01;
}
const char *parameters[] = {"velocity", "offset", "length"};
const int toolsX[] = {184, 208, 244, 268, 289, 312, 343, 366, 389, 411, 437, 463, 489};
const char *hints[] = {"Main menu",
                       "Previous bar  [←]",
                       "Bar • wheel or drag vertically",
                       "Next bar  [→]",
                       "Bars per view / triplets",
                       "Follow playback",
                       "Resolution • wheel or drag vertically",
                       "Extend preceding MIDI item / insert new",
                       "Show note controls",
                       "MIDI processor",
                       "Options",
                       "Themes",
                       "Dock / undock Sower"};
void redraw() {
  if (docker::view)
    docker::InvalidateRect(docker::view, nullptr, 0);
  else if (area)
    gtk_widget_queue_draw(area);
}
void layout() {
  W = std::round((docker::view ? docker::width : gtk_widget_get_allocated_width(area)) / scale());
  H = std::round((docker::view ? docker::height : gtk_widget_get_allocated_height(area)) / scale());
  ph = opt.panel ? min(90, max(60, H - top - sb - rh)) : 0;
  if (docker::view)
    ph = min(ph, max(0, H - top - sb - rh));
  if (ph < 40)
    ph = 0;
  bottom = max(top, H - sb - ph);
  visible = max(1, (bottom - top) / rh);
  cw = clamp((W - left - sb) / max(1, columns), 15, docker::view ? 160 : 64);
  shown = max(1, (W - left - sb) / cw);
  scrollX = clamp(scrollX, 0, max(0, columns - shown));
  scrollY = clamp(scrollY, 0, max(0, (int)rows.size() - visible));
}
int toolAt(double x) {
  for (int i = 0; i < 13; i++)
    if (x < toolsX[i])
      return i;
  return -1;
}
int rowAt(double y) {
  return y >= top && y < bottom ? scrollY + (int(y) - top) / rh : -1;
}
int colAt(double x) {
  return x >= left && x < W - sb ? scrollX + (int(x) - left) / cw : -1;
}
cairo_t *cr;
void color(int c, double a = 1) {
  cairo_set_source_rgba(cr, (c >> 16 & 255) / 255., (c >> 8 & 255) / 255., (c & 255) / 255., a);
}
void rect(double x, double y, double w, double h, int c) {
  color(c);
  cairo_rectangle(cr, x, y, w, h);
  cairo_fill(cr);
}
void roundBox(double x, double y, double w, double h, double r, int c) {
  r = min(r, min(w, h) * .5);
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -M_PI_2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI_2);
  cairo_arc(cr, x + r, y + h - r, r, M_PI_2, M_PI);
  cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI_2);
  cairo_close_path(cr);
  color(c);
  cairo_fill(cr);
}
void fill(double x, double y, double w, double h, std::initializer_list<std::pair<double, int>> stops,
          bool horizontal = false) {
  auto *p = cairo_pattern_create_linear(x, y, x + (horizontal ? w : 0), y + (horizontal ? 0 : h));
  for (auto [t, c] : stops)
    cairo_pattern_add_color_stop_rgb(p, t, (c >> 16 & 255) / 255., (c >> 8 & 255) / 255.,
                                     (c & 255) / 255.);
  cairo_set_source(cr, p);
  cairo_rectangle(cr, x, y, w, h);
  cairo_fill(cr);
  cairo_pattern_destroy(p);
}
void dot(double x, double y, double r, int c) {
  color(c);
  cairo_arc(cr, x, y, r, 0, 2 * M_PI);
  cairo_fill(cr);
}
void triangle(double x, double y, double sz, int dir, int c) {
  cairo_save(cr);
  cairo_translate(cr, x, y);
  cairo_rotate(cr, dir * M_PI_2);
  color(c);
  cairo_move_to(cr, sz * .65, 0);
  cairo_line_to(cr, -sz * .5, -sz * .82);
  cairo_line_to(cr, -sz * .5, sz * .82);
  cairo_close_path(cr);
  cairo_fill(cr);
  cairo_restore(cr);
}
void text(double x, double y, int w, const string &s, int size = 12, int col = 0xebe0c9, int align = 0,
          bool bold = true) {
  PangoLayout *l = pango_cairo_create_layout(cr);
  auto *f = pango_font_description_from_string(bold ? "DejaVu Sans Bold" : "DejaVu Sans");
  pango_font_description_set_absolute_size(f, size * PANGO_SCALE);
  pango_layout_set_font_description(l, f);
  pango_font_description_free(f);
  pango_layout_set_text(l, s.c_str(), -1);
  pango_layout_set_width(l, w * PANGO_SCALE);
  pango_layout_set_single_paragraph_mode(l, true);
  pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
  pango_layout_set_alignment(l, (PangoAlignment)align);
  int ht;
  pango_layout_get_pixel_size(l, nullptr, &ht);
  color(col);
  cairo_move_to(cr, x, std::round(y - ht * .5));
  pango_cairo_show_layout(cr, l);
  g_object_unref(l);
}
bool beat(int c);
#include "themes.h"
void toolbar() {
  fill(
      0, 0, W, top,
      {{0, 0xb19a77}, {.08, 0x59492f}, {.32, 0x333927}, {.65, 0x303727}, {.94, 0x473821}, {1, 0x251e18}});
  rect(left - 2, 1, 2, top - 2, 0x786647);
  rect(left, 0, 1, top, 0x312719);
  int ink = 0xd9c8a6;
  for (int i = 0; i <= 10; i++)
    if (i == hot || (i == 5 && opt.follow) || (i == 8 && opt.panel) ||
        (i == 4 && (opt.triplet || opt.bars != 1))) {
      int x = i ? toolsX[i - 1] : 0;
      roundBox(x + 1, 2, toolsX[i] - x - 2, 26, 3, 0x978767);
      roundBox(x + 2, 3, toolsX[i] - x - 4, 24, 2, 0x534f3a);
    }
  text(11, 15, 154, single ? (rows.empty() ? "single" : trackName(rows.front().tr)) : "multi");
  triangle(173, 16, 5, 1, 0xbda982);
  triangle(196, 15, 9, 2, ink);
  rect(197, 12, 5, 6, ink);
  text(208, 15, 36, to_string(bar + 1), bar > 999 ? 9 : 11, 0xffefd0, 1);
  triangle(256, 15, 9, 0, ink);
  rect(250, 12, 5, 6, ink);
  if (opt.bars == 1 && !opt.triplet) {
    triangle(282, 11, 6, 3, ink);
    triangle(275, 18, 6, 1, ink);
  } else
    text(268, 15, 21, to_string(opt.bars) + (opt.triplet ? "T" : ""), 11, 0xffedbe, 1);
  text(288, 15, 25, "⟳", 20, ink, 1);
  text(312, 15, 31, to_string(opt.res), 11, 0xffefd0, 1);
  triangle(349, 15, 9, 0, ink);
  triangle(360, 15, 9, 2, ink);
  if (opt.expand)
    rect(350, 12, 10, 6, ink);
  else {
    dot(355, 10, 1.3, ink);
    dot(355, 20, 1.3, ink);
  }
  for (int j = 0; j < 4; j++) {
    int h = std::array<int, 4>{11, 15, 7, 12}[j];
    rect(371 + j * 4, 22 - h, 2, h, ink);
  }
  text(389, 14, 22, "ƒ", 19, ink, 1);
  text(411, 15, 26, "⚙", 19, ink, 1);
}
bool beat(int c) {
  double q = c * step;
  return fabs(q - round(q)) < eps;
}
void lamp(int x, int y, bool on, bool mute, bool hover, bool current, int v) {
  int width = cw - 1;
  if (current)
    fill(x, y, width, rh, {{0, 0xffde8b}, {.3, 0x87754c}, {.72, 0x584831}, {1, 0xfac575}});
  else if (beat(scrollX + (x - left) / cw))
    fill(x, y, width, rh,
         {{0, 0xbbb18b}, {.1, 0x696951}, {.26, 0x333f2a}, {.7, 0x383c2c}, {.9, 0x21281a}, {1, 0x7f7250}});
  else
    fill(x, y, width, rh,
         {{0, 0xafa17f}, {.1, 0x87735a}, {.28, 0x5b4937}, {.7, 0x564636}, {.9, 0x785e46}, {1, 0x473428}});
  rect(x, y + rh - 2, width, 1, 0x3c3024);
  roundBox(x, y + 7, width, 16, 5, hover ? 0xffe8b6 : 0xa99a76);
  roundBox(x + 1, y + 8, width - 2, 14, 4, 0x393426);
  roundBox(x + 2, y + 9, width - 4, 12, 3, on ? (mute ? 0x887b67 : 0xcf9b43) : 0x484735);
  if (on && !mute) {
    roundBox(x + 3, y + 10, width - 6, 10, 3, v < 45 ? 0xcca655 : 0xf9d272);
    roundBox(x + 4, y + 11, width - 8, 8, 3, v < 45 ? 0xfdd477 : v < 90 ? 0xffe790 : 0xfff7b4);
  } else if (mute)
    rect(x + 3, y + 14, width - 6, 2, 0x473f34);
}
void slider(int x, int y, int c, int height) {
  auto *n = findNote(active, c);
  bool accent = beat(c);
  rect(x, y, cw - 1, height, accent ? 0x4e5039 : 0x695138);
  rect(x, y, 1, height, 0x988363);
  rect(x + cw - 2, y, 1, height, 0x392f25);
  if (!n)
    return;
  int w = max(5, cw / 2 - 2), sx = x + (cw - w) / 2, sz = height - 10;
  rect(sx - 1, y + 4, w + 2, sz + 2, 0x998565);
  rect(sx, y + 5, w, sz, 0x24221a);
  double ratio = opt.parameter == 0   ? n->vel / 127.
                 : opt.parameter == 1 ? .5 + (n->q - grid(c)) / step
                                      : n->len / (step * 2);
  int h = clamp(int(ratio * sz + .5), 1, sz);
  int zero = opt.parameter == 1 ? sz / 2 : 0;
  fill(sx, y + 5 + sz - max(h, zero), w, max(1, abs(h - zero)),
       {{0, 0xaa844d}, {.45, 0xffe69b}, {1, 0xc9a365}}, true);
  if (opt.parameter == 1)
    rect(sx - 2, y + 5 + sz / 2, w + 4, 1, 0xc4ad81);
}
void scrollbars() {
  int y = bottom;
  rect(left, y, W - left, sb, look ? skin().base : 0x2e281e);
  rect(W - sb, top, sb, bottom - top, look ? skin().base : 0x2e281e);
  triangle(left + 6, y + 6, 5, 2, look ? skin().soft : 0x867961);
  triangle(W - sb - 6, y + 6, 5, 0, look ? skin().soft : 0x867961);
  triangle(W - 6, top + 6, 5, 3, look ? skin().soft : 0x867961);
  triangle(W - 6, y - 6, 5, 1, look ? skin().soft : 0x867961);
  auto thumb = [](int total, int view, int pos, int len, int &p, int &n) {
    n = min(len, max(9, len * view / max(1, total)));
    p = (len - n) * pos / max(1, total - view);
  };
  int p, n;
  thumb(columns, shown, scrollX, W - left - 3 * sb, p, n);
  roundBox(left + sb + p, y + 2, n, 8, 2, look ? mix(skin().base, skin().soft, .38) : 0x786e5a);
  if (y > top + 2 * sb) {
    thumb(rows.size(), visible, scrollY, y - top - 2 * sb, p, n);
    roundBox(W - sb + 2, top + sb + p, 8, n, 2, look ? mix(skin().base, skin().soft, .38) : 0x786e5a);
  }
}
gboolean draw(GtkWidget *, cairo_t *context, gpointer) {
  cr = context;
  layout();
  cairo_save(cr);
  cairo_scale(cr, scale(), scale());
  const auto &s = skin();
  rect(0, 0, W, H, look ? s.base : 0x382f25);
  if (look)
    modernHeader();
  else
    toolbar();
  skinButtons();
  cairo_save(cr);
  cairo_rectangle(cr, 0, top, W - sb, bottom - top);
  cairo_clip(cr);
  rect(left - 3, top, 3, bottom - top, look ? s.base : 0x201f18);
  if (rows.empty())
    text(10, top + 15, W - 30, "Add channel…", 12, look ? s.accent : 0xd4bf98);
  for (int r = scrollY; r < (int)rows.size(); ++r) {
    int y = top + (r - scrollY) * rh;
    if (y >= bottom)
      break;
    if (look)
      modernLane(r, y);
    else {
      fill(0, y, left - 3, rh,
           {{0, 0x9b8865},
            {.09, 0x675c47},
            {.26, 0x514836},
            {.68, 0x524837},
            {.94, 0x45392b},
            {1, 0x272219}});
      rect(4, y + 5, 1, 20, 0x877354);
      rect(4, y + 5, 154, 1, 0x78684f);
      rect(4, y + 24, 154, 1, 0x75634d);
      rect(157, y + 5, 1, 20, 0x433a2d);
      text(10, y + 15, 144, rows[r].label, 12, rows[r].tr ? 0xebe0c9 : 0xd19177);
      dot(169, y + 15, 5, 0x3b3224);
      dot(169, y + 15, 3.7, selected.count(r) ? 0xffdf87 : 0x6b624e);
      dot(168.5, y + 14, 2, selected.count(r) ? 0xfffcd0 : 0x978a70);
      if (active == r && opt.panel)
        rect(0, y + 3, 2, rh - 6, 0xe7c176);
    }
    for (int c = scrollX; c < columns && c <= scrollX + shown; c++) {
      auto *n = findNote(r, c);
      if (look)
        pad(left + (c - scrollX) * cw, y, r, c, n);
      else
        lamp(left + (c - scrollX) * cw, y, n, n && n->muted, r == hoverRow && c == hoverCol, c == playCol,
             n ? n->vel : 0);
      if (n && n->repeat)
        dot(left + (c - scrollX) * cw + cw / 2, y + 26, 1.5, 0xeee2c2);
    }
  }
  cairo_restore(cr);
  scrollbars();
  if (ph) {
    int y = bottom + sb;
    rect(0, y, W, ph, look ? s.base : 0x382f26);
    rect(0, y, W, 1, look ? s.edge : 0x7a664d);
    rect(left - 3, y, 2, ph, look ? s.edge : 0x78664a);
    auto *n = findNote(active, hoverCol);
    int value =
        n ? (opt.parameter == 0
                 ? n->vel
                 : int(std::round((opt.parameter == 1 ? n->q - grid(hoverCol) : n->len) / step * 100)))
          : 0;
    string suffix = opt.parameter ? "%" : "";
    text(5, y + 13, left - 16,
         string(parameters[opt.parameter]) + "  " +
             (opt.parameter == 0   ? "127"
              : opt.parameter == 1 ? "+50%"
                                   : "200%"),
         11, look ? s.ink : 0xe8dac0, 2, false);
    text(6, y + ph / 2, left - 17,
         n ? to_string(value) + suffix
           : (opt.parameter == 0   ? "63"
              : opt.parameter == 1 ? "0"
                                   : "100%"),
         11, look ? s.accent : 0xf8dfa2, 2, false);
    text(6, y + ph - 11, left - 17, opt.parameter == 1 ? "−50%" : "1", 11, look ? s.ink : 0xe8dac0, 2,
         false);
    cairo_save(cr);
    cairo_rectangle(cr, left, y, W - left - sb, ph);
    cairo_clip(cr);
    for (int c = scrollX; c < columns && c <= scrollX + shown; c++)
      (look ? modernValue : slider)(left + (c - scrollX) * cw, y + 3, c, ph - 4);
    cairo_restore(cr);
  }
  if (!warning.empty() && now() < warnUntil) {
    roundBox(3, H - 25, W - 6, 23, 3, look ? s.strip : 0x29231b);
    text(9, H - 14, W - 18, warning, 11, look ? s.accent : 0xffdf99);
  }
  cairo_restore(cr);
  return FALSE;
}
bool current() {
  return proj && proj == EnumProjects(-1, nullptr, 0);
}
void sizeHint(bool reset = false) {
  int w, h;
  gtk_window_get_size(GTK_WINDOW(window), &w, &h);
  int count = clamp((int)rows.size(), 1, 12);
  int minH = top + rh + sb + (opt.panel ? 68 : 0);
  gtk_widget_set_size_request(area, ceil(490 * scale()), ceil(minH * scale()));
  if (reset)
    gtk_window_resize(GTK_WINDOW(window), int((look == Classic ? 500 : 644) * scale()),
                      int((top + count * rh + sb + (opt.panel ? 90 : 0)) * scale()));
  else
    gtk_window_resize(GTK_WINDOW(window), max(w, int(490 * scale())),
                      int((top + count * rh + sb + (opt.panel ? 90 : 0)) * scale()));
}
void changed(bool save = false) {
  finish();
  if (!current())
    return;
  if (save)
    saveLanes();
  refresh();
  redraw();
}
void page(int b, bool seek = false) {
  bar = clamp(b, 0, 999999);
  scrollX = 0;
  refresh(true);
  redraw();
  if (seek)
    SetEditCurPos2(proj, toTime(startQN), true, true);
}
void setRes(int n) {
  opt.res = clamp(n, 4, opt.limit);
  scrollX = 0;
  refresh();
  redraw();
}
void togglePanel() {
  int w, h;
  gtk_window_get_size(GTK_WINDOW(window), &w, &h);
  opt.panel = !opt.panel;
  sizeHint();
  gtk_window_resize(GTK_WINDOW(window), w, max(1, h + int((opt.panel ? 90 : -ph) * scale())));
  redraw();
}
void history(bool redo) {
  finish();
  if (redo)
    Undo_DoRedo2(proj);
  else
    Undo_DoUndo2(proj);
  refresh();
  redraw();
}
void togglePlay() {
  if (GetPlayStateEx(proj) & 1)
    OnStopButtonEx(proj);
  else
    OnPlayButtonEx(proj);
}
void loopPage() {
  double a = toTime(startQN), b = toTime(endQN);
  GetSet_LoopTimeRange2(proj, true, true, &a, &b, false);
  GetSetRepeatEx(proj, 1);
  SetEditCurPos2(proj, a, true, true);
}
using Fn = std::function<void()>;
void bind(GtkWidget *w, const char *sig, Fn fn) {
  auto cb = +[](GtkWidget *, gpointer d) {
    auto f = *static_cast<Fn *>(d);
    f();
  };
  g_signal_connect_data(
      w, sig, G_CALLBACK(cb), new Fn(std::move(fn)),
      +[](gpointer p, GClosure *) { delete static_cast<Fn *>(p); }, GConnectFlags(0));
}
void closeDialog() {
  if (dialog)
    gtk_widget_destroy(dialog);
}
void style(GtkWidget *w) {
  auto *css = gtk_css_provider_new();
  string rules =
      "window, menu, .background, box, grid, label, checkbutton { background-color:#383129; "
      "color:#ece2ce; font:12px Sans; }"
      "button, spinbutton, entry, check, menuitem {background-image:none; background-color:#51483c; "
      "color:#f0e6cf; border-color:#91836b; border-radius:2px; min-height:17px; padding:2px 5px;}"
      "button label, menuitem label, button box { background-color:transparent; color:inherit; }"
      "menuitem { background-color:#383129; padding:3px 12px; }"
      "menuitem:hover, button:hover, check:checked { background-color:#746544; color:#fff7da; }"
      "check { min-width:12px; min-height:12px; padding:0; }"
      "scale highlight {background-color:#be9a59;} scale slider {background-image:none; "
      "background-color:#b4a58b; border-radius:2px;}"
      "separator {background-color:#776a54; min-height:1px;} menuitem:disabled {color:#90836b;}"
      "";
  if (look) {
    auto &s = skin();
    auto replace = [&](string old, int color) {
      char hex[8];
      snprintf(hex, sizeof hex, "#%06x", color);
      size_t pos = 0;
      while ((pos = rules.find(old, pos)) != string::npos) {
        rules.replace(pos, old.size(), hex);
        pos += 7;
      }
    };
    replace("#383129", s.strip);
    replace("#ece2ce", s.ink);
    replace("#51483c", s.panel);
    replace("#f0e6cf", s.ink);
    replace("#91836b", s.edge);
    replace("#746544", mix(s.strip, s.accent, .26));
    replace("#fff7da", s.ink);
    replace("#be9a59", s.accent);
    replace("#b4a58b", s.soft);
    replace("#776a54", s.edge);
    replace("#90836b", mix(s.soft, s.strip, .4));
  }
  gtk_css_provider_load_from_data(css, rules.c_str(), -1, nullptr);
  std::function<void(GtkWidget *)> apply = [&](GtkWidget *widget) {
    gtk_style_context_add_provider(gtk_widget_get_style_context(widget), GTK_STYLE_PROVIDER(css),
                                   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 2);
    if (GTK_IS_CONTAINER(widget)) {
      gtk_container_forall(
          GTK_CONTAINER(widget),
          +[](GtkWidget *child, gpointer d) {
            (*static_cast<std::function<void(GtkWidget *)> *>(d))(child);
          },
          &apply);
    }
  };
  apply(w);
  g_object_unref(css);
}
GtkWidget *form(const char *title, bool modal = true) {
  closeDialog();
  dialog = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(dialog), title);
  if (!docker::view)
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(window));
  else {
    using OSWin = void *(*)(void *, const char *);
    auto os = reinterpret_cast<OSWin>(swell("SWELL_GetOSWindow"));
    gtk_widget_realize(dialog);
    if (os)
      if (auto *parent = os(host->hwnd_main, "GdkWindow"))
        gdk_window_set_transient_for(gtk_widget_get_window(dialog), GDK_WINDOW(parent));
  }
  gtk_window_set_position(GTK_WINDOW(dialog), GTK_WIN_POS_CENTER_ON_PARENT);
  gtk_window_set_modal(GTK_WINDOW(dialog), modal);
  gtk_window_set_resizable(GTK_WINDOW(dialog), false);
  gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), true);
  bind(dialog, "destroy", [] { dialog = nullptr; });
  g_signal_connect(dialog, "key-press-event",
                   G_CALLBACK(+[](GtkWidget *, GdkEventKey *e, gpointer) -> gboolean {
                     if (e->keyval == GDK_KEY_Escape) {
                       closeDialog();
                       return TRUE;
                     }
                     return FALSE;
                   }),
                   nullptr);
  auto *g = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(g), 7);
  gtk_grid_set_column_spacing(GTK_GRID(g), 9);
  gtk_container_set_border_width(GTK_CONTAINER(g), 12);
  gtk_container_add(GTK_CONTAINER(dialog), g);
  return g;
}
GtkWidget *put(GtkWidget *g, GtkWidget *w, int x, int y, int width = 1) {
  gtk_grid_attach(GTK_GRID(g), w, x, y, width, 1);
  return w;
}
void label(GtkWidget *g, const char *s, int x, int y) {
  auto *w = put(g, gtk_label_new(s), x, y);
  gtk_widget_set_halign(w, GTK_ALIGN_START);
}
GtkWidget *spin(GtkWidget *g, int x, int y, int a, int b, int value) {
  auto *w = put(g, gtk_spin_button_new_with_range(a, b, 1), x, y);
  gtk_spin_button_set_value(GTK_SPIN_BUTTON(w), value);
  gtk_entry_set_activates_default(GTK_ENTRY(w), true);
  return w;
}
int val(GtkWidget *w) {
  return gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(w));
}
GtkWidget *check(GtkWidget *g, int x, int y, const char *s, bool value, int span = 1) {
  auto *w = put(g, gtk_check_button_new_with_label(s), x, y, span);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), value);
  return w;
}
bool checked(GtkWidget *w) {
  return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w));
}
GtkWidget *combo(GtkWidget *g, int x, int y, const vector<string> &items, int initial) {
  auto *w = put(g, gtk_combo_box_text_new(), x, y);
  for (auto &item : items)
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(w), item.c_str());
  gtk_combo_box_set_active(GTK_COMBO_BOX(w), initial);
  return w;
}
int indexOf(GtkWidget *w) {
  return gtk_combo_box_get_active(GTK_COMBO_BOX(w));
}
GtkWidget *resolution(GtkWidget *g, int x, int y, int res) {
  vector<string> list;
  int n = 0;
  for (int i = 4; i <= 128; i *= 2) {
    if (i == res)
      n = list.size();
    list.push_back("1/" + to_string(i));
  }
  return combo(g, x, y, list, n);
}
void buttons(GtkWidget *g, int y, int cols, Fn apply, bool keep = false) {
  auto *box = put(g, gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), 0, y, cols);
  gtk_widget_set_halign(box, GTK_ALIGN_END);
  auto *ok = gtk_button_new_with_label(keep ? "Apply" : "OK"),
       *cancel = gtk_button_new_with_label(keep ? "Close" : "Cancel");
  for (auto *w : {ok, cancel}) {
    gtk_container_add(GTK_CONTAINER(box), w);
    gtk_widget_set_size_request(w, 78, 25);
  }
  bind(ok, "clicked", [=] {
    if (current())
      apply();
    if (!keep)
      closeDialog();
    redraw();
  });
  bind(cancel, "clicked", closeDialog);
  gtk_widget_set_can_default(ok, true);
  gtk_window_set_default(GTK_WINDOW(dialog), ok);
  style(dialog);
  gtk_widget_show_all(dialog);
}
bool appendLane(Lane l) {
  if (multi.size() >= 1024)
    return false;
  for (auto &r : multi)
    if (l.same(r))
      return false;
  multi.push_back(l);
  return true;
}
void laneForm(int edit = -1) {
  int count = CountTracks(proj);
  if (!count) {
    warn("Add a track in REAPER first");
    redraw();
    return;
  }
  Lane old = single      ? mono
             : edit >= 0 ? multi[edit]
                         : Lane{guid(GetSelectedTrack(proj, 0)), opt.ch, opt.pitch, nullptr, {}};
  auto *g = form(single || edit >= 0 ? "Set channel" : "Add channel");
  label(g, "Track:", 0, 0);
  label(g, "MIDI chn:", 1, 0);
  label(g, "Pitch:", 2, 0);
  vector<string> tracks, ids, pitches;
  int initial = 0;
  for (int i = 0; i < count; i++) {
    auto *t = GetTrack(proj, i);
    ids.push_back(guid(t));
    tracks.push_back(to_string(i + 1) + "  " + trackName(t));
    if (ids.back() == old.id)
      initial = i;
  }
  for (int i = 0; i < 128; ++i)
    pitches.push_back(pitchName(i) + "  (" + to_string(i) + ")");
  auto *t = combo(g, 0, 1, tracks, initial);
  auto *c = spin(g, 1, 1, 1, 16, old.ch + 1);
  auto *p = combo(g, 2, 1, pitches, old.pitch);
  auto names = [=] {
    int idx = indexOf(t), currentPitch = indexOf(p);
    if (idx < 0 || currentPitch < 0 || !current())
      return;
    auto *track = GetTrack(proj, idx);
    if (!track || guid(track) != ids[idx])
      return;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(p));
    for (int note = 0; note < 128; ++note) {
      const char *name = GetTrackMIDINoteNameEx(proj, track, note, val(c) - 1);
      string title = pitchName(note) + "  (" + to_string(note) + ")";
      if (name && *name)
        title += "  " + string(name);
      gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p), title.c_str());
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(p), currentPitch);
  };
  names();
  bind(t, "changed", names);
  bind(c, "value-changed", names);
  buttons(g, 2, 3, [=] {
    int i = indexOf(t);
    if (i < 0 || indexOf(p) < 0)
      return;
    Lane l{ids[i], val(c) - 1, indexOf(p), nullptr, {}};
    if (single) {
      mono = l;
      selectOne(127 - l.pitch);
      scrollY = max(0, active - 3);
    } else if (edit >= 0) {
      for (int j = 0; j < (int)multi.size(); ++j)
        if (j != edit && multi[j].same(l)) {
          warn("Channel already exists");
          return;
        }
      multi[edit] = l;
      selectOne(edit);
    } else if (appendLane(l))
      selectOne(multi.size() - 1);
    else {
      warn("Channel already exists");
      return;
    }
    changed(true);
    sizeHint();
    if (!single)
      scrollY = max(0, active - 11);
  });
}
void mode(bool toSingle, int r = -1) {
  if (toSingle) {
    if (r >= 0 && r < (int)rows.size())
      mono = rows[r];
    else if (mono.id.empty()) {
      auto *t = GetSelectedTrack(proj, 0);
      if (!t)
        t = GetTrack(proj, 0);
      mono = {guid(t), opt.ch, opt.pitch, nullptr, {}};
    }
    if (mono.id.empty()) {
      warn("Add a track in REAPER first");
      return;
    }
    selectOne(127 - mono.pitch);
    scrollY = max(0, active - 4);
  } else {
    selectOne(0);
    scrollY = 0;
  }
  single = toSingle;
  changed(true);
  sizeHint();
}
void options() {
  auto *g = form("Sower options");
  label(g, "Max. resolution", 0, 0);
  auto *limit = resolution(g, 1, 0, opt.limit);
  label(g, "Default pitch (MIDI)", 0, 1);
  auto *p = spin(g, 1, 1, 0, 127, opt.pitch);
  label(g, "Default MIDI channel", 0, 2);
  auto *c = spin(g, 1, 2, 1, 16, opt.ch + 1);
  label(g, "Default velocity", 0, 3);
  auto *v = spin(g, 1, 3, 1, 127, opt.velocity);
  label(g, "Note length (% of step)", 0, 4);
  auto *l = spin(g, 1, 4, 1, 400, opt.length);
  label(g, "Interface scale (%)", 0, 5);
  auto *z = spin(g, 1, 5, 75, 250, opt.zoom);
  auto *a = check(g, 0, 6, "Auto-increase resolution on bar change", opt.autoRes, 2);
  auto *b = check(g, 0, 7, "Delete empty single-take MIDI items", opt.remove, 2);
  auto *d = check(g, 0, 8, "Preview on channel labels", opt.previewLabel, 2);
  auto *e = check(g, 0, 9, "Preview inserted notes", opt.previewGrid, 2);
  label(g, "Theme", 0, 10);
  vector<string> styles;
  for (auto &s : skins)
    styles.push_back(s.name);
  auto *stylePick = combo(g, 1, 10, styles, look);
  buttons(g, 11, 2, [=] {
    setLook(indexOf(stylePick));
    opt.limit = 4 << indexOf(limit);
    opt.pitch = val(p);
    opt.ch = val(c) - 1;
    opt.velocity = val(v);
    opt.length = val(l);
    opt.zoom = val(z);
    opt.autoRes = checked(a);
    opt.remove = checked(b);
    opt.previewLabel = checked(d);
    opt.previewGrid = checked(e);
    setRes(opt.res);
    sizeHint(true);
    opt.save();
  });
}
void properties(int r, int c) {
  auto *n = findNote(r, c);
  auto *g = form("Note properties");
  label(g, "Velocity", 0, 0);
  label(g, "Offset (% of step)", 0, 1);
  label(g, "Length (% of step)", 0, 2);
  auto *v = spin(g, 1, 0, 1, 127, n ? n->vel : opt.velocity);
  auto *o = spin(g, 1, 1, -49, 49, n ? round(100 * (n->q - grid(c)) / step) : 0);
  auto *l = spin(g, 1, 2, 1, 6400, n ? round(100 * n->len / step) : opt.length);
  auto *m = check(g, 0, 3, "Mute", n && n->muted);
  int rev = revision, original = bar, oldOffset = val(o), oldLength = val(l);
  buttons(g, 4, 2, [=] {
    if (rev != GetProjectStateChangeCount(proj) || original != bar || midiChanged()) {
      warn("Project changed. Reopen note properties.");
      return;
    }
    auto *note = findNote(r, c);
    double q = max(startQN, grid(c) + val(o) * .01 * step), len = val(l) * .01 * step;
    if (note) {
      if (oldOffset == val(o))
        q = note->q;
      if (oldLength == val(l))
        len = note->len;
      changeNote(*note, q, len, val(v), checked(m));
    } else if (q < endQN)
      insertNote(r, q, len, val(v), checked(m));
    changed();
  });
}
void processor();
void menuStart() {
  if (popup)
    gtk_widget_destroy(popup);
  popup = gtk_menu_new();
  gtk_menu_attach_to_widget(GTK_MENU(popup), area, nullptr);
  bind(popup, "destroy", [] { popup = nullptr; });
}
void entry(string title, Fn fn = {}, bool enabled = true) {
  auto *w = fn ? gtk_menu_item_new_with_label(title.c_str()) : gtk_separator_menu_item_new();
  gtk_menu_shell_append(GTK_MENU_SHELL(popup), w);
  gtk_widget_set_sensitive(w, enabled);
  if (fn)
    bind(w, "activate", [=] {
      if (current()) {
        fn();
        redraw();
      }
    });
}
void menuEnd(GdkEventButton *e) {
  style(popup);
  gtk_widget_show_all(popup);
  auto *trigger = docker::view ? docker::SWELL_GetOSEvent("GdkEvent") : reinterpret_cast<GdkEvent *>(e);
  gtk_menu_popup_at_pointer(GTK_MENU(popup), trigger);
}
void themes() {
  for (int i = 0; i < int(std::size(skins)); ++i) {
    entry((i == look ? string("✓  ") : string("     ")) + skins[i].name, [i] { setLook(i); });
  }
}
void cut(bool copy) {
  if (midiChanged())
    refresh();
  if (copy)
    copyRows();
  clearRows(selected);
  changed();
}
void paste() {
  if (midiChanged())
    refresh();
  pasteRows();
  changed();
}
void menu(GdkEventButton *e, int r = -1) {
  menuStart();
  if (r >= 0) {
    if (!selected.count(r))
      selectOne(r);
    else
      active = r;
    entry("Set channel…", [=] { laneForm(r); });
    if (!single) {
      entry("Open in single-track mode", [=] { mode(true, r); });
      for (int delta : {-1, 1})
        entry(
            delta < 0 ? "Move up" : "Move down",
            [=] {
              std::swap(multi[r], multi[r + delta]);
              selectOne(r + delta);
              changed(true);
            },
            r + delta >= 0 && r + delta < (int)multi.size());
    }
    entry("");
  } else
    entry(single ? "Switch to multi-channel mode" : "Switch to single-track mode", [] { mode(!single); });
  if (!single) {
    entry("Add channel…", [] { laneForm(); });
    entry("Add selected tracks", [] {
      int first = multi.size();
      for (int i = 0; i < CountSelectedTracks(proj); ++i)
        appendLane({guid(GetSelectedTrack(proj, i)), opt.ch, opt.pitch, nullptr, {}});
      if (first < (int)multi.size()) {
        selectOne(first);
        changed(true);
        sizeHint();
        scrollY = max(0, first - 10);
      } else
        warn("Select new tracks in REAPER");
    });
    entry(
        "Remove selected channels",
        [] {
          for (auto i = selected.rbegin(); i != selected.rend(); ++i)
            if (*i < (int)multi.size())
              multi.erase(multi.begin() + *i);
          selectOne(0);
          changed(true);
          sizeHint();
        },
        !multi.empty());
    entry(
        "Remove all channels",
        [] {
          multi.clear();
          selectOne(0);
          changed(true);
          sizeHint();
        },
        !multi.empty());
  } else if (r < 0)
    entry("Set channel…", [] { laneForm(); });
  entry("");
  entry("Copy                         Ctrl+C", copyRows, !rows.empty());
  entry("Cut                            Ctrl+X", [] { cut(true); }, !rows.empty());
  entry("Paste                        Ctrl+V", paste, !clipboard.empty() && !rows.empty());
  entry("Delete notes             Del", [] { cut(false); }, !rows.empty());
  entry("Select all                   Ctrl+A", selectAll, !rows.empty());
  entry("");
  entry("Undo                         Ctrl+Z", [] { history(false); });
  entry("Redo                         Ctrl+Y", [] { history(true); });
  entry("Loop visible bars", loopPage);
  entry("");
  auto *choose = gtk_menu_item_new_with_label("Theme");
  gtk_menu_shell_append(GTK_MENU_SHELL(popup), choose);
  auto *root = popup;
  popup = gtk_menu_new();
  gtk_menu_item_set_submenu(GTK_MENU_ITEM(choose), popup);
  themes();
  style(popup);
  gtk_widget_show_all(popup);
  popup = root;
  entry(docker::view ? "Undock Sower" : "Dock in REAPER Docker",
        [] { docker::request = docker::view ? docker::Float : docker::Dock; });
  menuEnd(e);
}
void viewMenu(GdkEventButton *e, int tool) {
  menuStart();
  auto mark = [](bool v) { return v ? string("✓  ") : string("     "); };
  if (tool == 4) {
    for (int i : {1, 2, 4})
      entry(mark(opt.bars == i) + to_string(i) + (i == 1 ? " bar" : " bars"), [=] {
        opt.bars = i;
        page(bar);
      });
    entry("");
    entry(mark(opt.triplet) + "Triplets", [] {
      opt.triplet = !opt.triplet;
      page(bar);
    });
    entry("Loop visible bars", loopPage);
  } else if (tool == 6) {
    for (int i = 4; i <= opt.limit; i *= 2)
      entry(mark(opt.res == i) + "1/" + to_string(i), [=] { setRes(i); });
  } else if (tool == 7) {
    entry(mark(opt.expand) + "Extend previous item", [] { opt.expand = true; });
    entry(mark(!opt.expand) + "Insert new item", [] { opt.expand = false; });
  } else
    for (int i = 0; i < 3; i++)
      entry(mark(opt.parameter == i) + parameters[i], [=] { opt.parameter = i; });
  menuEnd(e);
}
enum Drag { Idle, Paint, Adjust, Bar, Resolution, Horizontal, Vertical };
Drag drag = Idle;
int lastCol, lastRow, initial, anchor;
bool painting;
void endDrag() {
  drag = Idle;
  finish();
  redraw();
}
void paint(int r, int c) {
  if (r < 0 || r >= (int)rows.size() || c < 0 || c >= columns)
    return;
  auto *n = findNote(r, c);
  if (painting && !n) {
    if (insertNote(r, grid(c), step * .01 * opt.length, opt.velocity) && opt.previewGrid)
      audition(r, opt.velocity);
  } else if (!painting && n)
    eraseNote(*n);
  else
    return;
  refresh(false, false);
  UpdateArrange();
}
void adjust(int c, int y) {
  if (c < 0 || c >= columns)
    return;
  auto *n = findNote(active, c);
  if (!n)
    return;
  double ratio = clamp((H - 6. - y) / max(1, ph - 14), 0., 1.);
  double q = n->q, len = n->len;
  int v = n->vel;
  if (opt.parameter == 0)
    v = clamp(int(round(ratio * 127)), 1, 127);
  else if (opt.parameter == 1)
    q = clamp(grid(c) + step * clamp(ratio - .5, -.49, .49), startQN, endQN - .001);
  else
    len = max(.01, 2 * ratio) * step;
  if (changeNote(*n, q, len, v, n->muted)) {
    refresh(false, false);
    UpdateArrange();
  }
}
void scrollDrag(int x, int y) {
  if (drag == Horizontal)
    scrollX = clamp(int(double(x - left - sb) * columns / max(1, W - left - sb * 3) - shown * .5 + .5), 0,
                    max(0, columns - shown));
  if (drag == Vertical)
    scrollY =
        clamp(int(double(y - top - sb) * rows.size() / max(1, bottom - top - sb * 2) - visible * .5 + .5),
              0, max(0, (int)rows.size() - visible));
}
bool syncProject();
gboolean press(GtkWidget *, GdkEventButton *e, gpointer) {
  if (e->type != GDK_BUTTON_PRESS || !syncProject())
    return TRUE;
  if (midiChanged())
    refresh();
  endDrag();
  layout();
  if (!docker::view)
    gtk_widget_grab_focus(area);
  int x = e->x / scale(), y = e->y / scale(), r = rowAt(y), c = colAt(x);
  bool right = e->button == 3;
  if (y < top) {
    switch (toolAt(x)) {
    case -1:
      if (right)
        menu(e);
      break;
    case 0:
      menu(e);
      break;
    case 1:
      page(bar - opt.bars, opt.follow);
      break;
    case 2:
      if (right)
        page(measure(toQN(GetCursorPositionEx(proj))));
      else {
        drag = Bar;
        anchor = y;
        initial = bar;
      }
      break;
    case 3:
      page(bar + opt.bars, opt.follow);
      break;
    case 4:
      viewMenu(e, 4);
      break;
    case 5:
      opt.follow = !opt.follow;
      break;
    case 6:
      if (right)
        viewMenu(e, 6);
      else {
        drag = Resolution;
        anchor = y;
        initial = opt.res;
      }
      break;
    case 7:
      if (right)
        viewMenu(e, 7);
      else
        opt.expand = !opt.expand;
      break;
    case 8:
      togglePanel();
      break;
    case 9:
      processor();
      break;
    case 10:
      if (!right) {
        options();
        break;
      }
      [[fallthrough]];
    case 11:
      menuStart();
      themes();
      menuEnd(e);
      break;
    case 12:
      docker::request = docker::view ? docker::Float : docker::Dock;
      break;
    }
  } else if (y >= bottom + sb) {
    if (right || x < left)
      viewMenu(e, 8);
    else {
      drag = Adjust;
      lastCol = c;
      adjust(c, y);
    }
  } else if (y >= bottom) {
    if (x >= left) {
      if (x < left + sb)
        --scrollX;
      else if (x >= W - sb * 2)
        ++scrollX;
      else {
        drag = Horizontal;
        scrollDrag(x, y);
      }
    }
  } else if (x >= W - sb) {
    if (y < top + sb)
      --scrollY;
    else if (y >= bottom - sb)
      ++scrollY;
    else {
      drag = Vertical;
      scrollDrag(x, y);
    }
  } else if (r >= 0 && r < (int)rows.size()) {
    if (x < left) {
      if (x >= left - 25 && !right) {
        if (e->state & GDK_SHIFT_MASK) {
          if (selected.count(r) && selected.size() > 1) {
            selected.erase(r);
            active = *selected.begin();
          } else {
            selected.insert(r);
            active = r;
          }
        } else if (selected.size() == 1 && selected.count(r))
          selectAll();
        else
          selectOne(r);
      } else {
        if (opt.previewLabel && !right)
          audition(r, opt.velocity);
        menu(e, r);
      }
    } else if (c >= 0 && c < columns) {
      if (!selected.count(r))
        selectOne(r);
      else
        active = r;
      if (right)
        properties(r, c);
      else if (e->button == 2)
        audition(r, opt.velocity);
      else {
        drag = Paint;
        painting = !findNote(r, c);
        lastCol = c;
        lastRow = r;
        paint(r, c);
      }
    }
  } else if (x < left && !single)
    laneForm();
  redraw();
  return TRUE;
}
gboolean motion(GtkWidget *, GdkEventMotion *e, gpointer) {
  if (!current())
    return TRUE;
  int x = e->x / scale(), y = e->y / scale(), r = rowAt(y), c = colAt(x);
  int t = y < top ? toolAt(x) : -1;
  if (hot != t) {
    hot = t;
    if (!docker::view)
      gtk_widget_set_tooltip_text(area, t < 0 ? nullptr : hints[t]);
  }
  hoverCol = c;
  hoverRow = r;
  if (drag != Idle && !(e->state & GDK_BUTTON1_MASK)) {
    endDrag();
    return TRUE;
  }
  if (drag != Idle && revision != GetProjectStateChangeCount(proj)) {
    endDrag();
    refresh();
    return TRUE;
  }
  if (drag == Paint && r >= 0 && r < (int)rows.size() && c >= 0 && c < columns) {
    int count = max(abs(r - lastRow), abs(c - lastCol));
    for (int i = 1; i <= count; i++)
      paint(round(lastRow + double(r - lastRow) * i / count),
            round(lastCol + double(c - lastCol) * i / count));
    lastRow = r;
    lastCol = c;
  } else if (drag == Adjust && c >= 0 && c < columns) {
    if (lastCol >= 0 && lastCol < columns && lastCol != c)
      for (int i = lastCol; i != c;) {
        i += i < c ? 1 : -1;
        adjust(i, y);
      }
    else
      adjust(c, y);
    lastCol = c;
  } else if (drag == Bar)
    page(initial + (anchor - y) / 7, opt.follow);
  else if (drag == Resolution)
    setRes(int(clamp(ldexp(double(initial), clamp((anchor - y) / 10, -5, 5)), 4., 128.)));
  else
    scrollDrag(x, y);
  redraw();
  return TRUE;
}
gboolean wheel(GtkWidget *, GdkEventScroll *e, gpointer) {
  if (!syncProject())
    return TRUE;
  int x = e->x / scale(), y = e->y / scale();
  int d = (e->direction == GDK_SCROLL_UP || e->direction == GDK_SCROLL_LEFT ||
           (e->direction == GDK_SCROLL_SMOOTH && (e->delta_y < 0 || e->delta_x < 0)))
              ? 1
              : -1;
  if ((e->state & GDK_CONTROL_MASK) || (y < top && toolAt(x) == 6))
    setRes(d > 0 ? opt.res * 2 : opt.res / 2);
  else if (y < top)
    page(bar + d, opt.follow);
  else if (e->state & GDK_SHIFT_MASK || e->direction == GDK_SCROLL_LEFT ||
           e->direction == GDK_SCROLL_RIGHT)
    scrollX -= d * 2;
  else if (y >= bottom + sb) {
    auto *n = findNote(active, colAt(x));
    if (n) {
      double q = n->q, len = n->len;
      int v = n->vel;
      if (opt.parameter == 0)
        v += d;
      if (opt.parameter == 1)
        q = clamp(q + step * .01 * d, max(startQN, grid(colAt(x)) - step * .49),
                  min(endQN - eps, grid(colAt(x)) + step * .49));
      if (opt.parameter == 2)
        len = max(.001, len + step * .01 * d);
      changeNote(*n, q, len, v, n->muted);
      changed();
    }
  } else
    scrollY -= d * 2;
  redraw();
  return TRUE;
}
gboolean key(GtkWidget *, GdkEventKey *e, gpointer) {
  if (!syncProject())
    return FALSE;
  if (midiChanged())
    refresh();
  endDrag();
  int k = gdk_keyval_to_lower(e->keyval);
  if (e->state & GDK_CONTROL_MASK) {
    // The same physical shortcuts also work with the Russian keyboard layout.
    switch (k) {
    case GDK_KEY_Cyrillic_ef:
      k = GDK_KEY_a;
      break;
    case GDK_KEY_Cyrillic_ya:
      k = GDK_KEY_z;
      break;
    case GDK_KEY_Cyrillic_en:
      k = GDK_KEY_y;
      break;
    case GDK_KEY_Cyrillic_es:
      k = GDK_KEY_c;
      break;
    case GDK_KEY_Cyrillic_em:
      k = GDK_KEY_v;
      break;
    case GDK_KEY_Cyrillic_che:
      k = GDK_KEY_x;
      break;
    }
    switch (k) {
    case GDK_KEY_a:
      selectAll();
      break;
    case GDK_KEY_z:
      history(e->state & GDK_SHIFT_MASK);
      break;
    case GDK_KEY_y:
      history(true);
      break;
    case GDK_KEY_c:
      copyRows();
      break;
    case GDK_KEY_v:
      paste();
      break;
    case GDK_KEY_x:
      cut(true);
      break;
    default:
      return FALSE;
    }
  } else
    switch (k) {
    case GDK_KEY_Escape:
      if (docker::view)
        docker::request = docker::Close;
      else
        gtk_widget_hide(window);
      break;
    case GDK_KEY_space:
      togglePlay();
      break;
    case GDK_KEY_Left:
      page(bar - opt.bars, opt.follow);
      break;
    case GDK_KEY_Right:
      page(bar + opt.bars, opt.follow);
      break;
    case GDK_KEY_Home:
      page(0, opt.follow);
      break;
    case GDK_KEY_Delete:
      cut(false);
      break;
    case GDK_KEY_Up:
    case GDK_KEY_Down:
      if (!rows.empty()) {
        selectOne(clamp(active + (k == GDK_KEY_Up ? -1 : 1), 0, int(rows.size()) - 1));
        scrollY = clamp(scrollY, max(0, active - visible + 1), active);
      }
      break;
    default:
      return FALSE;
    }
  redraw();
  return TRUE;
}
bool syncProject() {
  auto *p = EnumProjects(-1, nullptr, 0);
  if (!p)
    return false;
  if (p != proj) {
    endDrag();
    stopPreview();
    closeDialog();
    if (popup)
      gtk_widget_destroy(popup);
    proj = p;
    loadLanes();
    refresh(true);
    if (window)
      sizeHint(true);
  } else if (GetProjectStateChangeCount(p) != revision) {
    endDrag();
    refresh();
  } else if (drag == Idle && now() >= nextHashCheck) {
    nextHashCheck = now() + 350;
    if (midiChanged()) {
      refresh();
      redraw();
    }
  }
  return true;
}
#include "dock.inc"
void show();
void changeDock(bool enabled) {
  docker::preferred = enabled;
  SetExtState(section, "docked", enabled ? "1" : "0", true);
  hot = hoverRow = hoverCol = -1;
  if (!enabled)
    docker::remove();
  show();
  RefreshToolbar2(0, docker::command);
}
void tick() {
  auto pending = docker::request;
  docker::request = docker::None;
  if (pending == docker::Close)
    docker::remove();
  if (pending == docker::Float || pending == docker::Dock)
    changeDock(pending == docker::Dock);
  stopPreview(true);
  if (!window || (!docker::view && !gtk_widget_get_visible(window)) || !syncProject())
    return;
  if (!warning.empty() && now() > warnUntil) {
    warning.clear();
    redraw();
  }
  int state = GetPlayStateEx(proj);
  double q = toQN(state & 3 ? GetPlayPositionEx(proj) : GetCursorPositionEx(proj));
  if (opt.follow && drag == Idle && (!dialog || !gtk_window_get_modal(GTK_WINDOW(dialog))) &&
      (q < startQN - eps || q >= endQN - eps))
    page(measure(q));
  int c = (q >= startQN - eps && q < endQN - eps) ? int(floor((q - startQN + eps) / step)) : -1;
  if (c != playCol) {
    playCol = c;
    if (c >= 0 && opt.follow && (c < scrollX || c >= scrollX + shown))
      scrollX = c;
    redraw();
  }
}
void show() {
  if (!window) {
    using Ext = void *(*)(const char *, void *);
    auto ext = swell ? reinterpret_cast<Ext>(swell("SWELL_ExtendedAPI")) : nullptr;
    // REAPER must own the GDK event handler. Initialising GTK directly
    // on older builds would replace it and disable the arrange window.
    if (!ext || !ext("LOAD_GTK", nullptr)) {
      ShowMessageBox("Sower requires REAPER for Linux with GTK integration (7.82 or newer).", "Sower", 0);
      return;
    }
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "Sower");
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    area = gtk_drawing_area_new();
    gtk_container_add(GTK_CONTAINER(window), area);
    gtk_widget_set_can_focus(area, true);
    gtk_widget_add_events(area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
                                    GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_SCROLL_MASK);
    g_signal_connect(area, "draw", G_CALLBACK(draw), nullptr);
    g_signal_connect(area, "button-press-event", G_CALLBACK(press), nullptr);
    g_signal_connect(area, "button-release-event",
                     G_CALLBACK(+[](GtkWidget *, GdkEventButton *, gpointer) -> gboolean {
                       endDrag();
                       return TRUE;
                     }),
                     nullptr);
    g_signal_connect(area, "motion-notify-event", G_CALLBACK(motion), nullptr);
    g_signal_connect(area, "leave-notify-event",
                     G_CALLBACK(+[](GtkWidget *, GdkEventCrossing *, gpointer) -> gboolean {
                       hot = hoverCol = hoverRow = -1;
                       redraw();
                       return FALSE;
                     }),
                     nullptr);
    g_signal_connect(area, "scroll-event", G_CALLBACK(wheel), nullptr);
    g_signal_connect(window, "key-press-event", G_CALLBACK(key), nullptr);
    g_signal_connect(window, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), nullptr);
    bind(window, "hide", [] {
      endDrag();
      closeDialog();
      opt.save();
      RefreshToolbar2(0, commandId);
    });
    gtk_widget_realize(window);
    using OSWin = void *(*)(void *, const char *);
    auto os = swell ? reinterpret_cast<OSWin>(swell("SWELL_GetOSWindow")) : nullptr;
    if (os)
      if (auto parent = os(host->hwnd_main, "GdkWindow"))
        gdk_window_set_transient_for(gtk_widget_get_window(window), GDK_WINDOW(parent));
  }
  if (!syncProject())
    return;
  refresh();
  if (docker::preferred) {
    gtk_widget_hide(window);
    if (docker::add()) {
      RefreshToolbar2(0, commandId);
      return;
    }
    docker::preferred = false;
    SetExtState(section, "docked", "0", true);
    warn("Docker unavailable. Opened in a floating window.");
  }
  gtk_widget_show_all(window);
  gtk_window_present(GTK_WINDOW(window));
  if (!docker::view)
    gtk_widget_grab_focus(area);
  redraw();
  RefreshToolbar2(0, commandId);
}
bool hook(int id, int) {
  if (id == docker::command) {
    changeDock(!docker::preferred);
    return true;
  }
  if (id != commandId)
    return false;
  if (docker::view)
    docker::remove();
  else if (window && gtk_widget_get_visible(window))
    gtk_widget_hide(window);
  else
    show();
  return true;
}
int toggleState(int id) {
  if (id == docker::command)
    return docker::preferred;
  return id == commandId ? int(docker::view || (window && gtk_widget_get_visible(window))) : -1;
}
void mainMenu(const char *name, void *menu, int flag) {
  if (!flag && swell && name && !strcasecmp(name, "Main extensions")) {
    using Insert = void (*)(void *, int, unsigned, uintptr_t, const char *);
    auto fn = reinterpret_cast<Insert>(swell("SWELL_InsertMenu"));
    if (fn)
      fn(menu, -1, 0x400, commandId, "Sower");
  }
}
EXPORT int ReaperPluginEntry(void *, Host *h) {
  if (!h) {
    if (!host)
      return 0;
    host->Register("-accelerator", &docker::keys);
    host->Register("-timer", (void *)tick);
    host->Register("-hookcustommenu", (void *)mainMenu);
    host->Register("-toggleaction", (void *)toggleState);
    host->Register("-hookcommand", (void *)hook);
    host->Register("-gaccel", &action);
    host->Register("-gaccel", &docker::action);
    docker::remove();
    endDrag();
    stopPreview();
    closeDialog();
    if (popup)
      gtk_widget_destroy(popup);
    if (window) {
      opt.save();
      gtk_widget_destroy(window);
      area = window = nullptr;
    }
    for (auto &v : voices) {
      pthread_mutex_destroy(&v.reg.mutex);
    }
    host = nullptr;
    return 0;
  }
  if (h->caller_version != 0x20e || !h->GetFunc || !api::load(h))
    return 0;
  commandId = h->Register("command_id", (void *)"SOWER_LINUX");
  if (!commandId)
    return 0;
  host = h;
  action = {{0, 0, (unsigned short)commandId}, "Sower: Show/hide MIDI step sequencer"};
  for (auto &v : voices) {
    pthread_mutex_init(&v.reg.mutex, nullptr);
  }
  opt.load();
  loadLook();
  auto *saved = GetExtState(section, "docked");
  docker::preferred = saved && *saved == '1';
  docker::command = h->Register("command_id", (void *)"SOWER_DOCK");
  docker::action = {{0, 0, (unsigned short)docker::command}, "Sower: Toggle docking in REAPER Docker"};
  h->Register("gaccel", &docker::action);
  h->Register("gaccel", &action);
  h->Register("hookcommand", (void *)hook);
  h->Register("toggleaction", (void *)toggleState);
  h->Register("hookcustommenu", (void *)mainMenu);
  AddExtensionsMainMenu();
  h->Register("accelerator", &docker::keys);
  h->Register("timer", (void *)tick);
  return 1;
}

struct Processing {
  bool quantize = true, swing = false, extras = false, length = false, velocity = false;
  bool startRand = false, lenRand = false, velRand = false, first = false, on = false, off = false,
       range = false;
  int res = 16, windowPct = 100, swingPct = 15, lengthPct = 100, vel = 100, strength = 100, amount = 10,
      exclude = 16;
} proc;
void process() {
  auto &p = proc;
  double lo = startQN, hi = endQN;
  if (p.range) {
    double a = 0, b = 0;
    GetSet_LoopTimeRange2(proj, false, false, &a, &b, false);
    if (b <= a) {
      warn("Set a time selection in REAPER first");
      return;
    }
    lo = boundary(measure(toQN(a)));
    hi = boundary(measure(toQN(b) - .00001) + 1);
  }
  double unit = 4. / p.res * (opt.triplet ? 2. / 3 : 1.), strength = p.strength / 100.;
  double ex = 4. / p.exclude * (opt.triplet ? 2. / 3 : 1.);
  auto list = readNotes(lo, hi);
  // Work backwards per take to keep indices stable for deletions. Sort once afterwards.
  std::sort(list.begin(), list.end(), [](auto &a, auto &b) { return a.idx > b.idx; });
  std::set<Take *> dirty;
  std::set<std::pair<int, long long>> used;
  static std::mt19937 rng(std::random_device{}());
  auto jitter = [&]() { return std::uniform_real_distribution<double>(-1., 1.)(rng) * p.amount * .01; };
  for (auto &n : list) {
    if (!selected.count(n.row) || !writable(n))
      continue;
    double beginBar = boundary(measure(n.q)), local = n.q - beginBar;
    long long beatIndex = llround(local / ex);
    if ((p.first && fabs(local) < .0015) || (fabs(local - beatIndex * ex) < .0015 &&
                                             ((p.on && !(beatIndex & 1)) || (p.off && (beatIndex & 1)))))
      continue;
    double q = n.q, len = n.len;
    int v = n.vel;
    if (p.quantize) {
      int div = round(local / unit);
      double target = beginBar + div * unit;
      bool inside = fabs(target - q) <= unit * .005 * p.windowPct + eps;
      if (p.extras && (!inside || !used.insert({n.row, llround(target * 1000000)}).second)) {
        begin();
        if (MIDI_DeleteNote(n.take, n.idx))
          dirty.insert(n.take);
        continue;
      }
      if (inside) {
        if (p.swing && (div & 1))
          target += unit * p.swingPct * .01;
        q += (target - q) * strength;
      }
    }
    if (p.length)
      len += (unit * p.lengthPct * .01 - len) * strength;
    if (p.velocity)
      v += round((p.vel - v) * strength);
    if (p.startRand)
      q += unit * .5 * jitter();
    if (p.lenRand)
      len *= 1. + jitter();
    if (p.velRand)
      v += round(127 * jitter());
    q = clamp(q, lo, max(lo, hi - .002));
    if (fabs(n.q - q) < eps && fabs(n.len - len) < eps && v == n.vel)
      continue;
    if (changeNote(n, q, len, v, n.muted, true))
      dirty.insert(n.take);
  }
  for (auto *t : dirty)
    MIDI_Sort(t);
  changed();
}
GtkWidget *sliderControl(GtkWidget *g, int x, int y, int a, int b, int v, int span = 1) {
  auto *w = put(g, gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, a, b, 1), x, y, span);
  gtk_widget_set_size_request(w, 115, -1);
  gtk_scale_set_value_pos(GTK_SCALE(w), GTK_POS_RIGHT);
  gtk_scale_set_digits(GTK_SCALE(w), 0);
  gtk_range_set_value(GTK_RANGE(w), v);
  return w;
}
int rangeVal(GtkWidget *w) {
  return round(gtk_range_get_value(GTK_RANGE(w)));
}
void processor() {
  auto *g = form("MIDI processor", false);
  auto &p = proc;
  auto *q = check(g, 0, 0, "Quantize note position", p.quantize);
  auto *r = resolution(g, 1, 0, p.res);
  label(g, "Window %", 2, 0);
  auto *w = sliderControl(g, 3, 0, 0, 100, p.windowPct);
  auto *s = check(g, 0, 1, "Swing %", p.swing);
  auto *sv = sliderControl(g, 1, 1, 0, 75, p.swingPct);
  auto *e = check(g, 2, 1, "Delete extra notes", p.extras, 2);
  auto *l = check(g, 0, 2, "Align length to (%)", p.length);
  auto *lv = sliderControl(g, 1, 2, 1, 400, p.lengthPct, 3);
  auto *v = check(g, 0, 3, "Align velocity to", p.velocity);
  auto *vv = sliderControl(g, 1, 3, 1, 127, p.vel, 3);
  label(g, "Quantize amount %", 0, 4);
  auto *st = sliderControl(g, 1, 4, 0, 100, p.strength, 3);
  label(g, "Randomize", 0, 5);
  auto *rs = check(g, 1, 5, "Start time", p.startRand);
  auto *rl = check(g, 2, 5, "Length", p.lenRand);
  auto *rv = check(g, 3, 5, "Velocity", p.velRand);
  label(g, "Random amount %", 0, 6);
  auto *am = sliderControl(g, 1, 6, 0, 100, p.amount, 3);
  auto *f = check(g, 0, 7, "Exclude 1st beat", p.first);
  auto *on = check(g, 1, 7, "On-beats", p.on);
  auto *off = check(g, 2, 7, "Off-beats", p.off);
  auto *ex = resolution(g, 3, 7, p.exclude);
  auto *sel = check(g, 0, 8, "Process measures selected in arrange view", p.range, 4);
  buttons(
      g, 9, 4,
      [=] {
        auto &cfg = proc;
        cfg.quantize = checked(q);
        cfg.res = 4 << indexOf(r);
        cfg.windowPct = rangeVal(w);
        cfg.swing = checked(s);
        cfg.swingPct = rangeVal(sv);
        cfg.extras = checked(e);
        cfg.length = checked(l);
        cfg.lengthPct = rangeVal(lv);
        cfg.velocity = checked(v);
        cfg.vel = rangeVal(vv);
        cfg.strength = rangeVal(st);
        cfg.startRand = checked(rs);
        cfg.lenRand = checked(rl);
        cfg.velRand = checked(rv);
        cfg.amount = rangeVal(am);
        cfg.first = checked(f);
        cfg.on = checked(on);
        cfg.off = checked(off);
        cfg.exclude = 4 << indexOf(ex);
        cfg.range = checked(sel);
        process();
      },
      true);
}
