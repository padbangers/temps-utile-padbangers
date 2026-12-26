// Desktop tests for the noise generators and the AR envelope (TU_noise.h).
//   c++ -std=c++14 -Wall -I ../../soft/t_u_REV noise_test.cpp -o noise_test && ./noise_test
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "TU_noise.h"

using namespace TU::noise;

static const double kRate = 1000000.0 / 60;
static const int kN = 1 << 18;
static const int32_t kOne = 1 << 30;
static const char *const kNames[TYPE_LAST] = { "white", "pink", "brown", "blue", "crackle", "metal" };
static int failures = 0;

static void Check(bool ok, const char *test, const char *what, double value) {
  printf("%s %-18s %-8s %g\n", ok ? "ok  " : "FAIL", test, what, value);
  if (!ok) ++failures;
}

static std::vector<int32_t> Render(uint8_t type, int n = kN, uint32_t seed = 12345) {
  Generator g;
  g.Init(seed);
  std::vector<int32_t> out(n);
  for (auto &s : out) s = g.Next(type);
  return out;
}

// mean power per Hz in [f0, f1]: averaged DFT bins over 1024-sample Hann blocks
static double Density(const std::vector<int32_t> &x, double f0, double f1) {
  const int B = 1024;
  const int k0 = (int)ceil(f0 / kRate * B), k1 = (int)floor(f1 / kRate * B);
  double sum = 0;
  int count = 0;
  for (size_t start = 0; start + B <= x.size(); start += B * 2) {
    for (int k = k0; k <= k1; ++k) {
      double re = 0, im = 0;
      for (int i = 0; i < B; ++i) {
        double w = 0.5 - 0.5 * cos(2 * M_PI * i / B);
        re += w * x[start + i] * cos(2 * M_PI * k * i / B);
        im += w * x[start + i] * sin(2 * M_PI * k * i / B);
      }
      sum += re * re + im * im;
      ++count;
    }
  }
  return sum / count;
}

static uint32_t Coeff(double ms, double tau) { // as in Modulation_InitTables()
  return (uint32_t)((1.0 - exp(-tau / (ms * 0.001 * kRate))) * 2147483647.0);
}

int main() {
  for (int t = 0; t < TYPE_LAST; ++t) {
    auto x = Render(t);
    double sum = 0, sq = 0;
    int32_t lo = 0, hi = 0;
    int limits = 0;
    for (int32_t s : x) {
      sum += s; sq += (double)s * s;
      if (s < lo) lo = s;
      if (s > hi) hi = s;
      if (s >= 32767 || s <= -32768) ++limits;
    }
    Check(lo >= -32768 && hi <= 32767, "range", kNames[t], hi);
    if (t != CRACKLE) {
      Check(fabs(sum / kN / 32768) < (t == BROWN ? 0.1 : 0.03), "mean", kNames[t], sum / kN / 32768);
      double rms = sqrt(sq / kN) / 32768;
      Check(rms > 0.2 && rms < 0.6, "loudness", kNames[t], rms);
    }
    if (t == PINK || t == BROWN || t == BLUE)
      Check(limits < kN / 1000, "clipping", kNames[t], (double)limits / kN);
  }

  // slope from the band around 500 Hz to the band around 4 kHz (3 octaves)
  const struct { uint8_t type; double slope, tolerance; } kSlopes[] = {
    { WHITE, 0, 1 }, { PINK, -3, 1 }, { BROWN, -6, 1.5 }, { BLUE, 3, 1 }
  };
  for (auto &s : kSlopes) {
    auto x = Render(s.type);
    double db = 10 * log10(Density(x, 3800, 4200) / Density(x, 475, 525)) / 3;
    Check(fabs(db - s.slope) <= s.tolerance, "slope dB/oct", kNames[s.type], db);
  }

  {
    auto x = Render(CRACKLE);
    int impulses = 0;
    for (int32_t s : x) impulses += s != 0;
    double per_second = impulses / (kN / kRate);
    Check(per_second >= 40 && per_second <= 90, "crackle", "per sec", per_second);
  }
  for (uint32_t seed : { 0u, 1u, 12345u, 0xFFFFFFFFu }) {
    auto x = Render(METAL, 1000, seed);
    int period = 0;
    for (int p = 1; p < 500 && !period; ++p) {
      bool same = true;
      for (int i = 0; i + p < 1000 && same; ++i) same = x[i] == x[i + p];
      if (same) period = p;
    }
    Check(period == 93, "metal period", "samples", period);
  }
  {
    auto x = Render(WHITE, 100, 0);
    bool varies = false;
    for (int32_t s : x) varies |= s != x[0];
    Check(varies, "zero seed", "white", varies);
  }

  const uint32_t ka = Coeff(5, 1.79), kr = Coeff(300, 4.6);
  {
    ArState s = { 0, IDLE, false };
    int32_t peak = 0;
    StepAr(s, true, ka, kr);
    for (int i = 0; i < 20000; ++i) {
      StepAr(s, false, ka, kr);
      if (s.level > peak) peak = s.level;
    }
    Check(peak == kOne, "ar_short_trigger", "peak", (double)peak / kOne);
    Check(s.level == 0 && s.stage == IDLE, "ar_short_trigger", "end", s.level);
  }
  {
    ArState s = { 0, IDLE, false };
    for (int i = 0; i < 100000; ++i) StepAr(s, true, ka, kr);
    Check(s.level == kOne, "ar_hold", "level", (double)s.level / kOne);
  }
  {
    ArState s = { kOne, RELEASE, false };
    while (s.level > kOne / 2) StepAr(s, false, ka, kr);
    int32_t before = s.level;
    StepAr(s, true, ka, kr);
    Check(s.stage == ATTACK && s.level >= before && s.level - before < kOne / 20, "ar_retrigger", "rise", (double)(s.level - before) / kOne);
  }
  {
    ArState s = { 0, IDLE, false };
    for (int i = 0; i < 1000; ++i) StepAr(s, false, ka, kr);
    Check(s.level == 0 && s.stage == IDLE, "ar_idle", "level", s.level);
  }

  {
    // back from ENV mode (AD finished) with the gate still open
    ArState s = { 0, IDLE, true };
    for (int i = 0; i < 1000; ++i) StepAr(s, true, ka, kr);
    Check(s.level == kOne, "ar_open_gate_idle", "level", (double)s.level / kOne);
  }

  {
    // CV as gate: opens above 500 (~1.2 V), closes below 250, one gate per slow noisy ramp
    Check(!CvGate(500, false) && CvGate(501, false), "cv_gate", "opens", 501);
    Check(CvGate(250, true) && !CvGate(249, true), "cv_gate", "closes", 249);
    Check(!CvGate(-2000, false) && !CvGate(-2000, true), "cv_gate", "negative", -2000);
    bool open = false;
    int gates = 0;
    for (int i = 0; i < 4000; ++i) {
      int ramp = i < 2000 ? i : 4000 - i;
      bool now = CvGate(ramp + ((i & 1) ? 60 : -60), open);
      if (now && !open) ++gates;
      open = now;
    }
    Check(gates == 1 && !open, "cv_gate", "ramp", gates);
  }

  printf("%s (%d failed)\n", failures ? "FAILED" : "ALL PASSED", failures);
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
