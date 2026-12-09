#ifndef TU_LFO_EDITOR_H_
#define TU_LFO_EDITOR_H_

// Full-screen LFO editor (channel 4, LFO mode), same handling as the envelope editor:
// turn to move the cursor, push to edit, turn to change.
// Drawing only depends on a weegfx-like graphics object (desktop preview possible).

#include <stdint.h>
#include <string.h>
#include <math.h>
#include "TU_outputs_display.h"

namespace TU {
namespace lfo_editor {

using outputs_display::ChannelView;

enum Item {
  ITEM_SHAPE,
  ITEM_SYNC,
  ITEM_RATE,      // free running
  ITEM_DIV,       // clocked: mult/div
  ITEM_PHASE,
  ITEM_LEVEL,
  ITEM_POLARITY,
  ITEM_OFFSET,
  ITEM_CLOCK,     // clocked: clock source
  ITEM_RESET,
  ITEM_LAST
};

inline bool ItemAvailable(int item, bool clocked) {
  switch (item) {
    case ITEM_RATE: return !clocked;
    case ITEM_DIV:
    case ITEM_CLOCK: return clocked;
    default: return item >= 0 && item < ITEM_LAST;
  }
}

inline int MoveCursor(int item, int delta, bool clocked) {
  const int dir = delta > 0 ? 1 : -1;
  for (int n = delta > 0 ? delta : -delta; n > 0; --n) {
    int next = item + dir;
    while (next >= 0 && next < ITEM_LAST && !ItemAvailable(next, clocked))
      next += dir;
    if (next < 0 || next >= ITEM_LAST)
      break;
    item = next;
  }
  return item;
}

struct Texts {
  const char *shape;  // header left
  const char *sync;   // header right, e.g. "free" or "clock TR1"
  const char *name;   // item under the cursor
  const char *value;  // its value
};

static constexpr int kGraphX = 4, kGraphY = 13, kGraphW = 120, kGraphH = 30;
static constexpr int kCycles = 2;

// waveform at phase p (0..1), -1..1; random shapes use a fixed demo sequence per cycle
inline float Shape(int shape, float p, int cycle) {
  static const float kRandom[6] = { 0.6f, -0.4f, 0.9f, -0.8f, 0.1f, -0.2f };
  switch (shape) {
    case 0: return sinf(p * 6.2831853f);
    case 1: return p < 0.5f ? -1.0f + 4.0f * p : 3.0f - 4.0f * p;
    case 2: return -1.0f + 2.0f * p;
    case 3: return 1.0f - 2.0f * p;
    case 4: return p < 0.5f ? 1.0f : -1.0f;
    case 5: return kRandom[(cycle + 1) % 6];
    default: {
      float a = kRandom[cycle % 6], b = kRandom[(cycle + 1) % 6];
      float e = p * p * (3.0f - 2.0f * p);
      return a + (b - a) * e;
    }
  }
}

template <typename G>
void Draw(G &gfx, const ChannelView &v, int item, bool editing, bool clocked, const Texts &texts) {
  gfx.clearRect(0, 0, 128, 64);

  // header
  gfx.setPrintPos(1, 1);
  gfx.print(texts.shape);
  const int shape_w = (int)strlen(texts.shape) * 6;
  const int sync_w = (int)strlen(texts.sync) * 6;
  gfx.setPrintPos(127 - sync_w, 1);
  gfx.print(texts.sync);

  // graph: 4 V = half the height; unipolar sits on the bottom line
  const float px_per_volt = (kGraphH / 2) / 4.0f;
  const int zero_y = v.unipolar ? kGraphY + kGraphH : kGraphY + kGraphH / 2;
  for (int x = kGraphX; x < kGraphX + kGraphW; x += 2)
    gfx.setPixel(x, zero_y);

  const float amp_volts = 4.0f * v.lfo_level / 255.0f;
  const float phase_offset = v.lfo_phase_pct / 100.0f;
  const bool random_shape = v.lfo_shape >= 5;
  const int cycle_w = kGraphW / kCycles;
  const int draw_cycle_w = random_shape ? kGraphW / 6 : cycle_w; // random: show a few steps
  auto Volts = [&](float s) { return v.unipolar ? (s + 1.0f) * 0.5f * amp_volts : s * amp_volts; };
  auto Y = [&](float volts) {
    int y = zero_y - (int)((volts + v.lfo_offset) * px_per_volt * (v.unipolar ? 2 : 1) + (volts >= 0 ? 0.5f : -0.5f));
    if (y < kGraphY - 2) y = kGraphY - 2;
    if (y > kGraphY + kGraphH + 2) y = kGraphY + kGraphH + 2;
    return y;
  };

  int prev_y = 0;
  for (int i = 0; i < kGraphW; ++i) {
    float pos = (float)i / draw_cycle_w + phase_offset;
    int cycle = (int)pos;
    int y = Y(Volts(Shape(v.lfo_shape, pos - cycle, cycle)));
    if (i) gfx.drawLine(kGraphX + i - 1, prev_y, kGraphX + i, y);
    prev_y = y;
  }

  // dot: current position within the first cycle, at the actual output level
  if (!random_shape) { // random shapes don't follow the demo curve
    int dot_x = kGraphX + (int)((v.lfo_phase / 4294967296.0f) * cycle_w);
    float out_volts = (v.value / 32768.0f) * 4.0f - v.lfo_offset; // value includes the offset
    outputs_display::FillCircle(gfx, dot_x, Y(out_volts), 2);
  }

  // cursor: header items underlined; everything else marked in the dot row
  if (item == ITEM_SHAPE) gfx.drawHLine(0, 10, shape_w + 1);
  if (item == ITEM_SYNC) gfx.drawHLine(127 - sync_w - 1, 10, sync_w + 1);

  int count = 0, index = 0;
  for (int i = 0; i < ITEM_LAST; ++i) {
    if (!ItemAvailable(i, clocked)) continue;
    if (i == item) index = count;
    ++count;
  }
  const int dots_x = 64 - (count * 6) / 2;
  for (int i = 0; i < count; ++i) {
    if (i == index) gfx.drawRect(dots_x + i * 6, 48, 4, 4);
    else gfx.setPixel(dots_x + i * 6 + 1, 49);
  }

  // footer: selected parameter and value; inverted while editing
  gfx.setPrintPos(2, 55);
  gfx.print(texts.name);
  gfx.setPrintPos(126 - (int)strlen(texts.value) * 6, 55);
  gfx.print(texts.value);
  if (editing)
    gfx.invertRect(0, 53, 128, 11);
}

} // namespace lfo_editor
} // namespace TU

#endif // TU_LFO_EDITOR_H_
