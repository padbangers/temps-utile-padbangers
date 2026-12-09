#ifndef TU_ENVELOPE_EDITOR_H_
#define TU_ENVELOPE_EDITOR_H_

// Full-screen envelope editor (channel 4, ENV mode), O_C style:
// turn to move the cursor across the graph, push to edit, turn to change.
// Drawing only depends on a weegfx-like graphics object (desktop preview possible).

#include <stdint.h>
#include <string.h>
#include "TU_outputs_display.h"

namespace TU {
namespace envelope_editor {

using outputs_display::ChannelView;

enum Item {
  ITEM_TYPE,
  ITEM_ATTACK,
  ITEM_DECAY,
  ITEM_SUSTAIN,
  ITEM_RELEASE,
  ITEM_GATE,
  ITEM_LAST
};

inline bool ItemAvailable(int item, uint8_t shape) {
  switch (item) {
    case ITEM_DECAY: return shape != outputs_display::SHAPE_AR;
    case ITEM_SUSTAIN: return shape == outputs_display::SHAPE_ADSR;
    case ITEM_RELEASE: return shape != outputs_display::SHAPE_AD;
    default: return item >= 0 && item < ITEM_LAST;
  }
}

// step over items that the envelope type doesn't use; stops at the ends
inline int MoveCursor(int item, int delta, uint8_t shape) {
  const int dir = delta > 0 ? 1 : -1;
  for (int n = delta > 0 ? delta : -delta; n > 0; --n) {
    int next = item + dir;
    while (next >= 0 && next < ITEM_LAST && !ItemAvailable(next, shape))
      next += dir;
    if (next < 0 || next >= ITEM_LAST)
      break;
    item = next;
  }
  return item;
}

struct Texts {
  const char *type;   // "ADSR"
  const char *gate;   // "TR1"
  const char *name;   // name of the item under the cursor
  const char *value;  // its value
};

static constexpr int kGraphX = 4, kGraphY = 14, kGraphW = 120, kGraphH = 33;

template <typename G>
void Draw(G &gfx, const ChannelView &v, int item, bool editing, const Texts &texts) {
  gfx.clearRect(0, 0, 128, 64);

  // header: type (left), gate source (right)
  gfx.setPrintPos(1, 1);
  gfx.print(texts.type);
  const int type_w = (int)strlen(texts.type) * 6;

  char gate[12] = "gate ";
  strncat(gate, texts.gate, sizeof(gate) - strlen(gate) - 1);
  const int gate_w = (int)strlen(gate) * 6;
  gfx.setPrintPos(127 - gate_w, 1);
  gfx.print(gate);

  outputs_display::EnvLayout layout =
      outputs_display::DrawEnvelopeCurve(gfx, kGraphX, kGraphY, kGraphW, kGraphH, 14, 3, v);

  // cursor: underline the header item or the graph segment
  const int seg_y = kGraphY + kGraphH + 3;
  switch (item) {
    case ITEM_TYPE: gfx.drawHLine(0, 10, type_w + 1); break;
    case ITEM_GATE: gfx.drawHLine(127 - gate_w - 1, 10, gate_w + 1); break;
    case ITEM_ATTACK: gfx.drawRect(layout.attack, seg_y, layout.decay - layout.attack + 1, 2); break;
    case ITEM_DECAY: gfx.drawRect(layout.decay, seg_y, layout.sustain - layout.decay + 1, 2); break;
    case ITEM_SUSTAIN: gfx.drawRect(layout.sustain, seg_y, layout.release - layout.sustain + 1, 2); break;
    case ITEM_RELEASE: gfx.drawRect(layout.release, seg_y, layout.end - layout.release + 1, 2); break;
    default: break;
  }

  // footer: selected parameter and value; inverted while editing
  gfx.setPrintPos(2, 55);
  gfx.print(texts.name);
  gfx.setPrintPos(126 - (int)strlen(texts.value) * 6, 55);
  gfx.print(texts.value);
  if (editing)
    gfx.invertRect(0, 53, 128, 11);
}

} // namespace envelope_editor
} // namespace TU

#endif // TU_ENVELOPE_EDITOR_H_
