#ifndef TU_NOISE_H_
#define TU_NOISE_H_

// Noise voice for the DAC channel: noise generators and an AR envelope step.
// Runs once per core ISR (integer maths only) and doesn't depend on the
// hardware, see tools/noise_test for the desktop tests.

#include <stdint.h>

namespace TU {
namespace noise {

enum Type : uint8_t {
  WHITE,
  PINK,    // -3 dB/octave
  BROWN,   // -6 dB/octave
  BLUE,    // +3 dB/octave
  CRACKLE, // sparse random impulses
  METAL,   // short looping LFSR
  TYPE_LAST
};

class Generator {
public:

  void Init(uint32_t seed) {
    rng_ = seed ? seed : 0x2545F491; // xorshift gets stuck at zero
    lfsr_ = 1868;                    // a 93-step loop without audible DC (48 ones, 45 zeros)
    pink_[0] = pink_[1] = pink_[2] = 0;
    pink_prev_ = 0;
    brown_ = 0;
  }

  // next sample, -32768..32767
  int32_t Next(uint8_t type) {
    switch (type) {
      case PINK:
        return Saturate(Scale(NextPink(), 10500));
      case BROWN:
        // leaky integrator, corner ~40 Hz (state in Q8)
        brown_ += (White() * 256 - brown_) >> 6;
        return Saturate((brown_ * 5) >> 8);
      case BLUE: {
        int32_t pink = NextPink();
        int32_t diff = pink - pink_prev_;
        pink_prev_ = pink;
        return Saturate(Scale(diff, 19000));
      }
      case CRACKLE: {
        uint32_t r = Random();
        return (r & 0xFF) ? 0 : static_cast<int32_t>(r) >> 16;
      }
      case METAL: {
        uint32_t bit = (lfsr_ ^ (lfsr_ >> 6)) & 1;
        lfsr_ = (lfsr_ >> 1) | (bit << 14);
        return (lfsr_ & 1) ? 16384 : -16384;
      }
      default:
        return White();
    }
  }

private:

  uint32_t rng_;
  uint32_t lfsr_;
  int32_t pink_[3];
  int32_t pink_prev_;
  int32_t brown_;

  uint32_t Random() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
  }

  int32_t White() {
    return static_cast<int32_t>(Random()) >> 16;
  }

  // x * k, k in Q16
  static int32_t Scale(int32_t x, int32_t k) {
    return static_cast<int32_t>((static_cast<int64_t>(x) * k) >> 16);
  }

  static int32_t Saturate(int32_t x) {
    return x > 32767 ? 32767 : (x < -32768 ? -32768 : x);
  }

  // Paul Kellet's "economy" pink filter: three one-poles + white
  int32_t NextPink() {
    int32_t white = White();
    pink_[0] = Scale(pink_[0], 65382) + Scale(white, 6491);
    pink_[1] = Scale(pink_[1], 63111) + Scale(white, 19433);
    pink_[2] = Scale(pink_[2], 37356) + Scale(white, 68989);
    return pink_[0] + pink_[1] + pink_[2] + Scale(white, 12111);
  }
};

/* ---------- AR envelope ---------- */

// same order as ENV_STATES
enum Stage : uint8_t { IDLE, ATTACK, DECAY, SUSTAIN, RELEASE };

struct ArState {
  int32_t level;  // Q30
  uint8_t stage;
  bool gate_prev;
};

static constexpr int32_t kArOne = 1 << 30;

// One tick; coefficients in Q31. Same curves as the ENV mode, but a trigger
// that is shorter than the attack still gets the full attack, so percussive
// hits are equally loud whatever the pulsewidth.
inline void StepAr(ArState &s, bool gate, uint32_t k_attack, uint32_t k_release) {

  if (gate && !s.gate_prev)
    s.stage = ATTACK; // (re)trigger from the current level
  s.gate_prev = gate;

  switch (s.stage) {
    case ATTACK:
      s.level += static_cast<int32_t>((static_cast<int64_t>(kArOne + kArOne / 5 - s.level) * k_attack) >> 31);
      if (s.level >= kArOne) {
        s.level = kArOne;
        s.stage = SUSTAIN;
      }
      break;
    case RELEASE:
      s.level += static_cast<int32_t>((static_cast<int64_t>(-kArOne / 100 - s.level) * k_release) >> 31);
      if (s.level <= 0) {
        s.level = 0;
        s.stage = IDLE;
      }
      break;
    case IDLE:
      s.level = 0;
      if (gate)
        s.stage = ATTACK; // gate already open when the mode changed (e.g. ENV: AD had finished)
      break;
    default: // SUSTAIN; DECAY only if the mode changed while running
      if (gate) {
        s.level = kArOne;
        s.stage = SUSTAIN;
      }
      else
        s.stage = RELEASE;
      break;
  }
}

// CV input used as a gate (ADC counts, 500 = ~1.2 V); the hysteresis keeps
// slow or noisy signals from triggering twice
static constexpr int32_t kCvGateOpen = 500;
static constexpr int32_t kCvGateClose = 250;

inline bool CvGate(int32_t value, bool was_open) {
  return was_open ? value >= kCvGateClose : value > kCvGateOpen;
}

} // namespace noise
} // namespace TU

#endif // TU_NOISE_H_
