#pragma once
#include "Object/Collider.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

// 정적 장애물과 발 위치 기준 플레이어 AABB를 이용한 수평 이동 충돌.
class CollisionWorld {
public:
    void Clear() {
        obstacles.clear();
        supports.clear();
        dropObstacles.clear();
        gates.clear();
        dropFloorHeight.reset();
    }
    void SetDropFloorHeight(float height) { dropFloorHeight = height; }
    void Add(const Collider& obstacle) { obstacles.push_back(obstacle); }
    void AddSupport(const Collider& surface) { supports.push_back(surface); }
    void AddDropObstacle(const Collider& obstacle) { dropObstacles.push_back(obstacle); }
    const std::vector<Collider>& GetObstacles() const { return obstacles; }
    // 여닫는 문 자리: 닫혀 있을 때만 이동·카메라·떨어뜨린 물건을 막는다 (처음엔 닫힘)
    size_t AddGate(const Collider& gate) {
        gates.push_back({ gate, false });
        return gates.size() - 1;
    }
    // 움직이는 문짝처럼 막는 범위가 바뀌는 자리
    void SetGateCollider(size_t index, const Collider& collider) {
        if (index < gates.size()) gates[index].collider = collider;
    }
    void SetGateOpen(size_t index, bool open) {
        if (index < gates.size()) gates[index].open = open;
    }

    // 위에서 내려오는 물건이 이번 프레임에 통과한 지지면 중 가장 높은 곳을 찾는다.
    float LandingHeight(const Collider& before, const Collider& after, float floorY) const {
        float result = std::max(floorY, dropFloorHeight.value_or(floorY));
        for (const Collider& surface : supports) {
            if (before.max.x <= surface.min.x || before.min.x >= surface.max.x ||
                before.max.z <= surface.min.z || before.min.z >= surface.max.z) continue;
            const float top = surface.max.y;
            if (before.min.y >= top && after.min.y <= top) result = std::max(result, top);
        }
        return result;
    }

    // 손에서 놓는 순간 벽 반대편에 생기거나, 회전하며 벽 안으로 파고들지 않게 한다.
    glm::vec3 ResolveDrop(const Collider& bounds, const glm::vec3& anchor, bool sweep) const {
        const glm::vec3 half = (bounds.max - bounds.min) * 0.5f;
        glm::vec3 center = (bounds.min + bounds.max) * 0.5f;
        if (sweep) {
            const glm::vec3 delta = center - anchor;
            float closest = 1.0f;
            ForEach(dropObstacles, [&](const Collider& obstacle) {
                const glm::vec3 low = obstacle.min - half, high = obstacle.max + half;
                float enter = 0.0f, exit = 1.0f;
                for (int axis = 0; axis < 3; ++axis) {
                    if (std::abs(delta[axis]) < 0.000001f) {
                        if (anchor[axis] <= low[axis] || anchor[axis] >= high[axis]) { enter = 2.0f; break; }
                    } else {
                        float a = (low[axis] - anchor[axis]) / delta[axis];
                        float b = (high[axis] - anchor[axis]) / delta[axis];
                        if (a > b) std::swap(a, b);
                        enter = std::max(enter, a); exit = std::min(exit, b);
                        if (enter > exit) break;
                    }
                }
                if (enter <= exit && enter <= 1.0f) closest = std::min(closest, enter);
            });
            center = anchor + delta * closest;
        }
        // 기준점이 있는 쪽을 우선해 겹친 물건을 벽 또는 가구 밖으로 밀어낸다.
        for (int pass = 0; pass < 8; ++pass) {
            bool moved = false;
            ForEach(dropObstacles, [&](const Collider& obstacle) {
                const glm::vec3 low = obstacle.min - half, high = obstacle.max + half;
                if (center.x <= low.x || center.x >= high.x || center.y <= low.y || center.y >= high.y ||
                    center.z <= low.z || center.z >= high.z) return;
                float best = 1e30f;
                int bestAxis = 0;
                float bestPosition = center.x;
                for (int axis : {0, 2}) {
                    for (int side = 0; side < 2; ++side) {
                        if ((side == 0 && anchor[axis] >= obstacle.max[axis]) ||
                            (side == 1 && anchor[axis] <= obstacle.min[axis])) continue;
                        const float target = side == 0 ? low[axis] - 0.001f : high[axis] + 0.001f;
                        const float distance = std::abs(target - center[axis]);
                        if (distance < best) { best = distance; bestAxis = axis; bestPosition = target; }
                    }
                }
                center[bestAxis] = bestPosition;
                moved = true;
            });
            if (!moved) break;
        }
        return center - (bounds.min + bounds.max) * 0.5f;
    }

    // 눈에서 카메라까지의 선분이 장애물에 닿으면 카메라만 뒤로 당긴다.
    glm::vec3 ClipCamera(const glm::vec3& eye, const glm::vec3& desired) const {
        const glm::vec3 delta = desired - eye;
        float closest = 1.0f;
        constexpr float margin = 0.015f;
        ForEach(obstacles, [&](const Collider& obstacle) {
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
        });
        return eye + delta * closest;
    }

    // 가까운 절단면의 모서리까지 장애물 밖에 있도록 절단 거리를 줄인다.
    float CameraNearPlane(const glm::vec3& position, float preferred, float fovDegrees, float aspect) const {
        const float tangent = std::tan(fovDegrees * 0.00872664626f);
        const float cornerFactor = std::sqrt(1.0f + tangent * tangent * (1.0f + aspect * aspect));
        float distance = preferred * cornerFactor / 0.9f;
        ForEach(obstacles, [&](const Collider& obstacle) {
            const glm::vec3 nearest = glm::clamp(position, obstacle.min, obstacle.max);
            distance = std::min(distance, glm::length(position - nearest));
        });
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
            ForEach(obstacles, [&](const Collider& obstacle) {
                if (position.y + height <= obstacle.min.y || position.y >= obstacle.max.y) return;
                const float sideMin = obstacle.min[side] - radius;
                const float sideMax = obstacle.max[side] + radius;
                if (position[side] <= sideMin || position[side] >= sideMax) return;
                const float low = obstacle.min[axis] - radius;
                const float high = obstacle.max[axis] + radius;
                if (amount > 0.0f && position[axis] <= low && target > low)
                    target = std::min(target, low - clearance);
                else if (amount < 0.0f && position[axis] >= high && target < high)
                    target = std::max(target, high + clearance);
                // 이미 겹친 상태에서 시작한 경우 탈출을 막지 않는다.
            });
            position[axis] = target;
        }
        return position;
    }
private:
    struct Gate { Collider collider; bool open; };
    // list의 장애물과 닫힌 문 자리를 차례로 넘긴다
    template <typename Visit>
    void ForEach(const std::vector<Collider>& list, Visit&& visit) const {
        for (const Collider& collider : list) visit(collider);
        for (const Gate& gate : gates)
            if (!gate.open) visit(gate.collider);
    }

    std::vector<Gate> gates;
    std::vector<Collider> obstacles;
    std::vector<Collider> supports;
    std::vector<Collider> dropObstacles;
    std::optional<float> dropFloorHeight;
};
