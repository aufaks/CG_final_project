#include <Windows.h> // GetEnvironmentVariableA (GL 헤더보다 먼저)
#include "Scene/PlayScene.h"

#include "Core/GL.h"
#include "Core/SoundManager.h"
#include "Core/InputManager.h"
#include "Cooking/IngredientBox.h"
#include "Cooking/IngredientBundle.h"
#include "Cooking/Grill.h"
#include "Cooking/TrayStack.h"
#include "Cooking/CupStack.h"
#include "Cooking/CoralFryer.h"
#include "Cooking/Plate.h"
#include "Cooking/PrettyBurgerMaker.h"
#include "Cooking/SodaNozzle.h"
#include "Object/Door.h"
#include "Order/PaydayTarget.h"
#include "Order/ServeTarget.h"
#include "Object/PickupObject.h"
#include "Object/Ray.h"
#include "Object/TrashBin.h"
#include "Object/ShopSign.h"
#include "Render/ResourceManager.h"
#include "Render/TextTexture.h"
#include "Scene/KrustyKrabLayout.h"
#include "Scene/PlayAssets.h"
#include "Scene/PlaySnapshot.h"
#include "Scene/SceneManager.h"
#include "Scene/EndingScene.h"
#include "Scene/TitleScene.h"

#include <algorithm>
#include <limits>
#include <cstdio>
#include <fstream>
#include <cmath>
#include <iostream>

#include <vector>

namespace {
using namespace KrustyKrabLayout;
const char* kSpatulaPath = "obj/imported/spatula-spongebob/SpatulaSpongebob.obj";
// 집게리아 모자: "Krusty Krab Employee Hat (Spongebob)" by Anthony Yanez, CC-BY-4.0
const char* kHatPath = "obj/imported/krusty-krab-hat/KrustyKrabHat.obj";
constexpr float kHatModelHeight = 1.0f; // 위 OBJ의 바닥(원점) → 꼭대기(+Y) 높이
constexpr float kSpatulaModelLength = 0.5f; // 위 OBJ의 손잡이 끝(원점) → 날 끝(+Y) 길이
using namespace PlayAssets; // 꺼내는 물건 모델 경로 (세이브 복원도 같이 쓴다)
const char* kTrashBinPath = "obj/props/trash-bin/trash-bin.obj";
const char* kPlayerModelPath = "obj/imported/spongebob-squarepants/spongebob_bind.obj";
const char* kPlayerTexturePath = "obj/imported/spongebob-squarepants/textures/spongebob.png";
// 뼈대 애니메이션 모델 (Idle·Walk 클립). 없으면 위 OBJ로 그린다
const char* kPlayerGltfPath = "obj/mixamo/anim/SpongeBob.gltf";

// 캐릭터 크기와 상호작용 거리는 맵 배치와 분리된 게임 설정이다.
constexpr float kPlayerHeight = 1.0f;
constexpr float kInteractionDistance = 1.5f;
const char* kSquidwardGltfPath = "obj/mixamo/anim/Squidward.gltf";
constexpr float kSquidwardHeight = 1.6f;
const char* kKrabsGltfPath = "obj/mixamo/anim/Krabs.gltf"; // Blender에서 만든 집게사장 (Idle·Walk·Scold). 없으면 컷신에 안 나온다
constexpr float kKrabsHeight = 1.6f; // 눈자루 끝까지. 몸통은 스폰지밥보다 조금 작다

// 주문표 UI (1280x720 기준 픽셀, 화면 높이 비율로 늘린다): 화면 위쪽에 길쭉한 영수증이 왼쪽부터 쌓인다
constexpr float kUIReferenceHeight = 720.0f;
const glm::vec4 kTicketRect(24.0f, 16.0f, 100.0f, 204.0f); // 첫 장 x, y, w, h
constexpr float kTicketSpacing = 12.0f;
constexpr float kTicketDropSeconds = 0.35f; // 위에서 내려오는 시간
const char* kTicketPaperPath = "ui/order_receipt.png"; // 아래가 톱니로 찢긴 하얀 영수증
const char* kTicketCardPath = "ui/order_card.png";     // 하얀 둥근 카드 (날짜·시계·돈 패널)
const glm::vec4 kTicketPaperColor(1.0f, 0.99f, 0.95f, 1.0f);
const glm::vec4 kTicketShadowColor(0.0f, 0.0f, 0.0f, 0.35f);
// 영수증 안 배치 (영수증 왼쪽 위 기준): 남은 시간 바 → 점선 → 재료로 쌓은 버거
const glm::vec4 kTicketTimeBar(10.0f, 12.0f, 80.0f, 10.0f);
constexpr float kTicketDividerY = 30.0f;
// 버거 칸은 위쪽에 작게 둔다. 아래는 소스 줄, 남는 자리는 나중에 감자튀김·콜라를 넣는다
const glm::vec4 kTicketBurgerArea(18.0f, 36.0f, 64.0f, 84.0f);
const glm::vec4 kTicketTrackColor(0.86f, 0.85f, 0.80f, 1.0f);
const glm::vec4 kTicketInkColor(0.70f, 0.68f, 0.62f, 1.0f);
constexpr float kTicketBurgerMaxSpread = 0.03f; // 주문표에서 층 사이를 벌리는 최대 간격 (모델 단위)
constexpr float kTicketBurgerPitch = 22.0f;   // 버거를 내려다보는 각도(도)
constexpr float kTicketBurgerYaw = -30.0f;    // 버거를 돌려 놓는 각도(도). 재료 모양이 잘 보이게
// 소스 줄: 버거 칸 아래쪽을 소스 종류마다 한 줄씩 떼어 "소스통 x n"을 그린다 (영수증 안 좌표)
constexpr float kTicketSauceRowHeight = 26.0f;
const glm::vec4 kTicketSauceBottle(20.0f, 1.0f, 22.0f, 24.0f); // 줄 안에서 소스통 칸
const glm::vec4 kTicketSauceCross(47.0f, 8.0f, 10.0f, 10.0f);  // 줄 안에서 x 표시
constexpr float kTicketSauceDigitX = 61.0f;
constexpr float kTicketSauceDigitScale = 0.72f;
constexpr float kTicketBottlePitch = 12.0f; // 소스통을 내려다보는 각도(도)
constexpr float kTicketBottleYaw = -25.0f;
// 소스 줄 아래 함께 시킨 것 줄: 콜라·튀김을 실제 모델로 가운데에 나란히 그린다 (영수증 안 좌표).
// 이 줄이 있으면 영수증이 그만큼 아래로 길어진다
constexpr float kTicketExtraSize = 38.0f;
constexpr float kTicketExtraGap = 6.0f;
constexpr float kTicketBottomPad = 12.0f; // 마지막 줄 아래 톱니 자리
// 이쁜이 버거 주문: 버거는 재료가 보이게 원래 색으로 그리고, 영수증 왼쪽 위에 분홍 동그라미를 붙인다
const glm::vec4 kTicketPrettyDot(5.0f, 34.0f, 15.0f, 15.0f);
const glm::vec4 kTicketPrettyDotColor(1.0f, 0.45f, 0.75f, 1.0f);

// 불판 위 패티 머리 위 타이머 바 (월드 크기). 카메라를 향하는 빌보드로 그린다
constexpr float kGrillBarWidth = 0.14f;
constexpr float kGrillBarHeight = 0.022f;
constexpr float kGrillBarBorder = 0.004f; // 테두리 두께
constexpr float kGrillBarGap = 0.06f;     // 패티 윗면과 바 사이 간격
const glm::vec3 kGrillBarBorderColor(0.08f, 0.06f, 0.05f);
const glm::vec3 kGrillBarTrackColor(0.30f, 0.27f, 0.25f);
const glm::vec3 kGrillRawColor(0.30f, 0.80f, 0.30f);    // 익는 중: 초록 바가 왼쪽부터 차오른다
const glm::vec3 kGrillCookedColor(1.00f, 0.85f, 0.10f); // 다 익음: 노랑 바가 다시 차오르기 시작해
const glm::vec3 kGrillBurnColor(0.90f, 0.20f, 0.15f);   // 타기 직전 빨강이 된다
const glm::vec3 kGrillBurntColor(0.15f, 0.12f, 0.10f);  // 탔다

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

SaveData LoadSlotOrDefault(int slot) {
    SaveData data;
    if (slot > 0 && !SaveManager::Load(slot, data)) data = SaveData{};
    return data;
}

// 들고 있는 트레이를 받을 손님 강조: 노란 테두리 색과 깜빡이는 빠르기(초당 라디안)
const glm::vec4 kTicketHighlightColor(1.0f, 0.82f, 0.15f, 1.0f);
constexpr float kTicketHighlightRim = 5.0f;   // 주문표 바깥으로 두르는 테두리 두께 (기준 해상도 픽셀)
constexpr float kTicketHighlightDrop = 10.0f; // 강조한 주문표를 아래로 내리는 정도 (기준 해상도 픽셀)
constexpr float kServeHighlightSpeed = 2.6f; // 약 2.4초에 한 번 천천히 반짝인다
constexpr double kMoneyPopupSeconds = 1.6; // 번 돈 "+$금액"이 떠 있는 시간
// 디버그 모드: Ctrl + ` 로 켜고 끈다. 켜져 있을 때만 테스트용 키(], ←/→, F, 0)가 듣는다.
// 날짜를 넘겨 PlayScene을 새로 만들어도 유지되게 씬 밖에 둔다
bool gDebugMode = false;
constexpr std::int64_t kMissedCustomerFine = 3; // 손님을 놓쳤을 때 떼는 벌금(달러). 평균 주문값($9~20)의 2~3할

// 트레이 위 이쁜이 색·콜라·튀김 (서빙 판정과 받을 손님 찾기에 쓴다)
TrayExtras TrayExtrasOf(const TrayPickup& tray) {
    TrayExtras extras;
    if (const auto* plate = dynamic_cast<const PlatePickup*>(tray.GetPlate()))
        extras.pretty = plate->GetPrettyColor().has_value();
    if (const auto* cup = dynamic_cast<const CupPickup*>(tray.GetCup()))
        extras.cola = cup->IsDrinkComplete();
    if (const auto* bag = dynamic_cast<const FryBag*>(tray.GetFryBag())) {
        if (const auto type = bag->GetFryType())
            extras.side = *type == IngredientType::Coral ? SideOrder::CoralFries : SideOrder::Fries;
        extras.sideCooked = bag->GetFryState() == CookState::Cooked;
    }
    return extras;
}
} // namespace

PlayScene::PlayScene(int slot) : PlayScene(slot, LoadSlotOrDefault(slot)) {
    resumeFromSlot = true; // 영업 도중에 나간 슬롯이면 맵을 읽은 뒤 그 상태를 되살린다
}

PlayScene::PlayScene(int slot, const SaveData& saved) : PlayScene(slot, saved.day, Wallet(saved.money)) {}

PlayScene::PlayScene(int slot, int day, Wallet carriedWallet)
    : saveSlot(slot), wallet(carriedWallet), openingBalance(wallet.GetBalance()) {
    dayManager.day = std::clamp(day, DayManager::kFirstDay, DayManager::kLastDay);
    dayManager.quota = DayManager::QuotaForDay(dayManager.day);
    orderManager.day = dayManager.day;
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
    // 손님을 놓치면(제한 시간 안에 못 줘서 화나서 나가면) 벌금을 조금 뗀다. 매출(TodaySales)에서도 그만큼 빠진다.
    // 지갑에 돈이 모자라면 있는 만큼만 뗀다 (잔액은 0 아래로 내려가지 않는다)
    customerManager.onCustomerMissed = [this]() {
        const std::int64_t fine = std::min<std::int64_t>(kMissedCustomerFine, wallet.GetBalance());
        if (fine <= 0 || !wallet.Spend(fine)) return;
        moneyPopups.push_back({ -fine, glfwGetTime() }); // 돈 칸 아래에 빨간 "-$금액"이 떠오른다
    };
    krabsLoaded = krabs.LoadModel(kKrabsGltfPath, kKrabsHeight);
    if (!krabsLoaded) std::cerr << "[PlayScene] 집게사장 모델(" << kKrabsGltfPath << ")이 없어 컷신에서 빠집니다.\n";
    krabs.visible = false; // 컷신에서만 나온다
    saveData = LoadSlotOrDefault(saveSlot);
    unlocks = { saveData.colaUnlocked, saveData.friesUnlocked, saveData.coralFriesUnlocked, saveData.prettyBurgerUnlocked };
    unlocksPlaced = {};
    fryerPlaced = false;
    unlockOpen = false;
    char snapshotDir[512] = {};
    if (GetEnvironmentVariableA("CGFP_SNAPSHOT_TEST", snapshotDir, sizeof(snapshotDir)) > 0) {
        // 세이브 왕복 시험: 두 단계 모두 7일차, 전부 해금, 오프닝 컷신 없이 시작한다
        snapshotTestDir = snapshotDir;
        char phase[16] = {};
        GetEnvironmentVariableA("CGFP_SNAPSHOT_PHASE", phase, sizeof(phase));
        snapshotTestLoad = std::string_view(phase) == "load";
        saveData.introSeen = true;
        unlocks.fill(true);
        dayManager.day = DayManager::kLastDay;
        dayManager.quota = DayManager::QuotaForDay(dayManager.day);
        orderManager.day = dayManager.day;
    }
    SaveDayStart(); // 새 날이 시작됐으니 바로 저장해 둔다 (정산 뒤 게임을 꺼도 다음 날부터 이어 한다)
    customersLoaded = customerManager.LoadModels();
    if (!customersLoaded) std::cerr << "[PlayScene] 손님 모델을 하나도 불러오지 못했습니다.\n";
    ui.Init();
    SoundManager::SetBGMDucked(false);
    char dir[512] = {};
    if (GetEnvironmentVariableA("CGFP_CAPTURE", dir, sizeof(dir)) > 0) captureDir = dir;
    cutsceneCapture = !captureDir.empty() && GetEnvironmentVariableA("CGFP_CAPTURE_CUTSCENE", nullptr, 0) > 0;
    // 새 게임과 오프닝 점검에서는 컷신 곡부터 재생하고 이어 하기에서는 주방 곡을 쓴다.
    SoundManager::PlayBGM(((captureDir.empty() && !saveData.introSeen) || cutsceneCapture)
                              ? "bgm_intro" : "bgm_kitchen", 0.4f);
    kitchenCapture = !captureDir.empty() && !cutsceneCapture && GetEnvironmentVariableA("CGFP_CAPTURE_KITCHEN", nullptr, 0) > 0;
    ordersCapture = !captureDir.empty() && !cutsceneCapture && !kitchenCapture &&
                    GetEnvironmentVariableA("CGFP_CAPTURE_ORDERS", nullptr, 0) > 0;
    eatingCapture = !captureDir.empty() && !cutsceneCapture && !kitchenCapture && !ordersCapture &&
                    GetEnvironmentVariableA("CGFP_CAPTURE_EATING", nullptr, 0) > 0;
    char paydayMode[16] = {};
    paydayCapture = !captureDir.empty() && !cutsceneCapture && !kitchenCapture && !ordersCapture &&
                    GetEnvironmentVariableA("CGFP_CAPTURE_PAYDAY", paydayMode, sizeof(paydayMode)) > 0;
    paydayCaptureFail = paydayCapture && std::string_view(paydayMode) == "fail";
    if (paydayCapture && std::string_view(paydayMode) == "ending") { // 마지막 날 통과(엔딩) 컷신을 찍는다
        dayManager.day = DayManager::kLastDay;
        dayManager.quota = DayManager::QuotaForDay(dayManager.day);
        orderManager.day = dayManager.day;
    }
    krabsCapture = !captureDir.empty() && !cutsceneCapture && !kitchenCapture && !ordersCapture && !paydayCapture &&
                   GetEnvironmentVariableA("CGFP_CAPTURE_KRABS", nullptr, 0) > 0;
    InputManager::SetCursorCaptured(captureDir.empty() && snapshotTestDir.empty()); // 캡처·시험 모드에선 마우스가 카메라를 돌리지 않게
    // 캡처 모드는 예전 장면(튀김기 등)을 그대로 찍게 모두 해금한다. CGFP_CAPTURE_LOCKED가 있으면 잠근 채로
    unlockCapture = !captureDir.empty() && !cutsceneCapture && GetEnvironmentVariableA("CGFP_CAPTURE_UNLOCK", nullptr, 0) > 0;
    if (!captureDir.empty() && !unlockCapture && GetEnvironmentVariableA("CGFP_CAPTURE_LOCKED", nullptr, 0) == 0) unlocks.fill(true);
    SyncOrderMenu();
    // 해금 카드 배지에 실제 모델을 그린다 (콜라 컵·감자 봉투·산호 상자·이쁜이 버거 기계)
    unlockMenu.drawIcon = [this](int index, const glm::vec4& rect, const glm::vec4& clip) {
        static constexpr MenuIcon kIcons[kMenuUnlockCount] = { MenuIcon::Cola, MenuIcon::Fries, MenuIcon::CoralFries,
                                                               MenuIcon::PrettyMaker };
        int width = 0, height = 0;
        if (InputManager::GetWindow()) glfwGetFramebufferSize(InputManager::GetWindow(), &width, &height);
        ShaderManager& shaders = ResourceManager::Get().Shaders();
        MenuIconView::Begin(shaders);
        menuIcons.Draw(shaders, kIcons[index], rect, clip, height, 20.0f, -30.0f);
        MenuIconView::End(width, height);
    };
}

// 영업 도중에 나가면(타이틀로, 게임 끄기) 그 순간의 시각·돈·물건·손님을 save/slot<번호>.state에 쓰고,
// 다음에 슬롯을 고르면 맵을 읽은 뒤 그대로 되살린다 (PlaySnapshot).
// 그날이 끝나 정산 화면이나 다른 날로 넘어갈 때와 오프닝 컷신 중에는 도중 상태가 없으니 지운다
void PlayScene::SaveProgress() {
    if (saveSlot <= 0 || !captureDir.empty()) return;
    if (!map && !dayEnded) return; // 맵을 읽기 전에 나갔다: 지난번 도중 상태를 그대로 둔다
    const bool openingCutscene = introActive && cutsceneKind == CutsceneKind::Opening;
    if (!dayEnded && !openingCutscene && PlaySnapshot::Save(*this, SaveManager::StatePath(saveSlot))) {
        saveData.inProgress = true;
        saveData.resumeClock = dayManager.GetClockText();
        saveData.resumeMoney = wallet.GetBalance();
        return;
    }
    SaveManager::DeleteState(saveSlot);
    saveData.inProgress = false;
    saveData.resumeClock.clear();
    saveData.resumeMoney = 0;
}

// 날짜와 "그날 영업을 시작할 때의" 잔액을 저장한다. 정산 뒤 게임오버로 다시 시작하면 이 상태에서 그날을 처음부터 한다
void PlayScene::SaveDayStart() {
    if (saveSlot <= 0) return;
    saveData.day = dayManager.day;
    // 해금에 쓴 돈은 바로 빠진 채로 저장한다 (도중에 나가 그날을 다시 해도 해금은 남는다)
    saveData.money = static_cast<int>(std::clamp<std::int64_t>(openingBalance - spentToday + bonusToday, 0, (std::numeric_limits<int>::max)()));
    saveData.colaUnlocked = unlocks[static_cast<int>(MenuUnlock::Cola)];
    saveData.friesUnlocked = unlocks[static_cast<int>(MenuUnlock::Fries)];
    saveData.coralFriesUnlocked = unlocks[static_cast<int>(MenuUnlock::CoralFries)];
    saveData.prettyBurgerUnlocked = unlocks[static_cast<int>(MenuUnlock::PrettyBurger)];
    SaveManager::Save(saveSlot, saveData);
}

