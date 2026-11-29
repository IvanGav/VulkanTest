#pragma once

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

// BLoon Mathematics
// Or alternatively, Bloons Like Mathematics

namespace blm {
    f32 dir(glm::vec2 a) {
        return glm::atan(a.y, a.x);
    }
    f32 len(glm::vec2 a) {
        return glm::sqrt(a.x * a.x + a.y * a.y);
    }
    f32 len_sq(glm::vec2 a) {
        return a.x * a.x + a.y * a.y;
    }
    // Rotate `v` to the `angle`. Aka make a new vec2 that points to `angle` with the length of `v`
    glm::vec2 rotate_to(glm::vec2 v, f32 angle) {
        f32 s = sin(angle), c = cos(angle);
        //std::sincosf32(angle, &s, &c); // TODO
        f32 len = blm::len(v);
        return glm::vec2{ len * c, len * s };
    }
}