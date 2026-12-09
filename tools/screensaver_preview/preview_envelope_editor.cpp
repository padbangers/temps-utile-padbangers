// Desktop preview of the envelope editor (real weegfx + TU_envelope_editor.h).
#include <cstdio>
#include <cstring>
#include <vector>
#include "src/weegfx.h"
#include "TU_envelope_editor.h"

using namespace TU::outputs_display;
namespace ed = TU::envelope_editor;

static ChannelView Env(uint8_t shape, uint8_t stage, float level, int a, int d, int s, int r) {
  ChannelView v{}; v.kind = VIEW_ENV; v.env_shape = shape; v.env_stage = stage; v.env_level = (int32_t)(level * 32768);
  v.attack = a; v.decay = d; v.sustain = s; v.release = r; return v;
}

int main(int argc, char **argv) {
  struct Case { ChannelView v; int item; bool editing; ed::Texts t; };
  Case cases[4] = {
    { Env(SHAPE_ADSR, STAGE_DECAY, 0.8f, 45, 147, 160, 158), ed::ITEM_ATTACK, false, { "ADSR", "TR1", "attack", "5ms" } },
    { Env(SHAPE_ADSR, STAGE_SUSTAIN, 0.63f, 45, 190, 160, 158), ed::ITEM_DECAY, true, { "ADSR", "TR1", "decay", "896ms" } },
    { Env(SHAPE_ADSR, STAGE_RELEASE, 0.2f, 20, 120, 90, 220), ed::ITEM_SUSTAIN, true, { "ADSR", "ch2", "sustain", "35%" } },
    { Env(SHAPE_AD, STAGE_ATTACK, 0.5f, 140, 200, 0, 0), ed::ITEM_TYPE, true, { "AD", "TR2", "type", "AD" } },
  };

  const int S = 4, B = 24;
  const int pw = 128 * S + 2 * B, ph = 64 * S + 2 * B;
  const int W = 2 * pw, H = 2 * ph;
  std::vector<uint8_t> img(W * H * 3, 0x2a);

  weegfx::Graphics gfx;
  gfx.Init();
  uint8_t frame[weegfx::Graphics::kFrameSize];

  for (int c = 0; c < 4; ++c) {
    gfx.Begin(frame, true);
    ed::Draw(gfx, cases[c].v, cases[c].item, cases[c].editing, cases[c].t);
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
