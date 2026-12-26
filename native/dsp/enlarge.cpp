// kepyur (test build 6): the picture made larger for the screen. See enlarge.h.
#include "enlarge.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "line_separator.h"
#include "video_std.h"

namespace kp {
namespace {
constexpr double kPixelMhz = kDecoderFs * 1e-6 / kSamplesPerPixel;  // 13.3: a line's pixels
constexpr int kSteps = 8;                                          // strengths told apart
}  // namespace

float Enlarger::strength(int detail, float snr) {
  // (rolled off by its noise: there is nothing to undo up there. 0: not known yet)
  if (snr <= 0 || LineSeparator::roll_off(snr, detail) > 0) return 0;
  return std::clamp((snr - 60) / 80, 0.f, 1.f);
}

bool Enlarger::tune(int detail, float snr) {
  _snr = _snr > 0 && snr > 0 ? _snr + 0.02f * (snr - _snr) : snr;
  const float want = strength(detail, _snr) * kSteps;
  // (a step only once it is well past the one in use: the reading wanders)
  const int step = detail == _detail && std::fabs(want - static_cast<float>(_step)) < 0.8f ? _step : static_cast<int>(std::lround(want));
  if (detail == _detail && step == _step) return false;
  _detail = detail, _step = step;
  design(detail, static_cast<float>(step) / kSteps);
  return true;
}

// The weights: the wanted gain over frequency as a sum of cosines, a quarter of a pixel off, under a Kaiser-like window.
void Enlarger::design(int detail, float strength) {
  constexpr int kPoints = 512;
  double h[2 * kReach + 1] = {}, sum = 0;
  for (int i = 0; i < kPoints; i++) {
    const double f = (i + 0.5) / kPoints * kPixelMhz / 2;
    const double fade = f <= kLevelMhz ? 1 : f >= kEndMhz ? 0 : 0.5 + 0.5 * std::cos(M_PI * (f - kLevelMhz) / (kEndMhz - kLevelMhz));
    const double lost = std::max(LineSeparator::brightness_gain(f, detail), 0.3);
    const double gain = fade * (1 + strength * (1 / lost - 1));
    for (int t = -kReach; t <= kReach; t++) h[t + kReach] += 2.0 / kPoints * 0.5 * gain * std::cos(2 * M_PI * f / kPixelMhz * (t + 0.25));
  }
  for (int t = -kReach; t <= kReach; t++) {
    const double r = (t + 0.25) / (kReach + 1);
    h[t + kReach] *= std::pow(std::cos(M_PI / 2 * r), 0.7);
    sum += h[t + kReach];
  }
  // h[t]: for the pixel to the left, of the one t to the right
  int total = 0;
  for (int t = 0; t <= kReach; t++) {
    const double a = h[kReach + t] / sum, b = h[kReach - t] / sum;
    _even[t] = static_cast<int16_t>(std::lround(4096 * (t ? (a + b) / 2 : a)));
    _odd[t] = static_cast<int16_t>(std::lround(4096 * (t ? (a - b) / 2 : 0)));
    total += t ? 2 * _even[t] : _even[t];
  }
  _even[0] = static_cast<int16_t>(_even[0] + 4096 - total);  // (level grey stays what it is, to the digit)
}

double Enlarger::gain(double mhz) const {
  double re = _even[0], im = 0;  // (about the pixel's own place, left)
  for (int t = 1; t <= kReach; t++) {
    const double a = 2 * M_PI * mhz / kPixelMhz * t;
    re += 2 * _even[t] * std::cos(a), im += 2 * _odd[t] * std::sin(a);
  }
  return std::hypot(re, im) / 4096;
}

void Enlarger::widen(const uint8_t *in, uint8_t *out) {
  const int n = 4 * _w;
  int16_t *__restrict x = _in.data() + 4 * kReach;
  for (int i = 0; i < n; i++) x[i] = in[i];
  for (int i = 1; i <= kReach; i++)
    for (int c = 0; c < 4; c++) x[c - 4 * i] = x[c], x[n - 4 + c + 4 * i] = x[n - 4 + c];
  uint8_t *__restrict l = reinterpret_cast<uint8_t *>(_left.data()), *__restrict r = reinterpret_cast<uint8_t *>(_right.data());
  const int16_t *const e = _even, *const o = _odd;
  static_assert(kReach == 7);
  for (int i = 0; i < n; i++) {
    const auto s = [&](int t) { return static_cast<int16_t>(x[i + 4 * t] + x[i - 4 * t]); };
    const auto d = [&](int t) { return static_cast<int16_t>(x[i + 4 * t] - x[i - 4 * t]); };
    const int32_t both = x[i] * e[0] + s(1) * e[1] + s(2) * e[2] + s(3) * e[3] + s(4) * e[4] + s(5) * e[5] + s(6) * e[6] + s(7) * e[7] + 2048;
    const int32_t turn = d(1) * o[1] + d(2) * o[2] + d(3) * o[3] + d(4) * o[4] + d(5) * o[5] + d(6) * o[6] + d(7) * o[7];
    const int32_t a = (both + turn) >> 12, b = (both - turn) >> 12;
    l[i] = static_cast<uint8_t>(a < 0 ? 0 : a > 255 ? 255 : a);
    r[i] = static_cast<uint8_t>(b < 0 ? 0 : b > 255 ? 255 : b);
  }
  uint32_t *__restrict to = reinterpret_cast<uint32_t *>(out);
  const uint32_t *__restrict lp = _left.data(), *__restrict rp = _right.data();
  for (int i = 0; i < _w; i++) to[2 * i] = lp[i], to[2 * i + 1] = rp[i];
}

void Enlarger::run(const uint8_t *px, int w, int h, int &y0, int &y1, Size size) {
  if (w != _w || h != _h || size != _size) {
    _w = w, _h = h, _size = size;
    _in.assign(static_cast<size_t>(4 * (w + 2 * kReach)), 0);
    _left.assign(static_cast<size_t>(w), 0), _right.assign(static_cast<size_t>(w), 0);
    _wide.assign(static_cast<size_t>(w) * 2 * h * 4, 0);
    _out.assign(size == kBoth ? _wide.size() * 2 : 0, 0);
    y0 = 0, y1 = h;
  }
  if (_step < 0) design(0, 0), _detail = 0, _step = 0;
  const size_t in_row = static_cast<size_t>(w) * 4, row = 2 * in_row;
  for (int y = y0; y < y1; y++) widen(px + y * in_row, &_wide[y * row]);
  if (size != kBoth) return;
  // Each line makes two, a quarter of a line above and below its place, of the four lines about them (Catmull-Rom's
  // weights, of 64). A line reaches two up and two down.
  const int from = std::max(2 * (y0 - 2), 0), to = std::min(2 * (y1 + 2), 2 * h);
  for (int y = from; y < to; y++) {
    const int at = y / 2, way = y % 2 ? 1 : -1;  // the nearest line, and the side the next nearest is on
    const auto line = [&](int k) { return &_wide[static_cast<size_t>(std::clamp(k, 0, h - 1)) * row]; };
    const uint8_t *a = line(at - way), *b = line(at), *c = line(at + way), *d = line(at + 2 * way);
    uint8_t *__restrict o = &_out[static_cast<size_t>(y) * row];
    for (size_t i = 0; i < row; i++) {
      const int16_t v = static_cast<int16_t>((static_cast<int16_t>(56 * b[i]) + static_cast<int16_t>(14 * c[i]) -
                                              static_cast<int16_t>(4 * a[i]) - static_cast<int16_t>(2 * d[i]) + 32) >> 6);
      o[i] = static_cast<uint8_t>(v < 0 ? 0 : v > 255 ? 255 : v);
    }
  }
  y0 = from, y1 = to;
}

}  // namespace kp
