// Desktop preview of the LFO editor (real weegfx + TU_lfo_editor.h).
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include "src/weegfx.h"
#include "TU_lfo_editor.h"

using namespace TU::outputs_display;
namespace ed = TU::lfo_editor;

static ChannelView Lfo(int shape, float phase, int pct, int level, bool uni, int offset) {
  ChannelView v{}; v.kind = VIEW_BAR; v.lfo_shape = shape; v.lfo_phase = (uint32_t)(phase * 4294967295.0);
  v.lfo_phase_pct = pct; v.lfo_level = level; v.unipolar = uni; v.lfo_offset = offset;
  // what the engine would output at this phase
  float p = fmodf(phase + pct / 100.0f, 1.0f);
  float s = ed::Shape(shape, p, 0);
  float amp = 4.0f * level / 255.0f;
  float volts = (uni ? (s + 1) * 0.5f * amp : s * amp) + offset;
  v.value = (int32_t)(volts / 4.0f * 32767);
  return v;
}

int main(int argc, char **argv) {
  struct Case { ChannelView v; int item; bool editing; bool clocked; ed::Texts t; };
  Case cases[4] = {
    { Lfo(0, 0.30f, 0, 200, false, 0), ed::ITEM_RATE, false, false, { "sine", "free", "rate", "1.02Hz" } },
    { Lfo(1, 0.65f, 25, 255, false, 0), ed::ITEM_PHASE, true, false, { "tri", "free", "phase", "25%" } },
    { Lfo(2, 0.45f, 0, 180, true, 0), ed::ITEM_DIV, true, true, { "ramp", "clock TR1", "mult/div", "/4" } },
    { Lfo(5, 0.10f, 0, 220, false, 0), ed::ITEM_SHAPE, true, false, { "S&H", "free", "shape", "S&H" } },
  };

  const int S = 4, B = 24;
  const int pw = 128 * S + 2 * B, ph = 64 * S + 2 * B;
  const int W = 2 * pw, H = 2 * ph;
  std::vector<uint8_t> img(W * H * 3, 0x2a);
  weegfx::Graphics gfx; gfx.Init();
  uint8_t frame[weegfx::Graphics::kFrameSize];

  for (int c = 0; c < 4; ++c) {
    gfx.Begin(frame, true);
    ed::Draw(gfx, cases[c].v, cases[c].item, cases[c].editing, cases[c].clocked, cases[c].t);
    gfx.End();
    int ox = (c % 2) * pw, oy = (c / 2) * ph;
    for (int sy = 0; sy < 64 * S; ++sy)
      for (int sx = 0; sx < 128 * S; ++sx) {
        int lx = sx / S, ly = sy / S;
        bool on = frame[((ly >> 3) << 7) + lx] & (1 << (ly & 7));
        bool gapline = (sx % S == S - 1) || (sy % S == S - 1);
        uint8_t *d = &img[((oy + B + sy) * W + ox + B + sx) * 3];
        if (on && !gapline) { d[0] = 0xE8; d[1] = 0xF4; d[2] = 0xFF; }
        else if (on) { d[0] = 0x70; d[1] = 0x78; d[2] = 0x80; }
        else { d[0] = 0x05; d[1] = 0x06; d[2] = 0x08; }
      }
  }
  FILE *f = fopen(argv[1], "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  fwrite(img.data(), 1, img.size(), f);
  fclose(f);
  return 0;
}
