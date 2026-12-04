#include <Windows.h> // GetEnvironmentVariableA (GL 헤더보다 먼저)
#include "Scene/PlayScene.h"

#include "Core/GL.h"
#include "Core/InputManager.h"
#include "Cooking/IngredientBox.h"
#include "Cooking/Grill.h"
#include "Cooking/TrayStack.h"
#include "Cooking/CupStack.h"
#include "Cooking/CoralFryer.h"
#include "Cooking/Plate.h"
#include "Cooking/PrettyBurgerMaker.h"
#include "Cooking/SodaNozzle.h"
#include "Object/Door.h"
#include "Object/PickupObject.h"
#include "Object/Ray.h"
#include "Object/TrashBin.h"
#include "Object/ShopSign.h"
#include "Render/ResourceManager.h"
#include "Scene/KrustyKrabLayout.h"
#include "Scene/SceneManager.h"
#include "Scene/EndingScene.h"
#include "Scene/TitleScene.h"

#include <algorithm>
#include <fstream>
#include <cmath>
#include <iostream>

#include <vector>

namespace {
using namespace KrustyKrabLayout;
const char* kSpatulaPath = "obj/imported/spatula-spongebob/SpatulaSpongebob.obj";
const char* kTrayPath = "obj/imported/fast-food-tray/FastFoodTray.obj";
const char* kPlatePath = "obj/props/plate/plate.obj";
const char* kTrashBinPath = "obj/props/trash-bin/trash-bin.obj";
const char* kCupPath = "obj/props/coke/coke-cup.obj";
const char* kFryBagPath = "obj/props/coral-fryer/fry-bag.obj";
const char* CupAccessoryPath(CupAccessory type) {
    return type == CupAccessory::Lid ? "obj/props/coke/cup-lid.obj" : "obj/props/coke/cup-straw.obj";
}
const char* kIngredientModels[] = {
    "BottomBun.obj", "Patty.obj", "Lettuce.obj", "Cheese.obj", "Pickle.obj",
    "Tomato.obj", "Onion.obj", "KetchupBottle.obj", "MustardBottle.obj", "TopBun.obj"
};
std::string IngredientModelPath(IngredientType type) {
    if (type == IngredientType::Coral) return "obj/props/coral-fryer/coral.obj";
    return std::string("obj/imported/burger-ingredients/") + kIngredientModels[static_cast<int>(type)];
}
const char* kPlayerModelPath = "obj/imported/spongebob-squarepants/spongebob_bind.obj";
const char* kPlayerTexturePath = "obj/imported/spongebob-squarepants/textures/spongebob.png";
// 뼈대 애니메이션 모델 (Idle·Walk 클립). 없으면 위 OBJ로 그린다
const char* kPlayerGltfPath = "obj/mixamo/anim/SpongeBob.gltf";

// 캐릭터 크기와 상호작용 거리는 맵 배치와 분리된 게임 설정이다.
constexpr float kPlayerHeight = 1.0f;
constexpr float kInteractionDistance = 1.5f;
const char* kSquidwardGltfPath = "obj/mixamo/anim/Squidward.gltf";
constexpr float kSquidwardHeight = 1.6f;

// 주문표 UI (1280x720 기준 픽셀, 화면 높이 비율로 늘린다): 화면 위쪽에 하얀 종이가 왼쪽부터 쌓인다
constexpr float kUIReferenceHeight = 720.0f;
const glm::vec4 kTicketRect(24.0f, 16.0f, 96.0f, 96.0f); // 첫 장 x, y, w, h (머리 위 표시와 같은 정사각형 카드)
constexpr float kTicketSpacing = 12.0f;
constexpr float kTicketDropSeconds = 0.35f; // 위에서 내려오는 시간
const char* kTicketCardPath = "ui/order_card.png";     // 하얀 둥근 카드. 색을 곱해 남은 시간 카드로도 쓴다
const char* kTicketBurgerPath = "ui/krabby_patty.png"; // 투명 배경 버거
constexpr float kTicketBurgerScale = 0.8f;             // 카드 대비 버거 가로 크기
const glm::vec4 kTicketShadowColor(0.0f, 0.0f, 0.0f, 0.35f);

// 손님이 나가는 길 (OBJ 좌표). 자리로 올 때의 경로는 모두 계산대 옆 통로에서 시작해서,
// 그대로 거꾸로 걸으면 계산대 쪽으로 올라갔다가 줄 선 손님 사이를 가로질러 입구로 내려온다.
// 그래서 왔던 길 중 입구에 가장 가까운 경유점까지만 거꾸로 가고, 거기서 같은 쪽 통로를 따라 입구 앞으로 내려간다.
constexpr float kExitLaneZ = 2562.0f; // 통로를 따라 내려가는 입구 앞 높이 (입구 2557.5와 테이블 사이)

std::vector<glm::vec2> MakeExitPath(const SeatInObj& seat) {
    const glm::vec2 entrance(kEntranceInObj.x, kEntranceInObj.z);
    std::vector<glm::vec2> path(seat.path.rbegin(), seat.path.rend());
    if (path.empty()) return path;
    size_t nearest = 0;
    for (size_t i = 1; i < path.size(); ++i)
        if (glm::distance(path[i], entrance) < glm::distance(path[nearest], entrance)) nearest = i;
    path.resize(nearest + 1);
    const glm::vec2& aisle = seat.seat.x < entrance.x ? kLeftAisle : kRightAisle;
    // 통로 입구(계산대 옆)가 바로 앞 지점보다 계산대 쪽에 있으면 올라가지 않고 그 높이에서 옆으로 통로에 들어간다
    if (path.back() == aisle) {
        const float before = path.size() >= 2 ? path[path.size() - 2].y : seat.seat.y;
        path.back().y = std::min(aisle.y, before);
    }
    if (path.back().y > kExitLaneZ) path.emplace_back(aisle.x, kExitLaneZ); // 통로를 따라 입구 앞까지 내려간다
    return path;
}

// 손님은 충돌 검사 없이 경유점만 따라 걷는다. 그래서 경로가 벽·가구를 지나가지 않는지 맵을 읽을 때 검사해서 콘솔에 알린다.
constexpr float kCustomerBodyRadiusInObj = 1.0f; // 손님 몸 반지름 (OBJ 단위, 약 0.17 월드)

// XZ 평면에서 선분 a→b가 (radius만큼 키운) 장애물 박스를 지나가나
bool SegmentHitsBox(const glm::vec3& a, const glm::vec3& b, const Collider& box, float radius) {
    const glm::vec2 lo(box.min.x - radius, box.min.z - radius), hi(box.max.x + radius, box.max.z + radius);
    const glm::vec2 start(a.x, a.z), delta(b.x - a.x, b.z - a.z);
    float enter = 0.0f, exit = 1.0f;
    for (int axis = 0; axis < 2; ++axis) {
        if (std::abs(delta[axis]) < 1e-6f) {
            if (start[axis] < lo[axis] || start[axis] > hi[axis]) return false;
            continue;
        }
        float t0 = (lo[axis] - start[axis]) / delta[axis], t1 = (hi[axis] - start[axis]) / delta[axis];
        if (t0 > t1) std::swap(t0, t1);
        enter = std::max(enter, t0);
        exit = std::min(exit, t1);
        if (enter > exit) return false;
    }
    return true;
}

bool ContainsXZ(const Collider& box, const glm::vec3& point, float radius) {
    return point.x >= box.min.x - radius && point.x <= box.max.x + radius &&
           point.z >= box.min.z - radius && point.z <= box.max.z + radius;
}

const glm::vec3 kClearColor(0.12f, 0.27f, 0.39f);
const glm::vec3 kNightClearColor(0.015f, 0.035f, 0.085f);
const glm::vec3 kLightDirection(-0.5f, -1.0f, -0.6f);
} // namespace

