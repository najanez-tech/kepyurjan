// kepyur (test build 6): the decoder's picture made larger for the screen, with the fine detail that the decoder's own
// resampler takes off put back on the way.
//
// The picture is 720 pixels a line, 13.3 MHz of them, and an analog camera's detail goes up to 5.5 or 6 MHz: near enough to
// half of that for a screen's own way of enlarging, the mean of the two pixels either side, to take off nearly half of it.
// Made twice as wide here, by a filter that is level up to kLevelMhz, what the screen does after takes off a tenth.
// The decoder's resampler (line_separator.h) has to be down by the grid's end as well and begins early: 5.5 MHz comes out
// of it at 0.55 of its size, at detail 2 at 0.73. That is known, tap by tap, so the same filter undoes it. Noise that lies
// there comes up as well: so on a noisy signal less of it is undone, and none on a weak one (strength).
#pragma once
#include <cstdint>
#include <vector>

namespace kp {

class Enlarger {
public:
  enum Size { kSame = 0, kWide = 1, kBoth = 2 };  // as it is; twice as wide; twice as wide and as high
  static constexpr double kLevelMhz = 5.5, kEndMhz = 6.6;  // level up to here, nothing from there

  // How the next lines are filtered. detail, sync_snr: the frame's (Frame). True: that has changed, and the lines made
  // before are of the filter before.
  bool tune(int detail, float sync_snr);
  // How much of the resampler's loss is undone, 0 to 1
  static float strength(int detail, float sync_snr);
  // The filter's gain at so many MHz, for the tests: what tune() was asked for, and the taps as they are
  double gain(double mhz) const;

  // Lines [y0, y1) of px (RGBX, w x h, all of it there) are new: the lines of out() that are made from them are made
  // again, and [y0, y1) comes back as which those are. A new size or w or h: all of them.
  void run(const uint8_t *px, int w, int h, int &y0, int &y1, Size size);
  const uint8_t *out() const { return _size == kBoth ? _out.data() : _wide.data(); }
  int width() const { return 2 * _w; }
  int height() const { return _size == kBoth ? 2 * _h : _h; }

private:
  static constexpr int kReach = 7;  // pixels either side that a line's filter goes by
  void design(int detail, float strength);
  void widen(const uint8_t *in, uint8_t *out);
  int _w = 0, _h = 0;
  Size _size = kSame;
  int _detail = -1, _step = -1;
  float _snr = 0;
  // The two pixels made of each lie a quarter of a pixel to its left and its right, with the same weights in opposite
  // order: kept as the half sums and half differences of each pair of weights, of 4096.
  int16_t _even[kReach + 1] = {}, _odd[kReach + 1] = {};
  std::vector<int16_t> _in;
  std::vector<uint32_t> _left, _right;
  std::vector<uint8_t> _wide, _out;
};

}  // namespace kp
