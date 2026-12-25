#include "sharpen.h"

#include <algorithm>
#include <cstddef>

namespace kp {

void Sharpener::lines(uint8_t *frame, int W, int y0, int y1, int strength) {
  if (strength <= 0 || W < 8) return;
  const int gain = strength == 1 ? 3 : strength == 2 ? 6 : 10;  // sixteenths
  _y.resize(static_cast<size_t>(W));
  _add.assign(static_cast<size_t>(W), 0);
  int16_t *const y = _y.data(), *const add = _add.data();
  for (int line = y0; line < y1; line++) {
    uint8_t *const p = frame + static_cast<size_t>(line) * W * 4;
    for (int x = 0; x < W; x++) y[x] = static_cast<int16_t>((p[4 * x] * 77 + p[4 * x + 1] * 150 + p[4 * x + 2] * 29) >> 8);
    for (int x = 2; x < W - 2; x++) {
      const int d = 2 * y[x] - y[x - 2] - y[x + 2];
      const int past = std::max(d - kNoise, 0) + std::min(d + kNoise, 0);
      add[x] = static_cast<int16_t>(std::clamp(past * gain / 16, -kMost, kMost));
    }
    for (int x = 0; x < W; x++)
      for (int c = 0; c < 3; c++) p[4 * x + c] = static_cast<uint8_t>(std::clamp(p[4 * x + c] + add[x], 0, 255));
  }
}

}  // namespace kp
