#pragma once
#include "Core/GL.h"
#include <string>

// 집게리아 원본 OBJ의 문과 교체할 조리도구를 구분한다.
struct KrustyKrabRules {
    static bool ShopSignWindow(const std::string& material, const glm::vec3& center) {
        return material == "Glass1Mtl" && center.x > -2569.2f && center.x <= -2535.9f &&
            center.z >= 2553.7f && center.z <= 2554.1f;
    }
    static bool HallDoor(const std::string& material, const glm::vec3& center) {
        return material == "Door1Mtl" && center.x >= -2593.2f && center.x <= -2586.9f &&
            center.z >= 2600.2f && center.z <= 2601.7f;
    }
    static bool StorageDoor(const std::string& material) { return material == "Freezerdoorrim1Mtl"; }
    static bool RemovedKitchenCabinet(const std::string& material) {
        // 주방 왼쪽 벽의 금고처럼 생긴 수납장과 앞면 장식이다.
        return material == "Purplecab1Mtl" || material == "Purplecabglow1Mtl";
    }
    static bool OfficeDoor(const std::string& material, const glm::vec3& center) {
        return material == "Door1Mtl" && center.x >= -2558.1f && center.x <= -2557.0f &&
            center.z >= 2604.0f && center.z <= 2610.1f;
    }
    static bool ReplacedFork(const std::string& material, const glm::vec3& center) {
        return material == "Panrack1Mtl" && center.x >= -2559.52f && center.x <= -2559.31f &&
            center.y >= -117.64f && center.y <= -113.87f && center.z >= 2616.39f && center.z <= 2617.55f;
    }
    static bool ReplacedSauceBottles(const std::string& material, const glm::vec3& center) {
        // 주방 선반의 다섯 병과 펌프만 별도 상호작용 물체로 교체한다.
        return (material == "Bottle1Mtl" || material == "Bottle3Mtl" || material == "Nozzle1Mtl") &&
            center.x >= -2560.8f && center.x <= -2558.2f &&
            center.y >= -121.9f && center.y <= -118.5f &&
            center.z >= 2614.0f && center.z <= 2624.7f;
    }
    static bool DetachableFryerPart(const std::string& material, const glm::vec3& a,
                                     const glm::vec3& b, const glm::vec3& c) {
        if (material != "Frier1Mtl") return false;
        const glm::vec3 min = glm::min(a, glm::min(b, c));
        const glm::vec3 max = glm::max(a, glm::max(b, c));
        const auto inside = [&](const glm::vec3& lower, const glm::vec3& upper) {
            return glm::all(glm::greaterThanEqual(min, lower)) && glm::all(glm::lessThanEqual(max, upper));
        };
        // 양쪽 뜰채 몸체·손잡이와 밸브를 분리하고 튀김기 본체는 유지한다.
        return inside({-2570.24f, -122.79f, 2602.44f}, {-2569.03f, -121.76f, 2604.34f}) ||
            inside({-2569.93f, -121.798f, 2604.31f}, {-2569.36f, -121.794f, 2605.29f}) ||
            inside({-2569.68f, -123.19f, 2604.99f}, {-2569.06f, -122.57f, 2605.14f}) ||
            inside({-2572.06f, -122.79f, 2602.44f}, {-2570.85f, -121.76f, 2604.34f}) ||
            inside({-2571.74f, -121.798f, 2604.31f}, {-2571.18f, -121.794f, 2605.29f}) ||
            inside({-2572.04f, -123.19f, 2604.99f}, {-2571.43f, -122.57f, 2605.14f});
    }
    static bool WarehouseClutter(const std::string& material, const glm::vec3& center) {
        // 창고 입구에서 바닥 위에 떠 있는 통과 벽을 뚫고 나온 얼음 장식을 숨긴다.
        const bool floatingBarrel = material == "Barrel1Mtl" &&
            center.x >= -2602.9f && center.x <= -2598.8f &&
            center.y >= -122.5f && center.y <= -118.6f &&
            center.z >= 2630.5f && center.z <= 2634.6f;
        const bool protrudingIce = material == "Cickcle1Mtl" &&
            center.x >= -2607.1f && center.x <= -2602.4f &&
            center.z >= 2632.0f && center.z <= 2638.1f;
        const bool inWarehouse = center.x >= -2607.5f && center.x <= -2547.0f &&
            center.z >= 2631.0f && center.z <= 2690.5f;
        // 패티가 상자 밖으로 뚫고 나온 원본 장식은 통째로 제외한다.
        const bool looseFoodBoxes = inWarehouse &&
            (material == "Freezerbox1Mtl" || material == "Pattystack1Mtl");
        const bool backIce = inWarehouse && material == "Cickcle1Mtl" && center.z >= 2686.0f;
        return floatingBarrel || protrudingIce || looseFoodBoxes || backIce;
    }
    static float WarehouseHeightAdjustment(const std::string& material) {
        // 각각 바닥 높이 -125.46에 맞추어 통의 아랫면을 내린다.
        if (material == "Icecreamtubvanilla1Mtl") return -1.07f;
        if (material == "Icecreamtubstraw1Mtl") return -0.55f;
        if (material == "Icecreamtubchoc1Mtl") return -0.76f;
        return 0.0f;
    }
};
