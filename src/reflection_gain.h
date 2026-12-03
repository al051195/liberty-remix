// Dev aid: RECOMP_RT_REFL_GAIN scales how strongly the traced reflections
// are added to the image (RayReflection::output_scale and
// RayForwardReflection::output_scale), 2 by default: the shaders multiply
// the traced light back up by 10 (kTermScale), so the gain is a plain
// multiplier on the reflection term and leaves the surfaces' own weighting
// (Fresnel, specular, vertex colour) alone. The debug view divides by the
// same scale, so it shows the same picture at any gain.
#pragma once

#include <cstdlib>

namespace gtaiv_rt {

inline float ReflectionGain() {
  static const float gain = [] {
    const char* e = std::getenv("RECOMP_RT_REFL_GAIN");
    const float g = e ? float(std::atof(e)) : 2.0f;
    return g > 0.0f ? g : 2.0f;
  }();
  return gain;
}

}  // namespace gtaiv_rt