PlayScene::PlayScene(int day, Wallet carriedWallet)
    : wallet(carriedWallet), openingBalance(wallet.GetBalance()) {
    dayManager.day = std::clamp(day, DayManager::kFirstDay, DayManager::kLastDay);
}

void PlayScene::Enter() {
    lastClockUpdate = glfwGetTime();
    player.camera.fovDegrees = 55.0f;
    player.camera.farPlane = 250.0f;
    if (!player.LoadSkinnedModel(kPlayerGltfPath, kPlayerHeight) &&
        !player.LoadModel(kPlayerModelPath, kPlayerTexturePath, kPlayerHeight)) {
        std::cerr << "[PlayScene] 플레이어 모델을 불러오지 못했습니다.\n";
    }
    squidwardLoaded = squidward.LoadModel(kSquidwardGltfPath, kSquidwardHeight);
    if (!squidwardLoaded) std::cerr << "[PlayScene] 징징이 모델을 불러오지 못했습니다.\n";
    // 징징이가 영수증을 주방 창구에 넣으면 주문표가 화면에 뜬다
    squidward.onReceiptSubmitted = [this](Order& order) { orderManager.Submit(order); };
    customersLoaded = customerManager.LoadModels();
    if (!customersLoaded) std::cerr << "[PlayScene] 손님 모델을 하나도 불러오지 못했습니다.\n";
    ui.Init();
    char dir[512] = {};
    if (GetEnvironmentVariableA("CGFP_CAPTURE", dir, sizeof(dir)) > 0) captureDir = dir;
    InputManager::SetCursorCaptured(captureDir.empty()); // 캡처 모드에선 마우스가 카메라를 돌리지 않게
}

void PlayScene::Exit() {
    InputManager::SetCursorCaptured(false);
    player.SetCollisionWorld(nullptr);
    collisions.Clear();
    pickingWalls.clear();
    spatulaPickup = nullptr;
    interactions.Clear(player);
    ingredientBoxMesh.reset();
    pendingIngredient.reset();
    pendingCupAccessory.reset();
    pendingTray = false;
    pendingCup = false;
    pendingFryBag = false;
    pendingPlate = false;
    customerManager.customers.clear(); // 손님 메시(GL 버퍼)는 컨텍스트가 살아 있을 때 지운다
    squidward.Unload();
    squidwardLoaded = false;
    ui.Release();
    sodaDispenser.reset();
    drinkShelf.reset();
    map.reset();
}

glm::vec3 PlayScene::MapToWorld(const glm::vec3& objPosition) const {
    return (objPosition - mapCenter) * mapScale;
}

void PlayScene::SetupCustomers() {
    CustomerLayout layout;
    layout.entrance = MapToWorld(kEntranceInObj);
    layout.counterFront = MapToWorld(kCounterFrontInObj);
    layout.queueDirection = glm::normalize(layout.entrance - layout.counterFront);

    std::vector<Seat> seats;
    for (size_t i = 0; i < kTablesInObj.size(); ++i) {
        const TableInObj& table = kTablesInObj[i];
        for (const SeatInObj& def : table.seats) {
            Seat seat;
            seat.number = static_cast<int>(i) + 1;
            seat.transform.position = MapToWorld(glm::vec3(def.seat.x, kFloorY, def.seat.y));
            const glm::vec2 toTable = table.table - def.seat;
            seat.transform.rotation.y = glm::degrees(std::atan2(toTable.x, toTable.y));
            seat.seatHeight = (kSeatTopY - kFloorY) * mapScale;
            seat.seatRadius = kSeatRadius * mapScale;
            for (const glm::vec2& point : def.path)
                seat.approachPath.push_back(MapToWorld(glm::vec3(point.x, kFloorY, point.y)));
            for (const glm::vec2& point : MakeExitPath(def))
                seat.exitPath.push_back(MapToWorld(glm::vec3(point.x, kFloorY, point.y)));
            seats.push_back(std::move(seat));
        }
    }
    CheckCustomerPaths(layout, seats);
    customerManager.Setup(layout, std::move(seats), squidwardLoaded ? &squidward : nullptr, &orderManager);
}

void PlayScene::CheckCustomerPaths(const CustomerLayout& layout, const std::vector<Seat>& seats) const {
    const float radius = kCustomerBodyRadiusInObj * mapScale;
    // 맨 앞 손님은 계산대 면에서 몸 두께 절반만큼 떨어져 서므로 그 자리에서 출발한다
    const glm::vec3 start = layout.counterFront + layout.queueDirection * (radius * 2.0f);
    int problems = 0;
    auto check = [&](const Seat& seat, const char* kind, const std::vector<glm::vec3>& points) {
        for (size_t i = 0; i + 1 < points.size(); ++i) {
            const glm::vec3& a = points[i];
            const glm::vec3& b = points[i + 1];
            const bool touchesSeat = a == seat.transform.position || b == seat.transform.position;
            for (const Collider& box : collisions.GetObstacles()) {
                // 자리에 닿는 구간은 그 자리와 붙어 있는 자기 테이블을 봐준다
                if (touchesSeat && ContainsXZ(box, seat.transform.position, radius * 4.0f)) continue;
                if (!SegmentHitsBox(a, b, box, radius)) continue;
                ++problems;
                std::cerr << "[PlayScene] 손님 " << kind << " 경로가 충돌 박스를 지나갑니다: 테이블 " << seat.number
                          << " 구간 " << i << " (" << a.x << ", " << a.z << ") -> (" << b.x << ", " << b.z << ")\n";
                break;
            }
        }
    };
    for (const Seat& seat : seats) {
        std::vector<glm::vec3> in{ start };
        in.insert(in.end(), seat.approachPath.begin(), seat.approachPath.end());
        in.push_back(seat.transform.position);
        check(seat, "들어오는", in);
        std::vector<glm::vec3> out{ seat.transform.position };
        out.insert(out.end(), seat.exitPath.begin(), seat.exitPath.end());
        out.push_back(layout.entrance);
        check(seat, "나가는", out);
    }
    if (problems == 0) std::cout << "[PlayScene] 손님 경로 " << seats.size() * 2 << "개 충돌 검사 통과" << std::endl;
}

