#pragma once
#include "Object/Collider.h"
#include <algorithm>
#include <cmath>
#include <vector>

// 정적 장애물과 발 위치 기준 플레이어 AABB를 이용한 수평 이동 충돌.
class CollisionWorld {
public:
    void Clear() { obstacles.clear(); }
    void Add(const Collider& obstacle) { obstacles.push_back(obstacle); }
    const std::vector<Collider>& GetObstacles() const { return obstacles; }

    // 눈에서 카메라까지의 선분이 장애물에 닿으면 카메라만 뒤로 당긴다.
    glm::vec3 ClipCamera(const glm::vec3& eye, const glm::vec3& desired) const {
        const glm::vec3 delta = desired - eye;
        float closest = 1.0f;
        constexpr float margin = 0.015f;
        for (const Collider& obstacle : obstacles) {
            float enter = 0.0f, exit = 1.0f;
            for (int axis = 0; axis < 3; ++axis) {
                const float low = obstacle.min[axis] - margin;
                const float high = obstacle.max[axis] + margin;
                if (std::abs(delta[axis]) < 0.000001f) {
                    if (eye[axis] < low || eye[axis] > high) { enter = 2.0f; break; }
                } else {
                    float a = (low - eye[axis]) / delta[axis];
                    float b = (high - eye[axis]) / delta[axis];
                    if (a > b) std::swap(a, b);
                    enter = std::max(enter, a);
                    exit = std::min(exit, b);
                    if (enter > exit) break;
                }
            }
            if (enter <= exit && enter <= 1.0f) closest = std::min(closest, enter);
        }
        return eye + delta * closest;
    }

    // 가까운 절단면의 모서리까지 장애물 밖에 있도록 절단 거리를 줄인다.
    float CameraNearPlane(const glm::vec3& position, float preferred, float fovDegrees, float aspect) const {
        const float tangent = std::tan(fovDegrees * 0.00872664626f);
        const float cornerFactor = std::sqrt(1.0f + tangent * tangent * (1.0f + aspect * aspect));
        float distance = preferred * cornerFactor / 0.9f;
        for (const Collider& obstacle : obstacles) {
            const glm::vec3 nearest = glm::clamp(position, obstacle.min, obstacle.max);
            distance = std::min(distance, glm::length(position - nearest));
        }
        return std::max(0.001f, std::min(preferred, distance * 0.9f / cornerFactor));
    }

    glm::vec3 Move(const glm::vec3& feet, const glm::vec3& delta, float radius, float height) const {
        glm::vec3 position = feet;
        constexpr float clearance = 0.001f;
        // X와 Z를 각각 풀어 벽과 가구의 가장자리를 따라 이동할 수 있게 한다.
        for (int axis : {0, 2}) {
            const int side = axis == 0 ? 2 : 0;
            const float amount = delta[axis];
            if (amount == 0.0f) continue;
            float target = position[axis] + amount;
            for (const Collider& obstacle : obstacles) {
                if (position.y + height <= obstacle.min.y || position.y >= obstacle.max.y) continue;
                const float sideMin = obstacle.min[side] - radius;
                const float sideMax = obstacle.max[side] + radius;
                if (position[side] <= sideMin || position[side] >= sideMax) continue;
                const float low = obstacle.min[axis] - radius;
                const float high = obstacle.max[axis] + radius;
                if (amount > 0.0f && position[axis] <= low && target > low)
                    target = std::min(target, low - clearance);
                else if (amount < 0.0f && position[axis] >= high && target < high)
                    target = std::max(target, high + clearance);
                // 이미 겹친 상태에서 시작한 경우 탈출을 막지 않는다.
            }
            position[axis] = target;
        }
        return position;
    }
private:
    std::vector<Collider> obstacles;
};
