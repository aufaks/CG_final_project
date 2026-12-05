#include "Object/CollisionWorld.h"
#include "Scene/KrustyKrabLayout.h"
#include "Render/KrustyKrabRules.h"

#include <cassert>
#include <cmath>

int main() {
    CollisionWorld world;
    world.Add(Collider(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 2.0f, 1.0f)));
    constexpr float radius = 0.2f;
    constexpr float height = 1.0f;

    // 카메라만 벽 앞에서 멈추며, 멀리 있으면 원래 위치와 절단 거리를 유지한다.
    const glm::vec3 eye(-0.2f, 1.0f, 0.5f);
    const glm::vec3 clipped = world.ClipCamera(eye, glm::vec3(0.1f, 1.0f, 0.5f));
    assert(clipped.x < 0.0f && clipped.x > -0.03f);
    assert(world.CameraNearPlane(clipped, 0.21f, 55.0f, 16.0f / 9.0f) < 0.015f);
    assert(world.ClipCamera(eye, glm::vec3(-0.5f, 1.0f, 0.5f)).x == -0.5f);
    assert(std::abs(world.CameraNearPlane(glm::vec3(-1, 1, 0.5f), 0.21f, 55.0f, 16.0f / 9.0f) - 0.21f) < 0.001f);

    // 빠르게 떨어져 지지면을 통과하는 프레임에도 윗면에서 멈춘다.
    world.AddSupport(Collider(glm::vec3(0, 0, 0), glm::vec3(1, 0.5f, 1)));
    const Collider above(glm::vec3(0.2f, 0.8f, 0.2f), glm::vec3(0.8f, 1.0f, 0.8f));
    const Collider belowTop(glm::vec3(0.2f, 0.1f, 0.2f), glm::vec3(0.8f, 0.3f, 0.8f));
    assert(world.LandingHeight(above, belowTop, 0.0f) == 0.5f);
    assert(world.LandingHeight(belowTop, belowTop, 0.0f) == 0.0f);
    // 주방 바닥이 발 위치 기준보다 높아도, 이미 바닥에 걸친 얇은 물건까지 올려 준다.
    CollisionWorld kitchen;
    kitchen.SetDropFloorHeight(0.01f);
    const Collider thinItem(glm::vec3(0.0f), glm::vec3(0.15f, 0.006f, 0.15f));
    assert(kitchen.LandingHeight(thinItem, thinItem, 0.0f) == 0.01f);
    kitchen.AddSupport(Collider(glm::vec3(0), glm::vec3(1, 0.5f, 1)));
    assert(kitchen.LandingHeight(above, belowTop, 0.0f) == 0.5f);
    kitchen.Clear();
    assert(kitchen.LandingHeight(thinItem, thinItem, 0.0f) == 0.0f);

    world.AddDropObstacle(Collider(glm::vec3(0, 0, 0), glm::vec3(0.1f, 2, 2)));
    // 놓는 위치가 벽 안이나 반대편이어도 플레이어 쪽에서 시작한다.
    const glm::vec3 anchor(-0.5f, 1, 1);
    const Collider across(glm::vec3(0.3f, 0.9f, 0.9f), glm::vec3(0.5f, 1.1f, 1.1f));
    const glm::vec3 swept = world.ResolveDrop(across, anchor, true);
    assert(across.max.x + swept.x <= 0.001f);
    const Collider embedded(glm::vec3(-0.05f, 0.9f, 0.9f), glm::vec3(0.15f, 1.1f, 1.1f));
    const glm::vec3 resolved = world.ResolveDrop(embedded, anchor, false);
    assert(embedded.max.x + resolved.x <= 0.0f);

    // 한 프레임 이동이 벽을 통째로 넘어가더라도 앞에서 멈춘다.
    glm::vec3 blocked = world.Move(glm::vec3(-1, 0, 0.5f), glm::vec3(4, 0, 0), radius, height);
    assert(blocked.x < -radius && blocked.x > -radius - 0.01f);
    // 벽을 비스듬히 향하면 막힌 축 외의 방향으로 미끄러진다.
    glm::vec3 sliding = world.Move(glm::vec3(-1, 0, 0.2f), glm::vec3(1, 0, 0.5f), radius, height);
    assert(sliding.x < -radius && std::abs(sliding.z - 0.7f) < 0.001f);
    // 장애물이 발 위쪽에 떠 있으면 수평 이동을 막지 않는다.
    glm::vec3 below = world.Move(glm::vec3(-1, -2, 0.5f), glm::vec3(2, 0, 0), radius, height);
    assert(std::abs(below.x - 1.0f) < 0.001f);
    // 충돌체 안에서 시작해도 바깥으로 나갈 수 있다.
    glm::vec3 escape = world.Move(glm::vec3(0.5f, 0, 0.5f), glm::vec3(-2, 0, 0), radius, height);
    assert(std::abs(escape.x + 1.5f) < 0.001f);

    // 양쪽 문으로 순간이동한 위치와 주방 시작 위치가 벽에 끼지 않는지 확인한다.
    using namespace KrustyKrabLayout;
    // 원본 튀김기에서 양쪽 부품을 떼어 내고 본체를 유지한다.
    const auto detachable = [](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
        return KrustyKrabRules::DetachableFryerPart("Frier1Mtl", a, b, c);
    };
    assert(detachable({-2569.92f, -121.796f, 2604.32f}, {-2569.37f, -121.796f, 2604.32f},
        {-2569.37f, -121.796f, 2605.28f}));
    assert(detachable({-2569.58f, -122.67f, 2605.0f}, {-2569.16f, -123.10f, 2605.13f},
        {-2569.36f, -122.58f, 2605.0f}));
    assert(detachable({-2571.73f, -121.796f, 2604.32f}, {-2571.19f, -121.796f, 2604.32f},
        {-2571.19f, -121.796f, 2605.28f}));
    assert(detachable({-2571.49f, -122.71f, 2605.0f}, {-2571.57f, -123.13f, 2605.13f},
        {-2571.98f, -123.05f, 2605.13f}));
    assert(!detachable({-2570.55f, -120.773f, 2601.81f}, {-2568.51f, -120.773f, 2601.81f},
        {-2568.51f, -120.773f, 2601.14f}));
    assert(kFryerWells[0].max.x < kFryerWells[1].min.x);
    assert(kCoralBoxPosition.x > kStorageDoor.max.x && kCoralBoxPosition.z > kStorageDoor.max.z);
    constexpr float mapScale = 1200.0f / 7033.67f;
    const glm::vec3 points[] = { kSpawnFeetInObj, kHallDoor.first, kHallDoor.second,
                                 kStorageDoor.first, kStorageDoor.second, kOfficeDoor.first, kOfficeDoor.second };
    for (const auto& point : points) for (const auto& rect : kCollisionRects) {
        const float r = radius / mapScale;
        const bool overlaps = point.x + r > rect.minX && point.x - r < rect.maxX &&
                              point.z + r > rect.minZ && point.z - r < rect.maxZ;
        assert(!overlaps);
    }
    for (const auto& point : points) for (const auto& rect : kOfficeCollisionRects) {
        const float r = radius / mapScale;
        assert(!(point.x + r > rect.minX && point.x - r < rect.maxX &&
                 point.z + r > rect.minZ && point.z - r < rect.maxZ));
    }
    assert(KrustyKrabRules::OfficeDoor("Door1Mtl", glm::vec3(-2557.5f, -120, 2607)));
    assert(!KrustyKrabRules::OfficeDoor("Door1Mtl", glm::vec3(-2590, -120, 2601)));
    assert(!KrustyKrabRules::OfficeDoor("Officewood1Mtl", glm::vec3(-2557.5f, -120, 2607)));
    assert(KrustyKrabRules::RemovedKitchenCabinet("Purplecab1Mtl"));
    assert(KrustyKrabRules::RemovedKitchenCabinet("Purplecabglow1Mtl"));
    assert(!KrustyKrabRules::RemovedKitchenCabinet("Safe1Mtl"));
    // 컵 더미는 트레이와 겹치지 않으면서 같은 탁자 위에 있다.
    assert(kCupStackPosition.y == kTrayStackPosition.y);
    assert(std::abs(kCupStackPosition.x - kTrayStackPosition.x) * mapScale > 0.35f);
    const glm::vec3 removedCabinet(-2594.8f, kFloorY, 2613.25f);
    for (const auto& rect : kCollisionRects) {
        const float r = radius / mapScale;
        assert(!(removedCabinet.x + r > rect.minX && removedCabinet.x - r < rect.maxX &&
                 removedCabinet.z + r > rect.minZ && removedCabinet.z - r < rect.maxZ));
    }
    CollisionWorld map;
    for (const auto& rect : kCollisionRects) {
        map.Add(Collider(glm::vec3(rect.minX * mapScale, -1.0f, rect.minZ * mapScale),
                         glm::vec3(rect.maxX * mapScale, 3.0f, rect.maxZ * mapScale)));
    }
    const glm::vec3 hallSide(kHallDoor.first.x * mapScale, 0, kHallDoor.first.z * mapScale);
    const glm::vec3 blockedAtDoor = map.Move(hallSide, glm::vec3(0, 0, 2.0f), radius, height);
    assert(blockedAtDoor.z < kHallDoor.min.z * mapScale);
    const glm::vec3 kitchenSide(kHallDoor.second.x * mapScale, 0, kHallDoor.second.z * mapScale);
    const glm::vec3 insideKitchen = map.Move(kitchenSide, glm::vec3(0, 0, 0.2f), radius, height);
    assert(insideKitchen.z > kitchenSide.z + 0.19f);
    world.Clear();
    assert(world.GetObstacles().empty());
}