void PlayScene::Exit() {
    SaveProgress(); // 영업 도중이면 지금 상태(시각·물건·손님)를 따로 저장한다
    SaveDayStart(); // 타이틀로 가거나 게임을 끌 때 저장한다
    SoundManager::StopAllLoops();
    SoundManager::SetBGMDucked(false);
    InputManager::SetCursorCaptured(false);
    player.SetCollisionWorld(nullptr);
    collisions.Clear();
    pickingWalls.clear();
    spatulaPickup = nullptr;
    swingDoors.fill(nullptr);
    interactions.Clear(player);
    servedTrays.clear();
    ingredientBoxMesh.reset();
    pendingIngredient.reset();
    pendingBundle.reset();
    pendingCupAccessory.reset();
    pendingTray = false;
    pendingCup = false;
    pendingFryBag = nullptr;
    pendingPlate = false;
    customerManager.customers.clear(); // 손님 메시(GL 버퍼)는 컨텍스트가 살아 있을 때 지운다
    squidward.Unload();
    squidwardLoaded = false;
    krabs.Unload();
    krabsLoaded = false;
    intro.Clear();
    introActive = false;
    introShownLine = nullptr;
    startBannerTime = -1.0f;
    wasShopOpen = false;
    ui.Release();
    orderBurgerView.Release();
    menuIcons.Release();
    sodaDispenser.reset();
    drinkShelf.reset();
    prepTable.reset();
    mapDoors.clear();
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
            const glm::vec2 tray = table.table - glm::normalize(toTable) * kServedTrayFromTable;
            seat.tablePoint = MapToWorld(glm::vec3(tray.x, kServedTrayY, tray.y));
            for (const glm::vec2& point : def.path)
                seat.approachPath.push_back(MapToWorld(glm::vec3(point.x, kFloorY, point.y)));
            for (const glm::vec2& point : MakeExitPath(def))
                seat.exitPath.push_back(MapToWorld(glm::vec3(point.x, kFloorY, point.y)));
            seats.push_back(std::move(seat));
        }
    }
    CheckCustomerPaths(layout, seats);
    customerManager.SetDay(dayManager.day); // 날이 갈수록 손님이 자주 온다
    customerManager.Setup(layout, std::move(seats), squidwardLoaded ? &squidward : nullptr, &orderManager);
    servedTrays.assign(customerManager.GetSeatCount(), nullptr);

    // 자리마다 앉은 손님을 조준하는 서빙 대상. 트레이(접시 + 주문한 버거)를 들고 좌클릭하면 건넨다
    for (int i = 0; i < customerManager.GetSeatCount(); ++i) {
        ServeTarget::Hooks hooks;
        hooks.waitingOrder = [this, i]() -> const Recipe* {
            const Customer* customer = customerManager.GetServableCustomer(i);
            return customer ? &customer->order->recipe : nullptr;
        };
        hooks.bounds = [this, i]() {
            const Customer* customer = customerManager.GetServableCustomer(i);
            if (!customer) return Collider();
            // 앉은 몸통: 발 위치부터 정수리까지, 가로는 T포즈 폭(팔 포함)의 일부만 쓴다
            const glm::vec3 feet = customer->transform.position;
            const float top = customer->GetHeadTop().y + 0.05f;
            const float half = glm::clamp(customer->GetWidth() * 0.25f, 0.15f, 0.3f);
            return Collider(glm::vec3(feet.x - half, feet.y, feet.z - half), glm::vec3(feet.x + half, top, feet.z + half));
        };
        hooks.serve = [this, i](ServeResult result, TrayPickup& tray) {
            Customer* customer = customerManager.GetServableCustomer(i);
            if (!customer) return false;
            // 버거 값 = 재료 값의 합 (패티가 가장 비싸다). 주문 순서 그대로 쌓았으면 팁을 더 받는다
            const int price = RecipePrice(customer->order->recipe);
            const std::int64_t earned = price + (result == ServeResult::Perfect ? TipFor(price) : 0);
            AddMoney(earned);
            moneyPopups.push_back({ earned, glfwGetTime() }); // 돈 칸 아래에 "+$금액"이 떠오른다
            customerManager.Serve(*customer);
            PutTrayOnTable(i, tray); // 받은 음식을 테이블에 놓고 먹는다
            return true;
        };
        // 트레이 위 이쁜이 색·콜라·튀김을 서빙 판정에 넘긴다
        hooks.trayExtras = TrayExtrasOf;
        // 맞으면 계산대 소리, 틀리면 삑 소리 (화면 문구는 띄우지 않는다)
        hooks.feedback = [](ServeResult result) {
            if (IsServed(result)) SoundManager::PlaySFX("register", 0.9f);
            else SoundManager::PlaySFX("wrong", 0.8f, 0.05f);
        };
        interactions.Add(std::make_unique<ServeTarget>(std::move(hooks), i));
    }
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

namespace {
// 여닫는 문 네 개. LoadMap(문 생성)과 CutDoorways·SetupCollisions(문 자리)에서 함께 쓴다
const DoorLayout* const kSwingDoors[] = { &kHallDoor, &kStorageDoor, &kOfficeDoor, &kOfficeFrontDoor }; // kMapDoorFiles 앞 네 개와 같은 순서
} // namespace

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
    LoadMapDoors();

    hatModel = std::make_unique<Model>();
    if (!hatModel->LoadObj(kHatPath)) {
        std::cerr << "[PlayScene] 모자 모델을 불러오지 못했습니다.\n";
        hatModel.reset();
    }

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
    servedTrays.clear();
    spatulaPickup = nullptr;
    swingDoors.fill(nullptr);
    if (spatula) {
        auto pickup = std::make_unique<SpatulaPickup>(std::move(spatula), spatulaMatrix);
        pickup->ReturnHereOnDiscard();
        pickup->saveKey = SaveKey::kSpatula;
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
        pickup->saveKey = SaveKey::kSauce + i;
        interactions.Add(std::move(pickup));
    }
    // 여닫는 문 네 개 (홀·창고·사장실·사장실 앞문). E로 열면 경첩을 축으로 돌아 문 자리가 뚫리고, 다시 누르면 닫힌다.
    // 문짝은 맵에서 떼어 낸 문 모델(mapDoors 앞 네 개)이고 맵 좌표 그대로라 맵 행렬에 회전만 더해 그린다
    for (size_t i = 0; i < std::size(kSwingDoors); ++i) {
        const DoorLayout& layout = *kSwingDoors[i];
        DoorSwing swing;
        swing.base = mapMatrix;
        swing.hinge = glm::vec3(layout.hinge.x, kFloorY, layout.hinge.y);
        swing.openDegrees = layout.openDegrees;
        swing.hasBackHinge = layout.backHinge != glm::vec2(0.0f);
        swing.backHinge = glm::vec3(layout.backHinge.x, kFloorY, layout.backHinge.y);
        auto door = std::make_unique<Door>(Collider(MapToWorld(layout.min), MapToWorld(layout.max)),
                                           i < mapDoors.size() ? mapDoors[i].get() : nullptr, swing,
                                           &collisions, doorGates[i]);
        door->saveKey = SaveKey::kDoor + static_cast<int>(i);
        swingDoors[i] = door.get();
        interactions.Add(std::move(door));
    }
    // (콜라 기계·음료 선반은 콜라를 해금하면 SetupColaStation이 놓는다)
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
    SetupPrepTable();
    SetupPlateStack();
    ApplyUnlocks(); // 해금한 메뉴의 튀김기·재료 상자·이쁜이 버거 기계
    // 그릴 본체와 조리 면의 위치는 집게리아 OBJ 원본 좌표를 사용한다.
    std::vector<glm::vec3> grillPositions;
    for (float x : kGrillX)
        for (float z : kGrillZ)
            grillPositions.push_back(MapToWorld(glm::vec3(x, kGrillY, z)));
    auto grill = std::make_unique<Grill>(Collider(MapToWorld(kGrillMin), MapToWorld(kGrillMax)), std::move(grillPositions));
    grill->saveKey = SaveKey::kGrill;
    interactions.Add(std::move(grill));
    // 그릴 왼쪽 조리대의 실제 메시 범위와 윗면 높이(OBJ 원본 좌표).
    auto worktop = std::make_unique<TrayPlacementSurface>(
        Collider(MapToWorld(kWorktopMin), MapToWorld(kWorktopMax)), MapToWorld(kWorktopCenter));
    worktop->saveKey = SaveKey::kWorktop;
    interactions.Add(std::move(worktop));
    squidward.Place(MapToWorld(kSquidwardFeetInObj), kSquidwardYaw);
    if (customersLoaded) SetupCustomers();
    // 새 게임이면 오프닝 컷신부터. 이어 하기와 플레이어 자세 캡처 모드에선 건너뛴다
    // 사장실 책상 뒤 집게사장. 영업이 끝나면 조준하고 E를 눌러 오늘 번 돈을 낸다
    interactions.Add(std::make_unique<PaydayTarget>(
        Collider(MapToWorld(glm::vec3(kKrabsSeatInObj.x - 3.0f, kKrabsSeatInObj.y, kKrabsSeatInObj.z - 2.6f)),
                 MapToWorld(glm::vec3(kKrabsSeatInObj.x + 3.0f, kKrabsSeatInObj.y + 9.0f, kKrabsSeatInObj.z + 2.4f))),
        PaydayTarget::Hooks{ [this]() { return shiftOver && krabsLoaded && !introActive; },
                             [this]() { SetupPayday(); } }));
    if ((captureDir.empty() && !saveData.introSeen) || cutsceneCapture) SetupIntro();
    else {
        SeatKrabs();
        if (captureDir.empty()) ShowBanner(true); // 컷신 없이 들어온 날도 "N일차 시작!"
    }

    std::cout << "[PlayScene] 맵 로드 " << (glfwGetTime() - start) << "초" << std::endl;
}

void PlayScene::LoadMapDoors() {
    // 맵에서 떼어 낸 문을 맵 좌표 그대로 읽는다. 막는 문은 바운드를 벽 충돌로 넣는다 (얇은 쪽은 두께를 채운다)
    constexpr float kMinThickness = 1.2f; // OBJ 단위
    mapDoors.clear();
    for (const MapDoorFile& file : kMapDoorFiles) {
        auto model = std::make_unique<Model>();
        if (!model->LoadObj(std::string(kMapDoorDir) + file.name)) {
            std::cerr << "[PlayScene] 문 모델을 불러오지 못했습니다: " << file.name << "\n";
            mapDoors.push_back(nullptr);
            continue;
        }
        if (file.blocks) {
            glm::vec3 min = model->GetBoundsMin(), max = model->GetBoundsMax();
            for (int axis : { 0, 2 }) {
                const float missing = kMinThickness - (max[axis] - min[axis]);
                if (missing > 0.0f) { min[axis] -= missing * 0.5f; max[axis] += missing * 0.5f; }
            }
            collisions.Add(Collider(MapToWorld(glm::vec3(min.x, kFloorY - 1.0f, min.z)),
                                    MapToWorld(glm::vec3(max.x, -109.0f, max.z))));
            const Collider volume(MapToWorld(glm::vec3(min.x, kFloorY, min.z)), MapToWorld(glm::vec3(max.x, max.y, max.z)));
            collisions.AddDropObstacle(volume);
            pickingWalls.push_back(volume);
        }
        mapDoors.push_back(std::move(model));
    }
}

namespace {
// 벽 직사각형에서 여닫는 문 자리를 잘라 낸다 (문 자리는 Door가 닫혀 있을 때만 막는다)
std::vector<CollisionRect> CutDoorways(const CollisionRect& wall) {
    std::vector<CollisionRect> pieces{ wall };
    for (const DoorLayout* door : kSwingDoors) {
        std::vector<CollisionRect> next;
        for (const CollisionRect& piece : pieces) {
            if (piece.maxX <= door->min.x || piece.minX >= door->max.x ||
                piece.maxZ <= door->min.z || piece.minZ >= door->max.z) {
                next.push_back(piece);
                continue;
            }
            CollisionRect before = piece, after = piece;
            if (piece.maxX - piece.minX >= piece.maxZ - piece.minZ) { // x로 긴 벽
                before.maxX = door->min.x;
                after.minX = door->max.x;
                if (before.maxX > before.minX) next.push_back(before);
                if (after.maxX > after.minX) next.push_back(after);
            } else {
                before.maxZ = door->min.z;
                after.minZ = door->max.z;
                if (before.maxZ > before.minZ) next.push_back(before);
                if (after.maxZ > after.minZ) next.push_back(after);
            }
        }
        pieces = std::move(next);
    }
    return pieces;
}
} // namespace

