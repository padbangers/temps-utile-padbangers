// Desktop preview of the "outputs" screensaver page.
// Draws with the firmware's real weegfx library and TU_outputs_display.h.
#include <cstdio>
#include <cstring>
#include <vector>
#include "src/weegfx.h"
#include "TU_outputs_display.h"

using namespace TU::outputs_display;

static ChannelView Gate(bool on) { ChannelView v{}; v.kind = VIEW_GATE; v.active = on; return v; }
static ChannelView Euclid(int n, int k, int off, int step, bool on) {
  ChannelView v{}; v.kind = VIEW_EUCLID; v.length = n; v.hits = k; v.offset = off; v.step = step; v.active = on; return v;
}
static ChannelView Seq(uint16_t mask, int len, int step, bool on) {
  ChannelView v{}; v.kind = VIEW_SEQ; v.mask = mask; v.length = len; v.step = step; v.active = on; return v;
}
static ChannelView Lfsr(uint16_t bits, int len, bool on) {
  ChannelView v{}; v.kind = VIEW_LFSR; v.mask = bits; v.length = len; v.active = on; return v;
}
static ChannelView Die(int face, bool on) { ChannelView v{}; v.kind = VIEW_RANDOM; v.die = face; v.active = on; return v; }
static ChannelView Logic(const char *op, bool on) { ChannelView v{}; v.kind = VIEW_LOGIC; v.label = op; v.active = on; return v; }
static ChannelView Bar(int value, bool uni) { ChannelView v{}; v.kind = VIEW_BAR; v.value = value; v.unipolar = uni; return v; }
static ChannelView Env(uint8_t shape, uint8_t stage, float level, int a, int d, int s, int r) {
  ChannelView v{}; v.kind = VIEW_ENV; v.env_shape = shape; v.env_stage = stage; v.env_level = (int32_t)(level * 32768);
  v.attack = a; v.decay = d; v.sustain = s; v.release = r; return v;
}
static ChannelView CvSeq(int step) {
  ChannelView v{}; v.kind = VIEW_CV_SEQ; v.length = 16; v.step = step;
  const int16_t p[16] = { 0, 430, 860, 430, 1290, 860, 0, 215, 645, 1075, 1505, 1075, 645, 215, 0, 860 };
  memcpy(v.pitches, p, sizeof(p)); return v;
}

int main(int argc, char **argv) {
  ChannelView screens[4][6] = {
    // ch1..ch6
    { Gate(true), Euclid(16, 5, 0, 6, false), Seq(0x9249, 16, 3, true), Bar(20000, false), Die(5, true), Logic("XOR", false) },
    { Lfsr(0xB4D2, 16, true), Gate(false), Euclid(8, 3, 1, 2, true), Env(SHAPE_ADSR, STAGE_DECAY, 0.80f, 45, 147, 160, 158), Gate(false), Seq(0x0F0F, 12, 9, false) },
    { Gate(false), Euclid(13, 7, 0, 11, true), Lfsr(0x3A61, 12, false), CvSeq(5), Die(2, false), Logic("NAND", true) },
    { Gate(true), Gate(false), Seq(0xFFFF, 16, 15, true), Env(SHAPE_AR, STAGE_RELEASE, 0.35f, 30, 0, 0, 170), Euclid(32, 9, 0, 20, false), Gate(true) },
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
    Draw(gfx, screens[c]);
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
