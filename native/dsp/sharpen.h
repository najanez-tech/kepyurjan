// Sharpness: the picture's fine detail across the line made stronger, as a television's sharpness control does.
#pragma once
#include <cstdint>
#include <vector>

namespace kp {

class Sharpener {
public:
  // Lines [y0, y1) of the frame (RGBX, W wide), in place. strength: 1 to 3; 0 does nothing.
  // Brightness alone, by what a pixel stands out from those two either side of it (3.4 MHz: the top of what analog
  // video carries well). What stands out by little is noise and stays as it is; no edge overshoots by more than kMost.
  void lines(uint8_t *frame, int W, int y0, int y1, int strength);

private:
  static constexpr int kNoise = 10, kMost = 48;  // of 255
  std::vector<int16_t> _y, _add;
};

}  // namespace kp
