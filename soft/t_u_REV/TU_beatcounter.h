#ifndef TU_BEATCOUNTER_H_
#define TU_BEATCOUNTER_H_

// Bars:beats:quarters counter shown by the screensaver.
// Kept free of hardware dependencies, so the drawing code can also be
// compiled on a desktop machine to preview the screen.

#include <stdint.h>

namespace TU {

class BeatCounter {
public:
  static constexpr uint16_t kMaxBars = 9984; // wraps to 1 after this; a multiple of 32 keeps the phrase boxes in step
  static constexpr uint16_t kPhraseCycleBars = 32; // "phrase" count: 1..32, then 1 again
  static constexpr uint8_t kSubdivisions = 4; // "quarters" of a beat (16ths in 4/4)
  // a reset arriving this many core ticks (~5 ms) after a clock still counts as "on that clock"
  static constexpr uint16_t kResetWindowTicks = 83;
  // clock stopped: no pulse for 4 pulse lengths, at least ~2 s -> back to 1:1:1
  static constexpr uint32_t kMinStopTicks = 33333;
  // the current beat circle flashes a bit bigger for ~100 ms after the beat starts
  static constexpr uint32_t kFlashTicks = 1700;

  void Init() {
    beat_period_ = 0;
    Arm();
    manual_reset_ = false;
  }

  // next clock pulse will be 1:1:1
  void Arm() {
    bar_ = 1;
    beat_ = 1;
    sub_ = 1;
    pulse_ = 0;
    armed_ = true;
    ticks_since_pulse_ = 0xFFFFFFFF;
    ticks_since_beat_ = 0;
    pulse_period_ = 0;
  }

  // safe to call from the UI; applied in the next Tick()
  void RequestReset() {
    manual_reset_ = true;
  }

  // once per core ISR tick
  // max_bars: kMaxBars (endless) or kPhraseCycleBars
  void Tick(bool reset, bool pulse, uint8_t pulses_per_beat, uint8_t beats_per_bar, uint16_t max_bars = kMaxBars) {

    if (ticks_since_pulse_ < 0xFFFFFFFF)
      ++ticks_since_pulse_;
    if (ticks_since_beat_ < 0xFFFFFFFF)
      ++ticks_since_beat_;

    if (manual_reset_) {
      manual_reset_ = false;
      Arm();
    }

    // clock stopped: back to 1:1:1, the next clock is the downbeat again
    if (!armed_ && pulse_period_ && !pulse) {
      uint32_t stop_ticks = pulse_period_ < kMinStopTicks / 4 ? kMinStopTicks : 4 * pulse_period_;
      if (ticks_since_pulse_ > stop_ticks)
        Arm();
    }

    if (reset) {
      if (!armed_ && ticks_since_pulse_ <= kResetWindowTicks) {
        // reset was a bit late: the clock we just counted is the downbeat
        bar_ = 1;
        beat_ = 1;
        pulse_ = 0;
        ticks_since_beat_ = ticks_since_pulse_;
      } else {
        Arm();
      }
    }

    if (pulse) {
      if (!armed_)
        pulse_period_ = ticks_since_pulse_;
      ticks_since_pulse_ = 0;
      if (armed_) {
        armed_ = false;
        bar_ = 1;
        beat_ = 1;
        pulse_ = 0;
        ticks_since_beat_ = 0;
      } else if (++pulse_ >= pulses_per_beat) {
        pulse_ = 0;
        beat_period_ = ticks_since_beat_; // tempo, for subdividing slow clocks
        ticks_since_beat_ = 0;
        if (++beat_ > beats_per_bar) {
          beat_ = 1;
          if (++bar_ > max_bars)
            bar_ = 1;
        }
      }
    }

    // subdivision: from the clock pulses if they divide evenly, else from the measured beat length
    uint32_t sub = 0;
    if (armed_)
      sub = 0;
    else if (!(pulses_per_beat % kSubdivisions))
      sub = (pulse_ * kSubdivisions) / pulses_per_beat;
    else if (beat_period_)
      sub = (static_cast<uint64_t>(ticks_since_beat_) * kSubdivisions) / beat_period_;
    if (sub > kSubdivisions - 1)
      sub = kSubdivisions - 1; // clock stopped or slowing down: wait on the last quarter
    sub_ = sub + 1;
  }

