#pragma once
#include "engine.hpp"

namespace ascii {
// A deterministic surface-sampling morph. Particle index is its persistent
// identity; the same index maps to the same source/destination sample each frame.
std::vector<Triangle> morphParticles(const std::vector<Triangle>& source,
                                     const std::vector<Triangle>& destination,
                                     float progress, float time,
                                     int particleCount, float spread = 0.0f);
}
