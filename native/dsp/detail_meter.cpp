// kepyur (test build 5): how much picture there is at each frequency. See detail_meter.h.
#include "detail_meter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "log.h"

namespace kp {
namespace {
constexpr double kBinMhz = kDecoderFs * 1e-6 / 1024;
// The bins of a band: a quarter of a MHz either side of its middle
int first_bin(int band) { return static_cast<int>(std::ceil((DetailMeter::mhz(band) - 0.25) / kBinMhz)); }
}  // namespace

DetailMeter::DetailMeter() : _fft(kN), _win(hann(kN)), _x(kN) {
  for (Spec &s : _s) s.resize(kN);
}

void DetailMeter::set_std(const VideoStd &s, bool pal) {
  _lag = pal ? 2 : 1;
  // kN samples are 51.2 us: in the middle of the drawn window, 54 us, clear of the burst and of the blanking's edges
  _start = (s.window.start_us + (s.window.width_us - kN / (kDecoderFs * 1e-6)) / 2) * kDecoderFs * 1e-6;
  restart();
}

void DetailMeter::restart() {
  _all = _noise = _one = _two = {};
  _lines = _empty = _have = 0;
}

// A line's spectrum, with its start where it is between two samples
bool DetailMeter::take(const SampleRings &R, double ls, float span, Spec &out) {
  const double at = ls + _start;
  const int64_t from = static_cast<int64_t>(std::floor(at));
  if (!(span > 0) || !R.has(from, from + kN)) return false;
  R.read(from, _x.data(), kN);
  float mean = 0;
  for (const float v : _x) mean += v / kN;
  // (rms: a sine of amplitude a has a^2 / 2, half of it at the positive frequencies, through the window's 3/8)
  const float k = static_cast<float>(std::sqrt(2 / 0.375) / kN) / span;
  for (int i = 0; i < kN; i++) out[i] = (_x[i] - mean) * _win[i] * k;
  _fft.run(out.data());
  const double turn = 2 * M_PI * (at - static_cast<double>(from)) / kN;
  for (int b = first_bin(0); b < first_bin(kBands); b++) out[b] *= std::polar(1.f, static_cast<float>(turn * b));
  return true;
}

bool DetailMeter::line(const SampleRings &R, double ls, int64_t k, float span, bool good) {
  const auto add = [](std::array<double, kBands> &sum, const Spec &a, const Spec &b) {
    for (int band = 0; band < kBands; band++)
      for (int i = first_bin(band); i < first_bin(band + 1); i++) sum[band] += (a[i] * std::conj(b[i])).real();
  };
  if (k >= -8 && k <= -3) {  // after the equalising pulses, ahead of the picture
    if (k % 2 == 0 && good && take(R, ls, span, _s[0])) add(_noise, _s[0], _s[0]), _empty++;
    _have = 0;
    return false;
  }
  if (k < 4) return false;
  const int64_t in = (k - 4) % kEvery;
  if (in == 0) _have = 0, _k0 = k;
  if (in > 2 * _lag || in % _lag != 0) return false;
  if (!good || in / _lag != _have || k - _k0 != in || !take(R, ls, span, _s[_have])) {
    _have = -1;
    return false;
  }
  if (++_have < 3) return false;
  for (const Spec &s : _s) add(_all, s, s);
  add(_one, _s[0], _s[1]), add(_one, _s[1], _s[2]);
  add(_two, _s[0], _s[2]);
  if (++_lines < kLinesWanted) return false;
  finish();
  return true;
}

void DetailMeter::finish() {
  Reading &r = _reading;
  r = {};
  r.lines = _lines, r.empty = _empty;
  const auto size = [](double power) { return static_cast<float>(std::sqrt(std::max(power, 0.0))); };
  for (int b = 0; b < kBands; b++) {
    const double one = _one[b] / (2 * _lines), two = _two[b] / _lines;
    r.all[b] = size(_all[b] / (3 * _lines));
    r.noise[b] = size(_noise[b] / std::max(_empty, 1));
    r.bright[b] = size((two + one) / 2);
    r.colour[b] = size((two - one) / 2);
  }
  restart();
}

float DetailMeter::Reading::sharp(int band) const {
  const double low = (bright[0] * mhz(0) + bright[1] * mhz(1) + bright[2] * mhz(2)) / 3;
  return low > 0 ? static_cast<float>(bright[band] * mhz(band) / low) : 0;
}

void DetailMeter::log() const {
  const Reading &r = _reading;
  const auto row = [](auto value, const char *format) {
    std::string s;
    char one[16];
    for (int b = 0; b < kBands; b++) std::snprintf(one, sizeof one, format, value(b)), s += one;
    return s;
  };
  // (of 1000 from black to white)
  KP_LOGI("detail: MHz       %s (%d lines, %d empty; 1000 is black to white)", row([](int b) { return mhz(b); }, " %5.1f").c_str(), r.lines, r.empty);
  KP_LOGI("detail: signal    %s", row([&](int b) { return 1000 * r.all[b]; }, " %5.1f").c_str());
  KP_LOGI("detail: noise     %s", row([&](int b) { return 1000 * r.noise[b]; }, " %5.1f").c_str());
  KP_LOGI("detail: brightness%s", row([&](int b) { return 1000 * r.bright[b]; }, " %5.1f").c_str());
  KP_LOGI("detail: colour    %s", row([&](int b) { return 1000 * r.colour[b]; }, " %5.1f").c_str());
  KP_LOGI("detail: sharp %%   %s", row([&](int b) { return 100 * r.sharp(b); }, " %5.0f").c_str());
}

}  // namespace kp