void PlayScene::LoadMap() {
    const double start = glfwGetTime();
    map = std::make_unique<Model>();
    if (!map->LoadObj(kMapPath, true)) {
        map.reset();
        return;
    }

    const glm::vec3 boundsMin = map->GetBoundsMin();
    const glm::vec3 boundsMax = map->GetBoundsMax();
    const glm::vec3 center = (boundsMin + boundsMax) * 0.5f;
    const glm::vec3 size = boundsMax - boundsMin;
    const float largest = std::max({ size.x, size.y, size.z });
    const float scale = (largest > 0.0f ? 2.0f / largest : 1.0f) * kMapDisplayScale;

    mapMatrix = glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -center);
    mapCenter = center;
    mapScale = scale;
    SetupCollisions();

    auto spatula = std::make_unique<Model>();
    glm::mat4 spatulaMatrix(1.0f);
    if (spatula->LoadObj(kSpatulaPath)) {
        // 기존 포크 자리에서 벽면과 평행하게 놓고, 손잡이가 위로 오도록 뒤집어 건다.
        spatulaMatrix = mapMatrix *
            glm::translate(glm::mat4(1.0f), kRackHook) *
            glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), glm::radians(180.0f), glm::vec3(0.0f, 0.0f, 1.0f)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(7.5f));

    } else {
        std::cerr << "[PlayScene] 뒤집개 모델을 불러오지 못했습니다.\n";
        spatula.reset();
    }

    player.Spawn(MapToWorld(kSpawnFeetInObj), kSpawnYaw);
    interactions.Clear(player);
    spatulaPickup = nullptr;
    if (spatula) {
        auto pickup = std::make_unique<SpatulaPickup>(std::move(spatula), spatulaMatrix);
        pickup->ReturnHereOnDiscard();
        spatulaPickup = pickup.get();
        interactions.Add(std::move(pickup));
    }
    // 조리도구 걸이 아래 선반에 케첩과 머스타드를 하나씩 배치한다.
    for (int i = 0; i < 2; ++i) {
        const IngredientType type = i == 0 ? IngredientType::Ketchup : IngredientType::Mustard;
        auto bottle = std::make_unique<Model>();
        if (!bottle->LoadObj(IngredientModelPath(type))) {
            std::cerr << "[PlayScene] 소스통 모델을 불러오지 못했습니다.\n";
            continue;
        }
        glm::mat4 bottleMatrix = mapMatrix * glm::translate(glm::mat4(1.0f), kSaucePositions[i]) *
            glm::rotate(glm::mat4(1.0f), glm::radians(180.0f), glm::vec3(0, 1, 0)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(kBottleScale));
        auto pickup = std::make_unique<IngredientPickup>(type, std::move(bottle), bottleMatrix,
            mapScale * kBottleScale);
        pickup->ReturnHereOnDiscard();
        interactions.Add(std::move(pickup));
    }
    // z=2601 벽에 있는 주방 출입문. 보이는 문짝은 맵에 포함되어 있다.
    // 이 충돌 박스는 출입문만 감싸고, 두 좌표는 양쪽의 안전한 도착 위치다.
    interactions.Add(std::make_unique<Door>(
        Collider(MapToWorld(kHallDoor.min), MapToWorld(kHallDoor.max)),
        MapToWorld(kHallDoor.first), MapToWorld(kHallDoor.second),
        map->GetKitchenHallDoorMesh()));
    // z=2630 벽에 있는 주방과 창고 사이 출입문.
    interactions.Add(std::make_unique<Door>(
        Collider(MapToWorld(kStorageDoor.min), MapToWorld(kStorageDoor.max)),
        MapToWorld(kStorageDoor.first), MapToWorld(kStorageDoor.second),
        map->GetKitchenStorageDoorMesh()));
    // 주방 오른쪽 벽의 사장실 문은 같은 문 하나로 양방향 이동한다.
    interactions.Add(std::make_unique<Door>(
        Collider(MapToWorld(kOfficeDoor.min), MapToWorld(kOfficeDoor.max)),
        MapToWorld(kOfficeDoor.first), MapToWorld(kOfficeDoor.second),
        map->GetKitchenOfficeDoorMesh()));
    auto dispenserModel = std::make_unique<Model>();
    if (dispenserModel->LoadObj("obj/props/soda-dispenser/soda-dispenser.obj")) {
        sodaDispenserMatrix = glm::translate(mapMatrix, kSodaDispenserPosition) *
            glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        const Collider bounds = Collider::FromLocalBounds(dispenserModel->GetBoundsMin(),
            dispenserModel->GetBoundsMax(), sodaDispenserMatrix);
        collisions.Add(bounds);
        collisions.AddDropObstacle(bounds);
        sodaDispenser = std::move(dispenserModel);

        auto cola = std::make_shared<Model>();
        if (cola->LoadObj("obj/props/coke/cola-surface.obj")) {
            // 왼쪽 빨간 버튼부터 아래 받침대 사이의 컵을 대는 부분.
            const Collider nozzle = Collider::FromLocalBounds(glm::vec3(-2.10f, 4.58f, 0.38f),
                glm::vec3(-0.90f, 6.90f, 1.52f), sodaDispenserMatrix);
            interactions.Add(std::make_unique<SodaNozzle>(nozzle, std::move(cola)));
        }
    }

    auto prettyBurgerModel = std::make_unique<Model>();
    if (prettyBurgerModel->LoadObj("obj/props/pretty-burger-maker/pretty-burger-maker.obj")) {
        auto maker = std::make_unique<PrettyBurgerMaker>(
            std::move(prettyBurgerModel), glm::translate(mapMatrix, kPrettyBurgerMakerPosition));
        collisions.Add(maker->GetWorldCollider());
        collisions.AddDropObstacle(maker->GetWorldCollider());
        interactions.Add(std::move(maker));
    }

    auto binModel = std::make_unique<Model>();
    if (binModel->LoadObj(kTrashBinPath)) {
        auto bin = std::make_unique<TrashBin>(std::move(binModel), glm::translate(mapMatrix, kTrashBinPosition));
        collisions.Add(bin->GetWorldCollider());
        collisions.AddDropObstacle(bin->GetWorldCollider());
        interactions.Add(std::move(bin));
    }
    auto signModel = std::make_unique<Model>();
    if (signModel->LoadObj("obj/props/shopsign/shop-sign.obj")) {
        interactions.Add(std::make_unique<ShopSign>(
            std::move(signModel), glm::translate(mapMatrix, kShopSignPosition), dayManager));
    }
    SetupIngredientBoxes();
    SetupTrayStack();
    SetupCupStack();
    SetupDrinkShelf();
    SetupCoralFryer();
    SetupPlateStack();
    // 그릴 본체와 조리 면의 위치는 집게리아 OBJ 원본 좌표를 사용한다.
    std::vector<glm::vec3> grillPositions;
    for (float x : kGrillX)
        for (float z : kGrillZ)
            grillPositions.push_back(MapToWorld(glm::vec3(x, kGrillY, z)));
    interactions.Add(std::make_unique<Grill>(
        Collider(MapToWorld(kGrillMin), MapToWorld(kGrillMax)), std::move(grillPositions)));
    // 그릴 왼쪽 조리대의 실제 메시 범위와 윗면 높이(OBJ 원본 좌표).
    interactions.Add(std::make_unique<TrayPlacementSurface>(
        Collider(MapToWorld(kWorktopMin), MapToWorld(kWorktopMax)), MapToWorld(kWorktopCenter)));
    squidward.Place(MapToWorld(kSquidwardFeetInObj), kSquidwardYaw);
    if (customersLoaded) SetupCustomers();

    std::cout << "[PlayScene] 맵 로드 " << (glfwGetTime() - start) << "초" << std::endl;
}

