// Animated preview of the Temps Utile beat counter: writes one PPM per frame.
// Uses the firmware's own TU_beatcounter.h; only drawRect is emulated.
// Scene: 4/4 at 120 BPM, one frame per quarter of a beat (125 ms), from bar 7
// to the end of bar 9, so the first phrase box fills and the second starts
// blinking (blink every 250 ms, as on the module). Each frame is drawn right
// after its clock pulse, so the current beat circle flashes on the beat.
//
//   clang++ -std=c++17 -I../../soft/t_u_REV animate.cpp -o animate
//   ./animate /tmp/frames && ffmpeg -framerate 8 -i /tmp/frames/%03d.ppm ... beatcounter.gif
#include <cstdio>
#include <cstring>
#include <string>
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

static void WritePPM(const std::string &path, const FakeGraphics &g) {
  const int S = 4, B = 24;
  const int W = 128 * S + 2 * B, H = 64 * S + 2 * B;
  std::vector<uint8_t> img(W * H * 3);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      uint8_t *d = &img[(y * W + x) * 3];
      d[0] = d[1] = d[2] = 0x2a;  // module panel
      const int sx = x - B, sy = y - B;
      if (sx >= 0 && sx < 128 * S && sy >= 0 && sy < 64 * S) {
        const bool on = g.px[sy / S][sx / S];
        const bool gapline = (sx % S == S - 1) || (sy % S == S - 1);
        if (on && !gapline) { d[0] = 0xE8; d[1] = 0xF4; d[2] = 0xFF; }
        else if (on) { d[0] = 0x70; d[1] = 0x78; d[2] = 0x80; }
        else { d[0] = 0x05; d[1] = 0x06; d[2] = 0x08; }
      }
    }
  FILE *f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  fwrite(img.data(), 1, img.size(), f);
  fclose(f);
}

int main(int argc, char **argv) {
  const std::string dir = argc > 1 ? argv[1] : ".";
  const int kPpqn = 4, kBeats = 4;
  const int kPulseTicks = 2083;   // 125 ms at 16.67 kHz core ticks: one 16th at 120 BPM
  const int kStartBar = 7, kEndBar = 9;

  TU::BeatCounter bc;
  bc.Init();
  auto Pulse = [&]() { bc.Tick(false, true, kPpqn, kBeats); };
  auto Rest = [&]() {
    for (int t = 1; t < kPulseTicks; ++t) bc.Tick(false, false, kPpqn, kBeats);
  };
  // run up to the first frame: 1:1:1 is the first pulse
  for (int p = 0; p < (kStartBar - 1) * kBeats * kPpqn; ++p) { Pulse(); Rest(); }

  FakeGraphics g;
  const int frames = (kEndBar - kStartBar + 1) * kBeats * kPpqn;
  for (int k = 0; k < frames; ++k) {
    Pulse();
    g.clear();
    const bool blink_on = !((k / 2) & 1);  // 250 ms on, 250 ms off
    TU::beatcounter_display::Draw(g, bc.bar(), bc.beat(), bc.sub(), kBeats, !bc.armed(), blink_on,
                                  false, bc.flash());
    char name[16];
    snprintf(name, sizeof(name), "/%03d.ppm", k);
    WritePPM(dir + name, g);
    Rest();
  }
  printf("%d frames, last %u:%u:%u\n", frames, bc.bar(), bc.beat(), bc.sub());
  return 0;
}