void PlayScene::SetupCollisions() {
    collisions.Clear();
    collisions.SetDropFloorHeight(MapToWorld(glm::vec3(0.0f, kDropFloorY, 0.0f)).y);
    pickingWalls.clear();
    const auto addRect = [&](float minX, float minZ, float maxX, float maxZ) {
        collisions.Add(Collider(MapToWorld(glm::vec3(minX, kFloorY - 1.0f, minZ)),
                                MapToWorld(glm::vec3(maxX, -109.0f, maxZ))));
    };
    for (size_t i = 0; i < std::size(kCollisionRects); ++i) {
        // 벽은 여닫는 문 자리를 잘라 낸 조각들로 넣는다
        const std::vector<CollisionRect> pieces = kCollisionRects[i].isWall ? CutDoorways(kCollisionRects[i])
                                                                            : std::vector<CollisionRect>{ kCollisionRects[i] };
        for (const CollisionRect& rect : pieces) {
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
    }
    for (const auto& officeRect : kOfficeCollisionRects) {
        for (const CollisionRect& rect : CutDoorways(officeRect)) {
            addRect(rect.minX, rect.minZ, rect.maxX, rect.maxZ);
            const Collider volume(MapToWorld(glm::vec3(rect.minX, kFloorY, rect.minZ)),
                                  MapToWorld(glm::vec3(rect.maxX, -109.0f, rect.maxZ)));
            collisions.AddDropObstacle(volume);
            pickingWalls.push_back(volume);
        }
    }
    // 사장실 책상(보물상자)과 집게사장이 앉은 의자
    for (const CollisionRect& rect : kOfficeDeskCollisionRects) {
        addRect(rect.minX, rect.minZ, rect.maxX, rect.maxZ);
        collisions.AddDropObstacle(Collider(MapToWorld(glm::vec3(rect.minX, kFloorY, rect.minZ)),
                                            MapToWorld(glm::vec3(rect.maxX, -121.4f, rect.maxZ))));
    }
    // 여닫는 문 자리: 처음엔 닫혀 있어서 막는다 (Door가 열고 닫는다)
    for (size_t i = 0; i < std::size(kSwingDoors); ++i) {
        const DoorLayout& door = *kSwingDoors[i];
        doorGates[i] = collisions.AddGate(Collider(MapToWorld(glm::vec3(door.min.x, kFloorY - 1.0f, door.min.z)),
                                                   MapToWorld(glm::vec3(door.max.x, -109.0f, door.max.z))));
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
    player.SetCollisionWorld(&collisions); // 튀김 재료 상자의 충돌은 해금할 때 더한다 (SetupFrySupplies)
}

void PlayScene::Update(float deltaTime) {
    if (cutsceneCapture || !snapshotTestDir.empty()) deltaTime = 1.0f / 30.0f; // 캡처는 컴퓨터 속도와 상관없이 같은 장면이 찍히게
    if (snapshotTestShot > 0) return; // 세이브 시험: 저장한(되살린) 순간 그대로 화면을 찍는다
    const double now = glfwGetTime();
    const double clockDelta = now - lastClockUpdate;
    lastClockUpdate = now; // 컷신 동안에도 갱신해 둬야 컷신이 끝난 뒤 시계가 한꺼번에 튀지 않는다
    if (introActive) {
        UpdateIntro(deltaTime);
        return;
    }

    // 디버그 모드 켜기·끄기: Ctrl + `
    const bool ctrlDown = InputManager::GetKey(GLFW_KEY_LEFT_CONTROL) || InputManager::GetKey(GLFW_KEY_RIGHT_CONTROL);
    if (map && ctrlDown && InputManager::GetKeyDown(GLFW_KEY_GRAVE_ACCENT)) {
        gDebugMode = !gDebugMode;
        SoundManager::PlaySFX(gDebugMode ? "pause_on" : "pause_off");
        std::cout << "[PlayScene] 디버그 모드 " << (gDebugMode ? "켬" : "끔") << std::endl;
    }
    // 디버그: ] 키를 누르면 $100을 받는다 (오늘 매출로도 쳐서 할당량 진행이 오른다). 해금 창이 떠 있어도 된다
    if (gDebugMode && map && !paused && InputManager::GetKeyDown(GLFW_KEY_RIGHT_BRACKET) && wallet.Add(100)) {
        bonusToday += 100;
        SoundManager::PlaySFX("coins", 0.8f, 0.05f);
    }
    // 디버그: 0 키를 누르면 시계가 자정(AM 12:00)으로 가서 정산 컷신이 강제로 시작된다
    if (gDebugMode && map && !paused && !unlockOpen && (InputManager::GetKeyDown(GLFW_KEY_0) || InputManager::GetKeyDown(GLFW_KEY_KP_0)))
        dayManager.SkipToMidnight();
    if (unlockOpen && unlockCapture && map) UpdateCapture(deltaTime); // 캡처 중엔 창을 띄운 채로 찍는다
    if (unlockOpen) { // 해금 창이 떠 있는 동안엔 영업 시간도 멈춘다
        if (InputManager::GetKeyDown(GLFW_KEY_P) || InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) {
            CloseUnlockMenu();
            return;
        }
        int width = 0, height = 0;
        if (InputManager::GetWindow()) glfwGetFramebufferSize(InputManager::GetWindow(), &width, &height);
        const UnlockMenu::Result result = unlockMenu.Update(deltaTime, width, height, wallet.GetBalance(), unlocks);
        if (result.bought >= 0) BuyUnlock(result.bought);
        if (result.close) {
            SoundManager::PlaySFX("click");
            CloseUnlockMenu();
        }
        return;
    }

    if (paused && pauseSettingsOpen) {
        int width = 0, height = 0;
        if (InputManager::GetWindow()) glfwGetFramebufferSize(InputManager::GetWindow(), &width, &height);
        if (settingsMenu.Update(width, height)) {
            pauseSettingsOpen = false;
            pauseMenu.Reset();
        }
        return;
    }
    if (InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) {
        if (paused) {
            paused = false;
            InputManager::SetCursorCaptured(cursorCapturedBeforePause);
            SoundManager::PlaySFX("pause_off");
            SoundManager::SetBGMDucked(false);
        } else {
            cursorCapturedBeforePause = InputManager::IsCursorCaptured();
            paused = true;
            SoundManager::PlaySFX("pause_on");
            SoundManager::SetBGMDucked(true);
            SoundManager::StopAllLoops(); // 멈춘 동안엔 불판 소리도 멈춘다
            pauseMenu.Reset();
            InputManager::SetCursorCaptured(false);
        }
        return;
    }
    if (paused) {
        int width = 0, height = 0;
        if (InputManager::GetWindow()) glfwGetFramebufferSize(InputManager::GetWindow(), &width, &height);
        const auto action = pauseMenu.Update(width, height);
        if (action != PauseMenu::Action::None) SoundManager::PlaySFX("click");
        if (action == PauseMenu::Action::Resume) {
            paused = false;
            InputManager::SetCursorCaptured(cursorCapturedBeforePause);
            SoundManager::SetBGMDucked(false);
        } else if (action == PauseMenu::Action::Settings) {
            pauseSettingsOpen = true;
            settingsMenu.Open();
        } else if (action == PauseMenu::Action::Title && sceneManager) {
            sceneManager->ChangeScene(std::make_unique<TitleScene>());
        } else if (action == PauseMenu::Action::Quit && sceneManager) {
            sceneManager->RequestQuit();
        }
        return;
    }
    // 디버그: ← / → 로 전날·다음 날로 넘어간다
    const int dayOffset = !gDebugMode ? 0 : static_cast<int>(InputManager::GetKeyDown(GLFW_KEY_RIGHT)) -
        static_cast<int>(InputManager::GetKeyDown(GLFW_KEY_LEFT));
    const int requestedDay = dayManager.day + dayOffset;
    if (sceneManager && dayOffset != 0 && requestedDay >= DayManager::kFirstDay && requestedDay <= DayManager::kLastDay) {
        dayEnded = true;
        sceneManager->ChangeScene(std::make_unique<PlayScene>(saveSlot, requestedDay, wallet));
        return;
    }
    if (!loadRequested) {
        loadRequested = true;
        return;
    }
    if (!loadAttempted) { // 실패해도 매 프레임 다시 읽지 않는다
        loadAttempted = true;
        LoadMap();
        // 영업 도중에 나간 슬롯: 시각·물건·손님을 나갈 때 그대로 되살린다 ("N일차 시작!" 글자는 띄우지 않는다)
        if (map && resumeFromSlot && saveSlot > 0 && captureDir.empty() && saveData.inProgress &&
            PlaySnapshot::Load(*this, SaveManager::StatePath(saveSlot))) {
            startBannerTime = -1.0f;
            wasShopOpen = dayManager.IsOpen();
        }
        if (map && snapshotTestLoad) { // 세이브 시험 되살리기 단계: 되살린 그대로 다시 저장하고 화면을 찍는다
            const bool loaded = PlaySnapshot::Load(*this, snapshotTestDir + "/a.state");
            const bool saved = PlaySnapshot::Save(*this, snapshotTestDir + "/b.state");
            std::cout << "[PlaySnapshot] 시험 되살리기 " << (loaded ? "완료" : "실패") << ", 다시 저장 " << (saved ? "완료" : "실패")
                      << std::endl;
            startBannerTime = -1.0f;
            snapshotTestShot = 1;
            return;
        }
        lastClockUpdate = glfwGetTime();
    } else if (map) {
        dayManager.Update(clockDelta);
        // 영업 시간이 끝났다: 바로 정산 화면으로 가지 않고, 사장실의 집게사장에게 돈을 내러 가야 한다
        if (dayManager.IsFinished() && !shiftOver && krabsLoaded) {
            shiftOver = true;
            TextTexture::Create(paydayHintText, "영업 끝! 사장실의 집게사장님께 보고를 하자", 32, true);
            SoundManager::PlaySFX("bell", 0.8f);
        } else if (shiftOver && dayManager.IsMidnight()) { // 자정까지 보고하지 않았다: 어디에 있든 정산 컷신으로 끌려간다
            if (auto* held = dynamic_cast<PickupObject*>(player.heldObject)) held->Drop(player);
            SetupPayday();
            return;
        } else if (dayManager.IsFinished() && !krabsLoaded && sceneManager) { // 집게사장 모델이 없으면 예전처럼 바로 정산
            dayEnded = true;
            sceneManager->ChangeScene(std::make_unique<EndingScene>(
                dayManager.day, TodaySales(), dayManager.quota, wallet, saveSlot));
            return;
        }
    }

    if (introActive) return; // 맵을 읽으면서 컷신이 시작됐다
    if (startBannerTime >= 0.0f) startBannerTime += deltaTime;
    if (dayManager.IsOpen() && !wasShopOpen && captureDir.empty()) { // 간판을 뒤집어 영업을 시작했다
        ShowBanner(false);
        SoundManager::PlaySFX("bell", 0.8f);
    }
    wasShopOpen = dayManager.IsOpen();
    if (!captureDir.empty()) UpdateCapture(deltaTime);
    if (map && captureDir.empty() && InputManager::GetKeyDown(GLFW_KEY_P)) {
        OpenUnlockMenu();
        return;
    }
    // 디버그: F 키로 앉아 있는 손님 모두에게 밥을 준다 (정식 서빙은 트레이를 들고 손님을 좌클릭)
    if (gDebugMode && InputManager::GetKeyDown(GLFW_KEY_F)) customerManager.StartEatingAll();
    player.Update(deltaTime);
    if (krabsLoaded) krabs.Update(deltaTime);
    interactions.Update(player, map && (InputManager::IsCursorCaptured() || captureInteract),
                        kInteractionDistance, pickingWalls);
    if (!interactions.Contains(spatulaPickup)) spatulaPickup = nullptr;
    // 지글 소리는 가장 가까운 불판 패티·튀기는 튀김기까지의 거리로 크기를 정한다
    float sizzleDistance = std::numeric_limits<float>::infinity();
    const auto hearSizzle = [&](const glm::vec3& source) {
        sizzleDistance = std::min(sizzleDistance, glm::distance(player.camera.position, source));
    };
    for (const auto& object : interactions.Objects()) {
        if (auto* pickup = dynamic_cast<PickupObject*>(object.get())) pickup->Update(deltaTime);
        else if (auto* fryer = dynamic_cast<Fryer*>(object.get())) {
            fryer->Update(deltaTime);
            if (fryer->IsFrying()) {
                const Collider bounds = fryer->GetWorldCollider();
                hearSizzle((bounds.min + bounds.max) * 0.5f);
            }
        }
        else if (auto* door = dynamic_cast<Door*>(object.get())) door->Update(deltaTime);
        if (auto* ingredient = dynamic_cast<IngredientPickup*>(object.get()); ingredient && ingredient->IsOnGrill())
            hearSizzle(glm::vec3(ingredient->GetMatrix()[3]));
    }
    // kSizzleNear 안에서는 그대로, kSizzleFar 밖에서는 들리지 않는다 (사이는 부드럽게 줄어든다)
    constexpr float kSizzleNear = 2.0f, kSizzleFar = 5.5f;
    const float sizzleFade = 1.0f - glm::smoothstep(kSizzleNear, kSizzleFar, sizzleDistance);
    SoundManager::SetLoop("sizzle_loop", sizzleFade > 0.0f, 0.45f * sizzleFade);
    if (pendingIngredient) {
        DispenseIngredient(*pendingIngredient);
        pendingIngredient.reset();
    }
    if (pendingBundle) {
        DispenseBundle(*pendingBundle);
        pendingBundle.reset();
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
        DispenseFryBag(pendingFryBag);
        pendingFryBag = nullptr;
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
    ClearLeftTrays();
    if (squidwardLoaded) squidward.Update(deltaTime);
    if (map && !snapshotTestDir.empty() && !snapshotTestLoad && PlaySnapshot::UpdateTest(*this, deltaTime)) {
        startBannerTime = -1.0f;
        snapshotTestShot = 1; // 저장한 순간을 이번 프레임에 찍는다
    }
}

void PlayScene::UpdateSnapshotTestShots(int width, int height) {
    // 1) 플레이어 시점 그대로, 2) 홀(손님 자리)을 보는 시점. 다 찍으면 끝낸다
    if (snapshotTestShot <= 0) return;
    const std::string phase = snapshotTestLoad ? "load" : "save";
    captureDir = snapshotTestDir;
    captureName = phase + (snapshotTestShot == 1 ? "_player" : "_hall");
    SaveCapture(width, height);
    captureDir.clear();
    if (snapshotTestShot == 1) {
        snapshotTestShot = 2;
        player.heldObject = nullptr; // 손에 든 물건이 홀 시점을 가리지 않게 (저장은 이미 끝났다)
        player.SetView(Player::View::FirstPerson);
        player.Spawn(MapToWorld(glm::vec3(-2576.7f, kFloorY, 2578.0f)), kSpawnYaw);
        player.camera.pitch = -12.0f;
        player.Teleport(player.transform.position);
    } else if (sceneManager) {
        sceneManager->RequestQuit();
    }
}

void PlayScene::SetupTrayStack() {
    auto tray = std::make_unique<Model>();
    if (!tray->LoadObj(kTrayPath)) {
        std::cerr << "[PlayScene] 트레이 모델을 불러오지 못했습니다.\n";
        return;
    }
    // 창고 문 오른쪽 탁자의 윗면 중앙, OBJ 원본 좌표 기준.
    const glm::mat4 base = glm::translate(glm::mat4(1.0f), MapToWorld(kTrayStackPosition));
    auto stack = std::make_unique<TrayStack>(std::move(tray), base, [this] { pendingTray = true; });
    stack->SetReturnFilter([](const PickupObject& item) { // 아무것도 안 올린 쟁반만 도로 넣는다
        const auto* tray = dynamic_cast<const TrayPickup*>(&item);
        return tray && !tray->GetCup() && !tray->GetFryBag() && !tray->GetPlate();
    });
    interactions.Add(std::move(stack));
}

void PlayScene::DispenseTray() {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(kTrayPath)) {
        std::cerr << "[PlayScene] 트레이 모델을 불러오지 못했습니다.\n";
        return;
    }
    auto tray = std::make_unique<TrayPickup>(std::move(model));
    SoundManager::PlaySFX("tray", 0.8f, 0.05f);
    tray->OnInteract(player);
    tray->UpdateHeld(player);
    interactions.Add(std::move(tray));
}

void PlayScene::PutTrayOnTable(int seatIndex, TrayPickup& tray) {
    const std::vector<Seat>& seats = customerManager.GetSeats();
    if (seatIndex < 0 || seatIndex >= static_cast<int>(seats.size())) return;
    const Seat& seat = seats[seatIndex];
    // 트레이 앞쪽(로컬 +Z, 들고 있을 때 플레이어 쪽)이 손님을 보게 돌려 테이블 윗면에 올린다
    const glm::vec3 min = tray.GetModel().GetBoundsMin();
    const glm::vec3 max = tray.GetModel().GetBoundsMax();
    const glm::mat4 matrix = glm::translate(glm::mat4(1.0f), seat.tablePoint + glm::vec3(0.0f, 0.002f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), glm::radians(seat.transform.rotation.y + 180.0f), glm::vec3(0, 1, 0)) *
        glm::translate(glm::mat4(1.0f), glm::vec3(-(min.x + max.x) * 0.5f, -min.y, -(min.z + max.z) * 0.5f));
    if (servedTrays[seatIndex] && servedTrays[seatIndex] != &tray) servedTrays[seatIndex]->Discard();
    tray.HandOver(matrix);
    servedTrays[seatIndex] = &tray;
}

void PlayScene::ClearLeftTrays() {
    const std::vector<Seat>& seats = customerManager.GetSeats();
    for (size_t i = 0; i < servedTrays.size() && i < seats.size(); ++i) {
        if (!servedTrays[i]) continue;
        const Customer* customer = seats[i].customer;
        if (customer && customer->state == CustomerState::Eating) continue;
        servedTrays[i]->Discard(); // 다 먹고 일어나면 트레이·접시·컵·봉지를 함께 치운다
        servedTrays[i] = nullptr;
    }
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
        auto stack = std::make_unique<TrayStack>(std::move(model), base,
            [this, type] { pendingCupAccessory = type; }, isLid ? 5 : 4,
            isLid ? 0.012f : 0.022f, isLid ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0));
        stack->SetReturnFilter([type](const PickupObject& item) {
            const auto* accessory = dynamic_cast<const CupAccessoryPickup*>(&item);
            return accessory && accessory->GetType() == type;
        });
        interactions.Add(std::move(stack));
    }
    // 빈 컵 더미는 뚜껑과 빨대 사이에 둔다
    auto cup = std::make_unique<Model>();
    if (cup->LoadObj(kCupPath)) {
        const glm::vec3 top(drinkShelfMatrix * glm::vec4(0.18f, 4.36f, -0.47f, 1.0f));
        auto stack = std::make_unique<CupStack>(std::move(cup), glm::translate(glm::mat4(1.0f), top),
            [this] { pendingCup = true; });
        stack->SetReturnFilter([](const PickupObject& item) { // 콜라를 따르지 않은 빈 컵만
            const auto* cup = dynamic_cast<const CupPickup*>(&item);
            return cup && !cup->HasCola();
        });
        interactions.Add(std::move(stack));
    } else {
        std::cerr << "[PlayScene] 컵 모델을 불러오지 못했습니다.\n";
    }
}

void PlayScene::SetupPrepTable() {
    auto table = std::make_unique<Model>();
    if (!table->LoadObj("obj/props/prep-table/prep-table.obj")) {
        std::cerr << "[PlayScene] 조리대 모델을 불러오지 못했습니다.\n";
        return;
    }
    prepTableMatrix = glm::translate(mapMatrix, kPrepTablePosition);
    const Collider bounds = Collider::FromLocalBounds(table->GetBoundsMin(), table->GetBoundsMax(), prepTableMatrix);
    collisions.Add(bounds);
    collisions.AddDropObstacle(bounds);
    collisions.AddSupport(bounds); // 재료·쟁반을 위에 올려 둘 수 있다
    prepTable = std::move(table);
}

void PlayScene::SetupCoralFryer() {
    const auto placement = [&](const glm::vec3& position) {
        const glm::mat4 base = glm::translate(glm::mat4(1.0f), MapToWorld(position));
        return glm::scale(base, glm::vec3(mapScale / kFryerPartAssetScale));
    };
    Fryer* previous = nullptr;
    int wellIndex = 0; // 세이브 키 (기름칸·뜰채 짝 번호)
    for (const auto& well : kFryerWells) {
        auto oil = std::make_unique<Model>();
        auto basket = std::make_unique<Model>();
        auto valve = std::make_unique<Model>();
        if (!oil->LoadObj("obj/props/coral-fryer/oil.obj") ||
            !basket->LoadObj(well.basketPath) || !valve->LoadObj(well.valvePath)) continue;

        auto fryer = std::make_unique<Fryer>(Collider(MapToWorld(well.min), MapToWorld(well.max)),
            std::move(oil), placement(well.oil), placement(well.basket));
        auto* station = fryer.get();
        if (previous) { previous->SetPartner(station); station->SetPartner(previous); }
        previous = station;
        fryer->saveKey = SaveKey::kFryer + wellIndex;
        interactions.Add(std::move(fryer));
        auto fryerBasket = std::make_unique<FryerBasket>(std::move(basket), *station);
        fryerBasket->saveKey = SaveKey::kFryerBasket + wellIndex;
        ++wellIndex;
        interactions.Add(std::move(fryerBasket));
        interactions.Add(std::make_unique<FryerValve>(std::move(valve), placement(well.valve), *station));
    }
}

void PlayScene::DispenseFryBag(const char* path) {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(path)) return;

    auto bag = std::make_unique<FryBag>(std::move(model), std::string_view(path) == kCoralBagPath);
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

void PlayScene::SetupFrySupplies(IngredientType type) {
    const bool coral = type == IngredientType::Coral;
    // 창고 문 옆 궤짝 위, 트레이 왼쪽에 감자튀김 봉투 더미를, 그 오른쪽에 산호 튀김 상자 더미를 둔다
    const auto addBagStack = [&](const char* path, const glm::vec3& position) {
        auto bags = std::make_unique<Model>();
        if (!bags->LoadObj(path)) return;
        const glm::mat4 base = glm::translate(glm::mat4(1.0f), MapToWorld(position));
        auto stack = std::make_unique<TrayStack>(std::move(bags), base, [this, path] { pendingFryBag = path; }, 4, 0.019f);
        stack->SetReturnFilter([](const PickupObject& item) { // 빈 봉투만
            const auto* bag = dynamic_cast<const FryBag*>(&item);
            return bag && bag->CanFill();
        });
        interactions.Add(std::move(stack));
    };
    if (coral) addBagStack(kCoralBagPath, kCoralBagStackPosition);
    else addBagStack(kFryBagPath, kFryBagStackPosition);

    // 튀김 재료 상자: 창고에 산호와 감자 상자를 둔다
    const glm::vec3 boxPosition = coral ? kCoralBoxPosition : kPotatoBoxPosition;
    interactions.Add(std::make_unique<IngredientBox>(type, MapToWorld(boxPosition) + glm::vec3(0, 0.25f, 0),
        ingredientBoxMesh.get(),
        ResourceManager::Get().GetTexture(coral ? "obj/props/coral-fryer/coral-box.png" : "obj/props/coral-fryer/fries-box.png"),
        [this](IngredientType selected) { pendingBundle = selected; }, 1.0f));
    AddCrateCollision(boxPosition);
}

void PlayScene::AddCrateCollision(const glm::vec3& objPosition) {
    const glm::vec3 center = MapToWorld(objPosition);
    const Collider box(center + glm::vec3(-0.26f, -0.01f, -0.26f), center + glm::vec3(0.26f, 0.50f, 0.26f));
    collisions.Add(box);
    collisions.AddDropObstacle(box);
    collisions.AddSupport(box);
}

void PlayScene::SetupColaStation() {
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
        if (cola->LoadObj(kColaSurfacePath)) {
            // 왼쪽 빨간 버튼부터 아래 받침대 사이의 컵을 대는 부분.
            const Collider nozzle = Collider::FromLocalBounds(glm::vec3(-2.10f, 4.58f, 0.38f),
                glm::vec3(-0.90f, 6.90f, 1.52f), sodaDispenserMatrix);
            interactions.Add(std::make_unique<SodaNozzle>(nozzle, std::move(cola)));
        }
    }
    SetupDrinkShelf();
}

void PlayScene::SetupPrettyBurgerMaker() {
    auto prettyBurgerModel = std::make_unique<Model>();
    if (!prettyBurgerModel->LoadObj("obj/props/pretty-burger-maker/pretty-burger-maker.obj")) return;
    auto maker = std::make_unique<PrettyBurgerMaker>(
        std::move(prettyBurgerModel), glm::translate(mapMatrix, kPrettyBurgerMakerPosition));
    collisions.Add(maker->GetWorldCollider());
    collisions.AddDropObstacle(maker->GetWorldCollider());
    interactions.Add(std::move(maker));
}

void PlayScene::ApplyUnlocks() {
    if (!map) return;
    const auto place = [&](MenuUnlock item) {
        const int index = static_cast<int>(item);
        if (!unlocks[index] || unlocksPlaced[index]) return false;
        unlocksPlaced[index] = true;
        return true;
    };
    // 튀김기(기름칸·뜰채·밸브)는 해금 전에도 원래 모습 그대로 둔다. 튀길 재료 상자·봉투만 해금으로 생긴다
    if (!fryerPlaced) {
        fryerPlaced = true;
        SetupCoralFryer();
    }
    if (place(MenuUnlock::Cola)) SetupColaStation();
    if (place(MenuUnlock::Fries)) SetupFrySupplies(IngredientType::Potato);
    if (place(MenuUnlock::CoralFries)) SetupFrySupplies(IngredientType::Coral);
    if (place(MenuUnlock::PrettyBurger)) SetupPrettyBurgerMaker();
}

void PlayScene::SyncOrderMenu() {
    orderManager.menu.cola = unlocks[static_cast<int>(MenuUnlock::Cola)];
    orderManager.menu.fries = unlocks[static_cast<int>(MenuUnlock::Fries)];
    orderManager.menu.coralFries = unlocks[static_cast<int>(MenuUnlock::CoralFries)];
    orderManager.menu.prettyBurger = unlocks[static_cast<int>(MenuUnlock::PrettyBurger)];
}

void PlayScene::OpenUnlockMenu() {
    unlockOpen = true;
    cursorCapturedBeforeUnlock = InputManager::IsCursorCaptured();
    InputManager::SetCursorCaptured(false);
    unlockMenu.Reset();
    SoundManager::PlaySFX("pause_on");
    SoundManager::StopAllLoops(); // 창이 떠 있는 동안엔 불판 소리도 멈춘다
}

void PlayScene::CloseUnlockMenu() {
    unlockOpen = false;
    InputManager::SetCursorCaptured(cursorCapturedBeforeUnlock);
    SoundManager::PlaySFX("pause_off");
}

void PlayScene::BuyUnlock(int index) {
    if (index < 0 || index >= kMenuUnlockCount || unlocks[index]) return;
    const int price = kMenuUnlocks[index].price;
    if (!wallet.Spend(price)) {
        SoundManager::PlaySFX("wrong");
        return;
    }
    spentToday += price;
    unlocks[index] = true;
    ApplyUnlocks();
    SyncOrderMenu(); // 다음 손님부터 새 메뉴를 시킨다
    SaveDayStart();
    SoundManager::PlaySFX("unlock", 0.9f);
    SoundManager::PlaySFX("coins", 0.8f);
}

void PlayScene::DispenseCup() {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(kCupPath)) {
        std::cerr << "[PlayScene] 컵 모델을 불러오지 못했습니다.\n";
        return;
    }
    auto cup = std::make_unique<CupPickup>(std::move(model));
    SoundManager::PlaySFX("cup", 0.8f, 0.05f);
    cup->OnInteract(player);
    cup->UpdateHeld(player);
    interactions.Add(std::move(cup));
}

