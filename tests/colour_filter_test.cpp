// The natural and cool colour filters of a timecycle line (src/colour_filter.h).

#include <cstdio>

#include "colour_filter.h"

namespace {

namespace cf = gtaiv_colour_filter;

bool Natural() {
  cf::Line l{{109, 120, 122}, {0.76f, 0.7f}, {0.8f, 0.78f}};
  cf::Natural(&l);
  const bool ok = l.cc[0] == 128 && l.cc[1] == 128 && l.cc[2] == 128 && l.desaturation[0] == 0.76f &&
                  l.desaturation[1] == 0.7f && l.gamma[0] == 0.8f && l.gamma[1] == 0.78f;
  std::printf("%s natural: the colour correction neutral, the desaturation and the gamma the game's\n",
              ok ? "ok" : "FAIL");
  return ok;
}

// The game's own lines (EXTRASUNNY, pc/data/timecyc.dat): 7 am, 6 am.
bool Cool() {
  cf::Line l{{120, 105, 84}, {0.66f, 0.7f}, {0.71f, 0.78f}};
  cf::Cool(&l);
  bool ok = l.cc[0] == 93 && l.cc[1] == 103 && l.cc[2] == 115 && l.desaturation[0] == 0.66f &&
            l.desaturation[1] == 0.7f && l.gamma[0] == 0.71f && l.gamma[1] == 0.78f;
  cf::Line m{{86, 116, 117}, {}, {}};
  cf::Cool(&m);
  ok = ok && m.cc[0] == 96 && m.cc[1] == 106 && m.cc[2] == 119;
  // A bright line: blue held at 255.
  cf::Line b{{240, 240, 240}, {}, {}};
  cf::Cool(&b);
  ok = ok && b.cc[0] == 216 && b.cc[1] == 240 && b.cc[2] == 255;
  std::printf("%s cool: the cast out, red down and blue up, the rest the game's\n", ok ? "ok" : "FAIL");
  return ok;
}

}  // namespace

int main() {
  const bool ok = Natural() & Cool();
  std::puts(ok ? "colour_filter: ok" : "colour_filter: FAILED");
  return ok ? 0 : 1;
}