void PlayScene::SetupCollisions() {
    collisions.Clear();
    collisions.SetDropFloorHeight(MapToWorld(glm::vec3(0.0f, kDropFloorY, 0.0f)).y);
    pickingWalls.clear();
    const auto addRect = [&](float minX, float minZ, float maxX, float maxZ) {
        collisions.Add(Collider(MapToWorld(glm::vec3(minX, kFloorY - 1.0f, minZ)),
                                MapToWorld(glm::vec3(maxX, -109.0f, maxZ))));
    };
    for (size_t i = 0; i < std::size(kCollisionRects); ++i) {
        const auto& rect = kCollisionRects[i];
        addRect(rect.minX, rect.minZ, rect.maxX, rect.maxZ);
        // 이동 충돌과 달리 낙하 충돌은 가구의 실제 높이에 가깝게 둔다.
        const float top = i < 10 || i >= 18 ? -109.0f :
                          i == 11 ? kWorktopMax.y : i == 12 ? kGrillMax.y : -121.5f;
        const Collider volume(MapToWorld(glm::vec3(rect.minX, kFloorY, rect.minZ)),
                              MapToWorld(glm::vec3(rect.maxX, top, rect.maxZ)));
        collisions.AddDropObstacle(volume);
        if (rect.isWall) pickingWalls.push_back(volume);
        if (i >= 10 && i < 18) collisions.AddSupport(volume);
    }
    for (const auto& rect : kOfficeCollisionRects) {
        addRect(rect.minX, rect.minZ, rect.maxX, rect.maxZ);
        const Collider volume(MapToWorld(glm::vec3(rect.minX, kFloorY, rect.minZ)),
                              MapToWorld(glm::vec3(rect.maxX, -109.0f, rect.maxZ)));
        collisions.AddDropObstacle(volume);
        pickingWalls.push_back(volume);
    }
    // 테이블과 통 의자는 맵의 손님 배치와 같은 좌표를 공유한다.
    for (const auto& table : kTablesInObj) {
        constexpr float tableRadius = 3.8f;
        addRect(table.table.x - tableRadius, table.table.y - tableRadius,
                table.table.x + tableRadius, table.table.y + tableRadius);
        const Collider tableVolume(MapToWorld(glm::vec3(table.table.x - tableRadius, kFloorY, table.table.y - tableRadius)),
                                   MapToWorld(glm::vec3(table.table.x + tableRadius, -121.0f, table.table.y + tableRadius)));
        collisions.AddDropObstacle(tableVolume);
        collisions.AddSupport(tableVolume);
        for (const auto& seat : table.seats) {
            addRect(seat.seat.x - kSeatRadius, seat.seat.y - kSeatRadius,
                    seat.seat.x + kSeatRadius, seat.seat.y + kSeatRadius);
            const Collider seatVolume(MapToWorld(glm::vec3(seat.seat.x - kSeatRadius, kFloorY, seat.seat.y - kSeatRadius)),
                                      MapToWorld(glm::vec3(seat.seat.x + kSeatRadius, kSeatTopY, seat.seat.y + kSeatRadius)));
            collisions.AddDropObstacle(seatVolume);
            collisions.AddSupport(seatVolume);
        }
    }
    // 창고 재료 상자는 월드 단위 크기로 생성하므로 충돌도 같은 크기를 사용한다.
    const auto addBoxCollision = [&](const glm::vec3& position) {
        const glm::vec3 center = MapToWorld(position);
        const Collider box(center + glm::vec3(-0.26f, -0.01f, -0.26f),
                           center + glm::vec3(0.26f, 0.50f, 0.26f));
        collisions.Add(box);
        collisions.AddDropObstacle(box);
        collisions.AddSupport(box);
    };
    for (int i = 0; i < 8; ++i) {
        addBoxCollision(glm::vec3(i < 4 ? kBoxLeftX : kBoxRightX, kFloorY, kBoxFirstZ + (i % 4) * kBoxSpacingZ));
    }
    addBoxCollision(kCoralBoxPosition);
    player.SetCollisionWorld(&collisions);
}

void PlayScene::Update(float deltaTime) {
    const int dayOffset = static_cast<int>(InputManager::GetKeyDown(GLFW_KEY_RIGHT)) -
        static_cast<int>(InputManager::GetKeyDown(GLFW_KEY_LEFT));
    const int requestedDay = dayManager.day + dayOffset;
    if (sceneManager && dayOffset != 0 && requestedDay >= DayManager::kFirstDay && requestedDay <= DayManager::kLastDay) {
        sceneManager->ChangeScene(std::make_unique<PlayScene>(requestedDay, wallet));
        return;
    }

    const double now = glfwGetTime();
    const double clockDelta = now - lastClockUpdate;
    lastClockUpdate = now;
    if (InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) {
        if (paused) {
            paused = false;
            InputManager::SetCursorCaptured(cursorCapturedBeforePause);
        } else {
            cursorCapturedBeforePause = InputManager::IsCursorCaptured();
            paused = true;
            pauseMenu.Reset();
            InputManager::SetCursorCaptured(false);
        }
        return;
    }
    if (paused) {
        int width = 0, height = 0;
        if (InputManager::GetWindow()) glfwGetFramebufferSize(InputManager::GetWindow(), &width, &height);
        const auto action = pauseMenu.Update(width, height);
        if (action == PauseMenu::Action::Resume) {
            paused = false;
            InputManager::SetCursorCaptured(cursorCapturedBeforePause);
        } else if (action == PauseMenu::Action::Title && sceneManager) {
            sceneManager->ChangeScene(std::make_unique<TitleScene>());
        } else if (action == PauseMenu::Action::Quit && sceneManager) {
            sceneManager->RequestQuit();
        }
        return;
    }
    if (!loadRequested) {
        loadRequested = true;
        return;
    }
    if (!loadAttempted) { // 실패해도 매 프레임 다시 읽지 않는다
        loadAttempted = true;
        LoadMap();
        lastClockUpdate = glfwGetTime();
    } else if (map) {
        dayManager.Update(clockDelta);
        if (dayManager.IsFinished() && sceneManager) {
            sceneManager->ChangeScene(std::make_unique<EndingScene>(
                dayManager.day, wallet.GetBalance() - openingBalance, dayManager.quota, wallet));
            return;
        }
    }

    if (!captureDir.empty()) UpdateCapture(deltaTime);
    if (InputManager::GetKeyDown(GLFW_KEY_P)) {
        InputManager::SetCursorCaptured(!InputManager::IsCursorCaptured());
    }
    // 테스트: 음식 서빙이 생기기 전까지 F 키로 앉아 있는 손님에게 밥을 준다
    if (InputManager::GetKeyDown(GLFW_KEY_F)) customerManager.StartEatingAll();
    player.Update(deltaTime);
    interactions.Update(player, map && InputManager::IsCursorCaptured(), kInteractionDistance, pickingWalls);
    if (!interactions.Contains(spatulaPickup)) spatulaPickup = nullptr;
    for (const auto& object : interactions.Objects()) {
        if (auto* pickup = dynamic_cast<PickupObject*>(object.get())) pickup->Update(deltaTime);
        else if (auto* fryer = dynamic_cast<Fryer*>(object.get())) fryer->Update(deltaTime);
    }
    if (pendingIngredient) {
        DispenseIngredient(*pendingIngredient);
        pendingIngredient.reset();
    }
    if (pendingTray) {
        DispenseTray();
        pendingTray = false;
    }
    if (pendingCup) {
        DispenseCup();
        pendingCup = false;
    }
    if (pendingFryBag) {
        DispenseFryBag();
        pendingFryBag = false;
    }
    if (pendingCupAccessory) {
        DispenseCupAccessory(*pendingCupAccessory);
        pendingCupAccessory.reset();
    }
    if (pendingPlate) {
        DispensePlate();
        pendingPlate = false;
    }
    orderManager.Update(deltaTime);
    if (map) customerManager.Update(deltaTime, dayManager.IsOpen());
    if (squidwardLoaded) squidward.Update(deltaTime);
}

void PlayScene::SetupTrayStack() {
    auto tray = std::make_unique<Model>();
    if (!tray->LoadObj(kTrayPath)) {
        std::cerr << "[PlayScene] 트레이 모델을 불러오지 못했습니다.\n";
        return;
    }
    // 창고 문 오른쪽 탁자의 윗면 중앙, OBJ 원본 좌표 기준.
    const glm::mat4 base = glm::translate(glm::mat4(1.0f), MapToWorld(kTrayStackPosition));
    interactions.Add(std::make_unique<TrayStack>(std::move(tray), base, [this] { pendingTray = true; }));
}

void PlayScene::DispenseTray() {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(kTrayPath)) {
        std::cerr << "[PlayScene] 트레이 모델을 불러오지 못했습니다.\n";
        return;
    }
    auto tray = std::make_unique<TrayPickup>(std::move(model));
    tray->OnInteract(player);
    tray->UpdateHeld(player);
    interactions.Add(std::move(tray));
}

