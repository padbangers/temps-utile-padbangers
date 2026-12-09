#ifndef TU_OUTPUTS_DISPLAY_H_
#define TU_OUTPUTS_DISPLAY_H_

// "Outputs" screensaver page: one 42x32 cell per channel (3 x 2 grid).
// Only depends on a weegfx-like graphics object, so it can also be
// compiled on a desktop machine to preview the screen.

#include <stdint.h>
#include <math.h>

namespace TU {
namespace outputs_display {

enum ViewKind : uint8_t {
  VIEW_GATE,     // MULT, BURST: blinking circle
  VIEW_RANDOM,   // RAND: die
  VIEW_LOGIC,    // LOGIC: circle + operator
  VIEW_EUCLID,   // EUCL: ring of steps with a hand
  VIEW_SEQ,      // SEQ: 4x4 step grid
  VIEW_LFSR,     // LFSR: 4x4 register bits
  VIEW_BAR,      // DAC voltage (LFO, BIN, RAND, T_M, LGTC): bar from zero
  VIEW_CV_SEQ,   // DAC SEQ: pitch bars
  VIEW_ENV       // DAC ENV: curve + dot
};

enum EnvShape : uint8_t { SHAPE_AD, SHAPE_AR, SHAPE_ADSR };
enum EnvStage : uint8_t { STAGE_IDLE, STAGE_ATTACK, STAGE_DECAY, STAGE_SUSTAIN, STAGE_RELEASE };

struct ChannelView {
  ViewKind kind;
  bool active;            // gate high or recently fired
  uint8_t die;            // RAND: face 1..6
  const char *label;      // LOGIC: operator name
  uint8_t length;         // EUCL n / SEQ, LFSR, CV SEQ length
  uint8_t hits;           // EUCL k
  uint8_t offset;         // EUCL offset
  uint8_t step;           // current step
  uint16_t mask;          // SEQ pattern / LFSR register
  int32_t value;          // BAR: -32768..32767 (bipolar) or 0..32767 (unipolar)
  bool unipolar;
  int16_t pitches[16];    // CV SEQ
  // envelope
  uint8_t env_shape, env_stage;
  int32_t env_level;      // 0..32768
  uint8_t attack, decay, sustain, release; // parameter indices 0..255
  // LFO (editor)
  uint8_t lfo_shape;      // LFO_SHAPES order: sine, tri, ramp, saw, square, S&H, smooth
  uint32_t lfo_phase;     // running phase, full cycle = 2^32
  uint8_t lfo_phase_pct;  // phase offset 0..99 %
  uint8_t lfo_level;      // amplitude 1..255 (255 = 4 V)
  int8_t lfo_offset;      // volts
};

static constexpr int kCellW = 42;
static constexpr int kCellH = 32;

/* ---------- small drawing helpers ---------- */

template <typename G>
void FillCircle(G &gfx, int cx, int cy, int r) {
  for (int dy = -r; dy <= r; ++dy) {
    int dx = 0;
    while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) ++dx;
    gfx.drawHLine(cx - dx, cy + dy, 2 * dx + 1);
  }
}

// sin(2*pi*i/64) * 127
static const int8_t kSin64[64] = {
     0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 126,
   127, 126, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
     0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-126,
  -127,-126,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12
};

// point i of n on a circle, starting at 12 o'clock, clockwise
static inline void RingPoint(int i, int n, int cx, int cy, int r, int &x, int &y) {
  int a = (i * 64 + n / 2) / n;
  x = cx + (kSin64[a & 63] * r + 63) / 127;
  y = cy - (kSin64[(a + 16) & 63] * r + 63) / 127;
}

/* ---------- views ---------- */

template <typename G>
void DrawGate(G &gfx, int x, int y, const ChannelView &v) {
  if (v.active)
    FillCircle(gfx, x + 26, y + 16, 10);
  else
    gfx.drawCircle(x + 26, y + 16, 10);
}

template <typename G>
void DrawLogic(G &gfx, int x, int y, const ChannelView &v) {
  if (v.active)
    FillCircle(gfx, x + 32, y + 16, 8);
  else
    gfx.drawCircle(x + 32, y + 16, 8);
  if (v.label) {
    gfx.setPrintPos(x + 1, y + 23);
    gfx.print(v.label);
  }
}

template <typename G>
void DrawDie(G &gfx, int x, int y, const ChannelView &v) {
  const int s = 19, x0 = x + 17, y0 = y + 7;
  if (v.active) gfx.drawRect(x0, y0, s, s); else gfx.drawFrame(x0, y0, s, s);
  // pip positions on a 3x3 grid
  static const uint16_t kFaces[7] = { 0, 0x010, 0x101, 0x111, 0x145, 0x155, 0x16D };
  uint16_t face = kFaces[v.die > 6 ? 6 : v.die];
  for (int i = 0; i < 9; ++i) {
    if (!(face & (1 << i))) continue;
    int px = x0 + 4 + (i % 3) * 5, py = y0 + 4 + (i / 3) * 5;
    if (v.active) gfx.clearRect(px, py, 2, 2); else gfx.drawRect(px, py, 2, 2);
  }
}

template <typename G>
void DrawEuclid(G &gfx, int x, int y, const ChannelView &v) {
  const int cx = x + 26, cy = y + 16, r = 13;
  const int n = v.length ? v.length : 1;
  for (int i = 0; i < n; ++i) {
    int px, py;
    RingPoint(i, n, cx, cy, r, px, py);
    bool hit = ((i + v.offset) * v.hits) % n < v.hits;
    if (hit) gfx.drawRect(px - 1, py - 1, 3, 3); else gfx.setPixel(px, py);
  }
  int hx, hy;
  RingPoint(v.step % n, n, cx, cy, r - 4, hx, hy);
  gfx.drawLine(cx, cy, hx, hy);
  if (v.active) FillCircle(gfx, cx, cy, 3);
}

template <typename G>
void DrawGrid(G &gfx, int x, int y, const ChannelView &v, int frame_step) {
  const int x0 = x + 14, y0 = y + 3;
  for (int i = 0; i < 16 && i < v.length; ++i) {
    int px = x0 + (i % 4) * 7, py = y0 + (i / 4) * 7;
    if (v.mask & (1 << i)) gfx.drawRect(px, py, 5, 5); else gfx.setPixel(px + 2, py + 2);
    if (i == frame_step) gfx.drawFrame(px - 1, py - 1, 7, 7);
  }
  if (v.active) FillCircle(gfx, x + 6, y + 22, 3); else gfx.drawCircle(x + 6, y + 22, 3);
}

template <typename G>
void DrawBar(G &gfx, int x, int y, const ChannelView &v) {
  const int bx = x + 20, bw = 12;
  if (v.unipolar) {
    const int base = y + 30, span = 27;
    int h = (v.value * span) / 32768;
    if (h < 0) h = 0;
    gfx.drawHLine(x + 12, base, 28);
    if (h) gfx.drawRect(bx, base - h, bw, h);
  } else {
    const int mid = y + 16, span = 14;
    int h = (v.value * span) / 32768;
    for (int i = x + 12; i < x + 40; i += 2) gfx.setPixel(i, mid);
    if (h > 0) gfx.drawRect(bx, mid - h, bw, h);
    else if (h < 0) gfx.drawRect(bx, mid + 1, bw, -h);
    gfx.drawHLine(bx - 2, mid, bw + 4);
  }
}

template <typename G>
void DrawCvSeq(G &gfx, int x, int y, const ChannelView &v) {
  const int n = v.length > 16 ? 16 : (v.length ? v.length : 1);
  int lo = v.pitches[0], hi = v.pitches[0];
  for (int i = 1; i < n; ++i) {
    if (v.pitches[i] < lo) lo = v.pitches[i];
    if (v.pitches[i] > hi) hi = v.pitches[i];
  }
  const int x0 = x + 9, base = y + 26, span = 21;
  for (int i = 0; i < n; ++i) {
    int h = 2 + (hi > lo ? ((v.pitches[i] - lo) * (span - 2)) / (hi - lo) : span / 2);
    int w = (i == v.step) ? 2 : 1;
    gfx.drawRect(x0 + i * 2, base - h, w, h);
  }
  gfx.drawRect(x0 + v.step * 2, base + 2, 2, 2);
}

// x positions of the envelope segments, as drawn
struct EnvLayout {
  int attack, decay, sustain, release, end;
};

// envelope curve in a w x h box: one-pole segments like the engine
// (attack aims at 1.2, falls aim 1 % below target), plus a dot following the level
template <typename G>
EnvLayout DrawEnvelopeCurve(G &gfx, int x0, int y0, int w, int h, int sustain_w, int dot_r, const ChannelView &v) {
  const bool has_decay = v.env_shape != SHAPE_AR;
  const bool has_sustain = v.env_shape != SHAPE_AD;
  const bool has_release = v.env_shape != SHAPE_AD;
  const float s = v.env_shape == SHAPE_ADSR ? v.sustain / 255.0f : 1.0f;

  // segment widths from the (logarithmic) time settings
  float wa = v.attack + 40.0f, wd = has_decay ? v.decay + 40.0f : 0, wr = has_release ? v.release + 40.0f : 0;
  const int ws = has_sustain ? sustain_w : 0;
  float scale = (w - ws) / (wa + wd + wr);
  int na = (int)(wa * scale + 0.5f), nd = (int)(wd * scale + 0.5f);
  int nr = (w - ws) - na - nd;
  if (!has_release) { nd += nr; nr = 0; }

  auto Y = [&](float level) { return y0 + h - (int)(level * h + 0.5f); };
  auto attack = [](float t) { return 1.2f * (1.0f - expf(-1.79f * t)); };
  auto fall = [](float from, float to, float t) { return to + (from - to) * expf(-4.6f * t); };

  int px = x0, py = Y(0);
  auto LineTo = [&](int nx, int ny) { gfx.drawLine(px, py, nx, ny); px = nx; py = ny; };

  EnvLayout layout;
  layout.attack = x0;
  for (int i = 1; i <= na; ++i) LineTo(x0 + i, Y(attack((float)i / na)));
  layout.decay = x0 + na;
  for (int i = 1; i <= nd; ++i) LineTo(layout.decay + i, Y(fall(1.0f, has_sustain ? s : 0.0f, (float)i / nd)));
  layout.sustain = layout.decay + nd;
  if (ws) LineTo(layout.sustain + ws, Y(s));
  layout.release = layout.sustain + ws;
  for (int i = 1; i <= nr; ++i) LineTo(layout.release + i, Y(fall(s, 0.0f, (float)i / nr)));
  layout.end = layout.release + nr;

  gfx.drawHLine(x0, y0 + h + 1, w); // baseline

  // dot on the curve
  const float l = v.env_level / 32768.0f;
  float t = 0;
  int dx = -1;
  switch (v.env_stage) {
    case STAGE_ATTACK:
      t = -logf(1.0f - (l < 0.999f ? l : 0.999f) / 1.2f) / 1.79f;
      dx = x0 + (int)(t * na);
      break;
    case STAGE_DECAY: {
      float to = has_sustain ? s : 0.0f;
      t = (l - to) > 0.0001f ? -logf((l - to) / (1.0f - to)) / 4.6f : 1.0f;
      dx = layout.decay + (int)(t * nd);
    }
      break;
    case STAGE_SUSTAIN:
      dx = layout.sustain + ws / 2;
      break;
    case STAGE_RELEASE:
      t = l > 0.0001f ? -logf(l / s) / 4.6f : 1.0f;
      dx = layout.release + (int)(t * nr);
      break;
    default:
      break;
  }
  if (dx >= 0) {
    if (dx < x0) dx = x0;
    if (dx > x0 + w) dx = x0 + w;
    FillCircle(gfx, dx, Y(l), dot_r);
  }
  return layout;
}

template <typename G>
void DrawEnvelope(G &gfx, int x, int y, const ChannelView &v) {
  DrawEnvelopeCurve(gfx, x + 9, y + 4, 32, 24, 6, 2, v);
}

template <typename G>
void Draw(G &gfx, const ChannelView *views) {
  for (int ch = 0; ch < 6; ++ch) {
    const int x = (ch % 3) * (kCellW + 1);
    const int y = (ch / 3) * kCellH;
    const ChannelView &v = views[ch];

    gfx.setPrintPos(x + 1, y + 1);
    gfx.print((char)('1' + ch));

    switch (v.kind) {
      case VIEW_RANDOM: DrawDie(gfx, x, y, v); break;
      case VIEW_LOGIC: DrawLogic(gfx, x, y, v); break;
      case VIEW_EUCLID: DrawEuclid(gfx, x, y, v); break;
      case VIEW_SEQ: DrawGrid(gfx, x, y, v, v.step); break;
      case VIEW_LFSR: DrawGrid(gfx, x, y, v, 0); break;
      case VIEW_BAR: DrawBar(gfx, x, y, v); break;
      case VIEW_CV_SEQ: DrawCvSeq(gfx, x, y, v); break;
      case VIEW_ENV: DrawEnvelope(gfx, x, y, v); break;
      default: DrawGate(gfx, x, y, v); break;
    }
  }
}

} // namespace outputs_display
} // namespace TU

#endif // TU_OUTPUTS_DISPLAY_H_