  uint16_t bar() const { return bar_; }
  uint8_t beat() const { return beat_; }
  uint8_t sub() const { return sub_; }
  bool armed() const { return armed_; }  // waiting for the first clock after a reset
  bool flash() const { return !armed_ && ticks_since_beat_ < kFlashTicks; } // a beat just started

private:
  volatile uint16_t bar_;
  volatile uint8_t beat_;
  volatile uint8_t sub_;
  uint8_t pulse_;
  bool armed_;
  uint32_t ticks_since_pulse_;
  uint32_t pulse_period_;    // ticks between the last two clock pulses, 0 = unknown
  uint32_t ticks_since_beat_;
  uint32_t beat_period_;
  volatile bool manual_reset_;
};

namespace beatcounter_display {

static constexpr int kWidth = 128;
static constexpr int kHeight = 64;
static constexpr int kMaxDigitHeight = 60;

// Phrase boxes for phrase mixing, down the left edge: one per 8 bars, 32 bars
// in all. Finished phrases are filled, the current one blinks, later ones are
// empty; all empty while waiting for the first clock.
static constexpr int kPhraseBars = 8;
static constexpr int kPhrases = 4;
static constexpr int kPhraseW = 6, kPhraseH = 13, kPhraseGap = 4; // 4 x 13 + 3 x 4 = 64
static constexpr int kCounterX = kPhraseW + 2;                    // counter area starts here

template <typename Graphics>
void DrawPhrases(Graphics &gfx, unsigned bar, bool running, bool blink_on) {
  const int current = running ? ((bar - 1) / kPhraseBars) % kPhrases : -1;
  for (int i = 0; i < kPhrases; ++i) {
    const int y = i * (kPhraseH + kPhraseGap);
    if (i < current || (i == current && blink_on)) {
      gfx.drawRect(0, y, kPhraseW, kPhraseH);
    } else {
      gfx.drawRect(0, y, kPhraseW, 1);
      gfx.drawRect(0, y + kPhraseH - 1, kPhraseW, 1);
      gfx.drawRect(0, y + 1, 1, kPhraseH - 2);
      gfx.drawRect(kPhraseW - 1, y + 1, 1, kPhraseH - 2);
    }
  }
}

// Beat circles (as in the BeatCount applet), in a column right of the phrase
// boxes. The current beat is filled and flashes a bit bigger right after it
// starts; beat 1 carries a dot when it isn't current. Up to 8 beats sit in one
// column (with 4 beats one next to each phrase box); more are split over two
// columns. The circle size follows the number of beats per column.
struct BeatsLayout {
  int cols, per_col, pitch, r, col_pitch, width;
  explicit BeatsLayout(int beats) {
    if (beats < 1) beats = 1;
    cols = beats > 8 ? 2 : 1;
    per_col = (beats + cols - 1) / cols;
    pitch = kHeight / per_col;
    if (pitch > 16) pitch = 16;
    r = (pitch - 3) / 2; // at least 1 px between circles, also when one flashes
    if (r > 5) r = 5;
    if (r < 1) r = 1;
    col_pitch = 2 * r + 4;
    width = (cols - 1) * col_pitch + 2 * r + 3; // room for the flash
  }
};

template <typename Graphics>
void FillCircle(Graphics &gfx, int cx, int cy, int r) {
  for (int dy = -r; dy <= r; ++dy) {
    int dx = 0;
    while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) ++dx;
    gfx.drawRect(cx - dx, cy + dy, 2 * dx + 1, 1);
  }
}

template <typename Graphics>
void RingCircle(Graphics &gfx, int cx, int cy, int r) {
  // rows of the disc minus the inner disc
  for (int dy = -r; dy <= r; ++dy) {
    int dx = 0;
    while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) ++dx;
    int ix = -1;
    const int ri = r - 1;
    if (dy * dy <= ri * ri + ri) {
      ix = 0;
      while ((ix + 1) * (ix + 1) + dy * dy <= ri * ri + ri) ++ix;
    }
    if (ix < 0) {
      gfx.drawRect(cx - dx, cy + dy, 2 * dx + 1, 1);
    } else {
      gfx.drawRect(cx - dx, cy + dy, dx - ix, 1);
      gfx.drawRect(cx + ix + 1, cy + dy, dx - ix, 1);
    }
  }
}

