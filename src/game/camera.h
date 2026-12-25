// The classic RTS camera: a fixed 2:1 dimetric view. It pans and zooms, it never turns.
// World space: x and z are the map's x and y, y is up, one unit is one tile.
#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace game {

struct Camera {
    static constexpr float kNear = 9, kFar = 34;    // how small and how large the height gets in play
    glm::vec2 target{64, 64};   // map point in the centre of the screen
    float height = 15;          // world units from the top to the bottom of the screen
    glm::vec2 screen{1600, 900};
    float lift = 0;             // how high the land is there: on a mountain the picture rises with it

    // 30 degrees of elevation makes a square tile exactly twice as wide as tall.
    static glm::vec3 forward() { return glm::normalize(glm::vec3(-0.6123724f, -0.5f, -0.6123724f)); }
    static glm::vec3 right() { return glm::normalize(glm::cross(forward(), glm::vec3(0, 1, 0))); }
    static glm::vec3 up() { return glm::cross(right(), forward()); }
    float pixelsPerUnit() const { return screen.y / height; }
    glm::vec3 focus() const { return {target.x, 0.8f + lift, target.y}; }
    glm::mat4 viewProj() const {
        const float h = height / 2, w = h * screen.x / screen.y;
        return glm::ortho(-w, w, -h, h, 1.0f, 200.0f) * glm::lookAt(focus() - forward() * 100.0f, focus(), glm::vec3(0, 1, 0));
    }
    glm::vec2 toScreen(glm::vec3 p) const {
        const glm::vec3 d = p - focus();
        return {screen.x / 2 + glm::dot(d, right()) * pixelsPerUnit(), screen.y / 2 - glm::dot(d, up()) * pixelsPerUnit()};
    }
    // A point on the ray under a pixel, at world height y.
    glm::vec3 atHeight(glm::vec2 px, float y) const {
        const glm::vec2 o = (px - screen * 0.5f) / pixelsPerUnit();
        const glm::vec3 p = focus() + right() * o.x - up() * o.y, f = forward();
        return p + f * ((y - p.y) / f.y);
    }
};

}  // namespace game
