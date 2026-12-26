// kepyur (test build 5): how much picture there is at each frequency of the signal as it comes from the discriminator,
// ahead of every filter of the picture's: whether fine detail is there to be shown at all. For the log.
//
// The spectrum of a line's picture, of a few lines a field, against that of the empty lines above the picture, which have
// the noise and nothing else. And of each such line against the lines one and two of its kind further down (NTSC: the
// next two; PAL: the second and the fourth next, where the subcarrier goes the same way): what is alike on all of them
// is brightness, what turns over from one to the next is colour, and noise is neither, however strong it is.
#pragma once
#include <array>
#include <complex>
#include <cstdint>
#include <vector>

#include "rings.h"
#include "spectrum.h"
#include "video_std.h"

namespace kp {

class DetailMeter {
public:
  static constexpr int kBands = 13;  // 1 to 7 MHz, each half a MHz wide
  static constexpr double mhz(int band) { return 1 + 0.5 * band; }
  // Sizes (rms) of black to white
  struct Reading {
    std::array<float, kBands> all{};     // a picture line's, noise and colour and all
    std::array<float, kBands> noise{};   // an empty line's
    std::array<float, kBands> bright{};  // the brightness the lines share
    std::array<float, kBands> colour{};  // ... and the colour
    int lines = 0, empty = 0;
    // The brightness against what a picture of sharp edges has: that goes down as the frequency goes up, so size times
    // frequency is level. 1 at 1 to 2 MHz; the camera's, the transmitter's and the receiver's losses together after it.
    float sharp(int band) const;
  };

  DetailMeter();
  void set_std(const VideoStd &s, bool pal);
  void restart();
  // A line has ended: k its row in the picture (under 0: above it), ls its start, span black to white in MHz; good: its
  // own hsync was found and the levels are its own. True: a reading is ready (reading), about every 5 s.
  bool line(const SampleRings &R, double ls, int64_t k, float span, bool good);
  const Reading &reading() const { return _reading; }
  void log() const;

private:
  static constexpr int kN = 1024, kEvery = 48, kLinesWanted = 1500;
  using Spec = std::vector<cf>;
  bool take(const SampleRings &R, double ls, float span, Spec &out);
  void finish();

  Fft _fft;
  std::vector<float> _win, _x;
  double _start = 0;  // where on the line, samples after its hsync
  int _lag = 1, _have = 0;
  int64_t _k0 = 0;
  Spec _s[3];
  std::array<double, kBands> _all{}, _noise{}, _one{}, _two{};
  int _lines = 0, _empty = 0;
  Reading _reading;
};

}  // namespace kp
