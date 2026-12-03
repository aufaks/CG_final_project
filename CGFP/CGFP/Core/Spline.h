#pragma once
#include "Core/GL.h"

#include <algorithm>
#include <vector>

// 스플라인 곡선 도구. 컷신 카메라 경로와 캐릭터 걷는 길에 쓴다.
namespace Spline {

// 시간이 붙은 제어점. 곡선은 모든 제어점을 지난다.
struct TimedKey {
    float time;
    glm::vec3 value;
};

// 시간 기준 Catmull-Rom (3차 에르미트) 곡선.
// 안쪽 제어점의 접선 = (다음 점 - 이전 점) / (두 점 사이 시간) 이라서 구간 길이(시간)가 달라도 속도가 매끄럽게 이어진다.
// 처음과 끝 제어점은 접선을 0으로 둬서 천천히 출발하고 천천히 멈춘다.
inline glm::vec3 EvaluateTimed(const std::vector<TimedKey>& keys, float time) {
    if (keys.empty()) return glm::vec3(0.0f);
    if (keys.size() == 1 || time <= keys.front().time) return keys.front().value;
    if (time >= keys.back().time) return keys.back().value;

    size_t i = 0;
    while (i + 2 < keys.size() && time >= keys[i + 1].time) ++i;
    const TimedKey& k0 = keys[i];
    const TimedKey& k1 = keys[i + 1];
    const float h = k1.time - k0.time;
    if (h <= 0.0f) return k1.value;

    auto tangent = [&](size_t index) -> glm::vec3 {
        if (index == 0 || index + 1 >= keys.size()) return glm::vec3(0.0f);
        const float span = keys[index + 1].time - keys[index - 1].time;
        return span > 0.0f ? (keys[index + 1].value - keys[index - 1].value) / span : glm::vec3(0.0f);
    };
    const glm::vec3 m0 = tangent(i) * h;
    const glm::vec3 m1 = tangent(i + 1) * h;

    const float u = (time - k0.time) / h;
    const float u2 = u * u, u3 = u2 * u;
    return (2.0f * u3 - 3.0f * u2 + 1.0f) * k0.value + (u3 - 2.0f * u2 + u) * m0 +
           (-2.0f * u3 + 3.0f * u2) * k1.value + (u3 - u2) * m1;
}

// 균일 Catmull-Rom 한 구간 (p1 → p2, u = 0..1)
inline glm::vec3 CatmullRom(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3, float u) {
    const float u2 = u * u, u3 = u2 * u;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * u + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * u2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * u3);
}

// 경유점을 모두 지나는 Catmull-Rom 곡선을 촘촘한 꺾은선으로 바꾸고, 거리 기준으로 위치를 묻는다.
// 캐릭터가 모퉁이를 딱딱 꺾지 않고 둥글게 돌면서 일정한 속도로 걷게 한다.
class Path {
public:
    Path() = default;
    explicit Path(const std::vector<glm::vec3>& waypoints, int samplesPerSegment = 16) { Build(waypoints, samplesPerSegment); }

    void Build(const std::vector<glm::vec3>& waypoints, int samplesPerSegment = 16) {
        points.clear();
        distances.clear();
        if (waypoints.empty()) return;
        points.push_back(waypoints.front());
        for (size_t i = 0; i + 1 < waypoints.size(); ++i) {
            const glm::vec3& p0 = waypoints[i == 0 ? 0 : i - 1];
            const glm::vec3& p1 = waypoints[i];
            const glm::vec3& p2 = waypoints[i + 1];
            const glm::vec3& p3 = waypoints[std::min(i + 2, waypoints.size() - 1)];
            for (int s = 1; s <= samplesPerSegment; ++s)
                points.push_back(CatmullRom(p0, p1, p2, p3, static_cast<float>(s) / samplesPerSegment));
        }
        distances.push_back(0.0f);
        for (size_t i = 1; i < points.size(); ++i)
            distances.push_back(distances.back() + glm::distance(points[i - 1], points[i]));
    }

    float Length() const { return distances.empty() ? 0.0f : distances.back(); }

    glm::vec3 PointAt(float distance) const {
        if (points.empty()) return glm::vec3(0.0f);
        const size_t i = SegmentAt(distance);
        if (i + 1 >= points.size()) return points.back();
        const float span = distances[i + 1] - distances[i];
        const float t = span > 0.0f ? glm::clamp((distance - distances[i]) / span, 0.0f, 1.0f) : 0.0f;
        return glm::mix(points[i], points[i + 1], t);
    }

    // 진행 방향 (단위 벡터)
    glm::vec3 DirectionAt(float distance) const {
        if (points.size() < 2) return glm::vec3(0.0f, 0.0f, 1.0f);
        const size_t i = std::min(SegmentAt(distance), points.size() - 2);
        const glm::vec3 d = points[i + 1] - points[i];
        const float length = glm::length(d);
        return length > 1e-6f ? d / length : glm::vec3(0.0f, 0.0f, 1.0f);
    }

private:
    size_t SegmentAt(float distance) const {
        const auto it = std::upper_bound(distances.begin(), distances.end(), distance);
        if (it == distances.begin()) return 0;
        return static_cast<size_t>(it - distances.begin()) - 1;
    }

    std::vector<glm::vec3> points;
    std::vector<float> distances; // 처음부터 각 점까지의 누적 거리
};

} // namespace Spline