void PlayScene::SetupPlateStack() {
    auto plate = std::make_unique<Model>();
    if (!plate->LoadObj(kPlatePath)) return;

    const glm::mat4 base = glm::translate(glm::mat4(1.0f),
        MapToWorld(kPlateStackPosition) - glm::vec3(0.0f, plate->GetBoundsMin().y, 0.0f));
    auto stack = std::make_unique<TrayStack>(std::move(plate), base, [this] { pendingPlate = true; }, 4, 0.024f);
    stack->SetReturnFilter([](const PickupObject& item) { // 아무것도 안 올린 접시만
        const auto* plate = dynamic_cast<const PlatePickup*>(&item);
        return plate && !plate->IsBunBase() && plate->GetBurgerData().IsEmpty();
    });
    interactions.Add(std::move(stack));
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
            [this](IngredientType selected) { pendingBundle = selected; }));
    }
}

void PlayScene::DispenseIngredient(IngredientType type) {
    // 빈 뒤집개로 묶음을 떴으면 꺼낸 패티를 손 대신 뒤집개 위에 얹는다
    auto* spatula = dynamic_cast<SpatulaPickup*>(player.heldObject);
    if (spatula && !spatula->GetPatty() && type == IngredientType::Patty) {
        auto model = std::make_unique<Model>();
        if (!model->LoadObj(IngredientModelPath(type))) {
            std::cerr << "[PlayScene] 재료 모델을 불러오지 못했습니다.\n";
            return;
        }
        auto patty = spatula->CreateRawPatty(std::move(model));
        if (patty) interactions.Add(std::move(patty));
        return;
    }
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(IngredientModelPath(type))) {
        std::cerr << "[PlayScene] 재료 모델을 불러오지 못했습니다.\n";
        return;
    }
    std::unique_ptr<PickupObject> ingredient;
    if (type == IngredientType::Coral || type == IngredientType::Potato)
        ingredient = std::make_unique<CoralPickup>(std::move(model), type);
    // 아랫번은 접시 없이도 그 위에 재료를 쌓을 수 있는 받침이 된다.
    else if (type == IngredientType::Bottom_Bun) ingredient = PlatePickup::MakeBottomBun(std::move(model));
    else ingredient = std::make_unique<IngredientPickup>(type, std::move(model));
    SoundManager::PlaySFX("pickup", 0.7f, 0.08f);
    ingredient->OnInteract(player);
    ingredient->UpdateHeld(player);
    interactions.Add(std::move(ingredient));
}