void PlayScene::SetupDrinkShelf() {
    auto shelf = std::make_unique<Model>();
    if (!shelf->LoadObj("obj/props/drink-shelf/drink-shelf.obj")) return;

    drinkShelfMatrix = glm::translate(mapMatrix, kDrinkShelfPosition) *
        glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0, 1, 0)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, 0.90f, 1.0f));
    const Collider bounds = Collider::FromLocalBounds(shelf->GetBoundsMin(), shelf->GetBoundsMax(), drinkShelfMatrix);
    collisions.Add(bounds);
    collisions.AddDropObstacle(bounds);
    drinkShelf = std::move(shelf);

    for (const CupAccessory type : {CupAccessory::Lid, CupAccessory::Straw}) {
        auto model = std::make_unique<Model>();
        if (!model->LoadObj(CupAccessoryPath(type))) continue;

        const bool isLid = type == CupAccessory::Lid;
        const glm::vec4 shelfTop(isLid ? -1.2f : 1.6f, 4.36f, 0.25f, 1.0f);
        glm::mat4 base = glm::translate(glm::mat4(1.0f), glm::vec3(drinkShelfMatrix * shelfTop));
        if (!isLid) {
            base = glm::translate(base, glm::vec3(0.0f, 0.007f, 0.0f));
            base = glm::rotate(base, glm::radians(90.0f), glm::vec3(1, 0, 0));
        }
        interactions.Add(std::make_unique<TrayStack>(std::move(model), base,
            [this, type] { pendingCupAccessory = type; }, isLid ? 5 : 4,
            isLid ? 0.012f : 0.022f, isLid ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0)));
    }
    auto bags = std::make_unique<Model>();
    if (bags->LoadObj(kFryBagPath)) {
        const glm::vec3 top(drinkShelfMatrix * glm::vec4(0.18f, 4.36f, -0.47f, 1.0f));
        const glm::mat4 base = glm::translate(glm::mat4(1.0f), top);
        interactions.Add(std::make_unique<TrayStack>(std::move(bags), base,
            [this] { pendingFryBag = true; }, 4, 0.019f));
    }
}

void PlayScene::SetupCoralFryer() {
    const auto placement = [&](const glm::vec3& position) {
        const glm::mat4 base = glm::translate(glm::mat4(1.0f), MapToWorld(position));
        return glm::scale(base, glm::vec3(mapScale / kFryerPartAssetScale));
    };
    for (const auto& well : kFryerWells) {
        auto oil = std::make_unique<Model>();
        auto basket = std::make_unique<Model>();
        auto valve = std::make_unique<Model>();
        if (!oil->LoadObj("obj/props/coral-fryer/oil.obj") ||
            !basket->LoadObj(well.basketPath) || !valve->LoadObj(well.valvePath)) continue;

        auto fryer = std::make_unique<Fryer>(Collider(MapToWorld(well.min), MapToWorld(well.max)),
            std::move(oil), placement(well.oil));
        auto* station = fryer.get();
        interactions.Add(std::move(fryer));
        interactions.Add(std::make_unique<FryerBasket>(std::move(basket), placement(well.basket), *station));
        interactions.Add(std::make_unique<FryerValve>(std::move(valve), placement(well.valve), *station));
    }
}

void PlayScene::DispenseFryBag() {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(kFryBagPath)) return;

    auto bag = std::make_unique<FryBag>(std::move(model));
    bag->OnInteract(player);
    bag->UpdateHeld(player);
    interactions.Add(std::move(bag));
}

void PlayScene::DispenseCupAccessory(CupAccessory type) {
    if (player.heldObject) return;

    auto model = std::make_unique<Model>();
    if (!model->LoadObj(CupAccessoryPath(type))) return;

    auto accessory = std::make_unique<CupAccessoryPickup>(type, std::move(model));
    accessory->OnInteract(player);
    accessory->UpdateHeld(player);
    interactions.Add(std::move(accessory));
}

void PlayScene::SetupCupStack() {
    auto cup = std::make_unique<Model>();
    if (!cup->LoadObj(kCupPath)) {
        std::cerr << "[PlayScene] 컵 모델을 불러오지 못했습니다.\n";
        return;
    }
    const glm::mat4 base = glm::translate(glm::mat4(1.0f), MapToWorld(kCupStackPosition));
    interactions.Add(std::make_unique<CupStack>(std::move(cup), base, [this] { pendingCup = true; }));
}

void PlayScene::DispenseCup() {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(kCupPath)) {
        std::cerr << "[PlayScene] 컵 모델을 불러오지 못했습니다.\n";
        return;
    }
    auto cup = std::make_unique<CupPickup>(std::move(model));
    cup->OnInteract(player);
    cup->UpdateHeld(player);
    interactions.Add(std::move(cup));
}

void PlayScene::SetupPlateStack() {
    auto plate = std::make_unique<Model>();
    if (!plate->LoadObj(kPlatePath)) return;

    const glm::mat4 base = glm::translate(glm::mat4(1.0f),
        MapToWorld(kPlateStackPosition) - glm::vec3(0.0f, plate->GetBoundsMin().y, 0.0f));
    interactions.Add(std::make_unique<TrayStack>(std::move(plate), base,
        [this] { pendingPlate = true; }, 4, 0.024f));
}

void PlayScene::DispensePlate() {
    if (player.heldObject) return;

    auto model = std::make_unique<Model>();
    if (!model->LoadObj(kPlatePath)) return;

    auto plate = std::make_unique<PlatePickup>(std::move(model));
    plate->OnInteract(player);
    plate->UpdateHeld(player);
    interactions.Add(std::move(plate));
}

void PlayScene::SetupIngredientBoxes() {
    // 소스통을 제외한 재료 상자를 양쪽에 네 개씩 놓는다.
    ingredientBoxMesh = IngredientBox::CreateBoxMesh();
    Texture* contentsTexture = ResourceManager::Get().GetTexture("obj/imported/burger-ingredients/IngredientBoxContents.png");
    for (int i = 0; i < 8; ++i) {
        const auto type = kBoxTypes[i];
        const glm::vec3 position = MapToWorld(glm::vec3(i < 4 ? kBoxLeftX : kBoxRightX,
                                                        kFloorY, kBoxFirstZ + (i % 4) * kBoxSpacingZ)) + glm::vec3(0, 0.25f, 0);
        interactions.Add(std::make_unique<IngredientBox>(type, position, ingredientBoxMesh.get(), contentsTexture,
            [this](IngredientType selected) { pendingIngredient = selected; }));
    }
    Texture* coralTexture = ResourceManager::Get().GetTexture("obj/props/coral-fryer/coral-box.png");
    const glm::vec3 coralBox = MapToWorld(kCoralBoxPosition) + glm::vec3(0, 0.25f, 0);
    interactions.Add(std::make_unique<IngredientBox>(IngredientType::Coral, coralBox, ingredientBoxMesh.get(),
        coralTexture, [this](IngredientType selected) { pendingIngredient = selected; }));
}

void PlayScene::DispenseIngredient(IngredientType type) {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(IngredientModelPath(type))) {
        std::cerr << "[PlayScene] 재료 모델을 불러오지 못했습니다.\n";
        return;
    }
    std::unique_ptr<PickupObject> ingredient;
    if (type == IngredientType::Coral) ingredient = std::make_unique<CoralPickup>(std::move(model));
    else ingredient = std::make_unique<IngredientPickup>(type, std::move(model));
    ingredient->OnInteract(player);
    ingredient->UpdateHeld(player);
    interactions.Add(std::move(ingredient));
}

