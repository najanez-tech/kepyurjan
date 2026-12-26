// kp_enlarge_tests: the picture made larger (dsp/enlarge.h).
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

#include "enlarge.h"
#include "line_separator.h"

using namespace kp;

static int failed = 0;
#define CHECK(c) do { if (!(c)) failed++, std::printf("%d: CHECK failed: %s\n", __LINE__, #c); } while (0)

// The resampler's gain times the filter's is level up to 5.5 MHz on a clean signal; the filter's alone is on a noisy one.
static void the_loss_is_undone() {
  for (int detail = 0; detail < 3; detail++) {
    Enlarger e, noisy;
    e.tune(detail, 200), noisy.tune(detail, 50);
    std::printf("detail %d:", detail);
    for (double f = 0.5; f <= 6.6; f += 0.5) {
      const double all = LineSeparator::brightness_gain(f, detail) * e.gain(f);
      std::printf(" %.1f: %.2f/%.2f", f, all, noisy.gain(f));
      if (f <= 5) CHECK(std::fabs(all - 1) < 0.08 && std::fabs(noisy.gain(f) - 1) < 0.06);
      if (f == 5.5) CHECK(all > 0.8 && all < 1.06);
    }
    std::printf("\n");
  }
  CHECK(Enlarger::strength(0, 100) == 0 && Enlarger::strength(1, 100) > 0.4f && Enlarger::strength(1, 25) == 0);
}

// A level grey stays, a straight ramp stays straight and in its place, and there is no pattern of odd and even pixels.
static void level_and_straight() {
  const int w = 720, h = 60;
  std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4, 255);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) px[4 * (y * w + x)] = 137, px[4 * (y * w + x) + 1] = static_cast<uint8_t>(20 + x / 4), px[4 * (y * w + x) + 2] = static_cast<uint8_t>(20 + 3 * y);
  Enlarger e;
  e.tune(2, 200);
  int y0 = 0, y1 = h;
  e.run(px.data(), w, h, y0, y1, Enlarger::kBoth);
  CHECK(e.width() == 1440 && e.height() == 120 && y0 == 0 && y1 == 120);
  double worst = 0;
  bool grey = true;
  for (int y = 4; y < 116; y++)
    for (int x = 32; x < 1408; x++) {
      const uint8_t *p = e.out() + 4 * (y * 1440 + x);
      grey &= p[0] == 137 && p[3] == 255;
      worst = std::max({worst, std::fabs(p[1] - (20 + ((x + 0.5) / 2 - 0.5 - 1.5) / 4)), std::fabs(p[2] - (20 + 3 * ((y + 0.5) / 2 - 0.5)))});
    }
  CHECK(grey && worst < 1.6);
  if (!(grey && worst < 1.6)) std::printf("  grey %d, off by %.2f\n", grey, worst);
}

// A picture that comes in strips ends as the one that comes whole, and only the lines said to be new have changed.
static void strips_add_up() {
  const int w = 720, h = 484;
  std::mt19937 rng(3);
  std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
  for (auto size : {Enlarger::kWide, Enlarger::kBoth}) {
    Enlarger whole, strips;
    whole.tune(1, 200), strips.tune(1, 200);
    int a = 0, b = h;
    strips.run(px.data(), w, h, a, b, size);
    for (int y = 0; y < h;) {
      const int to = std::min(h, y + 62 + static_cast<int>(rng() % 5));
      for (size_t i = static_cast<size_t>(y) * w * 4; i < static_cast<size_t>(to) * w * 4; i++) px[i] = static_cast<uint8_t>(rng());
      const std::vector<uint8_t> before(strips.out(), strips.out() + static_cast<size_t>(strips.width()) * strips.height() * 4);
      a = y, b = to;
      strips.run(px.data(), w, h, a, b, size);
      const size_t row = static_cast<size_t>(strips.width()) * 4;
      CHECK(std::equal(before.begin(), before.begin() + static_cast<long>(a * row), strips.out()));
      CHECK(std::equal(before.begin() + static_cast<long>(b * row), before.end(), strips.out() + b * row));
      y = to;
    }
    a = 0, b = h;
    whole.run(px.data(), w, h, a, b, size);
    CHECK(std::equal(whole.out(), whole.out() + static_cast<size_t>(whole.width()) * whole.height() * 4, strips.out()));
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 60; i++) a = 0, b = h, whole.run(px.data(), w, h, a, b, size);
    std::printf("size %d: %.0f ms for 60 pictures\n", size, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
  }
}

int main() {
  the_loss_is_undone();
  level_and_straight();
  strips_add_up();
  std::printf("%d failed\n", failed);
  return failed ? 1 : 0;
}