void PlayScene::DispenseBundle(IngredientType type) {
    if (player.heldObject) return;
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(IngredientModelPath(type))) {
        std::cerr << "[PlayScene] 재료 모델을 불러오지 못했습니다.\n";
        return;
    }
    // 우클릭으로 하나 꺼내면 낱개 재료를 손에 쥐여 준다 (다음 프레임에 DispenseIngredient).
    auto bundle = std::make_unique<IngredientBundle>(type, std::move(model),
        [this](IngredientType selected) { pendingIngredient = selected; });
    SoundManager::PlaySFX("pickup", 0.7f, 0.08f);
    bundle->OnInteract(player);
    bundle->UpdateHeld(player);
    interactions.Add(std::move(bundle));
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
            if (pauseSettingsOpen) settingsMenu.Draw(ui, width, height);
        }
        return;
    }

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(glfwGetCurrentContext(), &width, &height);
    if (width <= 0 || height <= 0) return;

    const Camera& camera = introActive ? introCamera : player.camera;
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
    if (krabsLoaded) krabs.Render(shaders);

    useShader("map");
    player.Render(shaders); // glTF 모델을 쓰면 아무것도 안 그린다
    if (squidwardLoaded) squidward.RenderProps(shaders); // 손에 든 영수증
    // 표지판을 먼저 그리고 맵의 반투명 현관 옆 유리창를 그 위로 합성한다.
    for (const auto& object : interactions.Objects()) {
        if (const auto* sign = dynamic_cast<ShopSign*>(object.get()))
            sign->GetModel().Draw(shaders, sign->GetMatrix(), camera.position);
    }
    map->Draw(shaders, mapMatrix, camera.position);
    for (size_t i = 0; i < mapDoors.size(); ++i) {
        if (!mapDoors[i]) continue;
        const Door* swing = i < swingDoors.size() ? swingDoors[i] : nullptr; // 여닫는 문은 돌아간 만큼 그린다
        mapDoors[i]->Draw(shaders, swing ? swing->GetMatrix() : mapMatrix, camera.position);
    }
    if (sodaDispenser) sodaDispenser->Draw(shaders, sodaDispenserMatrix, camera.position);
    if (drinkShelf) drinkShelf->Draw(shaders, drinkShelfMatrix, camera.position);
    if (prepTable) prepTable->Draw(shaders, prepTableMatrix, camera.position);
    const bool holdingSpatula = spatulaPickup && player.heldObject == spatulaPickup;
    const Model* spatula = spatulaPickup ? &spatulaPickup->GetModel() : nullptr;
    const glm::mat4 spatulaMatrix = spatulaPickup ? spatulaPickup->GetMatrix() : glm::mat4(1.0f);
    InteractableObject* focusedObject = interactions.Focused();
    // 컷신 동안 스폰지밥은 뒤집개를 오른손에 쥐고 있다 (걸이에 걸린 것 대신 손에 그린다)
    glm::mat4 gripMatrix(1.0f);
    const bool spatulaInHand = introActive && cutsceneKind == CutsceneKind::Opening && spatula && player.visible &&
                               player.GetRightHandGrip(kSpatulaModelLength, gripMatrix);
    if (spatulaInHand) spatula->Draw(shaders, gripMatrix, camera.position);
    else if (spatula && !holdingSpatula) spatula->Draw(shaders, spatulaMatrix, camera.position);
    // 집게리아 모자는 늘 머리에 쓰고 있다. 1인칭에서는 챙이 화면을 가리므로 그리지 않는다
    glm::mat4 hatMatrix(1.0f);
    if (hatModel && player.visible && (introActive || !player.IsFirstPerson()) &&
        player.GetHatMatrix(kHatModelHeight, hatMatrix))
        hatModel->Draw(shaders, hatMatrix, camera.position);
    if (hatModel && squidwardLoaded && squidward.GetHatMatrix(kHatModelHeight, hatMatrix))
        hatModel->Draw(shaders, hatMatrix, camera.position);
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
            plate->DrawModel(shaders, plateMatrix, camera.position, opacity);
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

    // 주문을 마친 손님 머리 위의 주문 표시 (빌보드 카드 + 재료 모델로 쌓은 버거)
    useShader("map");
    customerManager.RenderOrderMarkers(shaders, view, orderBurgerView, ServeHighlightOrder(), ServeHighlightPulse());
    shaders.SetVec3("uLightDirection", glm::normalize(kLightDirection)); // 주문 버거가 바꾼 빛을 가게 조명으로 되돌린다
    DrawGrillTimers(shaders, view);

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
    const auto* focusedBundle = dynamic_cast<IngredientBundle*>(focusedObject);
    const bool outlineNozzle = focusedNozzle && sodaDispenser && focusedNozzle->CanFocus(player);
    const Mesh* outlineMesh = focusedBox ? focusedBox->mesh : nullptr;
    const Model* outlineModel = focusedDoor ? focusedDoor->GetModel() :
        focusedFryer ? map.get() :
        focusedValve ? &focusedValve->GetModel() :
        focusedMaker ? &focusedMaker->GetModel() :
        focusedPickup ? &focusedPickup->GetModel() :
        (focusedStack ? &focusedStack->GetModel() : (focusedBin ? &focusedBin->GetModel() :
            (focusedSign ? &focusedSign->GetModel() : (outlineNozzle ? sodaDispenser.get() : nullptr))));
    if (outlineMesh || outlineModel) {
        shaders.Use("outline");
        shaders.SetMat4("uProjection", projection);
        shaders.SetMat4("uView", view);
        const glm::mat4 outlinedMatrix = focusedDoor ? focusedDoor->GetMatrix() :
            focusedValve ? focusedValve->GetMatrix() :
            focusedMaker ? focusedMaker->GetMatrix() :
            focusedPickup ? focusedPickup->GetMatrix() :
            (focusedStack ? focusedStack->GetMatrix() : (focusedBin ? focusedBin->GetMatrix() :
                (focusedSign ? focusedSign->GetMatrix() : (focusedBox ? focusedBox->transform.GetMatrix() :
                    (outlineNozzle ? sodaDispenserMatrix : mapMatrix)))));

        const auto drawOutlineGeometry = [&](const glm::mat4& matrix) {
            shaders.SetMat4("uModel", matrix);
            if (focusedStack) focusedStack->DrawGeometry(shaders, matrix);
            else if (focusedBundle) focusedBundle->DrawGeometry(shaders, matrix);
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
        if (outlineNozzle || focusedFryer || focusedBundle) {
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

    // 트레이를 들고 기다리는 손님을 조준하면 물건처럼 흰 외곽선을 두른다
    if (const auto* serveTarget = dynamic_cast<ServeTarget*>(focusedObject); serveTarget && serveTarget->CanFocus(player)) {
        shaders.Use("skinned_outline");
        shaders.SetMat4("uProjection", projection);
        shaders.SetMat4("uView", view);
        customerManager.RenderOutline(shaders, serveTarget->GetSeat());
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

    if (introActive) {
        DrawIntroOverlay(width, height);
    } else {
        DrawOrderTickets(width, height);
        DrawShiftHud(width, height);
        if (player.IsFirstPerson()) DrawCrosshair(width, height);
        DrawStartBanner(width, height);
        DrawPaydayHint(width, height);
        DrawDebugBadge(width, height);
    }
    if (unlockOpen) unlockMenu.Draw(ui, width, height, wallet.GetBalance(), unlocks);
    if (paused) pauseMenu.Draw(ui, width, height);
    if (paused && pauseSettingsOpen) settingsMenu.Draw(ui, width, height);
    if (captureSaveThisFrame) SaveCapture(width, height);
    UpdateSnapshotTestShots(width, height);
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
    if (cutsceneCapture) { // 컷신이 끝난 뒤 게임 화면(1일차 시작 글자)까지 찍고 끝낸다
        cutsceneCaptureClock += deltaTime;
        if (cutsceneCaptureClock >= 0.6f) {
            captureName = "cutscene_end";
            captureSaveThisFrame = true;
        }
        return;
    }
    if (krabsCapture) {
        // 책상 앞에서 앉은 집게사장을 본다: 앉아 있을 때 → 돈 세는 중 두 장. 돈 세기 시작·끝 시각을 적어 간격(7~10초)을 확인한다
        if (krabsCaptureClock == 0.0f) {
            player.SetView(Player::View::FirstPerson);
            player.Spawn(MapToWorld(glm::vec3(-2546.5f, kFloorY, 2615.2f)), 90.0f);
            player.camera.pitch = -4.0f;
        }
        krabsCaptureClock += deltaTime;
        const bool counting = krabs.IsCountingMoney();
        if (counting != krabsCaptureCounting) {
            krabsCaptureCounting = counting;
            if (counting) {
                krabsCaptureCountStart = krabsCaptureClock;
                ++krabsCaptureCounts;
            }
            std::cout << "[PlayScene] 집게사장 돈 세기 " << (counting ? "시작" : "끝") << ": " << krabsCaptureClock << "초" << std::endl;
        }
        const float countTime = krabsCaptureClock - krabsCaptureCountStart;
        if (captureShot == 0 && krabsCaptureClock >= 1.0f) {
            captureName = "krabs_sit";
            captureSaveThisFrame = true;
        } else if (captureShot == 1 && counting && countTime >= 0.6f) {
            captureName = "krabs_count_a";
            captureSaveThisFrame = true;
        } else if (captureShot == 2 && counting && countTime >= 0.75f) {
            captureName = "krabs_count_b";
            captureSaveThisFrame = true;
        } else if (captureShot == 3 && !counting) {
            // 비스듬히 옆에서 앉은 모습 (위팔이 몸통을 파고들지 않는지 본다)
            if (captureName != "krabs_side_pose") {
                player.Spawn(MapToWorld(glm::vec3(-2544.8f, kFloorY, 2616.5f)), 102.0f);
                player.camera.pitch = -12.0f;
                captureName = "krabs_side_pose"; // 자리를 옮긴 다음 프레임에 찍는다
            } else {
                captureName = "krabs_side";
                captureSaveThisFrame = true;
            }
        } else if (captureShot >= 4 && krabsCaptureCounts >= 3 && !counting) {
            if (sceneManager) sceneManager->RequestQuit();
        }
        return;
    }
    if (paydayCapture) {
        // 영업 중 사장실의 집게사장 → 영업 끝 안내와 E 표시 → 정산 컷신 (대사 끝마다 찍는다, EndPayday가 끝낸다)
        struct PaydayShot { glm::vec2 feet; float yaw; float pitch; const char* name; };
        static const PaydayShot kShots[] = {
            { { -2552.0f, 2609.0f }, 71.7f, -6.0f, "payday_office" },
            { { -2546.5f, 2615.2f }, 90.0f, -4.0f, "payday_prompt" },
        };
        if (captureShot >= std::size(kShots)) {
            if (!introActive) SetupPayday();
            return;
        }
        const PaydayShot& shot = kShots[captureShot];
        if (captureTimer == 0.0f) {
            player.SetView(Player::View::FirstPerson);
            player.Spawn(MapToWorld(glm::vec3(shot.feet.x, kFloorY, shot.feet.y)), shot.yaw);
            player.camera.pitch = shot.pitch;
            if (captureShot == 1) { // 표지판을 뒤집어 영업을 시작했다가 다시 뒤집어 일찍 마감한 것과 같다
                dayManager.Open();
                dayManager.Close();
                captureInteract = true;
            }
        }
        captureTimer += deltaTime;
        if (captureTimer >= 1.0f) {
            captureSaveThisFrame = true;
            captureName = shot.name;
            if (captureShot == 1) // 캡처 모드는 마우스를 잡지 않아 E 아이콘이 안 그려지므로 조준 대상을 적는다
                std::cout << "[PlayScene] 정산 안내: 집게사장 조준 "
                          << (dynamic_cast<PaydayTarget*>(interactions.Focused()) ? "됨" : "안 됨") << std::endl;
        }
        return;
    }
    if (unlockCapture) {
        // 잠긴 주방 → 해금 창 ($250) → 옆으로 미는 중 → 콜라·감자 튀김·이쁜이 버거를 산 창 → 산 뒤 주방
        struct UnlockShot { glm::vec2 feet; float yaw; float pitch; const char* name; int step; float wait = 0.8f; };
        static const UnlockShot kShots[] = {
            { { -2570.5f, 2609.2f }, 270.0f, -28.0f, "unlock_kitchen_locked", 0 },
            { { -2578.0f, 2639.0f }, 340.0f, -15.0f, "unlock_storage_locked", 0 },
            { { -2586.0f, 2615.5f }, 180.0f, -10.0f, "unlock_drinks_locked", 0 },
            { { -2570.5f, 2609.2f }, 270.0f, -28.0f, "unlock_menu", 1 },
            { { -2570.5f, 2609.2f }, 270.0f, -28.0f, "unlock_menu_sliding", 2, 0.07f },
            { { -2570.5f, 2609.2f }, 270.0f, -28.0f, "unlock_menu_bought", 3 },
            { { -2570.5f, 2609.2f }, 270.0f, -28.0f, "unlock_kitchen_open", 4 },
            { { -2578.0f, 2639.0f }, 340.0f, -15.0f, "unlock_storage_open", 4 },
            { { -2586.0f, 2615.5f }, 180.0f, -10.0f, "unlock_drinks_open", 4 },
        };
        if (captureShot >= std::size(kShots)) {
            if (sceneManager) sceneManager->RequestQuit();
            return;
        }
        const UnlockShot& shot = kShots[captureShot];
        if (captureTimer == 0.0f) {
            player.SetView(Player::View::FirstPerson);
            player.Spawn(MapToWorld(glm::vec3(shot.feet.x, kFloorY, shot.feet.y)), shot.yaw);
            player.camera.pitch = shot.pitch;
            if (shot.step == 1 && !unlockOpen) {
                wallet.Add(250);
                OpenUnlockMenu();
            } else if (shot.step == 2) {
                unlockMenu.ScrollTo(1.0f, false); // 오른쪽 카드가 밀려 들어오는 중간을 찍는다
            } else if (shot.step == 3) {
                BuyUnlock(static_cast<int>(MenuUnlock::Cola));
                BuyUnlock(static_cast<int>(MenuUnlock::Fries));
                BuyUnlock(static_cast<int>(MenuUnlock::PrettyBurger));
                unlockMenu.ScrollTo(1.0f, true); // 맨 오른쪽 (남은 돈이 모자란 산호 튀김이 보인다)
            } else if (shot.step == 4 && unlockOpen) {
                CloseUnlockMenu();
            }
        }
        captureTimer += deltaTime;
        if (captureTimer >= shot.wait) {
            captureSaveThisFrame = true;
            captureName = shot.name;
        }
        return;
    }
    if (kitchenCapture) {
        struct KitchenShot { glm::vec2 feet; float yaw; const char* name; bool doorsOpen = false; float pitch = 0.0f;
                             glm::vec2 pushFrom{ 0.0f }; }; // pushFrom: 이 자리에서 E를 누른 것처럼 사장실 앞문을 연 뒤 feet로 옮긴다
        static const KitchenShot kShots[] = {
            { { -2590.0f, 2613.0f }, 0.0f, "kitchen_to_office" },   // 사장실 문 쪽을 본다 (+x)
            { { -2572.0f, 2605.8f }, 90.0f, "kitchen_to_storage" }, // 그릴 앞에서 창고 문 쪽
            { { -2560.5f, 2610.0f }, 140.0f, "kitchen_corner" },    // 사장실 문 옆에서 대각선으로
            { { -2590.0f, 2613.0f }, 0.0f, "kitchen_doors_open", true },   // 문을 모두 연 채로 (문짝·창문·문틀 확인)
            { { -2560.5f, 2610.0f }, 140.0f, "kitchen_corner_open", true },
            { { -2590.0f, 2609.0f }, 270.0f, "hall_door" },          // 주방에서 홀 문을 정면으로
            { { -2590.0f, 2609.0f }, 270.0f, "hall_door_open", true },
            { { -2578.0f, 2639.0f }, 250.0f, "storage_door_inside" },  // 창고 안에서 창고 문과 문틀을 비스듬히
            { { -2578.0f, 2639.0f }, 250.0f, "storage_door_inside_open", true },
            { { -2546.6f, 2591.0f }, 90.0f, "office_front_door" },        // 홀에서 사장실 앞문을 정면으로
            { { -2546.6f, 2591.0f }, 90.0f, "office_front_door_open", true },
            { { -2546.6f, 2610.0f }, 270.0f, "office_front_door_inside", false, 8.0f }, // 사장실 안에서 닫힌 앞문 (창문·튜브)
            { { -2546.6f, 2611.0f }, 270.0f, "office_front_door_inside_open", true }, // 사장실 안에서 열린 앞문 너머 홀
            { { -2608.5f, 2594.0f }, 90.0f, "bathroom_door", false, 8.0f }, // 홀에서 화장실 문 (맵에 붙은 창문 텍스처)
            // 홀에서 정면으로 본 앞문: 사장실 안에서 밀어 홀 쪽으로 연 것 / 홀에서 밀어 사장실 쪽으로 연 것
            { { -2546.6f, 2592.5f }, 90.0f, "office_front_to_hall", false, -8.0f, { -2546.6f, 2606.0f } },
            { { -2546.6f, 2592.5f }, 90.0f, "office_front_to_office", false, -8.0f, { -2546.6f, 2595.0f } },
            // 사장실 안에서 비스듬히 (사장실 쪽으로 연 문짝과 튜브, 홀 쪽으로 연 문짝)
            { { -2541.0f, 2612.0f }, 235.0f, "office_front_to_office_inside", false, -8.0f, { -2546.6f, 2595.0f } },
            { { -2541.0f, 2612.0f }, 235.0f, "office_front_to_hall_inside", false, -8.0f, { -2546.6f, 2606.0f } },
            { { -2570.5f, 2609.2f }, 270.0f, "fryer", false, -38.0f }, // 튀김기 앞에서 내려다보며 바구니·기름을 본다
            { { -2570.5f, 2609.2f }, 270.0f, "fryer_loaded", false, -38.0f }, // 바구니에 산호·감자를 넣은 채로
        };
        if (captureShot >= std::size(kShots)) {
            if (sceneManager) sceneManager->RequestQuit();
            return;
        }
        const KitchenShot& shot = kShots[captureShot];
        if (captureTimer == 0.0f) {
            player.SetView(Player::View::FirstPerson);
            player.Spawn(MapToWorld(glm::vec3(shot.feet.x, kFloorY, shot.feet.y)), shot.yaw);
            player.camera.pitch = shot.pitch;
            for (Door* door : swingDoors) if (door) door->SetOpen(shot.doorsOpen);
            if (shot.pushFrom != glm::vec2(0.0f) && swingDoors[3]) {
                // 문이 다 닫힌 뒤에 미는 쪽을 정해야 하므로 바로 닫고 연다
                swingDoors[3]->SetOpen(false);
                swingDoors[3]->Update(Door::kSwingSeconds);
                player.Spawn(MapToWorld(glm::vec3(shot.pushFrom.x, kFloorY, shot.pushFrom.y)), shot.yaw);
                swingDoors[3]->OnInteract(player);
                player.Spawn(MapToWorld(glm::vec3(shot.feet.x, kFloorY, shot.feet.y)), shot.yaw);
                player.camera.pitch = shot.pitch;
            }
            if (std::string_view(shot.name) == "fryer_loaded") { // 왼쪽 바구니엔 산호, 오른쪽엔 감자
                int index = 0;
                for (const auto& object : interactions.Objects()) {
                    auto* fryer = dynamic_cast<Fryer*>(object.get());
                    if (!fryer || !fryer->GetBasket()) continue;
                    const IngredientType type = index++ == 0 ? IngredientType::Coral : IngredientType::Potato;
                    auto model = std::make_shared<Model>();
                    if (!model->LoadObj(IngredientModelPath(type))) continue;
                    const_cast<FryerBasket*>(fryer->GetBasket())->LoadCoral(model, type);
                }
            }
        }
        captureTimer += deltaTime;
        if (captureTimer >= 0.8f) {
            captureSaveThisFrame = true;
            captureName = shot.name;
        }
        return;
    }
    if (eatingCapture) {
        UpdateEatingCapture(deltaTime);
        return;
    }
    if (ordersCapture) {
        // 홀 가운데에서 손님이 주문하고 자리에 앉기를 기다리며 몇 장 찍는다 (주문표·머리 위 주문 버거 확인용)
        struct OrderShot { float time; float yawOffset; const char* name; float pitch = 0.0f; };
        static const OrderShot kShots[] = {
            { 25.0f, 180.0f, "orders_a", 14.0f }, // 머리 위 주문 버거가 보이게 올려 본다
            { 40.0f, 180.0f, "orders_b" },
            { 55.0f, 0.0f, "orders_c" }, { 70.0f, 180.0f, "orders_d" },
            { 80.0f, 0.0f, "orders_serve" }, // 트레이를 들고 기다리는 손님을 조준 (흰 외곽선 확인용)
        };
        if (captureShot >= std::size(kShots)) {
            if (sceneManager) sceneManager->RequestQuit();
            return;
        }
        if (captureShot == 0 && captureTimer == 0.0f) {
            player.SetView(Player::View::FirstPerson);
            dayManager.Open(); // 간판을 뒤집지 않아도 바로 손님을 받는다
            if (GetEnvironmentVariableA("CGFP_CAPTURE_FINE", nullptr, 0) > 0) wallet.Add(50); // 벌금 점검: 뗄 돈을 넣어 둔다
        }
        captureTimer += deltaTime;
        // 벌금 점검(CGFP_CAPTURE_FINE): 20초쯤 앉아 기다리는 손님의 제한 시간을 다 쓴 것으로 만들어 화나서 나가게 하고,
        // 빨간 "-$금액"이 뜬 화면을 찍고 끝낸다
        if (GetEnvironmentVariableA("CGFP_CAPTURE_FINE", nullptr, 0) > 0) {
            if (captureTimer >= 20.0f && captureName != "orders_fine") {
                for (const auto& customer : customerManager.customers)
                    if (customer->state == CustomerState::Waiting && customer->order) customer->order->waitTime = customer->order->timeLimit;
                const bool fined = std::any_of(moneyPopups.begin(), moneyPopups.end(), [](const MoneyPopup& p) { return p.amount < 0; });
                if (fined) {
                    player.Spawn(MapToWorld(glm::vec3(-2576.7f, kFloorY, 2578.0f)), kSpawnYaw + 180.0f);
                    captureName = "orders_fine";
                    captureSaveThisFrame = true;
                    std::cout << "[PlayScene] 벌금 점검: 잔액 " << wallet.GetBalance() << ", 오늘 매출 " << TodaySales() << std::endl;
                }
            } else if (captureName == "orders_fine" && !captureSaveThisFrame && sceneManager) {
                sceneManager->RequestQuit();
            }
            return;
        }
        const OrderShot& shot = kShots[captureShot];
        if (captureTimer >= shot.time - 0.5f && !captureSaveThisFrame && captureName != shot.name) {
            const glm::vec3 hallCenter = MapToWorld(glm::vec3(-2576.7f, kFloorY, 2578.0f));
            player.Spawn(hallCenter, kSpawnYaw + shot.yawOffset);
            player.camera.pitch = shot.pitch;
            captureName = shot.name;
            if (std::string_view(shot.name) == "orders_serve") {
                // 기다리는 손님 하나를 골라 홀 가운데 쪽에서 1.25월드 떨어져(상호작용 거리 안) 가슴을 보게 선다
                for (int i = 0; i < customerManager.GetSeatCount(); ++i) {
                    const Customer* customer = customerManager.GetServableCustomer(i);
                    if (!customer) continue;
                    const glm::vec3 target = customer->transform.position;
                    glm::vec3 away = hallCenter - target;
                    away.y = 0.0f;
                    away = glm::length(away) > 0.01f ? glm::normalize(away) : glm::vec3(1, 0, 0);
                    const glm::vec3 feet(target.x + away.x * 1.25f, hallCenter.y, target.z + away.z * 1.25f);
                    player.Spawn(feet, glm::degrees(std::atan2(-away.z, -away.x)));
                    const float chest = glm::mix(target.y, customer->GetHeadTop().y, 0.6f);
                    player.camera.pitch = glm::degrees(std::atan2(chest - player.camera.position.y, 1.25f));
                    break;
                }
                DispenseTray();
                captureInteract = true;
            }
        }
        if (captureTimer >= shot.time) captureSaveThisFrame = true;
        return;
    }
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
    if (captureTimer >= shot.seconds) { // 이번 프레임 Render 끝에 저장
        captureSaveThisFrame = true;
        captureName = std::string("player_") + shot.name;
    }
}

void PlayScene::UpdateEatingCapture(float deltaTime) {
    if (captureTimer == 0.0f) {
        player.SetView(Player::View::FirstPerson);
        player.Spawn(MapToWorld(glm::vec3(-2576.7f, kFloorY, 2578.0f)), kSpawnYaw);
        dayManager.Open(); // 간판을 뒤집지 않아도 바로 손님을 받는다
    }
    captureTimer += deltaTime;
    if (captureTimer > 240.0f) {
        std::cerr << "[PlayScene] 먹기 캡처: 시간 안에 끝내지 못했습니다\n";
        if (sceneManager) sceneManager->RequestQuit();
        return;
    }
    const std::vector<Seat>& seats = customerManager.GetSeats();

    // 1) 음식을 기다리는 손님이 생기면 주문대로 만든 버거를 접시·트레이에 올려 실제 서빙 경로로 건넨다
    if (eatingCaptureSeat < 0) {
        for (int i = 0; i < customerManager.GetSeatCount(); ++i) {
            const Customer* customer = customerManager.GetServableCustomer(i);
            if (!customer) continue;
            const Recipe& recipe = customer->order->recipe;
            auto trayModel = std::make_unique<Model>();
            auto plateModel = std::make_unique<Model>();
            if (!trayModel->LoadObj(kTrayPath) || !plateModel->LoadObj(kPlatePath)) return;
            auto trayObject = std::make_unique<TrayPickup>(std::move(trayModel));
            auto plateObject = std::make_unique<PlatePickup>(std::move(plateModel));
            TrayPickup* tray = trayObject.get();
            PlatePickup* plate = plateObject.get();
            interactions.Add(std::move(trayObject));
            interactions.Add(std::move(plateObject));
            auto addSauces = [&] {
                for (int k = 0; k < recipe.ketchup; ++k) plate->AddSauce(IngredientType::Ketchup);
                for (int k = 0; k < recipe.mustard; ++k) plate->AddSauce(IngredientType::Mustard);
            };
            bool saucesAdded = false;
            for (IngredientType type : recipe.ingredients) {
                if (type == IngredientType::Ketchup || type == IngredientType::Mustard) {
                    plate->AddSauce(type);
                    continue;
                }
                if (type == IngredientType::Top_Bun && !saucesAdded) { addSauces(); saucesAdded = true; }
                auto model = std::make_shared<Model>();
                if (!model->LoadObj(IngredientModelPath(type))) continue;
                Ingredient ingredient(type);
                if (type == IngredientType::Patty) ingredient.AdvanceCooking(Ingredient::kCookedSeconds);
                plate->AddIngredient(model, ingredient);
            }
            if (!saucesAdded) addSauces();
            player.heldObject = plate;
            plate->UseOn(player, tray);
            player.heldObject = tray;
            for (const auto& object : interactions.Objects()) {
                auto* target = dynamic_cast<ServeTarget*>(object.get());
                if (target && target->GetSeat() == i) target->ReceiveItem(player, *tray);
            }
            if (player.heldObject) { // 판정에 떨어졌다 (해금 메뉴가 섞인 주문 등)
                std::cerr << "[PlayScene] 먹기 캡처: 서빙 실패 (CGFP_CAPTURE_LOCKED로 기본 메뉴만 받게 실행)\n";
                if (sceneManager) sceneManager->RequestQuit();
                return;
            }
            eatingCaptureSeat = i;
            eatingCaptureServedAt = captureTimer;
            std::cout << "[PlayScene] 먹기 캡처: " << seats[i].number << "번 테이블에 서빙 (" << captureTimer << "초)" << std::endl;
            break;
        }
        return;
    }

    // 2) 테이블 너머(맞은편 의자 뒤)에서 먹는 모습을 몇 장, 홀 쪽 옆에서 한 장 → 떠난 뒤 빈 테이블
    const Seat& seat = seats[eatingCaptureSeat];
    glm::vec3 across = seat.tablePoint - seat.transform.position;
    across.y = 0.0f;
    across = glm::normalize(across);
    glm::vec3 side(-across.z, 0.0f, across.x);
    const glm::vec3 hallCenter = MapToWorld(glm::vec3(-2576.7f, kFloorY, 2578.0f));
    if (glm::dot(hallCenter - seat.transform.position, side) < 0.0f) side = -side; // 벽 말고 홀 쪽 옆에서 본다
    const float unit = mapScale; // OBJ 1 단위 (의자 ↔ 테이블 가운데가 약 4.8)
    auto lookFrom = [&](const glm::vec3& eyeFeet, const glm::vec3& target) {
        player.Spawn(glm::vec3(eyeFeet.x, seat.transform.position.y, eyeFeet.z), 0.0f);
        const glm::vec3 to = target - player.camera.position;
        player.Spawn(glm::vec3(eyeFeet.x, seat.transform.position.y, eyeFeet.z), glm::degrees(std::atan2(to.z, to.x)));
        player.camera.pitch = glm::degrees(std::atan2(to.y, glm::length(glm::vec2(to.x, to.z))));
    };
    const glm::vec3 lookAt = glm::mix(seat.tablePoint, seat.transform.position + glm::vec3(0.0f, seat.seatHeight * 1.6f, 0.0f), 0.45f);
    const glm::vec3 frontFeet = seat.transform.position + across * (13.0f * unit);
    const glm::vec3 sideFeet = seat.transform.position + across * (3.0f * unit) + side * (9.0f * unit);
    const Customer* customer = seat.customer;
    const bool gone = !customer || customer->state != CustomerState::Eating;
    if (gone && eatingCaptureLeftAt < 0.0f) eatingCaptureLeftAt = captureTimer;

    struct EatingShot { float at; bool sideView; const char* name; };
    static const EatingShot kShots[] = {
        { 1.0f, false, "eating_a" }, { 1.8f, false, "eating_b" }, { 2.6f, false, "eating_c" },
        { 3.4f, false, "eating_d" }, { 4.4f, true, "eating_side" },
    };
    if (captureShot < std::size(kShots)) {
        const EatingShot& shot = kShots[captureShot];
        lookFrom(shot.sideView ? sideFeet : frontFeet, lookAt);
        if (captureTimer - eatingCaptureServedAt >= shot.at) {
            captureName = shot.name;
            captureSaveThisFrame = true;
        }
        return;
    }
    if (captureShot == std::size(kShots)) {
        lookFrom(frontFeet, lookAt);
        if (eatingCaptureLeftAt >= 0.0f && captureTimer - eatingCaptureLeftAt >= 1.5f) {
            captureName = "eating_after"; // 손님이 일어나 떠나는 중: 트레이가 치워졌는지 본다
            captureSaveThisFrame = true;
        }
        return;
    }
    if (sceneManager) sceneManager->RequestQuit();
}

void PlayScene::SaveCapture(int width, int height) {
    captureSaveThisFrame = false;
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    const std::string path = captureDir + "/" + captureName + ".ppm";
    std::ofstream file(path, std::ios::binary);
    if (file) {
        file << "P6 " << width << " " << height << " 255" << '\n'; // PPM 헤더 (공백으로 구분)
        for (int y = height - 1; y >= 0; --y) // OpenGL은 아래 줄부터 읽는다
            file.write(reinterpret_cast<const char*>(pixels.data() + static_cast<size_t>(y) * width * 3), static_cast<std::streamsize>(width) * 3);
        std::cout << "[PlayScene] 캡처 저장: " << path << std::endl;
    }
    if (cutsceneCapture) {
        if (!introActive && sceneManager) sceneManager->RequestQuit(); // 컷신 뒤 화면까지 찍었다
        return;
    }
    ++captureShot;
    if (!ordersCapture && !eatingCapture) captureTimer = 0.0f; // 주문 캡처는 영업 시작부터 잰 시각에 찍는다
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
        const auto* bundle = dynamic_cast<const IngredientBundle*>(interactions.Focused());
        if (bundle && !bundle->CanFocus(player)) bundle = nullptr;
        float nextX = centerX + 12.0f * scale; // 다음 아이콘·글자가 놓일 자리
        // 아이콘 오른쪽에 그 클릭으로 다루는 개수를 적는다. 밝은 재료 위에서도 보이게 그림자를 먼저 그린다.
        const auto drawCount = [&](int amount) {
            const std::string text = std::to_string(amount);
            const float textScale = 0.75f * scale;
            const float textX = nextX + 1.0f * scale;
            const float textY = centerY - 34.0f * scale + (28.0f - 28.0f * 0.75f) * 0.5f * scale;
            ui.DrawHudText(text, textX + 2.0f * scale, textY + 2.0f * scale, textScale, glm::vec4(0, 0, 0, 0.75f));
            ui.DrawHudText(text, textX, textY, textScale, glm::vec4(1.0f));
            nextX += (21.0f * 0.75f * static_cast<float>(text.size()) + 10.0f) * scale;
        };
        if (hint != InteractionSystem::Hint::None) {
            const char* icon = hint == InteractionSystem::Hint::InteractKey
                ? "ui/interaction_key_e.png" : "ui/interaction_left_click.png";
            ui.DrawImage(icon, glm::vec4(nextX, centerY - 34.0f * scale, 28.0f * scale, 28.0f * scale));
            nextX += 30.0f * scale;
            // 빈손 좌클릭은 묶음 통째로 들기이므로 남은 개수를 적는다. (재료를 들고 넣을 때는 1개)
            if (bundle) drawCount(player.heldObject ? 1 : bundle->GetCount());
        }
        if (interactions.HasSecondaryHint(player)) {
            // 좌클릭 그림을 좌우로 뒤집어 오른쪽 버튼이 칠해진 우클릭 아이콘으로 쓴다.
            ui.DrawImageRegion("ui/interaction_left_click.png", glm::vec4(nextX, centerY - 34.0f * scale,
                28.0f * scale, 28.0f * scale), glm::vec4(1.0f, 0.0f, -1.0f, 1.0f));
            nextX += 30.0f * scale;
            if (bundle) drawCount(1); // 우클릭은 하나씩 꺼낸다
        }
    }
    ui.End();
}

// 디버그 모드가 켜져 있으면 왼쪽 위에 빨간 "디버그 모드" 표시와 키 안내를 띄운다
void PlayScene::DrawDebugBadge(int width, int height) {
    if (!gDebugMode) return;
    if (!debugBadgeText.IsLoaded())
        TextTexture::Create(debugBadgeText, "디버그 모드     ] 돈 +100     방향키 좌우 날짜     F 밥 주기     0 자정", 28, true);
    if (!debugBadgeText.IsLoaded()) return;
    const float scale = std::min(width / 1280.0f, height / kUIReferenceHeight);
    const float textScale = 0.5f * scale;
    const glm::vec2 size(debugBadgeText.GetWidth() * textScale, debugBadgeText.GetHeight() * textScale);
    const glm::vec4 card(16.0f * scale, 16.0f * scale, size.x + 24.0f * scale, size.y + 12.0f * scale);
    ui.Begin(width, height);
    ui.DrawRect(card, glm::vec4(0.55f, 0.05f, 0.05f, 0.8f));
    ui.DrawTexture(debugBadgeText, glm::vec4(card.x + 12.0f * scale, card.y + 6.0f * scale, size), glm::vec4(1.0f));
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

    // 번 돈: 돈 칸 아래 오른쪽 맞춤으로 초록 "+$금액"이 떠오르며 사라진다 (글꼴에 '+'가 없어 사각형 두 개로 그린다).
    // 벌금(음수)은 빨간 "-$금액" (가로 막대 하나)
    const double now = glfwGetTime();
    moneyPopups.erase(std::remove_if(moneyPopups.begin(), moneyPopups.end(),
        [&](const MoneyPopup& popup) { return now - popup.start > kMoneyPopupSeconds; }), moneyPopups.end());
    float stackY = rect.y + rect.w + 10.0f * scale;
    for (auto it = moneyPopups.rbegin(); it != moneyPopups.rend(); ++it) {
        const float t = static_cast<float>((now - it->start) / kMoneyPopupSeconds); // 0~1
        const float alpha = t < 0.7f ? 1.0f : 1.0f - (t - 0.7f) / 0.3f;
        const float y = stackY + (1.0f - t) * 14.0f * scale; // 아래에서 위로 떠오른다
        const bool fine = it->amount < 0;
        const std::string text = Wallet::FormatAmount(fine ? -it->amount : it->amount);
        const float textWidth = glyphWidth * scale * static_cast<float>(text.size());
        const float plusSize = 20.0f * scale, plusBar = 5.0f * scale;
        const float textX = right - textWidth - 6.0f * scale;
        const float plusX = textX - plusSize - 6.0f * scale;
        const float plusY = y + 5.0f * scale;
        const auto drawPopup = [&](float dx, float dy, const glm::vec4& color) {
            // '-'는 '+'의 가로 막대보다 짧고 가늘게, 글자 바로 앞에 붙인다
            const float barWidth = fine ? plusSize * 0.5f : plusSize;
            const float barHeight = fine ? plusBar * 0.7f : plusBar;
            const float barX = fine ? textX - barWidth - 4.0f * scale : plusX;
            ui.DrawRect(glm::vec4(barX + dx, plusY + dy + (plusSize - barHeight) * 0.5f, barWidth, barHeight), color);
            if (!fine) ui.DrawRect(glm::vec4(plusX + dx + (plusSize - plusBar) * 0.5f, plusY + dy, plusBar, plusSize), color);
            ui.DrawHudText(text, textX + dx, y + dy, scale, color);
        };
        drawPopup(2.0f * scale, 2.0f * scale, fine ? glm::vec4(0.18f, 0.03f, 0.03f, 0.7f * alpha)
                                                   : glm::vec4(0.05f, 0.15f, 0.08f, 0.7f * alpha)); // 그림자
        drawPopup(0.0f, 0.0f, fine ? glm::vec4(0.95f, 0.25f, 0.22f, alpha) : glm::vec4(0.2f, 0.85f, 0.3f, alpha));
        stackY += 38.0f * scale; // 여러 개가 동시에 뜨면 아래로 쌓는다
    }
    ui.End();
}

void PlayScene::DrawGrillTimers(ShaderManager& shaders, const glm::mat4& view) {
    // 불판 위 패티마다 굽기 진행을 바로 보여 준다.
    // 생(익는 중): 초록 바가 왼쪽에서 오른쪽으로 차오른다 → 익음: 빈 바에서 다시 왼쪽부터 차오르며 노랑에서 빨강이 되고,
    // 다 차면 탄다 → 탐: 검은 바
    Mesh* quad = ResourceManager::Get().GetQuad();
    if (!quad) return;
    const glm::vec3 cameraPosition = glm::vec3(glm::inverse(view)[3]);
    const glm::vec3 cameraRight(view[0][0], view[1][0], view[2][0]);
    bool started = false;
    for (const auto& object : interactions.Objects()) {
        // 불판 위 패티와 기름에 잠긴 튀김기 뜰채의 감자튀김에 같은 바를 띄운다
        const PickupObject* cooking = nullptr;
        const Ingredient* cookingIngredient = nullptr;
        if (const auto* patty = dynamic_cast<const IngredientPickup*>(object.get());
            patty && patty->IsOnGrill() && patty->GetType() == IngredientType::Patty) {
            cooking = patty;
            cookingIngredient = &patty->GetIngredient();
        } else if (const auto* basket = dynamic_cast<const FryerBasket*>(object.get())) {
            cookingIngredient = basket->GetFryingIngredient();
            if (cookingIngredient) cooking = basket;
        }
        if (!cooking) continue;
        if (!started) {
            shaders.SetBool("uUnlit", true);
            shaders.SetBool("uUseTexture", false);
            shaders.SetFloat("uOpacity", 1.0f);
            shaders.SetFloat("uFillTop", 1.0f);
            started = true;
        }
        const Ingredient& ingredient = *cookingIngredient;
        const float cookTime = ingredient.GetCookTime();
        const CookState state = ingredient.GetCookState().value_or(CookState::Raw);
        float fill = 1.0f;
        glm::vec3 color = kGrillBurntColor;
        if (state == CookState::Raw) {
            fill = glm::clamp(cookTime / Ingredient::kCookedSeconds, 0.0f, 1.0f);
            color = kGrillRawColor;
        } else if (state == CookState::Cooked) {
            const float left = glm::clamp((Ingredient::kBurntSeconds - cookTime) /
                                          (Ingredient::kBurntSeconds - Ingredient::kCookedSeconds), 0.0f, 1.0f);
            fill = 1.0f - left; // 다시 빈 바에서 왼쪽부터 차오른다 (다 차면 탄다)
            color = glm::mix(kGrillBurnColor, kGrillCookedColor, left);
        }

        // 집기용 범위(GetWorldCollider)는 위아래로 넉넉히 키워 두었으니 실제 모델 범위로 윗면을 잡는다
        const Collider bounds = Collider::FromLocalBounds(cooking->GetModel().GetBoundsMin(),
                                                          cooking->GetModel().GetBoundsMax(), cooking->GetMatrix());
        float top = bounds.max.y;
        if (const auto* basket = dynamic_cast<const FryerBasket*>(cooking)) top = std::max(top, basket->GetContentsTopY());
        const glm::vec3 center((bounds.min.x + bounds.max.x) * 0.5f, top + kGrillBarGap,
                               (bounds.min.z + bounds.max.z) * 0.5f);
        const glm::vec3 offset = cameraPosition - center;
        if (glm::length(offset) < 1e-4f) continue;
        const glm::vec3 forward = glm::normalize(offset);
        glm::vec3 right = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), forward);
        right = glm::length(right) > 1e-4f ? glm::normalize(right) : cameraRight;
        const glm::vec3 up = glm::cross(forward, right); // right는 화면 오른쪽: 바가 화면 왼쪽에서 오른쪽으로 차오른다
        // 가로 left~left+width 구간에 layer번째 장을 그린다 (layer만큼 카메라 쪽으로 띄워 깊이 깜빡임을 막는다)
        const auto drawBar = [&](float left, float width, float height, int layer, const glm::vec3& barColor) {
            glm::mat4 model(1.0f);
            model[0] = glm::vec4(right * width, 0.0f);
            model[1] = glm::vec4(up * height, 0.0f);
            model[2] = glm::vec4(forward, 0.0f);
            model[3] = glm::vec4(center + right * (left + width * 0.5f) + forward * (0.001f * static_cast<float>(layer)), 1.0f);
            shaders.SetMat4("uModel", model);
            shaders.SetVec3("uColor", barColor);
            quad->Draw();
        };
        const float inner = kGrillBarWidth - kGrillBarBorder * 2.0f;
        const float innerHeight = kGrillBarHeight - kGrillBarBorder * 2.0f;
        drawBar(-kGrillBarWidth * 0.5f, kGrillBarWidth, kGrillBarHeight, 0, kGrillBarBorderColor);
        drawBar(-inner * 0.5f, inner, innerHeight, 1, kGrillBarTrackColor);
        if (fill > 0.0f) drawBar(-inner * 0.5f, inner * fill, innerHeight, 2, color);
    }
    if (started) shaders.SetBool("uUnlit", false);
}