void PlayScene::Render() {
    const float nightBlend = dayManager.GetOutdoorNightBlend();
    const glm::vec3 clearColor = glm::mix(kClearColor, kNightClearColor, nightBlend);
    glClearColor(clearColor.r, clearColor.g, clearColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    if (!map) {
        if (paused && InputManager::GetWindow()) {
            int width = 0, height = 0;
            glfwGetFramebufferSize(InputManager::GetWindow(), &width, &height);
            pauseMenu.Draw(ui, width, height);
        }
        return;
    }

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(glfwGetCurrentContext(), &width, &height);
    if (width <= 0 || height <= 0) return;

    const Camera& camera = player.camera;
    ShaderManager& shaders = ResourceManager::Get().Shaders();
    const glm::mat4 projection = camera.GetProjectionMatrix(static_cast<float>(width) / static_cast<float>(height));
    const glm::mat4 view = camera.GetViewMatrix();
    auto useShader = [&](const char* name) {
        shaders.Use(name);
        shaders.SetMat4("uProjection", projection);
        shaders.SetMat4("uView", view);
        shaders.SetVec3("uLightDirection", glm::normalize(kLightDirection));
        shaders.SetBool("uReferenceLighting", true);
        shaders.SetFloat("uOutdoorNightBlend", nightBlend);
        shaders.SetVec3("uMainInteriorMin", MapToWorld(kMainInteriorMin));
        shaders.SetVec3("uMainInteriorMax", MapToWorld(kMainInteriorMax));
        shaders.SetVec3("uStorageInteriorMin", MapToWorld(kStorageInteriorMin));
        shaders.SetVec3("uStorageInteriorMax", MapToWorld(kStorageInteriorMax));
        shaders.SetInt("uTexture", 0);
    };

    // 뼈대 애니메이션 캐릭터(손님·플레이어·징징이)는 GPU 스키닝 셰이더로 그린다
    useShader("skinned");
    customerManager.Render(shaders);
    player.RenderSkinned(shaders);
    if (squidwardLoaded) squidward.Render(shaders);

    useShader("map");
    player.Render(shaders); // glTF 모델을 쓰면 아무것도 안 그린다
    if (squidwardLoaded) squidward.RenderProps(shaders); // 손에 든 영수증
    // 표지판을 먼저 그리고 맵의 반투명 현관 옆 유리창를 그 위로 합성한다.
    for (const auto& object : interactions.Objects()) {
        if (const auto* sign = dynamic_cast<ShopSign*>(object.get()))
            sign->GetModel().Draw(shaders, sign->GetMatrix(), camera.position);
    }
    map->Draw(shaders, mapMatrix, camera.position);
    if (sodaDispenser) sodaDispenser->Draw(shaders, sodaDispenserMatrix, camera.position);
    if (drinkShelf) drinkShelf->Draw(shaders, drinkShelfMatrix, camera.position);
    const bool holdingSpatula = spatulaPickup && player.heldObject == spatulaPickup;
    const Model* spatula = spatulaPickup ? &spatulaPickup->GetModel() : nullptr;
    const glm::mat4 spatulaMatrix = spatulaPickup ? spatulaPickup->GetMatrix() : glm::mat4(1.0f);
    InteractableObject* focusedObject = interactions.Focused();
    if (spatula && !holdingSpatula) spatula->Draw(shaders, spatulaMatrix, camera.position);
    for (const auto& object : interactions.Objects()) {
        if (auto* box = dynamic_cast<IngredientBox*>(object.get())) {
            shaders.SetFloat("uOpacity", 1.0f);
            box->Render(shaders);
            box->DrawPreview(shaders);
        } else if (const auto* maker = dynamic_cast<PrettyBurgerMaker*>(object.get())) {
            maker->GetModel().Draw(shaders, maker->GetMatrix(), camera.position);
        } else if (const auto* fryer = dynamic_cast<Fryer*>(object.get())) {
            fryer->DrawWell(shaders, camera.position);
        } else if (const auto* valve = dynamic_cast<FryerValve*>(object.get())) {
            valve->GetModel().Draw(shaders, valve->GetMatrix(), camera.position);
        } else if (const auto* bin = dynamic_cast<TrashBin*>(object.get())) {
            bin->GetModel().Draw(shaders, bin->GetMatrix(), camera.position);
        } else if (auto* stack = dynamic_cast<TrayStack*>(object.get())) {
            stack->Draw(shaders, camera.position);
        } else if (auto* pickup = dynamic_cast<PickupObject*>(object.get())) {
            const auto* ingredient = dynamic_cast<IngredientPickup*>(pickup);
            if (ingredient && (ingredient->IsAttached() || ingredient->IsOnSpatula())) continue;
            if (pickup == spatulaPickup || pickup == player.heldObject ||
                (player.heldObject && pickup->GetSupport() == player.heldObject)) continue;
            pickup->DrawModel(shaders, pickup->GetMatrix(), camera.position);
            if (const auto* plate = dynamic_cast<PlatePickup*>(pickup))
                plate->DrawContents(shaders, plate->GetMatrix(), camera.position);
        }
    }

    const auto drawTrayContents = [&](const TrayPickup& tray, const glm::mat4& matrix, float opacity) {
        const glm::mat4 transform = matrix * glm::inverse(tray.GetMatrix());
        if (const auto* bag = tray.GetFryBag())
            bag->DrawModel(shaders, transform * bag->GetMatrix(), camera.position, opacity);
        if (const auto* cup = tray.GetCup())
            cup->DrawModel(shaders, transform * cup->GetMatrix(), camera.position, opacity);
        if (const auto* plate = dynamic_cast<const PlatePickup*>(tray.GetPlate())) {
            const glm::mat4 plateMatrix = transform * plate->GetMatrix();
            plate->GetModel().Draw(shaders, plateMatrix, camera.position, opacity);
            plate->DrawContents(shaders, plateMatrix, camera.position, opacity);
        }
    };

    const auto* traySurface = dynamic_cast<TrayPlacementSurface*>(focusedObject);
    const auto* heldTray = dynamic_cast<TrayPickup*>(player.heldObject);
    if (traySurface && heldTray && traySurface->CanFocus(player)) {
        // 트레이가 놓일 실제 위치와 동일한 행렬을 반투명으로 미리 보여준다.
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        const glm::mat4 preview = traySurface->Placement(heldTray->GetModel());
        heldTray->GetModel().Draw(shaders, preview, camera.position, 0.25f);
        drawTrayContents(*heldTray, preview, 0.25f);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // 주문을 마친 손님 머리 위의 버거 그림 (빌보드, 조명 없음)
    useShader("map");
    customerManager.RenderOrderMarkers(shaders, view);

    const Door* focusedDoor = dynamic_cast<Door*>(focusedObject);
    const auto* focusedBox = dynamic_cast<IngredientBox*>(focusedObject);
    const auto* focusedPickup = dynamic_cast<PickupObject*>(focusedObject);
    const auto* focusedStack = dynamic_cast<TrayStack*>(focusedObject);
    const auto* focusedBin = dynamic_cast<TrashBin*>(focusedObject);
    const auto* focusedSign = dynamic_cast<ShopSign*>(focusedObject);
    const auto* focusedNozzle = dynamic_cast<SodaNozzle*>(focusedObject);
    const auto* focusedMaker = dynamic_cast<PrettyBurgerMaker*>(focusedObject);
    const auto* focusedFryer = dynamic_cast<Fryer*>(focusedObject);
    const auto* focusedValve = dynamic_cast<FryerValve*>(focusedObject);
    const bool outlineNozzle = focusedNozzle && sodaDispenser && focusedNozzle->CanFocus(player);
    const Mesh* outlineMesh = focusedDoor ? focusedDoor->GetOutlineMesh() : (focusedBox ? focusedBox->mesh : nullptr);
    const Model* outlineModel = focusedFryer ? map.get() :
        focusedValve ? &focusedValve->GetModel() :
        focusedMaker ? &focusedMaker->GetModel() :
        focusedPickup ? &focusedPickup->GetModel() :
        (focusedStack ? &focusedStack->GetModel() : (focusedBin ? &focusedBin->GetModel() :
            (focusedSign ? &focusedSign->GetModel() : (outlineNozzle ? sodaDispenser.get() : nullptr))));
    if (outlineMesh || outlineModel) {
        shaders.Use("outline");
        shaders.SetMat4("uProjection", projection);
        shaders.SetMat4("uView", view);
        const glm::mat4 outlinedMatrix = focusedValve ? focusedValve->GetMatrix() :
            focusedMaker ? focusedMaker->GetMatrix() :
            focusedPickup ? focusedPickup->GetMatrix() :
            (focusedStack ? focusedStack->GetMatrix() : (focusedBin ? focusedBin->GetMatrix() :
                (focusedSign ? focusedSign->GetMatrix() : (focusedBox ? focusedBox->transform.GetMatrix() :
                    (outlineNozzle ? sodaDispenserMatrix : mapMatrix)))));

        const auto drawOutlineGeometry = [&](const glm::mat4& matrix) {
            shaders.SetMat4("uModel", matrix);
            if (focusedStack) focusedStack->DrawGeometry(shaders, matrix);
            else if (outlineModel) outlineModel->DrawGeometry(outlineNozzle ? "ColaNozzle" : (focusedFryer ? "Frier1Mtl" : ""));
            else outlineMesh->Draw();
            if (const auto* plate = dynamic_cast<const PlatePickup*>(focusedPickup))
                plate->DrawContentsGeometry(shaders, matrix);
        };

        glEnable(GL_STENCIL_TEST);
        glStencilMask(0xFF);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);
        // 같은 표면을 그린 깊이 값의 반올림 오차로 스텐실에 구멍이 생기지 않게 한다.
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-0.5f, -1.0f);
        drawOutlineGeometry(outlinedMatrix);
        glDisable(GL_POLYGON_OFFSET_FILL);

        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
        glStencilMask(0x00);
        const glm::vec3 boundsMin = outlineModel ? outlineModel->GetBoundsMin() : outlineMesh->GetBoundsMin();
        const glm::vec3 boundsMax = outlineModel ? outlineModel->GetBoundsMax() : outlineMesh->GetBoundsMax();
        glm::vec3 center = (boundsMin + boundsMax) * 0.5f;
        if (outlineNozzle || focusedFryer) {
            const Collider focusBounds = focusedObject->GetWorldCollider();
            const glm::vec3 worldCenter = (focusBounds.min + focusBounds.max) * 0.5f;
            center = glm::vec3(glm::inverse(outlinedMatrix) * glm::vec4(worldCenter, 1.0f));
        }
        const glm::vec3 outlineScale = outlineNozzle ? glm::vec3(1.14f, 1.09f, 1.10f) : glm::vec3(1.08f, 1.05f, 1.08f);
        const glm::mat4 expanded = outlinedMatrix * glm::translate(glm::mat4(1.0f), center) *
            glm::scale(glm::mat4(1.0f), outlineScale) *
            glm::translate(glm::mat4(1.0f), -center);
        drawOutlineGeometry(expanded);

        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glStencilMask(0xFF);
        glDisable(GL_STENCIL_TEST);
    }

    if (auto* held = dynamic_cast<PickupObject*>(player.heldObject)) {
        // 월드 깊이와 분리해 벽 가까이에서도 1인칭 도구가 가려지지 않게 한다.
        glClear(GL_DEPTH_BUFFER_BIT);
        useShader("map");
        held->DrawModel(shaders, held->GetMatrix(), camera.position);
        if (const auto* tool = dynamic_cast<SpatulaPickup*>(held)) {
            if (const auto* patty = tool->GetPatty())
                patty->GetModel().Draw(shaders, tool->PattyMatrix(), camera.position);
        }
        if (const auto* tray = dynamic_cast<TrayPickup*>(held))
            drawTrayContents(*tray, tray->GetMatrix(), 1.0f);
        if (const auto* plate = dynamic_cast<PlatePickup*>(held))
            plate->DrawContents(shaders, plate->GetMatrix(), camera.position);
    }

    DrawOrderTickets(width, height);
    DrawShiftHud(width, height);
    if (player.IsFirstPerson()) DrawCrosshair(width, height);
    if (paused) pauseMenu.Draw(ui, width, height);
    if (captureSaveThisFrame) SaveCapture(width, height);
}

