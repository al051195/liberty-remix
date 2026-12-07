// The timecycle's colour filter, as GTAIV_COLOUR_FILTER=natural (the
// default) changes a line of timecyc.dat (community_fixes.cpp, the hook
// after its sscanf): the colour correction (columns 39-41, the scene's
// colour times CC * 2 / 255 in rage_postfx: the blue-green nights, the
// yellow evenings) neutral, 128. Nothing else: the desaturation (45, 48)
// and the gamma (47, 50) stay the game's. The gamma is the game's own lift
// of the darks (rage_postfx multiplies the colour by lum^(gamma - 1): at
// 0.8 by day, 1.58 times at a luminance of 0.1); set to 1 (2026-11-09 to
// 11-13) the darks crushed, and with the desaturation moved toward full
// colour the grass and leaves went acid (a park by day,
// 2026-11-13). gta4-rtx keeps that gamma too, as an exposure bias.
//
// GTAIV_COLOUR_FILTER=cool (never the default): the colour correction's
// own cast taken out, its brightness kept (the mean of the three), then
// red times 0.90 and blue times 1.12. Neutral alone leaves the picture as
// yellow: most of the warmth is in the light itself (Amb1 and Dir, columns
// 3-8: 255 216 117 and 227 172 100 at midday, EXTRASUNNY), so the
// correction leans the other way to meet it. 7 am clear: 120 105 84 ->
// 93 103 115; 6 am: 86 116 117 -> 96 106 119.

#pragma once

#include <cstdint>

namespace gtaiv_colour_filter {

inline constexpr uint32_t kColourCorrect = 39;  // columns 39, 40, 41 (%d)
inline constexpr uint32_t kColumns = 51;         // a line the filter applies to has at least these

struct Line {
  int32_t cc[3];
  float desaturation[2];  // near, far
  float gamma[2];
};

inline void Natural(Line* l) {
  for (int32_t& c : l->cc) c = 128;
}

inline void Cool(Line* l) {
  static constexpr float kScale[3] = {0.90f, 1.00f, 1.12f};
  const float mean = float(l->cc[0] + l->cc[1] + l->cc[2]) / 3.0f;
  for (int k = 0; k < 3; k++) {
    const int32_t c = int32_t(mean * kScale[k] + 0.5f);
    l->cc[k] = c > 255 ? 255 : c;
  }
}

}  // namespace gtaiv_colour_filter