const Order* PlayScene::ServeHighlightOrder() const {
    const auto* tray = dynamic_cast<const TrayPickup*>(player.heldObject);
    if (!tray) return nullptr;
    // 서빙 대상(ServeTarget)과 같은 판정으로, 건네면 받을 손님만 고른다
    const auto* plate = dynamic_cast<const PlatePickup*>(tray->GetPlate());
    const TrayExtras extras = TrayExtrasOf(*tray);
    const Order* best = nullptr;
    float bestLeft = 0.0f;
    for (int i = 0; i < customerManager.GetSeatCount(); ++i) {
        const Customer* customer = customerManager.GetServableCustomer(i);
        if (!customer || !customer->order) continue;
        const ServeResult result = JudgeTray(plate ? &plate->GetBurgerData() : nullptr, plate && plate->IsBunBase(),
                                             extras, customer->order->recipe);
        if (!IsServed(result)) continue;
        const float left = orderManager.GetTimeLeft(*customer->order);
        if (!best || left < bestLeft) { best = customer->order; bestLeft = left; }
    }
    return best;
}

float PlayScene::ServeHighlightPulse() {
    return 0.5f + 0.5f * std::sin(static_cast<float>(glfwGetTime()) * kServeHighlightSpeed);
}

void PlayScene::DrawOrderTickets(int width, int height) {
    // 창구에 들어간 주문마다 영수증 한 장을 화면 위에 띄운다. 음식을 받으면(served) 바로 사라진다.
    // 종이·남은 시간 바는 UI로 그리고, 주문 버거는 실제 재료 모델을 영수증 안 작은 뷰포트에 3D로 그린다
    const float scale = static_cast<float>(height) / kUIReferenceHeight;
    const float now = orderManager.GetTime();
    struct Ticket { const Order* order; glm::vec4 rect; };
    // 주문표 아래쪽 소스 줄: 종류와 횟수 (케첩 줄이 위)
    struct SauceRow { IngredientType type; int count; };
    const auto sauceRows = [](const Order& order) {
        std::vector<SauceRow> rows;
        if (order.recipe.ketchup > 0) rows.push_back({ IngredientType::Ketchup, order.recipe.ketchup });
        if (order.recipe.mustard > 0) rows.push_back({ IngredientType::Mustard, order.recipe.mustard });
        return rows;
    };
    const auto sauceRowRect = [](size_t, size_t row) { // 영수증 안 좌표. 버거 칸 바로 아래부터 한 줄씩
        const float top = kTicketBurgerArea.y + kTicketBurgerArea.w + 2.0f;
        return glm::vec4(0.0f, top + kTicketSauceRowHeight * static_cast<float>(row),
                         kTicketRect.z, kTicketSauceRowHeight);
    };
    // 함께 시킨 것 (콜라·튀김): 모델로 그린다
    const auto extraIcons = [](const Order& order) {
        std::vector<MenuIcon> icons;
        if (order.recipe.cola) icons.push_back(MenuIcon::Cola);
        if (order.recipe.side == SideOrder::Fries) icons.push_back(MenuIcon::Fries);
        if (order.recipe.side == SideOrder::CoralFries) icons.push_back(MenuIcon::CoralFries);
        return icons;
    };
    const auto extraRowTop = [&](const Order& order) { return sauceRowRect(0, sauceRows(order).size()).y; };
    const auto extraRect = [&](const Order& order, size_t index, size_t count) {
        const float total = static_cast<float>(count) * kTicketExtraSize + static_cast<float>(count - 1) * kTicketExtraGap;
        const float left = (kTicketRect.z - total) * 0.5f + static_cast<float>(index) * (kTicketExtraSize + kTicketExtraGap);
        return glm::vec4(left, extraRowTop(order), kTicketExtraSize, kTicketExtraSize);
    };
    const Order* highlight = ServeHighlightOrder();
    std::vector<Ticket> tickets;
    for (const auto& order : orderManager.orders) {
        if (order->state != OrderState::Submitted || order->served) continue;
        const float t = glm::clamp((now - order->submittedTime) / kTicketDropSeconds, 0.0f, 1.0f);
        const float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        glm::vec4 rect = kTicketRect * scale;
        if (!extraIcons(*order).empty()) // 콜라·튀김 줄만큼 길게
            rect.w = std::max(kTicketRect.w, extraRowTop(*order) + kTicketExtraSize + kTicketBottomPad) * scale;
        rect.x += (kTicketRect.z + kTicketSpacing) * scale * static_cast<float>(tickets.size());
        rect.y = -rect.w + (rect.y + rect.w) * ease; // 화면 위에서 내려온다
        if (order.get() == highlight) rect.y += kTicketHighlightDrop * scale; // 받을 손님의 주문표는 조금 내려온다
        tickets.push_back({ order.get(), rect });
    }
    if (tickets.empty()) return;

    const auto inside = [&](const glm::vec4& rect, const glm::vec4& local) {
        return glm::vec4(rect.x + local.x * scale, rect.y + local.y * scale, local.z * scale, local.w * scale);
    };
    ui.Begin(width, height);
    for (const Ticket& ticket : tickets) {
        const glm::vec4& rect = ticket.rect;
        ui.DrawImage(kTicketPaperPath, rect + glm::vec4(4.0f, 4.0f, 0.0f, 0.0f) * scale, kTicketShadowColor);
        if (ticket.order == highlight) { // 받을 손님의 주문표: 종이 뒤에 노란 테두리를 깜빡이게 두른다
            const float rim = kTicketHighlightRim * scale;
            glm::vec4 color = kTicketHighlightColor;
            color.a = ServeHighlightPulse(); // 투명 ↔ 불투명
            ui.DrawImage(kTicketPaperPath, rect + glm::vec4(-rim, -rim, 2.0f * rim, 2.0f * rim), color);
        }
        ui.DrawImage(kTicketPaperPath, rect, kTicketPaperColor);
        // 남은 시간 바: 머리 위 표시와 같은 색(초록 → 노랑 → 빨강)으로 왼쪽부터 줄어든다
        const glm::vec4 track = inside(rect, kTicketTimeBar);
        ui.DrawRect(track, kTicketTrackColor);
        const float ratio = orderManager.GetTimeLeftRatio(*ticket.order);
        ui.DrawRect(glm::vec4(track.x, track.y, track.z * ratio, track.w),
                    glm::vec4(OrderManager::TimerColor(orderManager.GetTimeLeft(*ticket.order)), 1.0f));
        if (ticket.order->recipe.pretty) // 이쁜이 버거 표시
            ui.DrawImage("ui/ticket_dot.png", inside(rect, kTicketPrettyDot), kTicketPrettyDotColor);
        // 영수증 점선
        for (float x = 8.0f; x + 4.0f <= kTicketRect.z - 8.0f; x += 7.0f)
            ui.DrawRect(inside(rect, glm::vec4(x, kTicketDividerY, 4.0f, 1.5f)), kTicketInkColor);
        // 소스 줄의 "x n" (소스통은 아래 3D 단계에서 그린다). x는 HUD 글꼴에 없어서 작은 점으로 찍는다
        const std::vector<SauceRow> rows = sauceRows(*ticket.order);
        const glm::vec4 ink(0.20f, 0.18f, 0.15f, 1.0f);
        for (size_t r = 0; r < rows.size(); ++r) {
            const glm::vec4 row = sauceRowRect(rows.size(), r);
            const float dot = kTicketSauceCross.z / 4.0f;
            for (int i = 0; i < 4; ++i) {
                const float step = (kTicketSauceCross.z - dot) / 3.0f * static_cast<float>(i);
                ui.DrawRect(inside(rect, glm::vec4(kTicketSauceCross.x + step, row.y + kTicketSauceCross.y + step, dot, dot)), ink);
                ui.DrawRect(inside(rect, glm::vec4(kTicketSauceCross.x + kTicketSauceCross.z - dot - step,
                                                   row.y + kTicketSauceCross.y + step, dot, dot)), ink);
            }
            const float digitHeight = 28.0f * kTicketSauceDigitScale;
            ui.DrawHudText(std::to_string(rows[r].count), rect.x + kTicketSauceDigitX * scale,
                           rect.y + (row.y + (row.w - digitHeight) * 0.5f) * scale, kTicketSauceDigitScale * scale, ink);
        }
    }
    ui.End();

    // 버거: 영수증마다 버거 칸만 뷰포트로 잡고 깊이를 비운 뒤, 직교 카메라로 내려다본 재료 더미를 그린다
    ShaderManager& shaders = ResourceManager::Get().Shaders();
    shaders.Use("map");
    shaders.SetVec3("uLightDirection", glm::normalize(glm::vec3(-0.4f, -1.0f, -0.7f)));
    shaders.SetBool("uReferenceLighting", true);
    shaders.SetFloat("uOutdoorNightBlend", 0.0f);
    shaders.SetBool("uUnlit", false);
    shaders.SetFloat("uFillTop", 1.0f);
    shaders.SetBool("uUsePrettyBurgerTint", false);
    shaders.SetInt("uTexture", 0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    const float pitch = glm::radians(kTicketBurgerPitch);
    const glm::vec3 viewDirection(0.0f, std::sin(pitch), std::cos(pitch)); // 버거 → 카메라
    // 소스통: 줄마다 작은 뷰포트에 옆에서 조금 내려다본 모습으로 그린다
    const auto drawBottle = [&](const Model& bottle, const glm::vec4& area) {
        const int x = static_cast<int>(std::round(area.x));
        const int w = static_cast<int>(std::round(area.z));
        const int h = static_cast<int>(std::round(area.w));
        const int y = height - static_cast<int>(std::round(area.y)) - h;
        if (w <= 0 || h <= 0 || y + h <= 0) return;
        glViewport(x, y, w, h);
        glScissor(x, std::max(0, y), w, h - std::max(0, -y));
        glClear(GL_DEPTH_BUFFER_BIT);
        const glm::vec3 min = bottle.GetBoundsMin(), max = bottle.GetBoundsMax();
        const glm::vec3 size = max - min;
        const float bottlePitch = glm::radians(kTicketBottlePitch);
        const float radius = 0.5f * std::max(size.x, size.z);
        float halfHeight = (size.y * std::cos(bottlePitch) + 2.0f * radius * std::sin(bottlePitch)) * 0.5f * 1.06f;
        float halfWidth = radius * 1.06f;
        const float aspect = static_cast<float>(w) / static_cast<float>(h);
        if (halfWidth / halfHeight > aspect) halfHeight = halfWidth / aspect;
        else halfWidth = halfHeight * aspect;
        const glm::vec3 eye = glm::vec3(0.0f, std::sin(bottlePitch), std::cos(bottlePitch)) * (size.y + radius * 4.0f);
        shaders.SetMat4("uProjection", glm::ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, 0.01f,
                                                  2.0f * (size.y + radius * 4.0f)));
        shaders.SetMat4("uView", glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f)));
        const glm::mat4 model = glm::rotate(glm::mat4(1.0f), glm::radians(kTicketBottleYaw), glm::vec3(0.0f, 1.0f, 0.0f)) *
                                glm::translate(glm::mat4(1.0f), -(min + max) * 0.5f);
        bottle.Draw(shaders, model, eye);
    };
    for (const Ticket& ticket : tickets) {
        const std::vector<SauceRow> rows = sauceRows(*ticket.order);
        for (size_t r = 0; r < rows.size(); ++r) {
            const Model* bottle = orderBurgerView.GetBottle(rows[r].type);
            if (!bottle) continue;
            const glm::vec4 row = sauceRowRect(rows.size(), r);
            drawBottle(*bottle, inside(ticket.rect, glm::vec4(kTicketSauceBottle.x, row.y + kTicketSauceBottle.y,
                                                              kTicketSauceBottle.z, kTicketSauceBottle.w)));
        }
        // 콜라·튀김: 실제 모델 (이쁜이 버거는 위 버거 색으로 보인다)
        const std::vector<MenuIcon> icons = extraIcons(*ticket.order);
        for (size_t e = 0; e < icons.size(); ++e)
            menuIcons.Draw(shaders, icons[e], inside(ticket.rect, extraRect(*ticket.order, e, icons.size())),
                           glm::vec4(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)), height, 22.0f, -25.0f);
        const glm::vec4 area = inside(ticket.rect, kTicketBurgerArea);
        const int x = static_cast<int>(std::round(area.x));
        const int w = static_cast<int>(std::round(area.z));
        const int h = static_cast<int>(std::round(area.w));
        const int y = height - static_cast<int>(std::round(area.y)) - h; // GL은 아래가 0
        if (w <= 0 || h <= 0 || y + h <= 0) continue;
        glViewport(x, y, w, h);
        glScissor(x, std::max(0, y), w, h - std::max(0, -y));
        glClear(GL_DEPTH_BUFFER_BIT);

        const auto& ingredients = ticket.order->recipe.ingredients;
        OrderBurgerView::Stack stack = orderBurgerView.Build(ingredients);
        if (stack.layers.empty()) continue;
        // 버거가 칸 너비를 채운 채로 남는 세로 공간만큼 층 사이를 벌린다 (재료가 많아도 하나씩 보이게)
        const float aspect = static_cast<float>(w) / static_cast<float>(h);
        if (stack.layers.size() > 1) {
            const float fullHeight = 2.0f * stack.radius * 1.12f / aspect / 1.08f;
            const float extra = fullHeight - OrderBurgerView::ProjectedHeight(stack, kTicketBurgerPitch);
            const float spread = glm::clamp(extra / (static_cast<float>(stack.layers.size() - 1) * std::cos(pitch)),
                                            0.0f, kTicketBurgerMaxSpread);
            stack = orderBurgerView.Build(ingredients, spread);
        }
        // 버거 전체가 칸에 들어가도록 직교 투영 크기를 정한다 (칸 비율에 맞춰 남는 쪽을 넓힌다)
        float halfHeight = OrderBurgerView::ProjectedHeight(stack, kTicketBurgerPitch) * 0.5f * 1.08f;
        float halfWidth = stack.radius * 1.12f;
        if (halfWidth / halfHeight > aspect) halfHeight = halfWidth / aspect;
        else halfWidth = halfHeight * aspect;
        const glm::vec3 target(0.0f, stack.height * 0.5f, 0.0f);
        const glm::vec3 eye = target + viewDirection * 2.0f;
        shaders.SetMat4("uProjection", glm::ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, 0.1f, 4.0f));
        shaders.SetMat4("uView", glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f)));
        const glm::mat4 base = glm::rotate(glm::mat4(1.0f), glm::radians(kTicketBurgerYaw), glm::vec3(0.0f, 1.0f, 0.0f));
        orderBurgerView.Draw(shaders, stack, base, eye);
    }
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, width, height);
}