namespace {
struct CaptureShot {
    const char* clip;
    float seconds;      // 클립을 이만큼 재생한 뒤 찍는다
    Player::View view;
    const char* name;
    float bodyYaw = 0.0f; // 몸만 더 돌리는 각도(도). 90이면 전방 카메라에 옆모습이 보인다
};
const CaptureShot kCaptureShots[] = {
    { "Idle", 0.5f, Player::View::ThirdFront, "idle_front_a" },
    { "Idle", 3.0f, Player::View::ThirdFront, "idle_front_b" },
    { "Idle", 6.5f, Player::View::ThirdFront, "idle_front_c" },
    { "Idle", 1.0f, Player::View::ThirdBack, "idle_back" },
    { "Walk", 0.25f, Player::View::ThirdFront, "walk_front_a" },
    { "Walk", 0.55f, Player::View::ThirdFront, "walk_front_b" },
    { "Walk", 0.85f, Player::View::ThirdFront, "walk_front_c" },
    { "Walk", 0.4f, Player::View::ThirdBack, "walk_back" },
    { "Idle", 1.0f, Player::View::ThirdFront, "idle_side", 90.0f },
    { "Walk", 0.25f, Player::View::ThirdFront, "walk_side_a", 90.0f },
    { "Walk", 0.55f, Player::View::ThirdFront, "walk_side_b", 90.0f },
    { "Walk", 0.85f, Player::View::ThirdFront, "walk_side_c", 90.0f },
};
} // namespace

void PlayScene::UpdateCapture(float deltaTime) {
    if (!map) return; // 맵을 다 읽은 뒤 시작
    captureSaveThisFrame = false;
    if (captureShot == 0 && captureTimer == 0.0f && player.debugClip.empty())
        player.Spawn(MapToWorld(glm::vec3(-2576.7f, kFloorY, 2578.0f)), kSpawnYaw); // 홀 가운데, 입구 쪽을 본다 (앞뒤가 트여 있다)
    if (captureShot >= std::size(kCaptureShots)) {
        if (sceneManager) sceneManager->RequestQuit();
        return;
    }
    const CaptureShot& shot = kCaptureShots[captureShot];
    if (player.debugClip != shot.clip || player.GetView() != shot.view) {
        player.debugClip = shot.clip;
        player.debugYawOffset = shot.bodyYaw;
        player.SetView(shot.view);
        player.debugRestart = true;
        captureTimer = 0.0f;
    }
    captureTimer += deltaTime;
    if (captureTimer >= shot.seconds) captureSaveThisFrame = true; // 이번 프레임 Render 끝에 저장
}

void PlayScene::SaveCapture(int width, int height) {
    captureSaveThisFrame = false;
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    const std::string path = captureDir + "/player_" + kCaptureShots[captureShot].name + ".ppm";
    std::ofstream file(path, std::ios::binary);
    if (file) {
        file << "P6 " << width << " " << height << " 255" << '\n'; // PPM 헤더 (공백으로 구분)
        for (int y = height - 1; y >= 0; --y) // OpenGL은 아래 줄부터 읽는다
            file.write(reinterpret_cast<const char*>(pixels.data() + static_cast<size_t>(y) * width * 3), static_cast<std::streamsize>(width) * 3);
        std::cout << "[PlayScene] 캡처 저장: " << path << std::endl;
    }
    ++captureShot;
    player.debugClip.clear(); // 다음 장면에서 클립을 처음부터 다시 튼다
}

