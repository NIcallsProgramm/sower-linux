#pragma once
#include "reaper_api.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <sstream>
#include <vector>
#include <random>
#include <chrono>
#include <tuple>
using namespace api;
using std::clamp;
using std::max;
using std::min;
using std::string;
using std::to_string;
using std::vector;
using Take = MediaItem_Take;
constexpr double eps = 1e-6;
const char *section = "SowerLinux";
ReaProject *proj = nullptr;
bool alive(ReaProject *p) {
  for (int i = 0; auto *q = EnumProjects(i, nullptr, 0); ++i)
    if (p == q)
      return true;
  return false;
}
string guid(MediaTrack *t) {
  char s[64] = {};
  if (t)
    guidToString(GetTrackGUID(t), s);
  return s;
}
string trackName(MediaTrack *t) {
  char s[1024] = {};
  if (t)
    GetTrackName(t, s, sizeof s);
  return t ? s : "[missing]";
}
string pitchName(int p) {
  const char *names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return names[p % 12] + to_string(p / 12 - 1);
}
struct Lane {
  string id;
  int ch = 0, pitch = 60;
  MediaTrack *tr = nullptr;
  string label;
  bool same(const Lane &b) const { return id == b.id && ch == b.ch && pitch == b.pitch; }
};
struct Options {
  int pitch = 60, ch = 0, velocity = 100, length = 90, limit = 64;
  bool expand = false, remove = false, autoRes = false, previewLabel = true, previewGrid = false,
       follow = false, triplet = false, panel = false;
  int res = 16, bars = 1, parameter = 0, zoom = 100;
  void save() {
    std::ostringstream s;
    s << pitch << ' ' << ch << ' ' << velocity << ' ' << length << ' ' << limit << ' ' << expand << ' '
      << remove << ' ' << autoRes << ' ' << previewLabel << ' ' << previewGrid << ' ' << follow << ' '
      << triplet << ' ' << panel << ' ' << res << ' ' << bars << ' ' << parameter << ' ' << zoom;
    SetExtState(section, "options", s.str().c_str(), true);
  }
  void load() {
    const char *v = GetExtState(section, "options");
    if (!v)
      return;
    std::istringstream s(v);
    Options o;
    if (s >> o.pitch >> o.ch >> o.velocity >> o.length >> o.limit >> o.expand >> o.remove >> o.autoRes >>
            o.previewLabel >> o.previewGrid >> o.follow >> o.triplet >> o.panel >> o.res >> o.bars >>
            o.parameter >> o.zoom &&
        o.pitch >= 0 && o.pitch < 128 && o.ch >= 0 && o.ch < 16 && o.velocity > 0 && o.velocity <= 127 &&
        o.length > 0 && o.length <= 400 && o.limit >= 4 && o.limit <= 128 && !(o.limit & (o.limit - 1)) &&
        o.res >= 4 && o.res <= o.limit && !(o.res & (o.res - 1)) &&
        (o.bars == 1 || o.bars == 2 || o.bars == 4) && o.parameter >= 0 && o.parameter < 3 &&
        o.zoom >= 75 && o.zoom <= 250)
      *this = o;
  }
} opt;
vector<Lane> multi, rows;
Lane mono;
bool single = false;
long long nextHashCheck = 0;
int bar = 0, active = 0, revision = -1, scrollY = 0, scrollX = 0;
std::set<int> selected;
double startQN, endQN, step;
int columns;
string warning;
long long now() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
long long warnUntil = 0;
void warn(const string &s) {
  warning = s;
  warnUntil = now() + 2700;
}
double toTime(double q) {
  return TimeMap2_QNToTime(proj, q);
}
double toQN(double t) {
  return TimeMap2_timeToQN(proj, t);
}
int measure(double q) {
  return max(0, TimeMap_QNToMeasures(proj, q + eps, nullptr, nullptr));
}
double boundary(int m) {
  double q = 0, end;
  TimeMap_GetMeasureInfo(proj, m, &q, &end, nullptr, nullptr, nullptr);
  return q;
}
void selectOne(int i) {
  active = max(0, i);
  selected = {active};
}
void selectAll() {
  selected.clear();
  for (int i = 0; i < (int)rows.size(); i++)
    selected.insert(i);
}
void saveLanes() {
  std::ostringstream s;
  auto write = [&](const Lane &r) {
    s << (r.id.empty() ? "-" : r.id) << ' ' << r.ch << ' ' << r.pitch << '\n';
  };
  s << single << ' ';
  write(mono);
  for (auto &r : multi)
    write(r);
  SetProjExtState(proj, section, "channels", s.str().c_str());
  MarkProjectDirty(proj);
}
void loadLanes() {
  multi.clear();
  single = false;
  mono = {};
  scrollX = scrollY = 0;
  selectOne(0);
  vector<char> data(65536);
  if (GetProjExtState(proj, section, "channels", data.data(), data.size())) {
    std::istringstream s(data.data());
    Lane r;
    auto read = [&] {
      return (s >> r.id >> r.ch >> r.pitch) && r.ch >= 0 && r.ch < 16 && r.pitch >= 0 && r.pitch < 128;
    };
    if ((s >> single) && read()) {
      mono = r;
      if (mono.id == "-")
        mono.id.clear();
      while (read() && multi.size() < 1024)
        multi.push_back(r);
    }
  }
  if (single) {
    selectOne(127 - mono.pitch);
    scrollY = max(0, active - 3);
  }
  bar = measure(toQN(GetCursorPositionEx(proj)));
}
void resolve() {
  std::map<string, MediaTrack *> tracks;
  for (int i = 0; i < CountTracks(proj); ++i) {
    auto *t = GetTrack(proj, i);
    tracks[guid(t)] = t;
  }
  rows.clear();
  if (single)
    for (int i = 127; i >= 0; --i) {
      rows.push_back(mono);
      rows.back().pitch = i;
    }
  else
    rows = multi;
  for (auto &r : rows) {
    r.tr = tracks[r.id];
    auto *n = r.tr ? GetTrackMIDINoteNameEx(proj, r.tr, r.pitch, r.ch) : nullptr;
    r.label = trackName(r.tr) + " " + (n && *n ? string(n) : pitchName(r.pitch));
  }
  if (active >= (int)rows.size())
    selectOne(max(0, int(rows.size()) - 1));
}
// Some deferred ReaScripts update MIDI without advancing the project change counter.
std::map<MediaTrack *, string> hashes;
string trackHash(MediaTrack *track) {
  char buf[128] = {};
  if (!ValidatePtr2(proj, track, "MediaTrack*"))
    return "-";
  MIDI_GetTrackHash(track, true, buf, sizeof buf);
  return buf;
}
bool midiChanged() {
  for (auto &[t, h] : hashes)
    if (trackHash(t) != h)
      return true;
  return false;
}
struct Note {
  Take *take;
  MediaItem *item;
  int idx, row, vel;
  double q, len, lo, hi;
  bool muted, repeat;
};
vector<Note> notes;
std::map<std::pair<int, int>, int> cells;
double itemStart(MediaItem *it) {
  return GetMediaItemInfo_Value(it, "D_POSITION");
}
double itemEnd(MediaItem *it) {
  return itemStart(it) + GetMediaItemInfo_Value(it, "D_LENGTH");
}
bool locked(MediaItem *it) {
  return int(GetMediaItemInfo_Value(it, "C_LOCK")) & 1;
}
double loopLength(MediaItem *item, Take *t) {
  if (!GetMediaItemInfo_Value(item, "B_LOOPSRC"))
    return 0;
  bool qn = false;
  double len = GetMediaSourceLength(GetMediaItemTake_Source(t), &qn);
  double rate = GetMediaItemTakeInfo_Value(t, "D_PLAYRATE");
  return qn && len > 0 && rate > 0 ? len / rate : 0;
}
vector<Note> readNotes(double a, double b) {
  vector<Note> result;
  std::map<MediaTrack *, std::map<int, int>> lookup;
  for (int i = 0; i < (int)rows.size(); i++) {
    auto &r = rows[i];
    if (r.tr)
      lookup[r.tr][128 * r.ch + r.pitch] = i;
  }
  for (auto &[tr, m] : lookup) {
    int count = CountTrackMediaItems(tr);
    for (int i = 0; i < count; i++) {
      auto *it = GetTrackMediaItem(tr, i);
      double lo = toQN(itemStart(it)), hi = toQN(itemEnd(it));
      if (lo >= b - eps || hi <= a + eps)
        continue;
      Take *t = GetActiveTake(it);
      if (!t || !TakeIsMIDI(t))
        continue;
      int num = 0;
      MIDI_CountEvts(t, &num, nullptr, nullptr);
      double period = loopLength(it, t);
      // Long, non-repeating takes are sorted by note start. Seek to the first visible note.
      if (period > eps && MIDI_GetProjQNFromPPQPos(t, 0) + period >= hi - eps)
        period = 0;
      int firstIndex = 0;
      if (period <= eps && num > 128) {
        int stop = num;
        double wanted = MIDI_GetPPQPosFromProjQN(t, max(lo, a) - eps);
        while (firstIndex < stop) {
          int mid = (firstIndex + stop) / 2;
          double ppq;
          if (!MIDI_GetNote(t, mid, nullptr, nullptr, &ppq, nullptr, nullptr, nullptr, nullptr)) {
            firstIndex = 0;
            break;
          }
          if (ppq < wanted)
            firstIndex = mid + 1;
          else
            stop = mid;
        }
      }
      double endPPQ = MIDI_GetPPQPosFromProjQN(t, b - eps);
      for (int k = firstIndex; k < num; ++k) {
        int ch, p, v;
        bool mute;
        double x, y;
        if (!MIDI_GetNote(t, k, nullptr, &mute, &x, &y, &ch, &p, &v))
          continue;
        if (period <= eps && x >= endPPQ)
          break;
        auto pos = m.find(128 * ch + p);
        if (pos == m.end())
          continue;
        double q = MIDI_GetProjQNFromPPQPos(t, x), len = MIDI_GetProjQNFromPPQPos(t, y) - q;
        double first = q;

        if (period > eps)
          first += max(0., ceil((max(a, lo) - eps - q) / period)) * period;
        for (double time = first; time < min(b, hi) - eps; time += period) {
          if (time >= max(a, lo) - eps)
            result.push_back({t, it, k, pos->second, v, time, len, lo, hi, mute, time > q + eps});
          if (period <= eps)
            break;
          if (result.size() > 250000) {
            warn("Too many MIDI events");
            return {};
          }
        }
      }
    }
  }
  return result;
}
int column(double q) {
  return clamp(int(std::round((q - startQN) / step)), 0, columns - 1);
}
double grid(int c) {
  return startQN + c * step;
}
Note *findNote(int r, int c) {
  auto it = cells.find({r, c});
  return it == cells.end() ? nullptr : &notes[it->second];
}
void refresh(bool autoExpand = false, bool tracks = true) {
  if (tracks)
    resolve();
  startQN = boundary(bar);
  endQN = boundary(bar + opt.bars);
  if (endQN <= startQN)
    endQN = startQN + 4 * opt.bars;
  notes = readNotes(startQN, endQN);
  for (;;) {
    step = 4.0 / opt.res * (opt.triplet ? 2. / 3 : 1.);
    columns = clamp((int)ceil((endQN - startQN) / step - eps), 1, 65536);
    cells.clear();
    bool need = false;
    for (int i = 0; i < (int)notes.size(); i++) {
      auto &n = notes[i];
      int c = column(n.q);
      if (std::abs(n.q - grid(c)) > .28 * step || findNote(n.row, c))
        need = true;
      if (!findNote(n.row, c) || std::abs(n.q - grid(c)) < std::abs(findNote(n.row, c)->q - grid(c)))
        cells[{n.row, c}] = i;
    }
    if (!(need && autoExpand && opt.autoRes && opt.res < opt.limit))
      break;
    opt.res *= 2;
  }
  hashes.clear();
  for (auto &r : rows)
    if (r.tr && !hashes.count(r.tr))
      hashes[r.tr] = trackHash(r.tr);
  nextHashCheck = now() + 350;
  revision = GetProjectStateChangeCount(proj);
}
ReaProject *editing = nullptr;
void begin() {
  if (!editing) {
    editing = proj;
    Undo_BeginBlock2(proj);
  }
}
void finish() {
  if (editing && alive(editing)) {
    Undo_EndBlock2(editing, "Sower: edit MIDI", -1);
    UpdateArrange();
  }
  editing = nullptr;
}
bool writable(const Note &n) {
  if (!ValidatePtr2(proj, n.take, "MediaItem_Take*") || !ValidatePtr2(proj, n.item, "MediaItem*"))
    return false;
  if (locked(n.item)) {
    warn("Item is locked");
    return false;
  }
  if (n.repeat) {
    warn("Edit the first iteration of this loop");
    return false;
  }
  int ch, p;
  double position;
  if (n.row < 0 || n.row >= (int)rows.size() ||
      !MIDI_GetNote(n.take, n.idx, nullptr, nullptr, &position, nullptr, &ch, &p, nullptr) ||
      ch != rows[n.row].ch || p != rows[n.row].pitch ||
      fabs(MIDI_GetProjQNFromPPQPos(n.take, position) - n.q) > eps) {
    warn("MIDI changed. Please try again.");
    return false;
  }
  return true;
}
void eraseNote(Note n) {
  if (!writable(n))
    return;
  begin();
  if (!MIDI_DeleteNote(n.take, n.idx))
    return;
  if (opt.remove && CountTakes(n.item) == 1) {
    int a = -1, b = -1, c = -1;
    MIDI_CountEvts(n.take, &a, &b, &c);
    if (!a && !b && !c)
      DeleteTrackMediaItem(GetMediaItem_Track(n.item), n.item);
  }
}
bool changeNote(Note n, double q, double len, int v, bool mute, bool deferSort = false) {
  if (!writable(n))
    return false;
  q = clamp(q, n.lo, max(n.lo, n.hi - .002));
  double x = MIDI_GetPPQPosFromProjQN(n.take, q);
  double y = max(x + 1, MIDI_GetPPQPosFromProjQN(n.take, q + max(.001, len)));
  v = clamp(v, 1, 127);
  begin();
  return MIDI_SetNote(n.take, n.idx, nullptr, &mute, &x, &y, nullptr, nullptr, &v, &deferSort);
}
bool insertNote(int row, double q, double len, int vel, bool muted = false) {
  if (row < 0 || row >= (int)rows.size())
    return false;
  auto &r = rows[row];
  MediaTrack *tr = r.tr;
  if (!tr || !ValidatePtr2(proj, tr, "MediaTrack*")) {
    warn("Select a track for this channel");
    return false;
  }
  MediaItem *it = nullptr, *prev = nullptr;
  double left = boundary(measure(q)), right = boundary(measure(q) + 1), last = -1;
  bool occupied = false;
  for (int i = 0; i < CountTrackMediaItems(tr); i++) {
    MediaItem *p = GetTrackMediaItem(tr, i);
    double a = toQN(itemStart(p)), b = toQN(itemEnd(p));
    if (a <= q + eps && b > q + eps) {
      occupied = true;
      auto *t = GetActiveTake(p);
      if (t && TakeIsMIDI(t)) {
        it = p;
        break;
      }
    } else if (b <= q + eps && b > last) {
      last = b;
      left = max(left, b);
      prev = p;
    } else if (a > q + eps)
      right = min(right, a);
  }
  if (!it && occupied) {
    warn("No editable MIDI take here");
    return false;
  }
  if (it && locked(it)) {
    warn("Item is locked");
    return false;
  }
  if (!it && opt.expand && prev && !locked(prev) && CountTakes(prev) == 1) {
    Take *t = GetActiveTake(prev);
    if (t && TakeIsMIDI(t)) {
      double a = toQN(itemStart(prev)), period = loopLength(prev, t);
      if (!period || last - a <= period + eps) {
        begin();
        if (MIDI_SetItemExtents(prev, a, right))
          it = prev;
      }
    }
  }
  bool created = false;
  if (!it) {
    if (right - left < eps)
      return false;
    begin();
    bool qn = true;
    it = CreateNewMIDIItemInProj(tr, left, right, &qn);
    if (!it) {
      warn("Could not create MIDI item");
      return false;
    }
    SetMediaItemInfo_Value(it, "B_LOOPSRC", 0);
    created = true;
  }
  auto *t = GetActiveTake(it);
  if (!t || !TakeIsMIDI(t))
    return false;
  double period = loopLength(it, t);
  if (period > eps && q >= MIDI_GetProjQNFromPPQPos(t, 0) + period - eps) {
    warn("Edit the first iteration of this loop");
    return false;
  }
  double x = MIDI_GetPPQPosFromProjQN(t, q);
  double y = max(x + 1, MIDI_GetPPQPosFromProjQN(t, min(q + len, toQN(itemEnd(it)))));
  begin();
  if (MIDI_InsertNote(t, false, muted, x, y, r.ch, r.pitch, clamp(vel, 1, 127), nullptr))
    return true;
  if (created)
    DeleteTrackMediaItem(tr, it);
  warn("Could not insert MIDI note");
  return false;
}
struct Clip {
  int lane, vel;
  double offset, len;
  bool mute;
};
vector<Clip> clipboard;
int clipRows = 0;
void copyRows() {
  clipboard.clear();
  clipRows = 0;
  for (int r : selected) {
    for (auto &n : notes)
      if (n.row == r)
        clipboard.push_back({clipRows, n.vel, n.q - startQN, n.len, n.muted});
    ++clipRows;
  }
}
void clearRows(const std::set<int> &targets) {
  auto list = notes;
  std::sort(list.begin(), list.end(), [](auto &a, auto &b) { return a.idx > b.idx; });
  for (auto &n : list)
    if (targets.count(n.row))
      eraseNote(n);
}
void pasteRows() {
  if (clipboard.empty())
    return;
  vector<int> dest(selected.begin(), selected.end());
  if (dest.size() == 1)
    for (int i = 1; i < clipRows && active + i < (int)rows.size(); i++)
      dest.push_back(active + i);
  // Resolve replacements before inserts. Inserting would renumber later note indices.
  vector<std::pair<int, Clip>> additions;
  for (auto &c : clipboard)
    for (int i = c.lane; i < (int)dest.size(); i += clipRows) {
      if (startQN + c.offset >= endQN - eps)
        continue;
      int r = dest[i];
      if (r < 0 || r >= (int)rows.size())
        continue;
      auto *n = findNote(r, column(startQN + c.offset));
      if (n && fabs(n->q - startQN - c.offset) < eps)
        changeNote(*n, n->q, c.len, c.vel, c.mute);
      else
        additions.push_back({r, c});
    }
  for (auto &[r, c] : additions)
    insertNote(r, startQN + c.offset, c.len, c.vel, c.mute);
}

