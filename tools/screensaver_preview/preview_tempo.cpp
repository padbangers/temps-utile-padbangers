// Desktop preview of the tempo page (press UP once): channel activity squares,
// the counter line, beat circles left of it and phrase boxes right of it.
// Draws with the firmware's real weegfx library (see README.md for the stub
// Arduino.h and the patched weegfx.cpp) and TU_beatcounter.h. The title bar
// and the squares are drawn here the way APP_CLK.ino draws them.
#include <cstdio>
#include <cstring>
#include <vector>
#include "src/weegfx.h"
#include "TU_beatcounter.h"

struct Case { const char *label; int bpb; unsigned bar, beat, sub; bool running, flash, blink_on; uint8_t active; };

static void DrawTempoPage(weegfx::Graphics &g, const Case &c) {
  // title bar: channel numbers, line below
  for (int i = 0; i < 6; ++i) {
    g.setPrintPos(i * 21 + 2, 2);
    g.print((char)('1' + i));
  }
  g.drawHLine(0, 12, 128);
  // channel activity (Clock_channel::RenderScreensaver)
  for (int i = 0; i < 6; ++i) {
    const int x = 4 + 22 * i;
    if (c.active & (1 << i)) { g.drawRect(x, 36, 10, 10); g.drawFrame(x - 2, 34, 14, 14); }
    else g.drawRect(x + 3, 39, 4, 4);
  }
  // counter line, as in CLOCKS_menu()
  char counter[16];
  snprintf(counter, sizeof(counter), "%u:%u:%u", c.bar, c.beat, c.sub);
  g.setPrintPos(64 - (int)strlen(counter) * 3, 53);
  g.print(counter);
  TU::beatcounter_display::DrawBeatsSmall(g, 0, 50, 36, 14, c.bpb, c.running ? (int)c.beat - 1 : -1, c.flash);
  TU::beatcounter_display::DrawPhrasesRow(g, 128 - TU::beatcounter_display::kPhraseRowW, 53, c.bar, c.running, c.blink_on);
}

int main(int argc, char **argv) {
  const Case cases[] = {
    { "4/4, Takt 12, Beat 3, Flash", 4, 12, 3, 1, true, true, true, 0x15 },
    { "7/8, Takt 3, Beat 5", 7, 3, 5, 2, true, false, true, 0x09 },
    { "12/8, Takt 27, Beat 8", 12, 27, 8, 2, true, false, false, 0x22 },
    { "16/16, Takt 1234, Beat 16", 16, 1234, 16, 4, true, false, true, 0x3f },
  };
  const int n = sizeof(cases) / sizeof(cases[0]);
  const int S = 4, B = 24;
  const int pw = 128 * S + 2 * B, ph = 64 * S + 2 * B;
  const int W = 2 * pw, H = ((n + 1) / 2) * ph;
  std::vector<uint8_t> img(W * H * 3, 0x2a);

  weegfx::Graphics gfx;
  gfx.Init();
  uint8_t frame[weegfx::Graphics::kFrameSize];

  for (int c = 0; c < n; ++c) {
    gfx.Begin(frame, true);
    DrawTempoPage(gfx, cases[c]);
    gfx.End();
    printf("%s\n", cases[c].label);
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
