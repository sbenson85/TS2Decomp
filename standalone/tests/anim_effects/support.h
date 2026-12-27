#pragma once
// golden_anim_effects' shared helpers: the areas and a comparison with a tolerance. The test harness is golden_core's.
#include "tests/core/harness.h"

#include <cmath>
#include <initializer_list>
#include <string>

namespace golden {

Area AnimationTests();
Area BlendingTests();
Area TimerAndEventTests();
Area EffectDescriptionTests();
Area ParticleTests();

// Registers the classes that reading an animation resource makes (anim_tests.cpp).
void RegisterAnimationClasses();

namespace fxtest {

inline void Near(Test &test, const std::string &what, double actual, double expected, double tolerance = 1e-5)
{
    if (std::fabs(actual - expected) <= tolerance) test.True(what, true);
    else test.Fail(what + " got " + std::to_string(actual) + " want " + std::to_string(expected));
}
inline void NearAll(Test &test, const std::string &what, const float *actual, std::initializer_list<float> expected,
                    double tolerance = 1e-5)
{
    size_t i = 0;
    for (const float value : expected) {
        Near(test, what + " [" + std::to_string(i) + "]", actual[i], value, tolerance);
        ++i;
    }
}

} // namespace fxtest
} // namespace golden