// A short, silent PCM source carrying only a MIDI note pair to the track FX.
struct Audition : PCM_source {
  int ch = 0, p = 0, v = 0;
  PCM_source *Duplicate() override { return new Audition(*this); }
  bool IsAvailable() override { return true; }
  const char *GetType() override { return "MIDI"; }
  bool SetFileName(const char *) override { return false; }
  int GetNumChannels() override { return 0; }
  double GetSampleRate() override { return 0; }
  double GetLength() override { return .35; }
  int PropertiesWindow(HWND) override { return 0; }
  void GetSamples(PCM_source_transfer_t *b) override {
    b->samples_out = b->length;
    if (b->samples && b->nch > 0)
      std::fill_n(b->samples, b->length * b->nch, 0.);
    if (!b->midi_events)
      return;
    for (int i = 0; i < 2; ++i) {
      int offset = (int)llround((i * .19 - b->time_s) * b->samplerate);
      if (offset >= 0 && offset < b->length) {
        MIDI_event_t e = {
            offset,
            3,
            {(unsigned char)((i ? 128 : 144) | ch), (unsigned char)p, (unsigned char)(i ? 0 : v), 0}};
        b->midi_events->AddItem(&e);
      }
    }
  }
  void GetPeakInfo(PCM_source_peaktransfer_t *) override {}
  void SaveState(ProjectStateContext *) override {}
  int LoadState(const char *, ProjectStateContext *) override { return -1; }
  void Peaks_Clear(bool) override {}
  int PeaksBuild_Begin() override { return 0; }
  int PeaksBuild_Run() override { return 0; }
  void PeaksBuild_Finish() override {}
};
// Keep a preview registered until the matching note-off has been delivered.
// Do not restart a still-playing source when the mouse crosses another cell.
struct Voice {
  Audition source;
  preview_register_t reg{};
  ReaProject *project = nullptr;
  long long deadline = 0;
} voices[16];
void stopPreview(bool expiredOnly = false) {
  for (auto &v : voices) {
    if (!v.project || (expiredOnly && now() < v.deadline))
      continue;
    if (alive(v.project))
      StopTrackPreview2(v.project, &v.reg);
    v.project = nullptr;
  }
}
void audition(int r, int velocity) {
  if (r < 0 || r >= (int)rows.size() || !rows[r].tr)
    return;
  auto &row = rows[r];
  for (auto &v : voices)
    if (!v.project) {
      v.source.ch = row.ch;
      v.source.p = row.pitch;
      v.source.v = velocity;
      auto &pr = v.reg;
      pr.src = &v.source;
      pr.m_out_chan = -1;
      pr.preview_track = row.tr;
      pr.curpos = 0;
      pr.volume = 1;
      if (PlayTrackPreview2(proj, &pr)) {
        v.project = proj;
        v.deadline = now() + 500;
      }
      return;
    }
}
