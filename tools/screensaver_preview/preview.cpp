// Desktop preview of the Temps Utile beat counter screensaver.
// Uses the firmware's own TU_beatcounter.h; only drawRect is emulated.
#include <cstdio>
#include <cstring>
#include <vector>
#include "TU_beatcounter.h"

struct FakeGraphics {
  uint8_t px[64][128];
  void clear() { memset(px, 0, sizeof(px)); }
  void drawRect(int x, int y, int w, int h) {
    for (int j = y; j < y + h; ++j)
      for (int i = x; i < x + w; ++i)
        if (i >= 0 && i < 128 && j >= 0 && j < 64) px[j][i] = 1;
  }
};

int main(int argc, char **argv) {
  const char *out = argv[1];
  const int S = 4;          // pixel scale
  const int B = 24;         // bezel
  const int L = 0;         // label area
  const int cols = 2, rows = 4;
  const int pw = 128 * S + 2 * B, ph = 64 * S + 2 * B + L;
  const int W = cols * pw, H = rows * ph;
  std::vector<uint8_t> img(W * H * 3, 0);

  // ticks are core ISR ticks (16.67 kHz); 120 BPM = 8333 ticks per beat
  struct Case { const char *label; int ppqn, bpb, pulses, period, extra_ticks; bool phrase; };
  Case cases[] = {
    { "nach Reset (wartet auf Clock)", 1, 4, 0, 8333, 0, false },
    { "Downbeat Takt 5", 1, 4, 17, 8333, 100, false },
    { "Takt 12, Beat 3, 4. Viertel", 1, 4, 47, 8333, 7000, false },
    // (bar 12: second phrase blinking; bar 128: last phrase of 32 bars)
    { "Takt 128, Beat 4", 24, 4, 24 * 511 + 1, 347, 100, false },
    // phrase count: beat circles below the counter
    { "Phrase 4/4, Takt 12, Beat 3 (Flash)", 1, 4, 47, 8333, 100, true },
    { "Phrase 7/8, Takt 3, Beat 5", 1, 7, 19, 8333, 4000, true },
    { "Phrase 12/8, Takt 27, Beat 8", 1, 12, 26 * 12 + 8, 8333, 4000, true },
    { "Phrase 16/16, nach Reset", 1, 16, 0, 8333, 0, true },
  };
  const int ncases = sizeof(cases) / sizeof(cases[0]);

  FakeGraphics g;
  for (int c = 0; c < ncases; ++c) {
    TU::BeatCounter bc; bc.Init();
    for (int p = 0; p < cases[c].pulses; ++p) {
      bc.Tick(false, true, cases[c].ppqn, cases[c].bpb, cases[c].phrase ? TU::BeatCounter::kPhraseCycleBars : TU::BeatCounter::kMaxBars);
      int rest = (p == cases[c].pulses - 1) ? cases[c].extra_ticks : cases[c].period - 1;
      for (int t = 0; t < rest; ++t) bc.Tick(false, false, cases[c].ppqn, cases[c].bpb, cases[c].phrase ? TU::BeatCounter::kPhraseCycleBars : TU::BeatCounter::kMaxBars);
    }
    g.clear();
    TU::beatcounter_display::Draw(g, bc.bar(), bc.beat(), bc.sub(), cases[c].bpb, !bc.armed(), true, cases[c].phrase, bc.flash());
    printf("%-52s -> %u:%u:%u\n", cases[c].label, bc.bar(), bc.beat(), bc.sub());

    int ox = (c % cols) * pw, oy = (c / cols) * ph;
    for (int y = 0; y < ph; ++y)
      for (int x = 0; x < pw; ++x) {
        uint8_t *d = &img[((oy + y) * W + ox + x) * 3];
        // module panel grey + black display window
        d[0] = d[1] = d[2] = 0x2a;
        int sx = x - B, sy = y - B;
        if (sx >= 0 && sx < 128 * S && sy >= 0 && sy < 64 * S) {
          int lx = sx / S, ly = sy / S;
          bool on = g.px[ly][lx];
          bool gapline = (sx % S == S - 1) || (sy % S == S - 1);
          if (on && !gapline) { d[0] = 0xE8; d[1] = 0xF4; d[2] = 0xFF; }
          else if (on) { d[0] = 0x70; d[1] = 0x78; d[2] = 0x80; }
          else { d[0] = 0x05; d[1] = 0x06; d[2] = 0x08; }
        }
      }
  }

  FILE *f = fopen(out, "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  fwrite(img.data(), 1, img.size(), f);
  fclose(f);
  return 0;
}
