#pragma once
#include "Core/GL.h"
#include "Cooking/IngredientTypes.h"
#include <vector>

// 집게리아 OBJ의 배치 정보. 좌표는 별도 표기하지 않으면 OBJ 원본 기준이다.
namespace KrustyKrabLayout {
inline constexpr const char* kMapPath = "obj/imported/krusty-krab-interior/Krusty_Krab_Interior.obj";
// 맵에서 떼어 내 따로 그리는 문들 (Blender에서 맵과 같은 좌표로 내보냈다). 맵과 같은 행렬로 그린다.
// 앞의 네 개는 E로 여닫는 문(kHallDoor·kStorageDoor·kOfficeDoor·kOfficeFrontDoor)의 문짝이라 Door가 돌려서 그리고,
// blocks가 켜진 문은 열리지 않는 벽처럼 그 자리를 막는다 (정문 틀은 두 유리문이 막는다)
inline constexpr const char* kMapDoorDir = "obj/imported/krusty-krab-interior/doors/";
struct MapDoorFile { const char* name; bool blocks; };
inline constexpr MapDoorFile kMapDoorFiles[] = {
    { "KitchenHall.obj", false }, // 홀 ↔ 주방
    { "Freezer.obj", false },     // 주방 ↔ 창고 (문짝만. 틀은 FreezerFrame)
    { "Office.obj", false },      // 주방 ↔ 사장실
    { "OfficeFront.obj", false }, // 홀 ↔ 사장실 앞문 (주방-홀 문짝을 옮겨 단 것. 틀은 OfficeFrontFrame)
    { "BathroomWall.obj", true }, { "OfficeFrontFrame.obj", false },
    { "FrontLeft.obj", true }, { "FrontRight.obj", true }, { "FrontFrame.obj", false },
    { "Stall1.obj", true }, { "Stall2.obj", true }, { "FreezerFrame.obj", false },
    { "KitchenHallFrame.obj", false }, { "OfficeFrame.obj", false }, // 홀·사장실 문틀 (문짝은 위 KitchenHall·Office)
};
inline constexpr float kMapDisplayScale = 600.0f;
inline constexpr float kFloorY = -125.5f;
// 바닥 메시의 윗면은 구역별로 -125.459~-125.451이다. 얇은 물건이 묻히지 않게 약간 띄운다.
inline constexpr float kDropFloorY = -125.44f;
// 실내 조명 범위. 홀·주방·사장실은 본관 범위를, 뒤쪽 창고는 별도 범위를 사용한다.
inline const glm::vec3 kMainInteriorMin(-2622.4f, -126.0f, 2553.5f);
inline const glm::vec3 kMainInteriorMax(-2531.0f, -109.9f, 2630.1f);
inline const glm::vec3 kStorageInteriorMin(-2607.6f, -126.0f, 2629.7f);
inline const glm::vec3 kStorageInteriorMax(-2547.2f, -109.9f, 2689.0f);
inline const glm::vec3 kSpawnFeetInObj(-2576.7f, kFloorY, 2609.0f);
inline constexpr float kSpawnYaw = -90.0f;
inline const glm::vec3 kSquidwardFeetInObj(-2576.7f, -125.0f, 2595.4f);
inline constexpr float kSquidwardYaw = 180.0f;
inline const glm::vec3 kShopSignPosition(-2564.9f, -118.3f, 2554.65f);
inline const glm::vec3 kEntranceInObj(-2576.7f, kFloorY, 2557.5f);
inline const glm::vec3 kCounterFrontInObj(-2576.7f, kFloorY, 2589.6f);
inline constexpr float kSeatTopY = -122.45f;
// 손님 테이블 윗면은 가운데(-121.72)에서 반지름 3 테두리(-121.42)로 조금씩 올라가는 얕은 원뿔이다.
// 서빙한 트레이는 테두리 높이에 올려 바깥 모서리가 윗면에 묻히지 않게 한다
inline constexpr float kServedTrayY = -121.42f;
inline constexpr float kServedTrayFromTable = 1.6f;   // 서빙한 트레이 가운데: 테이블 가운데에서 손님 쪽으로 이만큼 (OBJ 단위)
inline constexpr float kSeatRadius = 1.6f;
inline const glm::vec3 kRackHook(-2559.415f, -113.885f, 2616.975f);
inline constexpr float kBottleScale = 17.6f;
inline const glm::vec3 kSaucePositions[] = { {-2559.55f, -121.72f, 2617.4f}, {-2559.55f, -121.72f, 2620.6f} };
// 여닫는 문: min·max = 조준 범위이자 문 자리 (벽 충돌에서 잘라 내고, 닫혀 있을 때만 막는다),
// first·second = 문 양쪽의 빈 바닥, hinge = 경첩 (x, z), openDegrees = 열린 각도 (Y축 회전, 부호가 여는 방향),
// backHinge = 반대쪽으로 열 때의 경첩 (0이면 hinge 그대로)
struct DoorLayout { glm::vec3 min, max, first, second; glm::vec2 hinge; float openDegrees; glm::vec2 backHinge{ 0.0f }; };
// 홀 문: 왼쪽 경첩, 홀 쪽(-z)으로 연다
inline const DoorLayout kHallDoor = { {-2593.2f,-125.6f,2600.2f}, {-2586.9f,-113.8f,2601.7f}, {-2590.0f,kFloorY,2597.8f}, {-2590.0f,kFloorY,2603.8f}, {-2592.375f,2600.735f}, 90.0f };
// 냉동 창고 문: 손잡이 반대쪽(왼쪽) 경첩, 창고 쪽(+z)으로 연다
inline const DoorLayout kStorageDoor = { {-2585.2f,-125.6f,2628.6f}, {-2576.3f,-114.4f,2631.1f}, {-2580.8f,kFloorY,2626.6f}, {-2580.8f,kFloorY,2633.2f}, {-2584.12f,2630.19f}, -90.0f };
// 사장실 문: 홀 쪽 끝 경첩, 사장실 쪽(+x)으로 연다
inline const DoorLayout kOfficeDoor = { {-2558.1f,-125.6f,2604.0f}, {-2557.0f,-113.8f,2610.1f}, {-2560.6f,kFloorY,2607.0f}, {-2554.2f,kFloorY,2607.0f}, {-2557.325f,2604.73f}, 90.0f };
// 사장실 앞문 (홀 쪽): 홀 문과 같은 모양을 x로 43.49 옮긴 자리. 왼쪽 경첩, 사장실 쪽(+z)으로 연다.
// 문틀이 두꺼워(z 2600.44~2601.27) 여는 쪽마다 축이 다르다. 다 열렸을 때 문짝 판(z 2600.735~2601.05)이
// 문틀 안쪽 면(x -2548.91)과 여는 쪽 틀 면(사장실 z 2601.27 / 홀 z 2600.44)에 0.03씩 파묻히도록 계산한 축.
// 딱 맞추면 이음매로 바닥이 실처럼 비치므로 일부러 겹친다 (겹친 부분은 문틀 속이라 안 보인다. Blender로 확인)
inline const DoorLayout kOfficeFrontDoor = { {-2549.71f,-125.6f,2600.2f}, {-2543.41f,-113.8f,2601.7f}, {-2546.6f,kFloorY,2597.8f}, {-2546.6f,kFloorY,2603.8f},
                                             {-2549.0075f,2601.1175f}, -90.0f, {-2549.045f,2600.63f} };
struct FryerWellLayout {
    glm::vec3 min, max;
    glm::vec3 basket, oil, valve;
    const char* basketPath;
    const char* valvePath;
};
inline constexpr float kFryerPartAssetScale = 0.17f;
inline const FryerWellLayout kFryerWells[] = {
    {{-2572.09f, -122.52f, 2602.27f}, {-2570.81f, -121.68f, 2604.43f},
        {-2571.46f, -122.955f, 2603.395f}, {-2571.46f, -122.40f, 2603.395f},
        {-2571.735f, -122.8815f, 2605.0f},
        "obj/props/coral-fryer/basket-left.obj", "obj/props/coral-fryer/valve-left.obj"},
    {{-2570.29f, -122.52f, 2602.27f}, {-2569.01f, -121.68f, 2604.43f},
        {-2569.645f, -122.955f, 2603.395f}, {-2569.645f, -122.40f, 2603.395f},
        {-2569.37f, -122.8815f, 2605.0f},
        "obj/props/coral-fryer/basket.obj", "obj/props/coral-fryer/valve.obj"}
};
inline const glm::vec3 kGrillMin(-2579.93f,-125.23f,2601.89f), kGrillMax(-2573.53f,-121.89f,2605.39f);
inline constexpr float kGrillX[] = { -2578.7f, -2576.7f, -2574.7f };
inline constexpr float kGrillZ[] = { 2602.7f, 2604.1f };
inline constexpr float kGrillY = -121.87f;
inline const glm::vec3 kWorktopMin(-2584.77f,-125.47f,2601.39f), kWorktopMax(-2580.88f,-122.70f,2604.12f);
inline const glm::vec3 kWorktopCenter(-2582.825f,-122.712f,2602.755f);
inline const glm::vec3 kPrettyBurgerMakerPosition(-2565.85f, kFloorY, 2603.40f);
inline const glm::vec3 kDrinkShelfPosition(-2595.55f, kFloorY, 2612.7f);
inline const glm::vec3 kSodaDispenserPosition(-2595.55f, kFloorY, 2618.4f);
// 주방 가운데 길쭉한 조리대. 긴 쪽이 X(사장실 문 쪽)를 향한다. 모델 원점은 바닥 가운데
inline const glm::vec3 kPrepTablePosition(-2573.0f, kFloorY, 2615.2f); // 길이 16: x -2581.1 ~ -2564.9 (소스 선반과 3칸 띄운다)
inline const glm::vec3 kTrashBinPosition(-2595.25f, kFloorY, 2603.2f);
inline const glm::vec3 kTrayStackPosition(-2591.13f,-121.72f,2627.5f);
inline const glm::vec3 kPlateStackPosition(-2593.87f,-121.72f,2627.5f);
inline const glm::vec3 kFryBagStackPosition(-2589.0f,-121.72f,2627.5f);
inline const glm::vec3 kCoralBagStackPosition(-2587.4f,-121.72f,2627.5f); // 산호 튀김 상자 더미 (감자튀김 봉투 오른쪽)
inline const glm::vec3 kCoralBoxPosition(-2572.3f, kFloorY, 2633.4f);
inline const glm::vec3 kPotatoBoxPosition(-2566.8f, kFloorY, 2638.6f);
inline constexpr float kBoxLeftX = -2597.0f, kBoxRightX = -2558.0f, kBoxFirstZ = 2641.0f, kBoxSpacingZ = 9.0f;
inline constexpr IngredientType kBoxTypes[] = { IngredientType::Bottom_Bun, IngredientType::Patty,
    IngredientType::Lettuce, IngredientType::Cheese, IngredientType::Pickle,
    IngredientType::Tomato, IngredientType::Onion, IngredientType::Top_Bun };

// 벽과 고정 가구의 바닥 평면 범위. 문은 E 상호작용으로 반대편에 이동한다.
struct CollisionRect {
    float minX, minZ, maxX, maxZ;
    bool isWall = false;
};
inline constexpr CollisionRect kCollisionRects[] = {
    // 홀 바깥 벽과 주방 앞 벽
    {-2620.0f,2553.7f,-2533.4f,2554.2f,true},
    {-2620.0f,2554.0f,-2619.5f,2601.2f,true}, {-2534.0f,2554.0f,-2533.4f,2601.2f,true},
    {-2620.0f,2600.7f,-2533.4f,2601.2f,true},
    // 주방 양옆 벽과 창고 사이 벽
    {-2597.5f,2601.1f,-2597.0f,2630.0f,true}, {-2557.8f,2601.1f,-2557.2f,2630.0f,true},
    {-2607.5f,2629.7f,-2547.2f,2630.1f,true},
    // 창고 벽
    {-2607.6f,2630.0f,-2607.1f,2689.0f,true}, {-2547.7f,2630.0f,-2547.2f,2689.0f,true},
    {-2607.5f,2688.5f,-2547.2f,2689.0f,true},
    // 계산대, 조리대, 그릴, 튀김기, 소스 선반과 주방 수납장
    {-2581.0f,2589.9f,-2572.5f,2600.7f},
    {-2584.77f,2601.39f,-2580.88f,2604.12f}, {-2579.93f,2601.89f,-2573.53f,2605.39f},
    {-2572.63f,2601.11f,-2568.48f,2605.28f}, {-2561.26f,2613.91f,-2557.73f,2624.67f},
    {-2595.58f,2625.34f,-2586.68f,2629.8f},
    {-2570.93f,2625.07f,-2562.95f,2629.58f}, {-2575.5f,2625.6f,-2571.6f,2629.4f},
    // 홀 기둥과 창고의 상자 더미
    {-2604.1f,2578.1f,-2600.8f,2581.4f}, {-2552.6f,2578.1f,-2549.3f,2581.4f},
    {-2607.1f,2645.0f,-2602.0f,2673.0f}, {-2607.1f,2678.0f,-2601.5f,2688.5f},
    {-2553.0f,2635.0f,-2547.7f,2659.0f}, {-2553.0f,2668.0f,-2547.7f,2688.5f},
    {-2578.0f,2684.0f,-2553.0f,2688.5f}
};

// 사장실 외곽. 주방과의 경계는 기존 주방 벽 충돌체를 공유한다.
inline constexpr CollisionRect kOfficeCollisionRects[] = {
    {-2557.2f,2600.7f,-2534.3f,2601.2f},
    {-2535.0f,2601.2f,-2534.3f,2630.0f},
    {-2557.2f,2629.7f,-2534.3f,2630.1f}
};
// 사장실 보물상자 책상과 그 뒤 의자. 의자 가운데(x, z)와 앉는 면 높이(y). 집게사장이 늘 여기 앉아 있다
inline const glm::vec3 kKrabsSeatInObj(-2546.47f, -122.86f, 2625.6f);
inline constexpr float kKrabsSeatYaw = 180.0f; // 책상 너머 -Z(사장실 앞쪽 벽)를 본다 (Object 규칙: 0이면 +Z)
// 책상(보물상자)과 의자·앉은 집게사장 자리. 지나가지 못하게 막는다
inline constexpr CollisionRect kOfficeDeskCollisionRects[] = {
    {-2551.0f,2617.9f,-2541.4f,2623.5f},
    {-2549.2f,2623.5f,-2543.8f,2628.4f}
};
// 퇴근 정산 컷신에서 스폰지밥이 서는 자리 (책상 앞, 집게사장을 본다)
inline const glm::vec2 kPaydaySpongeInObj(-2546.5f, 2614.6f);

struct SeatInObj { glm::vec2 seat; std::vector<glm::vec2> path; };
struct TableInObj { glm::vec2 table; SeatInObj seats[2]; };
inline const glm::vec2 kLeftAisle(-2584.0f,2587.0f), kRightAisle(-2569.5f,2587.0f);
inline const std::vector<TableInObj> kTablesInObj = {
    { { -2606.3f,2568.55f }, { { { -2601.6f,2567.0f }, { kLeftAisle, { -2585.0f,2566.0f } } }, { { -2610.7f,2570.6f }, { kLeftAisle, { -2585.0f,2563.0f }, { -2610.7f,2563.5f } } } } },
    // 바깥 자리는 테이블과 기둥 사이 틈이 좁아서 테이블 위쪽(벽 쪽)으로 돌아 들어간다
    { { -2604.5f,2586.9f }, { { { -2599.7f,2587.9f }, { kLeftAisle } }, { { -2609.25f,2586.55f }, { kLeftAisle, { -2584.0f,2593.5f }, { -2612.5f,2593.5f }, { -2612.5f,2586.55f } } } } },
    { { -2592.8f,2575.85f }, { { { -2592.05f,2580.6f }, { kLeftAisle } }, { { -2593.1f,2570.9f }, { kLeftAisle, { -2586.5f,2571.0f } } } } },
    { { -2560.75f,2575.1f }, { { { -2560.4f,2580.1f }, { kRightAisle } }, { { -2561.45f,2570.4f }, { kRightAisle, { -2566.5f,2571.0f } } } } },
    { { -2549.1f,2567.9f }, { { { -2553.9f,2566.95f }, { kRightAisle, { -2568.0f,2566.0f } } }, { { -2544.4f,2568.35f }, { kRightAisle, { -2568.0f,2563.0f }, { -2544.4f,2562.5f } } } } },
    { { -2546.95f,2585.8f }, { { { -2551.6f,2587.4f }, { kRightAisle } }, { { -2542.5f,2583.75f }, { kRightAisle, { -2569.5f,2593.5f }, { -2539.5f,2593.5f }, { -2539.5f,2583.75f } } } } },
};
}