// current: 0-based beat, -1 = none (waiting for the first clock)
template <typename Graphics>
void DrawBeats(Graphics &gfx, int x, const BeatsLayout &l, int beats, int current, bool flash) {
  const int y0 = (kHeight - l.per_col * l.pitch) / 2 + l.pitch / 2;
  for (int i = 0; i < beats; ++i) {
    const int cx = x + 1 + l.r + (i / l.per_col) * l.col_pitch;
    const int cy = y0 + (i % l.per_col) * l.pitch;
    if (i == current) {
      FillCircle(gfx, cx, cy, flash ? l.r + 1 : l.r);
    } else {
      RingCircle(gfx, cx, cy, l.r);
      if (i == 0) {
        if (l.r >= 5) gfx.drawRect(cx - 1, cy - 1, 3, 3);
        else gfx.drawRect(cx, cy, 1, 1);
      }
    }
  }
}

// Small versions for the tempo page, next to the counter text line.

// Beat circles in a box of w x h: one row, or two if that gives bigger
// circles. Very small circles (r = 1) don't flash and carry no dot.
struct BeatsGrid {
  int rows, per_row, pitch_x, pitch_y, r;
  BeatsGrid(int beats, int w, int h) : rows(1), per_row(1), pitch_x(1), pitch_y(1), r(-1) {
    if (beats < 1) beats = 1;
    for (int n = 1; n <= 2; ++n) {
      const int pr = (beats + n - 1) / n;
      const int px = w / pr, py = h / n;
      const int p = px < py ? px : py;
      int rr = p >= 3 ? (p - 3) / 2 : -1;
      if (rr > 5) rr = 5;
      if (rr > r) { r = rr; rows = n; per_row = pr; pitch_x = px; pitch_y = py; }
    }
    if (r < 1) r = 1;
  }
  bool can_flash() const {
    const int p = pitch_x < pitch_y ? pitch_x : pitch_y;
    return 2 * r + 3 <= p;
  }
};

template <typename Graphics>
void DrawBeatsSmall(Graphics &gfx, int x, int y, int w, int h, int beats, int current, bool flash) {
  const BeatsGrid l(beats, w, h);
  const int x0 = x + (w - l.per_row * l.pitch_x) / 2 + l.pitch_x / 2;
  const int y0 = y + (h - l.rows * l.pitch_y) / 2 + l.pitch_y / 2;
  for (int i = 0; i < beats; ++i) {
    const int cx = x0 + (i % l.per_row) * l.pitch_x;
    const int cy = y0 + (i / l.per_row) * l.pitch_y;
    if (i == current) {
      FillCircle(gfx, cx, cy, flash && l.can_flash() ? l.r + 1 : l.r);
    } else {
      RingCircle(gfx, cx, cy, l.r);
      if (i == 0 && l.r >= 2) {
        if (l.r >= 5) gfx.drawRect(cx - 1, cy - 1, 3, 3);
        else gfx.drawRect(cx, cy, 1, 1);
      }
    }
  }
}

// the four phrase boxes in a row, 6 x 7 each: x .. x + 26
static constexpr int kPhraseRowW = 4 * 6 + 3;

template <typename Graphics>
void DrawPhrasesRow(Graphics &gfx, int x, int y, unsigned bar, bool running, bool blink_on) {
  const int w = 6, h = 7;
  const int current = running ? ((bar - 1) / kPhraseBars) % kPhrases : -1;
  for (int i = 0; i < kPhrases; ++i, x += w + 1) {
    if (i < current || (i == current && blink_on)) {
      gfx.drawRect(x, y, w, h);
    } else {
      gfx.drawRect(x, y, w, 1);
      gfx.drawRect(x, y + h - 1, w, 1);
      gfx.drawRect(x, y + 1, 1, h - 2);
      gfx.drawRect(x + w - 1, y + 1, 1, h - 2);
    }
  }
}

//                                     0     1     2     3     4     5     6     7     8     9
static const uint8_t kSegments[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };

template <typename Graphics>
void DrawDigit(Graphics &gfx, int x, int y, int w, int h, int t, uint8_t digit) {
  const uint8_t s = kSegments[digit % 10];
  const int upper = (h + t) / 2;   // height of the upper vertical segments
  const int mid = (h - t) / 2;     // y of the middle bar
  if (s & 0x01) gfx.drawRect(x, y, w, t);                     // a: top
  if (s & 0x02) gfx.drawRect(x + w - t, y, t, upper);         // b: upper right
  if (s & 0x04) gfx.drawRect(x + w - t, y + mid, t, h - mid); // c: lower right
  if (s & 0x08) gfx.drawRect(x, y + h - t, w, t);             // d: bottom
  if (s & 0x10) gfx.drawRect(x, y + mid, t, h - mid);         // e: lower left
  if (s & 0x20) gfx.drawRect(x, y, t, upper);                 // f: upper left
  if (s & 0x40) gfx.drawRect(x, y + mid, w, t);               // g: middle
}

