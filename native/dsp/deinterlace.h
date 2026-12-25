// kepyur: the Deinterlacer is fpvDROID's of 051d2b0 (its native/dsp/deinterlace.h).
// fpvDROID decoder: fields into frames. A field is every other line of the picture: W x A pixels (RGBX), into a
// frame of W x 2A.
#pragma once
#include <cstdint>
#include <vector>

namespace kp {

// Field a on the frame's even lines and b on the odd ones: a frame woven from its two fields.
void weave(const uint8_t *a, const uint8_t *b, int W, int A, uint8_t *frame);

// Lines [y0, y1) of the frame made from one field with each of its lines twice: frame line y is field row y / 2.
// frame is the whole frame (line 0 first).
void double_lines(const uint8_t *f, int W, int A, uint8_t *frame, int y0, int y1);

// Smooth lines (PictureOpts::smooth_lines): one field into the frame at its own lines (the even ones when upper), and the
// lines between made up in two steps.
//  - From the field alone: interpolated from its lines above and below, along whichever of 5 directions matches best, so
//    that a diagonal edge stays a clean diagonal instead of a staircase. Each pixel is kept between the pixels straight
//    above and below it.
//  - What stands still has its own line at that place: the other field's, in the picture before. So the brightness of a
//    pixel made up is brought to that one's, as near as what moves there allows (reach). Without this step an edge that
//    lies level was whole in one picture and half grey in the next: an OSD's letters, half of whose edges one field has
//    and the other has not. The colour stays the field's own, for a noisy signal's is another in every field: held
//    against the picture before as well, it was drawn in stripes a line high.
// (The second step is after the bound of yadif, ffmpeg's deinterlacer, with fields that are past alone: none is waited
// for.)
class Deinterlacer {
public:
  // Lines [y0, y1) of the frame; frame is the whole frame (line 0 first). A field's lines come in order from line 0 on, in
  // as many parts as it is drawn in (PictureOpts::strips), each the same as in the whole frame: a line between field rows
  // reads the rows either side of it, line y up to row y / 2 + 1 (upper) or y / 2.
  // A row not drawn (drawn: one flag a row) is the frame's own line there, which stays as it is; so does a line
  // between two of those. W: 20 at least.
  void smooth(const uint8_t *field, const uint8_t *drawn, bool upper, int W, int A, uint8_t *frame, int y0, int y1);
  // The fields so far are no longer what the next ones are held against.
  void forget() { _seen[0] = _seen[1] = {}, _rows = 0; }

private:
  // Of each kind of field (the lower ones, the upper), a byte a pixel: the brightness of each row when it was last drawn,
  // and how far that was from the time before (255: not known), the most of the pixel and the two beside it.
  struct Seen {
    std::vector<uint8_t> bright, moved, drawn;  // (drawn: a flag a row)
  };
  void see(Seen &s, int r, const uint8_t *row, bool drawn, int W);
  Seen _seen[2];
  int _rows = 0;                    // how many of the field's rows are in there already
  std::vector<uint8_t> _was, _off;  // see(): the row's brightness before, and how far off that it is
};

}  // namespace kp
