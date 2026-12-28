#pragma once
// Shared geometry and hit targets for every skin. Classic keeps Sower's original brass controls.
struct Skin {
  const char *name;
  int base, strip, panel, edge, ink, soft, accent, play, idle, alt;
  std::array<int, 6> lanes;
};
enum Look { Classic, Studio, Aurora, Carbon, Porcelain };
constexpr Skin skins[] = {{"Sower Classic",
                           0x383129,
                           0x51483c,
                           0x51483c,
                           0x91836b,
                           0xece2ce,
                           0xb4a58b,
                           0xffdc8a,
                           0xffdf8d,
                           0x746544,
                           0x746544,
                           {}},
                          {"FL Studio",
                           0x353f46,
                           0x4e5b64,
                           0x505e68,
                           0x273038,
                           0xe2e8ee,
                           0xb5c2ca,
                           0xffaa46,
                           0xaff073,
                           0x66727a,
                           0x936968,
                           {0xf69770, 0xf0c573, 0x95c674, 0x75c6cb, 0x8ea9d0, 0xd397be}},
                          {"Aurora",
                           0x111323,
                           0x1b1f36,
                           0x20253f,
                           0x313854,
                           0xebeefa,
                           0x9fa9ca,
                           0x74f5d5,
                           0xffdf89,
                           0x282e4a,
                           0x343854,
                           {0x65ecd3, 0x81bdff, 0xad9cff, 0xf498dc, 0xff9b95, 0xffcf7b}},
                          {"Carbon",
                           0x161718,
                           0x262729,
                           0x303135,
                           0x414245,
                           0xf5f1e9,
                           0xb9b7b1,
                           0xff883e,
                           0xffdc86,
                           0x333538,
                           0x424447,
                           {0xff7f33, 0xff913e, 0xffac50, 0xffbf64, 0xff965e, 0xff824e}},
                          {"Porcelain",
                           0xe8eced,
                           0xf9faf9,
                           0xffffff,
                           0xc6cfd1,
                           0x1d3442,
                           0x536d77,
                           0x036c79,
                           0xd75228,
                           0xd3dddf,
                           0xc3d1d6,
                           {0x087c81, 0x356fb1, 0x6b60b5, 0xb74868, 0xcd622a, 0x497f52}}};