static inline int CountDigits(unsigned v) {
  int n = 1;
  while (v >= 10) { v /= 10; ++n; }
  return n;
}

// all digits share one cell width ("monospaced"); '1' gets a flag and a foot
// so it is as wide as the others
template <typename Graphics>
void DrawCell(Graphics &gfx, int x, int y, int w, int h, int t, unsigned digit) {
  if (digit == 1) {
    const int stem_x = x + (w - t) / 2;
    gfx.drawRect(stem_x, y, t, h);                 // stem
    gfx.drawRect(x + w / 6, y, stem_x - x - w / 6, t); // flag, top left
    gfx.drawRect(x, y + h - t, w, t);              // foot, full width
  } else {
    DrawDigit(gfx, x, y, w, h, t, digit);
  }
}

// value right-aligned in a field of `cells` digit cells; returns x after the field
template <typename Graphics>
int DrawField(Graphics &gfx, int x, int y, int w, int h, int t, int gap, unsigned value, int cells) {
  const int digits = CountDigits(value);
  unsigned div = 1;
  for (int i = 1; i < digits; ++i) div *= 10;
  for (int c = 0; c < cells; ++c) {
    if (c >= cells - digits) {
      DrawCell(gfx, x, y, w, h, t, (value / div) % 10);
      div /= 10;
    }
    x += w + gap;
  }
  return x;
}

// "bar:beat:quarter" in a fixed layout: the bar field is at least 3 digits wide, the beat field
// as wide as the beats per bar need. Size and positions only change past bar 999.
// The phrase boxes sit at the left edge, the beat circles next to them; the
// counter is centred in the rest.
// phrase: phrase count (bars 1..32), so the bar field needs only 2 digits.
template <typename Graphics>
void Draw(Graphics &gfx, unsigned bar, unsigned beat, unsigned sub, unsigned beats_per_bar,
          bool running, bool blink_on, bool phrase = false, bool flash = false) {
  DrawPhrases(gfx, bar, running, blink_on);
  const BeatsLayout beats(beats_per_bar);
  DrawBeats(gfx, kCounterX, beats, beats_per_bar, running ? static_cast<int>(beat) - 1 : -1, flash);
  const int area_x = kCounterX + beats.width + 2;
  const int area_w = kWidth - area_x;

  static constexpr int kFields = 3;
  const unsigned values[kFields] = { bar, beat, sub };
  int cells[kFields] = { CountDigits(bar), CountDigits(beats_per_bar), 1 };
  const int min_bar_cells = phrase ? 2 : 3;
  if (cells[0] < min_bar_cells) cells[0] = min_bar_cells;
  if (cells[1] < CountDigits(beat)) cells[1] = CountDigits(beat);
  const int total_cells = cells[0] + cells[1] + cells[2];

  // largest cell width that fits; tall, slim digits
  int w = kMaxDigitHeight / 2, h = 0, t = 0, gap = 0, total = 0;
  for (; w > 4; --w) {
    h = 3 * w;
    if (h > kMaxDigitHeight) h = kMaxDigitHeight;
    t = w / 4; if (t < 2) t = 2;
    gap = w / 4; if (gap < 2) gap = 2;
    // digits with gaps inside fields; between fields: gap, colon, gap
    total = total_cells * w + (total_cells - kFields) * gap + (kFields - 1) * (2 * gap + t);
    if (total <= area_w - 2 && h <= kHeight - 2)
      break;
  }

  int x = area_x + (area_w - total) / 2;
  const int y = (kHeight - h) / 2;

  for (int f = 0; f < kFields; ++f) {
    x = DrawField(gfx, x, y, w, h, t, gap, values[f], cells[f]) - gap;
    if (f < kFields - 1) { // colon
      x += gap;
      gfx.drawRect(x, y + h / 3 - t / 2, t, t);
      gfx.drawRect(x, y + (2 * h) / 3 - t / 2, t, t);
      x += t + gap;
    }
  }
}

} // namespace beatcounter_display
} // namespace TU

#endif // TU_BEATCOUNTER_H_