// ---------------------------------------------------------------------------
// 오프닝 컷신
// 카메라는 샷마다 시간이 붙은 제어점을 지나는 Catmull-Rom 스플라인(Core/Spline.h)으로 움직이고,
// 집게사장은 경유점을 지나는 Catmull-Rom 길을 일정한 속도로 걷는다 (걷기·호통·서 있기 클립은 glTF 그대로).
namespace {
constexpr float kIntroDuration = 18.4f; // 아래 시각들은 모두 기본 빠르기 기준. 실제로는 kIntroPace배 길다
constexpr float kIntroPace = 1.6f;      // 컷신 전체 빠르기 (대사를 읽을 시간이 넉넉하도록 늘린다)
constexpr float kKrabsEnterTime = 3.6f;   // 사장실 문이 열리고 집게사장이 걸어 나오는 시각 (첫 대사를 넘긴 뒤)
constexpr float kKrabsScoldEnd = 13.8f;   // 호통 클립을 그만 트는 시각
constexpr float kKrabsLeaveTime = 13.9f;  // 돌아서 사장실로 걸어가기 시작하는 시각 (다음 대사 끝 전에 문으로 사라진다)
constexpr float kKrabsWalkSpeed = 0.8f;   // 월드 단위/초 (Walk 클립 보폭에 맞춘 속도)
constexpr float kKrabsWalkInYaw = -90.0f; // 사장실에서 나올 때 보는 방향 (-X, Object 규칙)
const glm::vec2 kKrabsStopInObj(-2570.2f, 2609.0f); // 스폰지밥 오른쪽에 서는 자리 (OBJ x, z)
constexpr float kDoorShotStart = 4.6f;      // 샷 2 시작 (아래 SetupIntro의 샷 시각과 같아야 한다)
constexpr float kFaceShotStart = 14.0f;     // 샷 4 시작
constexpr float kSpongeFocusHeight = 0.62f; // 스폰지밥 얼굴 높이 (월드, 키 1.0 기준)
constexpr float kKrabsFocusHeight = 0.9f;   // 집게사장 얼굴 높이 (눈자루 아래)
constexpr float kFocusDrop = 0.05f;         // 두 얼굴 가운데보다 이만큼 아래를 봐서, 인물이 대사 상자 위쪽에 오게 한다
constexpr float kFramePullBack = 1.45f;     // 카메라를 시선 점에서 원래 거리의 몇 배로 물릴까 (두 인물이 다 들어오게)
constexpr float kSpongeTurnTime = 5.2f;      // 스폰지밥이 집게사장 쪽으로 돌아보는 시각
constexpr float kSpongeTurnBackTime = 15.0f; // 다시 그릴 쪽으로 돌아서는 시각
constexpr float kIntroFadeIn = 0.8f;       // 처음 검은 화면에서 밝아지는 시간
constexpr float kLetterboxRatio = 0.10f;   // 위아래 검은 띠 높이 (화면 높이 비율)
constexpr float kLetterboxOut = 0.7f;      // 끝나기 전 띠가 빠지는 시간
constexpr float kTextSupersample = 2.0f;   // 글자 텍스처를 720p 기준의 몇 배로 그려 둘까 (큰 화면에서도 또렷하게)
constexpr float kStartBannerSeconds = 2.4f;
const char* kStartLogoPath = "ui/start_logo.png"; // tools/make_start_logo.py가 만든다
constexpr float kStartLogoAspect = 1397.0f / 460.0f; // 그림의 가로/세로
constexpr float kStartLogoWidth = 620.0f;            // 기준 해상도에서의 가로 픽셀
// "N일차 시작!": tools/make_day_logo.py가 ui/day_logo_1.png ~ day_logo_7.png로 만든다
constexpr float kDayLogoAspect = 1577.0f / 471.0f;
constexpr float kDayLogoWidth = 700.0f;
const glm::vec3 kSpongeBobColor(1.0f, 0.90f, 0.30f);
const glm::vec3 kKrabsColor(1.0f, 0.45f, 0.35f);
const char* kDialogBoxPath = "ui/dialog_box.png";   // tools/make_slot_ui.py가 만든다
const char* kDialogNamePath = "ui/dialog_name.png";
const glm::vec3 kDialogOutline(0.29f, 0.13f, 0.04f); // 일시정지 메뉴 글자와 같은 진한 갈색

float YawFromDirection(const glm::vec3& d) { return glm::degrees(std::atan2(d.z, d.x)); }

// current를 target 쪽으로 (360° 넘어가는 쪽 포함해서 가까운 방향으로) 부드럽게 돌린다
float TurnToward(float current, float target, float rate) {
    const float diff = std::fmod(target - current + 540.0f, 360.0f) - 180.0f;
    return current + diff * std::min(1.0f, rate);
}
} // namespace

void PlayScene::SetupIntro() {
    SoundManager::PlayBGM("bgm_intro", 0.4f);
    intro.Clear();
    introSpawn = MapToWorld(kSpawnFeetInObj);
    const auto obj = [this](float x, float y, float z) { return MapToWorld(glm::vec3(x, y, z)); };
    const auto floor = [this](float x, float z) { return MapToWorld(glm::vec3(x, kFloorY, z)); };

    // 집게사장이 걷는 길: 사장실 안 → 주방 오른쪽 벽의 사장실 문 → 스폰지밥 오른쪽 (튀김기 뒤)
    krabsPath.Build({ floor(-2552.0f, 2607.0f), floor(-2557.5f, 2607.0f), floor(-2563.0f, 2608.0f),
                      floor(kKrabsStopInObj.x, kKrabsStopInObj.y) });
    krabsDoorPlayed = false;
    krabsLeftPlayed = false;
    krabs.visible = false;
    if (krabsLoaded) {
        krabs.Place(krabsPath.PointAt(0.0f), kKrabsWalkInYaw);
        krabs.Play("Idle");
    }

    // 마지막 샷이 끝나는 자리 = 게임이 시작될 때의 1인칭 카메라
    player.SetView(Player::View::FirstPerson);
    player.Spawn(introSpawn, kSpawnYaw);
    player.idleClipOverride = "HoldSpatula"; // 컷신 내내 뒤집개를 쥐고 있다 (Blender에서 만든 클립)
    const glm::vec3 eyeCamera = player.camera.position;
    const glm::vec3 forward = player.camera.GetFlatForward(); // 그릴 쪽
    const glm::vec3 right = player.camera.GetRight();         // 사장실 쪽
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    introActorYaw = kSpawnYaw; // 처음엔 그릴을 보고 일한다
    player.UpdateScripted(0.0f, introSpawn, introActorYaw);

    // 샷 1 (0 ~ 4.6초): 그릴 너머에서 일하는 스폰지밥을 비추며 옆으로 흐른다
    Cutscene::Shot grill;
    grill.fovDegrees = 50.0f;
    grill.position = { { 0.0f, obj(-2571.5f, -118.2f, 2602.4f) }, { 2.3f, obj(-2575.0f, -118.0f, 2602.5f) },
                       { 4.6f, obj(-2578.5f, -118.2f, 2602.7f) } };
    grill.target = { { 0.0f, obj(-2576.7f, -121.3f, 2609.0f) }, { 4.6f, obj(-2576.7f, -121.2f, 2609.0f) } };
    intro.AddShot(grill);

    // 샷 2 (4.6 ~ 8.2초): 스폰지밥 왼쪽 어깨 뒤에서, 사장실 문으로 나와 다가오는 집게사장을 본다
    Cutscene::Shot door;
    // 너무 가까우면 집게사장이 화면을 꽉 채우므로, 문 쪽 시선 그대로 뒤로 빼서 문·주방이 함께 보이게 한다
    door.fovDegrees = 52.0f;
    door.position = { { 4.6f, obj(-2584.0f, -117.0f, 2615.5f) }, { 8.2f, obj(-2583.0f, -117.3f, 2615.2f) } };
    door.target = { { 4.6f, obj(-2558.0f, -120.0f, 2607.0f) }, { 6.4f, obj(-2565.0f, -120.2f, 2608.5f) },
                    { 8.2f, obj(-2570.0f, -120.5f, 2609.0f) } };
    intro.AddShot(door);

    // 샷 3 (8.2 ~ 14.0초): 스폰지밥 뒤 옆에서 호통치는 집게사장을 천천히 당겨 잡는다
    Cutscene::Shot scold;
    scold.fovDegrees = 50.0f;
    scold.position = { { 8.2f, obj(-2582.2f, -118.3f, 2617.1f) }, { 14.0f, obj(-2580.7f, -118.6f, 2615.9f) } };
    scold.target = { { 8.2f, obj(kKrabsStopInObj.x, -120.6f, kKrabsStopInObj.y) },
                     { 14.0f, obj(kKrabsStopInObj.x, -120.4f, kKrabsStopInObj.y) } };
    intro.AddShot(scold);

    // 샷 4 (14.0 ~ 18.2초): 놀란 스폰지밥 얼굴(사장실 쪽 앞)에서 정면으로 돌고,
    // 얼굴 앞에서 왼쪽으로 고개를 돌리듯 시선을 돌려 1인칭 시점에 그대로 들어간다
    const glm::vec3 center = introSpawn + up * 0.65f; // 스폰지밥 얼굴 높이
    const auto orbit = [&](float degrees, float radius, float height) {
        const float a = glm::radians(degrees);
        return center + (right * std::sin(a) + forward * std::cos(a)) * radius + up * height;
    };
    const glm::vec3 nearFace = eyeCamera + forward * 0.45f + up * 0.08f;
    Cutscene::Shot face;
    face.fovDegrees = player.camera.fovDegrees; // 게임 화면과 같아야 끝날 때 튀지 않는다
    // "해, 해고요?!" 대사가 끝나 Enter를 기다리는 동안(16.1초 무렵)엔 스폰지밥 얼굴을 정면에서 보고 있게 한다
    face.position = { { 14.0f, orbit(65.0f, 0.95f, 0.15f) }, { 15.4f, orbit(15.0f, 0.85f, 0.08f) },
                      { 16.15f, orbit(5.0f, 0.8f, 0.08f) }, { 16.9f, nearFace }, { 18.2f, eyeCamera } };
    face.target = { { 14.0f, center }, { 15.4f, center }, { 16.15f, center },
                    { 16.9f, nearFace - right * 2.0f + forward * 0.6f }, { 18.2f, eyeCamera + forward * 3.0f } };
    intro.AddShot(face);

    // 게임의 전제: 판매가 저조해서 집게사장이 하루 할당량을 정한다. 못 채우면 해고 (퇴근 때 검사)
    intro.AddLine({ 0.8f, 3.4f, "스폰지밥", "징징이, 오늘도 패티 굽기 딱 좋은 날이야!", kSpongeBobColor });
    intro.AddLine({ 4.4f, 6.6f, "집게사장", "스폰지바아압!", kKrabsColor });
    intro.AddLine({ 6.8f, 9.9f, "집게사장", "요즘 판매가 영 저조하다! 이러다간 가게 문 닫게 생겼어!", kKrabsColor });
    intro.AddLine({ 10.1f, 13.8f, "집게사장", "오늘부터 하루 할당량을 정하겠다. 못 채우면… 넌 해고야!", kKrabsColor });
    intro.AddLine({ 14.0f, 16.2f, "스폰지밥", "해고요?! 안 돼요 사장님! 열심히 할게요!", kSpongeBobColor });
    intro.AddLine({ 16.4f, kIntroDuration, "스폰지밥", "준비됐어요! 준비됐어요! 준비됐어요!", kSpongeBobColor });
    intro.SetDuration(kIntroDuration + kLetterboxOut + 0.1f); // 마지막 대사가 끝난 뒤에 띠가 걷히게 (정산 컷신과 같다)
    intro.ScaleTime(kIntroPace);
    // 대사마다 Enter를 기다린다. 걷는 도중에 멈추면 제자리걸음이 되므로, 집게사장이 걷는 동안엔 대사가 끝나지 않게 시각을 맞춰 뒀다
    intro.waitForInput = true;
    intro.Start();

    introCamera = player.camera;
    introCamera.nearPlane = 0.05f;
    intro.ApplyCamera(introCamera);
    introShownLine = nullptr;
    const int hintPixels = static_cast<int>(16.0f * kTextSupersample);
    TextTexture::Create(introHintText, "Enter  다음      Esc  건너뛰기", hintPixels);
    TextTexture::Create(introNextText, "▼", hintPixels, true);
    startBannerTime = -1.0f;
    introActive = true;
}

void PlayScene::UpdateIntro(float deltaTime) {
    if (InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) intro.Skip();
    else if (InputManager::GetKeyDown(GLFW_KEY_ENTER) || InputManager::GetKeyDown(GLFW_KEY_KP_ENTER)) intro.Advance();

    const float step = intro.Update(deltaTime);
    // Enter를 기다리는 동안에도 캐릭터 동작(숨쉬기·호통)은 실제 시간으로 계속 재생한다 (위치는 컷신 시간을 따른다)
    const float animationStep = intro.IsHolding() ? deltaTime : step;
    if (cutsceneKind == CutsceneKind::Payday) UpdatePaydayActors(animationStep, deltaTime);
    else UpdateIntroActors(animationStep, deltaTime);
    for (Door* door : swingDoors)
        if (door) door->Update(step);
    if (squidwardLoaded) squidward.Update(animationStep);

    // 점검용 캡처: 대사 끝에서 기다리는 모습을 찍고 1초 뒤 Enter를 누른 것처럼 넘긴다
    const Cutscene::Line* heldLine = intro.IsHolding() ? intro.CurrentLine() : nullptr;
    if ((cutsceneCapture || paydayCapture) && heldLine && intro.RevealRatio(*heldLine) >= 1.0f) { // 글자가 다 나온 뒤부터 센다
        cutsceneHoldClock += deltaTime;
        if (cutsceneHoldClock >= 1.0f) {
            char name[32];
            std::snprintf(name, sizeof(name), cutsceneKind == CutsceneKind::Payday ? "payday_hold_%02d" : "hold_%02d",
                          cutsceneHoldIndex++);
            captureName = name;
            captureSaveThisFrame = true;
            cutsceneHoldClock = 0.0f;
            intro.Advance();
        }
    }
    intro.ApplyCamera(introCamera);
    if (cutsceneKind == CutsceneKind::Opening) FrameIntroActors();

    // 대사가 바뀌면 글자 텍스처를 새로 만든다
    const Cutscene::Line* line = intro.CurrentLine();
    if (line != introShownLine) {
        introShownLine = line;
        if (line) {
            TextTexture::Create(introSpeakerText, line->speaker, static_cast<int>(22.0f * kTextSupersample), true);
            TextTexture::Create(introLineText, line->text, static_cast<int>(28.0f * kTextSupersample), true,
                                &introLineEdges);
        }
    }

    if (cutsceneCapture && cutsceneKind == CutsceneKind::Opening) {
        static const float kShots[] = { 0.4f, 2.0f, 3.8f, 5.0f, 6.2f, 7.4f, 9.0f, 11.0f, 12.8f,
                                        14.4f, 15.6f, 16.8f, 17.8f };
        if (cutsceneCaptureIndex < std::size(kShots) && intro.GetTime() >= kShots[cutsceneCaptureIndex] * kIntroPace) {
            char name[32];
            std::snprintf(name, sizeof(name), "cutscene_%02zu", cutsceneCaptureIndex);
            captureName = name;
            captureSaveThisFrame = true;
            ++cutsceneCaptureIndex;
        }
    }
    if (intro.IsFinished()) {
        if (cutsceneKind == CutsceneKind::Payday) EndPayday();
        else EndIntro();
    }
}

void PlayScene::UpdateIntroActors(float step, float realDelta) {
    const float time = intro.GetTime() / kIntroPace; // 기본 빠르기 기준 시각 (위 상수들과 비교한다)

    // 집게사장: 사장실에서 나와 걷고 → 서서 호통 → 돌아서 사장실로 들어간다
    glm::vec3 krabsFeet = krabsPath.PointAt(0.0f);
    if (krabsLoaded) {
        const float length = krabsPath.Length();
        const float walkedIn = std::max(0.0f, time - kKrabsEnterTime) * kIntroPace * kKrabsWalkSpeed; // 실제 초 × 속도
        const float walkedOut = std::max(0.0f, time - kKrabsLeaveTime) * kIntroPace * kKrabsWalkSpeed;
        // Enter로 대사를 넘기면 컷신이 빨리 감기되므로, 제자리 동작(호통·숨쉬기)은 실제 시간으로 틀어야 팔이 갑자기 빨라지지 않는다.
        // 걷는 동안만 발이 미끄러지지 않게 컷신 시간을 따른다
        bool krabsWalking = false;
        if (time < kKrabsEnterTime) {
            krabs.visible = false;
        } else if (time < kKrabsLeaveTime) {
            krabs.visible = true;
            if (!krabsDoorPlayed) {
                krabsDoorPlayed = true;
                if (Door* office = swingDoors[2]) office->SetOpen(true);
            }
            if (walkedIn < length) {
                krabsFeet = krabsPath.PointAt(walkedIn);
                const glm::vec3 dir = krabsPath.DirectionAt(walkedIn);
                krabs.Place(krabsFeet, glm::degrees(std::atan2(dir.x, dir.z)));
                krabs.Play("Walk");
                krabsWalking = true;
            } else {
                krabsFeet = krabsPath.PointAt(length);
                const glm::vec3 toSponge = introSpawn - krabsFeet;
                const float facing = glm::degrees(std::atan2(toSponge.x, toSponge.z));
                krabs.Place(krabsFeet, TurnToward(krabs.transform.rotation.y, facing, step * 8.0f));
                krabs.Play(time < kKrabsScoldEnd ? "Scold" : "Idle");
            }
        } else if (walkedOut < length) {
            const float distance = length - walkedOut;
            krabsFeet = krabsPath.PointAt(distance);
            const glm::vec3 dir = -krabsPath.DirectionAt(distance);
            krabs.Place(krabsFeet, TurnToward(krabs.transform.rotation.y, glm::degrees(std::atan2(dir.x, dir.z)),
                                              step * 6.0f));
            krabs.Play("Walk");
            krabsWalking = true;
            // 사장실 문(주방 오른쪽 벽)을 지나면 안 보이게 하고 문 소리를 낸다
            if (krabsFeet.x > MapToWorld(glm::vec3(-2557.0f, kFloorY, 0.0f)).x) {
                krabs.visible = false;
                if (!krabsLeftPlayed) {
                    krabsLeftPlayed = true;
                    if (Door* office = swingDoors[2]) office->SetOpen(false);
                }
            }
        } else {
            krabs.visible = false;
        }
        krabs.Update(krabsWalking ? step : realDelta);
    }

    // 스폰지밥: 그릴을 보며 일하다가 → 집게사장 쪽으로 돌아보고 → 다시 그릴로
    float targetYaw = kSpawnYaw;
    if (krabsLoaded && time >= kSpongeTurnTime && time < kSpongeTurnBackTime) {
        const glm::vec3 toKrabs = krabsFeet - introSpawn;
        targetYaw = glm::degrees(std::atan2(toKrabs.z, toKrabs.x)); // Player는 forward = (cos yaw, 0, sin yaw)
    }
    introActorYaw = TurnToward(introActorYaw, targetYaw, step * 5.0f);
    player.UpdateScripted(step, introSpawn, introActorYaw);
}

void PlayScene::FrameIntroActors() {
    const float time = intro.GetTime() / kIntroPace;
    if (!krabsLoaded || !krabs.visible || time < kDoorShotStart || time >= kFaceShotStart) return;
    // 샷의 시선 곡선은 문·주방을 보도록 짜여 있어서 인물이 화면 구석(대사 상자 뒤)으로 밀린다.
    // 시선을 두 인물 얼굴의 가운데로 맞추고(집게사장이 걸어오면 따라간다), 카메라는 같은 방향에서 조금 뒤로 물린다
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    const glm::vec3 sponge = introSpawn + up * kSpongeFocusHeight;
    const glm::vec3 boss = krabs.transform.position + up * kKrabsFocusHeight;
    const glm::vec3 focus = (sponge + boss) * 0.5f - up * kFocusDrop;
    introCamera.position = focus + (introCamera.position - focus) * kFramePullBack;
    introCamera.lookAt = focus;
}