void PlayScene::DrawCrosshair(int width, int height) {
    const float scale = static_cast<float>(height) / kUIReferenceHeight;
    const float centerX = static_cast<float>(width) * 0.5f;
    const float centerY = static_cast<float>(height) * 0.5f;
    const float outerLength = 18.0f * scale;
    const float outerThickness = 4.0f * scale;
    const float innerLength = 14.0f * scale;
    const float innerThickness = 2.0f * scale;

    ui.Begin(width, height);
    // 밝은 벽에서도 보이도록 검은 테두리 위에 흰 십자를 겹쳐 그린다.
    ui.DrawRect(glm::vec4(centerX - outerLength * 0.5f, centerY - outerThickness * 0.5f,
                          outerLength, outerThickness), glm::vec4(0.0f, 0.0f, 0.0f, 0.75f));
    ui.DrawRect(glm::vec4(centerX - outerThickness * 0.5f, centerY - outerLength * 0.5f,
                          outerThickness, outerLength), glm::vec4(0.0f, 0.0f, 0.0f, 0.75f));
    ui.DrawRect(glm::vec4(centerX - innerLength * 0.5f, centerY - innerThickness * 0.5f,
                          innerLength, innerThickness), glm::vec4(1.0f));
    ui.DrawRect(glm::vec4(centerX - innerThickness * 0.5f, centerY - innerLength * 0.5f,
                          innerThickness, innerLength), glm::vec4(1.0f));
    if (!paused && InputManager::IsCursorCaptured()) {
        const auto hint = interactions.GetHint(player);
        if (hint != InteractionSystem::Hint::None) {
            const char* icon = hint == InteractionSystem::Hint::InteractKey
                ? "ui/interaction_key_e.png" : "ui/interaction_left_click.png";
            ui.DrawImage(icon, glm::vec4(centerX + 12.0f * scale, centerY - 34.0f * scale,
                28.0f * scale, 28.0f * scale));
        }
    }
    ui.End();
}

void PlayScene::DrawShiftHud(int width, int height) {
    const float scale = std::min(width / 1280.0f, height / kUIReferenceHeight);
    constexpr float glyphWidth = 21.0f;
    const std::string amount = Wallet::FormatAmount(GetMoney());

    const float panelWidth = (78.0f + glyphWidth * static_cast<float>(amount.size())) * scale;
    const float right = width - 24.0f * scale;
    const glm::vec4 clockRect(right - 156.0f * scale, 16.0f * scale, 156.0f * scale, 34.0f * scale);
    const std::string dayText = "Day " + std::to_string(dayManager.day);
    const float clockGlyphScale = 0.8f * scale;
    constexpr float spaceAdvance = 0.45f;
    const float dayWidth = 28.0f * scale +
        glyphWidth * clockGlyphScale * (static_cast<float>(dayText.size() - 1) + spaceAdvance);
    const glm::vec4 dayRect(clockRect.x - 8.0f * scale - dayWidth, clockRect.y, dayWidth, clockRect.w);
    const glm::vec4 rect(right - panelWidth, clockRect.y + clockRect.w + 8.0f * scale, panelWidth, 48.0f * scale);
    const glm::vec4 ink(0.12f, 0.25f, 0.16f, 1.0f);

    const auto drawCard = [&](const glm::vec4& panel) {
        ui.DrawImage(kTicketCardPath, panel + glm::vec4(4.0f, 4.0f, 0.0f, 0.0f) * scale, kTicketShadowColor);
        ui.DrawImage(kTicketCardPath, panel, glm::vec4(1.0f, 0.98f, 0.85f, 1.0f));
    };
    ui.Begin(width, height);
    drawCard(dayRect);
    ui.DrawHudText(dayText, dayRect.x + 14.0f * scale, dayRect.y + 6.0f * scale, clockGlyphScale, ink);
    drawCard(clockRect);
    ui.DrawHudText(dayManager.GetClockText(), clockRect.x + 14.0f * scale, clockRect.y + 6.0f * scale, clockGlyphScale, ink);
    if (dayManager.IsClosingSoon()) {
        const glm::vec4 badge(right + 4.0f * scale, clockRect.y + 5.0f * scale, 18.0f * scale, 24.0f * scale);
        ui.DrawImage(kTicketCardPath, badge, glm::vec4(1.0f, 0.91f, 0.87f, 1.0f));
        const glm::vec4 red(0.78f, 0.09f, 0.13f, 1.0f);
        ui.DrawRect(glm::vec4(badge.x + 7.0f * scale, badge.y + 4.0f * scale, 4.0f * scale, 10.0f * scale), red);
        ui.DrawRect(glm::vec4(badge.x + 7.0f * scale, badge.y + 16.0f * scale, 4.0f * scale, 4.0f * scale), red);
    }
    drawCard(rect);
    ui.DrawImage("obj/imported/krusty-krab-interior/Dollar2_diff.png",
        glm::vec4(rect.x + 12.0f * scale, rect.y + 12.0f * scale, 48.0f * scale, 24.0f * scale));
    ui.DrawRect(glm::vec4(rect.x + 67.0f * scale, rect.y + 11.0f * scale, 2.0f * scale, 26.0f * scale),
        glm::vec4(0.57f, 0.68f, 0.51f, 1.0f));

    ui.DrawHudText(amount, rect.x + 73.0f * scale, rect.y + 10.0f * scale, scale, ink);
    ui.End();
}

void PlayScene::DrawOrderTickets(int width, int height) {
    // 창구에 들어간 주문마다 주문 카드 한 장을 화면 위에 띄운다. 음식을 받으면(served) 바로 사라진다
    const float scale = static_cast<float>(height) / kUIReferenceHeight;
    const float now = orderManager.GetTime();
    ui.Begin(width, height);
    int index = 0;
    for (const auto& order : orderManager.orders) {
        if (order->state != OrderState::Submitted || order->served) continue;
        const float t = glm::clamp((now - order->submittedTime) / kTicketDropSeconds, 0.0f, 1.0f);
        const float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        glm::vec4 rect = kTicketRect * scale;
        rect.x += (kTicketRect.z + kTicketSpacing) * scale * static_cast<float>(index);
        rect.y = -rect.w + (rect.y + rect.w) * ease; // 화면 위에서 내려온다
        // 그림자 → 하얀 카드 → 남은 시간만큼 높이가 줄어드는 색 카드 → 버거 (머리 위 표시와 같은 구성)
        ui.DrawImage(kTicketCardPath, rect + glm::vec4(4.0f, 4.0f, 0.0f, 0.0f) * scale, kTicketShadowColor);
        ui.DrawImage(kTicketCardPath, rect);
        const glm::vec2 center(rect.x + rect.z * 0.5f, rect.y + rect.w * 0.5f);
        ui.DrawImageBottom(kTicketCardPath, rect, orderManager.GetTimeLeftRatio(*order),
                           glm::vec4(OrderManager::TimerColor(orderManager.GetTimeLeft(*order)), 1.0f));
        if (Texture* burger = ResourceManager::Get().GetTexture(kTicketBurgerPath); burger && burger->IsLoaded()) {
            const float w = rect.z * kTicketBurgerScale;
            const float h = w * static_cast<float>(burger->GetHeight()) / static_cast<float>(burger->GetWidth());
            ui.DrawImage(kTicketBurgerPath, glm::vec4(center.x - w * 0.5f, center.y - h * 0.5f, w, h));
        }
        ++index;
    }
    ui.End();
}