int look = Classic;
const Skin &skin() {
  return skins[look];
}
int mix(int a, int b, double f) {
  auto part = [&](int n) {
    return int(std::round(((a >> n) & 255) * (1 - f) + ((b >> n) & 255) * f)) << n;
  };
  return part(0) | part(8) | part(16);
}
int laneColor(int i) {
  return skin().lanes[max(0, i) % 6];
}
void loadLook() {
  const char *v = GetExtState(section, "theme");
  if (v)
    for (int i = 0; i < int(std::size(skins)); i++)
      if (!strcmp(v, skins[i].name))
        look = i;
}
void setLook(int i) {
  if (i < 0 || i >= int(std::size(skins)))
    return;
  look = i;
  SetExtState(section, "theme", skin().name, true);
  hot = hoverRow = hoverCol = -1;
  redraw();
}
void stroke(double x, double y, double x2, double y2, int c, double w = 1.5) {
  color(c);
  cairo_set_line_width(cr, w);
  cairo_move_to(cr, x, y);
  cairo_line_to(cr, x2, y2);
  cairo_stroke(cr);
}
void skinButtons() {
  auto &s = skin();
  for (int i = 11; i <= 12; ++i) {
    int x = toolsX[i - 1];
    bool active = i == 12 && docker::view;
    if (i == hot || active)
      roundBox(x + 1, 3, 23, 24, 4, mix(s.strip, s.accent, .17));
    int ink = i == hot || active ? s.accent : s.ink;
    if (i == 11) {
      int a = look == Classic ? 0xffc575 : s.accent;
      dot(x + 9, 12, 4, a);
      dot(x + 17, 12, 4, look == Classic ? 0xa5c1a2 : laneColor(2));
      dot(x + 9, 20, 4, look == Classic ? 0xd99470 : laneColor(3));
      dot(x + 17, 20, 4, s.ink);
    } else {
      roundBox(x + 5, 8, 16, 14, 2, ink);
      rect(x + 7, 10, 12, 10, i == hot || active ? mix(s.strip, s.accent, .17) : s.strip);
      rect(x + 8, 16, 10, 3, ink);
    }
  }
}
void modernHeader() {
  auto &s = skin();
  rect(0, 0, W, top, s.strip);
  rect(0, top - 1, W, 1, s.edge);
  rect(left - 2, 4, 1, 22, s.edge);
  for (int i = 0; i <= 10; i++) {
    bool active =
        (i == 5 && opt.follow) || (i == 8 && opt.panel) || (i == 4 && (opt.triplet || opt.bars != 1));
    int x = i ? toolsX[i - 1] : 0;
    if (i == hot || active)
      roundBox(x + 1, 3, toolsX[i] - x - 2, 24, 4, mix(s.strip, s.accent, .18));
  }
  auto ink = [&](int i) {
    return i == hot || (i == 5 && opt.follow) || (i == 8 && opt.panel) ? s.accent : s.ink;
  };
  for (int i = 0; i < 3; i++) {
    rect(10, 9 + i * 5, 3, 3, s.accent);
    rect(15, 9 + i * 5, 9, 3, s.accent);
  }
  text(32, 15, 127, single ? (rows.empty() ? "single" : trackName(rows.front().tr)) : "Multi", 12,
       ink(0));
  triangle(171, 15, 5, 1, s.soft);
  for (int i : {1, 3}) {
    int x = i == 1 ? 196 : 256, d = i == 1 ? 1 : -1;
    stroke(x + 3 * d, 10, x - 2 * d, 15, ink(i), 2);
    stroke(x - 2 * d, 15, x + 3 * d, 20, ink(i), 2);
  }
  text(208, 15, 36, to_string(bar + 1), bar > 999 ? 9 : 12, ink(2), 1);
  if (opt.triplet || opt.bars != 1)
    text(268, 15, 21, to_string(opt.bars) + (opt.triplet ? "T" : ""), 11, s.accent, 1);
  else {
    triangle(279, 11, 5, 3, ink(4));
    triangle(279, 20, 5, 1, ink(4));
  }
  color(ink(5));
  cairo_set_line_width(cr, 1.7);
  cairo_arc(cr, 300, 15, 6, .3, 5.6);
  cairo_stroke(cr);
  triangle(305, 12, 4, 1, ink(5));
  text(312, 15, 31, to_string(opt.res), 12, ink(6), 1);
  if (opt.expand) {
    triangle(349, 15, 5, 2, ink(7));
    triangle(360, 15, 5, 0, ink(7));
    rect(348, 14, 13, 2, ink(7));
  } else {
    rect(348, 9, 2, 12, ink(7));
    rect(359, 9, 2, 12, ink(7));
    rect(351, 14, 7, 2, ink(7));
    rect(354, 11, 1.5, 8, ink(7));
  }
  for (int j = 0; j < 4; j++) {
    int h = std::array<int, 4>{7, 14, 9, 12}[j];
    roundBox(370 + j * 4, 22 - h, 2.5, h, 1, ink(8));
  }
  text(389, 14, 22, "ƒ", 18, ink(9), 1);
  text(411, 15, 26, "⚙", 18, ink(10), 1);
  if (W > 678) {
    text(494, 15, W - 600, skin().name, 11, s.soft, 0, false);
    text(W - 97, 15, 84, "S O W E R", 11, s.soft, 2);
  }
}
void modernLane(int r, int y) {
  auto &s = skin();
  int a = laneColor(r);
  bool sel = selected.count(r);
  int panel = mix(s.panel, a, sel ? .12 : 0.);
  if (look == Studio) {
    rect(0, y, left, rh, s.base);
    roundBox(7, y + 2, 149, 26, 4, s.edge);
    fill(8, y + 3, 147, 23, {{0, mix(panel, 0xffffff, .16)}, {.2, panel}, {1, mix(panel, 0, .16)}});
    rect(9, y + 4, 4, 21, a);
    text(19, y + 15, 131, rows[r].label, 11, s.ink, 1);
    roundBox(162, y + 3, 13, 24, 4, 0x253139);
    roundBox(164, y + 5, 9, 20, 3, sel ? 0x9fed76 : 0x47575c);
    if (sel)
      rect(166, y + 6, 5, 1, 0xd8fcca);
  } else {
    roundBox(4, y + 2, 174, 26, look == Carbon ? 2 : 6, panel);
    if (look == Carbon)
      rect(5, y + 4, 3, 22, sel ? a : s.soft);
    int number = (r + 1);
    text(10, y + 15, 24, (number < 10 ? "0" : "") + to_string(number), 10, sel ? a : s.soft, 1);
    text(39, y + 15, 117, rows[r].label, 11, rows[r].tr ? s.ink : s.play);
    if (look == Carbon) {
      roundBox(161, y + 9, 12, 12, 2, s.base);
      roundBox(163, y + 11, 8, 8, 1, sel ? a : s.edge);
    } else {
      dot(167, y + 15, 5.5, sel ? a : s.soft);
      dot(167, y + 15, 4, panel);
      if (sel)
        dot(167, y + 15, 2.5, a);
    }
  }
  if (active == r)
    rect(0, y + 6, 2, 18, look == Studio ? s.play : a);
}
void pad(int x, int y, int r, int c, Note *n) {
  auto &s = skin();
  int a = laneColor(r);
  bool alternate = int(floor(c * step + eps)) % 2;
  bool on = n && !n->muted, hover = r == hoverRow && c == hoverCol;
  int idle = alternate ? s.alt : s.idle;
  double power = on ? n->vel / 127. : 0.;
  bool current = c == playCol;
  if (current)
    rect(x, y, cw, rh, mix(s.base, s.play, .19));
  int w = cw - 4;
  if (look == Studio) {
    int lit = alternate ? 0xff908d : 0xe3e6d8;
    int face = on ? mix(idle, lit, .5 + power * .5) : idle;
    if (hover)
      face = mix(face, 0xffffff, .19);
    roundBox(x + 1, y + 2, cw - 2, 26, 4, s.edge);
    roundBox(x + 2, y + 3, w, 23, 3, mix(face, 0, .23));
    roundBox(x + 2, y + 3, w, 21, 3, face);
    rect(x + 4, y + 4, w - 4, 1, mix(face, 0xffffff, .37));
    rect(x + 3, y + 22, w - 2, 2, mix(face, 0, .1));
    if (on)
      roundBox(x + 4, y + 6, w - 4, 4, 1, mix(face, 0xffffff, .15));
  } else if (look == Carbon) {
    roundBox(x + 1, y + 3, cw - 2, 25, 2, 0x090a0b);
    int face = on ? mix(idle, a, .54 + .46 * power) : idle;
    fill(x + 2, y + 4, w, 21,
         {{0, mix(face, 0xffffff, hover ? .3 : .13)}, {.18, face}, {1, mix(face, 0, .14)}});
    rect(x + 4, y + 7, w - 4, 2, on ? 0xffeec7 : 0x242427);
    if (on)
      rect(x + 4, y + 21, w - 4, 1, mix(a, 0, .25));
  } else {
    int face = on ? mix(idle, a, .47 + .53 * power) : idle;
    if (hover)
      face = mix(face, on ? s.strip : a, .27);
    int radius = look == Aurora ? 5 : 9;
    roundBox(x + 2, y + 4, w, 22, radius, face);
    if (on && look == Aurora)
      roundBox(x + 5, y + 7, w - 6, 2, 1, mix(face, 0xffffff, .5));
    if (on && look == Porcelain)
      dot(x + cw * .5, y + 15, 2.2, 0xfdfdfb);
  }
  if (n && n->muted)
    rect(x + 5, y + 14, w - 6, 2, s.soft);
  if (current)
    roundBox(x + 3, y + 27, cw - 6, 2, 1, s.play);
}
void modernValue(int x, int y, int c, int height) {
  auto &s = skin();
  auto *n = findNote(active, c);
  int a = look == Studio ? s.accent : laneColor(active);
  int h = height - 10, z = opt.parameter == 1 ? h / 2 : 0;
  if (beat(c))
    rect(x, y, 1, height, s.edge);
  if (c == playCol)
    rect(x + 1, y, cw - 2, height, mix(s.base, s.play, .10));
  for (int j = 1; j < 4; j++)
    rect(x + 1, y + 5 + h * j / 4, cw - 1, 1, s.edge);
  if (!n)
    return;
  double ratio = opt.parameter == 0   ? n->vel / 127.
                 : opt.parameter == 1 ? .5 + (n->q - grid(c)) / step
                                      : n->len / (step * 2);
  int size = clamp(int(ratio * h + .5), 1, h), v = y + 5 + h - max(z, size), len = max(1, abs(size - z)),
      w = max(4, cw / 2);
  int mid = x + cw / 2;
  if (look == Studio || look == Porcelain) {
    rect(mid - 1, v, 3, len, a);
    dot(mid + .5, y + 5 + h - size, 3.5, a);
  } else if (look == Carbon) {
    for (int j = 0; j < len; j += 5)
      rect(mid - w / 2, v + len - min(j + 4, len), w, min(4, len - j), a);
  } else {
    fill(mid - w / 2, v, w, len, {{0, a}, {1, mix(s.base, a, .24)}});
    rect(mid - w / 2, v, w, 2, a);
  }
}
