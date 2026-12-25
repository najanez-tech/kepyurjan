// The lines of the picture not yet handed to the worker (kepyur_web.cpp on_frame). With Low latency a field comes as
// several frames, each with some of its lines new (Frame::y0, y1); one may come while the worker still draws the one
// before. Its lines then wait here and go with the next: a frame's data is always the whole picture, so whatever
// range goes later has them. Decoder thread only.
#pragma once
#include <algorithm>

namespace kp {

struct PendingLines {
  int width = 0, height = 0;
  int y0 = 0, y1 = 0;  // [y0, y1): what the page does not have; none: y0 == y1
  double since = 0;    // when the oldest of it came

  // A frame of w x h has come at time t, its lines [a, b) new. Of a new size: the page has nothing of it.
  void add(int w, int h, int a, int b, double t) {
    if (w != width || h != height) {
      width = w;
      height = h;
      a = 0;
      b = h;
      y0 = y1 = 0;
    }
    if (y0 == y1) {
      y0 = a;
      y1 = b;
      since = t;
    } else {
      y0 = std::min(y0, a);
      y1 = std::max(y1, b);
    }
  }
  void sent() { y0 = y1 = 0; }
};

}  // namespace kp