void PlayScene::EndIntro() {
    introActive = false;
    SoundManager::PlayBGM("bgm_kitchen", 0.4f);
    for (Door* door : swingDoors) // 컷신을 건너뛰어도 문은 닫힌 채로 시작한다
        if (door) door->SetOpen(false);
    player.idleClipOverride.clear();
    introShownLine = nullptr;
    SeatKrabs(); // 사장실로 돌아가 책상 뒤에 앉는다
    player.SetView(Player::View::FirstPerson);
    player.UpdateScripted(0.0f, introSpawn, kSpawnYaw);
    player.Spawn(introSpawn, kSpawnYaw);
    ShowBanner(true);
    SoundManager::SetLoop("sizzle_loop", false);
    SoundManager::PlaySFX("bell", 0.8f);
    if (saveSlot > 0) { // 컷신을 봤으니 이어 하기에선 다시 틀지 않는다
        saveData.introSeen = true;
        SaveManager::Save(saveSlot, saveData);
    }
}

void PlayScene::DrawIntroOverlay(int width, int height) {
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float scale = h / kUIReferenceHeight;
    const float textScale = scale / kTextSupersample;
    const float time = intro.GetTime();
    ui.Begin(width, height);

    // 위아래 검은 띠 (끝나기 직전에 빠진다)
    const float out = glm::clamp((intro.GetDuration() - time) / kLetterboxOut, 0.0f, 1.0f);
    const float bar = h * kLetterboxRatio * out;
    ui.DrawRect(glm::vec4(0.0f, 0.0f, w, bar), glm::vec4(0, 0, 0, 1));
    ui.DrawRect(glm::vec4(0.0f, h - bar, w, bar), glm::vec4(0, 0, 0, 1));

    // 글자에 진한 갈색 외곽선을 둘러 그린다 (게임 UI 글자처럼). u0~u1: 텍스처에서 그릴 가로 범위
    const auto drawOutlined = [&](const Texture& t, const glm::vec4& rect, const glm::vec4& color, float outline,
                                  float u0 = 0.0f, float u1 = 1.0f) {
        const float o = outline * scale;
        const glm::vec4 ink(kDialogOutline, color.a);
        for (int i = 0; i < 12; ++i) {
            const float a = i * 3.14159265f / 6.0f;
            const glm::vec2 d = glm::vec2(std::cos(a), std::sin(a)) * o;
            ui.DrawTextureRegion(t, glm::vec4(rect.x + d.x, rect.y + d.y, rect.z, rect.w), ink, u0, u1);
        }
        ui.DrawTextureRegion(t, glm::vec4(rect.x, rect.y + o, rect.z, rect.w), ink, u0, u1); // 아래로 살짝 두껍게
        ui.DrawTextureRegion(t, rect, color, u0, u1);
    };

    // 대사 상자 (노란 테두리 + 갈색 판, 왼쪽 위에 이름표)
    if (const Cutscene::Line* line = intro.CurrentLine(); line && introLineText.IsLoaded()) {
        const float fade = glm::clamp((time - line->start) / 0.15f, 0.0f, 1.0f) *
                           glm::clamp((line->end - time) / 0.15f, 0.0f, 1.0f);
        const glm::vec4 box(w * 0.5f - 480.0f * scale, h - 172.0f * scale, 960.0f * scale, 153.0f * scale);
        ui.DrawImage(kDialogBoxPath, box, glm::vec4(1.0f, 1.0f, 1.0f, fade));

        // 이름표: 말하는 사람 색을 살짝 입힌 노란 알약, 흰 글자 + 갈색 외곽선
        const glm::vec2 nameSize(introSpeakerText.GetWidth() * textScale, introSpeakerText.GetHeight() * textScale);
        const glm::vec4 tag(box.x + 36.0f * scale, box.y - 26.0f * scale,
                            std::max(170.0f * scale, nameSize.x + 60.0f * scale), 50.0f * scale);
        ui.DrawImage(kDialogNamePath, tag, glm::vec4(glm::mix(glm::vec3(1.0f), line->speakerColor, 0.55f), fade));
        drawOutlined(introSpeakerText,
                     glm::vec4(tag.x + (tag.z - nameSize.x) * 0.5f, tag.y + (tag.w - nameSize.y) * 0.5f, nameSize),
                     glm::vec4(1.0f, 1.0f, 1.0f, fade), 2.0f);

        // 대사: 한 글자씩. 다 나온 글자는 그대로, 지금 나오는 글자는 제자리에서 진해진다
        // 긴 대사는 상자 안(양옆 72px 여백)에 들어오도록 글자를 줄인다
        const float maxTextWidth = box.z - 144.0f * scale;
        const float lineWidth = introLineText.GetWidth() * textScale;
        const float fit = lineWidth > maxTextWidth ? maxTextWidth / lineWidth : 1.0f;
        const glm::vec2 textSize(lineWidth * fit, introLineText.GetHeight() * textScale * fit);
        const glm::vec2 textPos(box.x + 72.0f * scale, box.y + box.w * 0.47f - textSize.y * 0.5f);
        const float revealed = intro.RevealedCharacters(*line);
        const size_t count = introLineEdges.size();
        const size_t shown = std::min(count, static_cast<size_t>(revealed));
        const float shownEdge = shown == 0 ? 0.0f : (shown >= count ? 1.0f : introLineEdges[shown - 1]);
        const glm::vec4 textColor(1.0f, 1.0f, 1.0f, fade);
        drawOutlined(introLineText, glm::vec4(textPos, textSize), textColor, 2.0f, 0.0f, shownEdge);
        if (shown < count) {
            const float appear = revealed - static_cast<float>(shown); // 0 → 1
            drawOutlined(introLineText, glm::vec4(textPos, textSize),
                         glm::vec4(1.0f, 1.0f, 1.0f, fade * appear), 2.0f, shownEdge, introLineEdges[shown]);
        }

        if (shown >= count && introNextText.IsLoaded()) { // 다 나오면 오른쪽 아래에 ▼를 띄운다
            const glm::vec2 size(introNextText.GetWidth() * textScale, introNextText.GetHeight() * textScale);
            drawOutlined(introNextText, glm::vec4(box.x + box.z - size.x - 40.0f * scale,
                                                  box.y + box.w - size.y - 24.0f * scale, size),
                         glm::vec4(1.0f, 0.88f, 0.35f, fade), 1.5f);
        }
    }

    // 조작 안내 (위 띠 오른쪽)
    if (introHintText.IsLoaded() && out > 0.0f) {
        const glm::vec2 size(introHintText.GetWidth() * textScale, introHintText.GetHeight() * textScale);
        ui.DrawTexture(introHintText, glm::vec4(w - size.x - 20.0f * scale, bar * 0.5f - size.y * 0.5f, size),
                       glm::vec4(0.75f, 0.75f, 0.75f, out));
    }

    // 처음엔 검은 화면에서 밝아진다
    const float fadeIn = 1.0f - glm::clamp(time / kIntroFadeIn, 0.0f, 1.0f);
    if (fadeIn > 0.0f) ui.DrawRect(glm::vec4(0.0f, 0.0f, w, h), glm::vec4(0, 0, 0, fadeIn));
    ui.End();
}

void PlayScene::ShowBanner(bool dayStart) {
    startBannerTime = 0.0f;
    startBannerDay = dayStart;
}

void PlayScene::DrawStartBanner(int width, int height) {
    if (startBannerTime < 0.0f || startBannerTime > kStartBannerSeconds) return;
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float scale = h / kUIReferenceHeight;
    const float t = startBannerTime;
    // 튀어나오는 곡선: 0 → 1을 조금 넘었다가 돌아온다
    const auto popOut = [](float x) {
        x = glm::clamp(x, 0.0f, 1.0f);
        const float c = 1.9f;
        return 1.0f + (c + 1.0f) * std::pow(x - 1.0f, 3.0f) + c * std::pow(x - 1.0f, 2.0f);
    };
    // 1) 타이틀 로고와 같은 그림체의 'N일차 시작!'/'영업 시작!' 그림이 통 튀어나온다 (0~0.35초)
    const float pop = popOut(t / 0.35f);
    // 2) 끝날 때는 위로 살짝 올라가며 사라진다 (마지막 0.4초)
    const float leave = glm::clamp((t - (kStartBannerSeconds - 0.4f)) / 0.4f, 0.0f, 1.0f);
    const float alpha = 1.0f - leave;
    const float centerY = h * 0.3f - leave * leave * 40.0f * scale;
    // 살짝 기울었다 바로 서며 들어온다
    const float wobble = 1.0f + 0.04f * std::sin(t * 9.0f) * std::exp(-t * 3.0f);

    const float logoWidth = startBannerDay ? kDayLogoWidth : kStartLogoWidth;
    const float logoAspect = startBannerDay ? kDayLogoAspect : kStartLogoAspect;
    const glm::vec2 size(logoWidth * scale * pop * wobble, logoWidth / logoAspect * scale * pop / wobble);
    const int day = std::clamp(dayManager.day, DayManager::kFirstDay, DayManager::kLastDay);
    const std::string path = startBannerDay ? "ui/day_logo_" + std::to_string(day) + ".png" : kStartLogoPath;
    ui.Begin(width, height);
    ui.DrawImage(path, glm::vec4(w * 0.5f - size.x * 0.5f, centerY - size.y * 0.5f, size),
                 glm::vec4(1.0f, 1.0f, 1.0f, alpha));
    ui.End();
}

// ---------------------------------------------------------------------------
// 집게사장 자리·퇴근 정산
// 집게사장은 영업 중 내내 사장실 보물상자 책상 뒤 의자에 앉아 있다 (SitIdle: 앉은 자리에서 숨쉬기, 7~10초마다 CountMoney: 돈 세기. Blender에서 만든 클립).
// 영업 시간이 끝나면 사장실로 가서 빈손으로 집게사장을 조준하고 E → 책상 앞 컷신 → 정산 화면.
namespace {
constexpr float kPaydayDuration = 13.0f;
constexpr float kPaydayEndingDuration = 17.0f; // 엔딩(마지막 날 통과)이면 집게사장의 부탁 대사가 여기까지 이어진다
constexpr float kPaydayPace = 1.3f;          // 대사를 읽을 시간이 넉넉하도록 늘린다
constexpr float kPaydayReportTime = 6.0f;    // 스폰지밥이 매출을 말하는 대사
constexpr float kPaydayVerdictTime = 9.0f;   // 집게사장이 할당량 판정을 말하는 대사 (기뻐하기 / 호통)
constexpr float kPaydaySpongeYaw = 90.0f;    // 스폰지밥이 책상 쪽(+Z)을 본다 (Player 규칙: forward = (cos, 0, sin))
} // namespace

void PlayScene::SeatKrabs() {
    if (!krabsLoaded) return;
    krabs.Place(MapToWorld(kKrabsSeatInObj), kKrabsSeatYaw); // 앉는 면 높이에 놓으면 SitIdle 클립이 몸을 의자에 앉힌다
    krabs.StartSeatedIdle(); // SitIdle로 앉아 있다가 7~10초마다 돈을 센다 (정산 컷신은 Play로 클립을 직접 고른다)
    krabs.visible = true;
}

std::int64_t PlayScene::TodaySales() const {
    // 해금에 쓴 돈은 매출에서 빼지 않는다. ] 키로 받은 돈도 매출로 친다
    return wallet.GetBalance() - openingBalance + spentToday;
}

void PlayScene::SetupPayday() {
    paydaySales = TodaySales();
    if (paydayCapture) paydaySales = paydayCaptureFail ? dayManager.quota - 20 : dayManager.quota + 35;
    paydayPassed = paydaySales >= dayManager.quota;
    paydayCoinsPlayed = paydayVerdictPlayed = false;
    const bool finalDay = dayManager.day >= DayManager::kLastDay;
    const std::string sales = Wallet::FormatAmount(paydaySales);
    const std::string quota = Wallet::FormatAmount(dayManager.quota);

    intro.Clear();
    const auto obj = [this](float x, float y, float z) { return MapToWorld(glm::vec3(x, y, z)); };
    paydaySpongeFeet = MapToWorld(glm::vec3(kPaydaySpongeInObj.x, kFloorY, kPaydaySpongeInObj.y));
    player.SetView(Player::View::FirstPerson);
    player.UpdateScripted(0.0f, paydaySpongeFeet, kPaydaySpongeYaw);
    SeatKrabs();
    if (Door* office = swingDoors[2]) office->SetOpen(false);

    // 정산 컷신의 샷은 모두 고정 카메라다 (키 하나 = 샷 동안 움직이지 않는다. 샷이 바뀔 때만 컷으로 넘어간다)
    // 샷 1 (0 ~ 6초): 사장실 문 옆에서 책상 앞 스폰지밥과 앉은 집게사장을 함께 본다
    Cutscene::Shot wide;
    wide.fovDegrees = 50.0f;
    wide.position = { { 0.0f, obj(-2554.0f, -116.6f, 2609.5f) } };
    wide.target = { { 0.0f, obj(-2546.5f, -120.6f, 2620.0f) } };
    intro.AddShot(wide);
    // 샷 2 (6 ~ 9초): 책상 너머(집게사장 쪽)에서 매출을 보고하는 스폰지밥
    Cutscene::Shot report;
    report.fovDegrees = 45.0f;
    report.position = { { 6.0f, obj(-2551.8f, -117.4f, 2623.2f) } };
    report.target = { { 6.0f, obj(-2546.5f, -122.0f, 2614.6f) } };
    intro.AddShot(report);
    // 샷 3 (9초 ~): 스폰지밥 머리 너머에서 집게사장을 잡는다 (집게발이 얼굴을 가리지 않을 만큼 떨어져서)
    Cutscene::Shot verdict;
    verdict.fovDegrees = 42.0f;
    verdict.position = { { 9.0f, obj(-2549.6f, -117.0f, 2610.2f) } };
    verdict.target = { { 9.0f, obj(kKrabsSeatInObj.x, -119.4f, kKrabsSeatInObj.z) } };
    intro.AddShot(verdict);

    intro.AddLine({ 0.6f, 3.2f, "스폰지밥", "사장님! 오늘 영업 끝났어요!", kSpongeBobColor });
    intro.AddLine({ 3.4f, 5.8f, "집게사장", "오오, 스폰지밥! 어디, 오늘 번 돈 좀 보자.", kKrabsColor });
    intro.AddLine({ kPaydayReportTime, 8.8f, "스폰지밥", "오늘 매출은 " + sales + "이에요!", kSpongeBobColor });
    // 마지막 날을 통과하면 엔딩: 집게사장이 늘어난 매출을 칭찬하고 앞으로도 잘 부탁한다는 대사를 하나 더 한다
    const bool ending = paydayPassed && finalDay;
    std::string verdictText;
    if (!paydayPassed) verdictText = "할당량은 " + quota + "인데 고작 " + sales + "?! 스폰지밥, 넌 해고야!";
    else if (ending) verdictText = "요즘 우리 가게 매출이 아주 많이 늘었구나! 이게 다 네 덕분이다, 스폰지밥!";
    else verdictText = "할당량 " + quota + " 달성! 돈, 돈, 돈! 내일도 이렇게만 벌어 와라!";
    intro.AddLine({ kPaydayVerdictTime, kPaydayDuration, "집게사장", verdictText, kKrabsColor });
    if (ending) {
        intro.AddLine({ kPaydayDuration, kPaydayEndingDuration - 0.4f, "집게사장", "앞으로도 잘 부탁한다! 집게리아는 너만 믿는다!", kKrabsColor });
        intro.AddLine({ kPaydayEndingDuration - 0.2f, kPaydayEndingDuration + 3.0f, "스폰지밥", "네, 사장님! 내일도 맛있는 게살 버거를 만들게요!", kSpongeBobColor });
    }
    // 위아래 띠는 끝나기 kLetterboxOut초 전부터 걷힌다. 마지막 대사가 끝난 뒤에 걷히도록 그만큼 더 둔다
    // (안 두면 마지막 대사에서 Enter를 기다리는 동안 띠가 빠지며 위쪽 안내 글자가 잘린다)
    intro.SetDuration((ending ? kPaydayEndingDuration + 3.0f : kPaydayDuration) + kLetterboxOut + 0.1f);
    intro.ScaleTime(kPaydayPace);
    intro.waitForInput = true;
    intro.Start();

    introCamera = player.camera;
    introCamera.nearPlane = 0.05f;
    intro.ApplyCamera(introCamera);
    introShownLine = nullptr;
    cutsceneHoldClock = 0.0f;
    cutsceneHoldIndex = 0;
    const int hintPixels = static_cast<int>(16.0f * kTextSupersample);
    TextTexture::Create(introHintText, "Enter  다음      Esc  건너뛰기", hintPixels);
    TextTexture::Create(introNextText, "▼", hintPixels, true);
    startBannerTime = -1.0f;
    SoundManager::StopAllLoops(); // 불판·튀김기 소리는 끈다 (컷신 효과음은 UpdatePaydayActors의 두 가지뿐)
    cutsceneKind = CutsceneKind::Payday;
    introActive = true;
}

void PlayScene::UpdatePaydayActors(float step, float realDelta) {
    const float time = intro.GetTime() / kPaydayPace;
    // 컷신 효과음은 이 두 가지뿐: 매출을 보고할 때 돈 소리, 판정할 때 계산대 소리(달성) / 화난 소리(미달)
    if (time >= kPaydayReportTime && !paydayCoinsPlayed) {
        paydayCoinsPlayed = true;
        SoundManager::PlaySFX("coins", 0.9f);
    }
    if (time >= kPaydayVerdictTime && !paydayVerdictPlayed) {
        paydayVerdictPlayed = true;
        SoundManager::PlaySFX(paydayPassed ? "register" : "angry", 0.8f);
    }
    if (krabsLoaded) {
        krabs.Play(time < kPaydayVerdictTime ? "SitIdle" : (paydayPassed ? "SitHappy" : "SitScold"));
        krabs.Update(realDelta); // 제자리 동작이라 Enter로 빨리 감아도 실제 시간으로 튼다
    }
    player.UpdateScripted(step, paydaySpongeFeet, kPaydaySpongeYaw);
}

void PlayScene::EndPayday() {
    introActive = false;
    introShownLine = nullptr;
    cutsceneKind = CutsceneKind::Opening;
    if (paydayCapture) { // 점검용: 정산 화면으로 넘어가지 않고 끝낸다
        if (sceneManager) sceneManager->RequestQuit();
        return;
    }
    dayEnded = true; // 그날은 끝났다: 도중 상태 파일을 지운다
    if (sceneManager)
        sceneManager->ChangeScene(std::make_unique<EndingScene>(dayManager.day, paydaySales, dayManager.quota, wallet, saveSlot));
}

void PlayScene::DrawPaydayHint(int width, int height) {
    if (!shiftOver || !paydayHintText.IsLoaded()) return;
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float scale = h / kUIReferenceHeight;
    const float textScale = scale * 0.6f;
    const glm::vec2 textSize(paydayHintText.GetWidth() * textScale, paydayHintText.GetHeight() * textScale);
    const float pulse = 0.85f + 0.15f * std::sin(static_cast<float>(glfwGetTime()) * 4.0f);
    const glm::vec4 card(w * 0.5f - textSize.x * 0.5f - 24.0f * scale, 70.0f * scale,
                         textSize.x + 48.0f * scale, textSize.y + 22.0f * scale);
    ui.Begin(width, height);
    ui.DrawImage(kTicketCardPath, card + glm::vec4(4.0f, 4.0f, 0.0f, 0.0f) * scale, kTicketShadowColor);
    ui.DrawImage(kTicketCardPath, card, glm::vec4(1.0f, 0.93f, 0.80f, 1.0f));
    ui.DrawTexture(paydayHintText, glm::vec4(card.x + 24.0f * scale, card.y + 11.0f * scale, textSize),
                   glm::vec4(0.62f * pulse, 0.10f, 0.08f, 1.0f));
    ui.End();
}
