#pragma once
#include "Character/Player.h"
#include "Core/Wallet.h"
#include "Object/InteractableObject.h"
#include "Object/InteractionSystem.h"
#include "Cooking/Ingredient.h"
#include "Character/Squidward.h"
#include "Character/Krabs.h"
#include "Core/SaveManager.h"
#include "Core/Spline.h"
#include "Event/Cutscene.h"
#include "Render/Texture.h"
#include "Order/CustomerManager.h"
#include "Order/DayManager.h"
#include "Order/OrderManager.h"
#include "Order/OrderBurgerView.h"
#include "Order/Serving.h"
#include "Render/MenuIconView.h"
#include "Render/Model.h"
#include "Render/UI.h"
#include "Scene/Scene.h"
#include "Scene/PauseMenu.h"
#include "Scene/SettingsMenu.h"
#include "Scene/UnlockMenu.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Ray;
class PickupObject;
class Door;
class TrayPickup;
enum class CupAccessory;

class PlayScene : public Scene {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    // slot: 세이브 슬롯 번호(1~3). 0이면 저장하지 않는다 (캡처 모드)
    // 슬롯만 주면 세이브 파일에 적힌 날짜와 잔액으로 시작한다
    explicit PlayScene(int slot = 0);
    // 정산 화면·날짜 이동처럼 이미 진행 중인 날짜와 지갑을 넘겨받을 때
    PlayScene(int slot, int day, Wallet carriedWallet);
    void Enter() override;
    void Exit() override;
    void Update(float deltaTime) override;
    void Render() override;

    bool AddMoney(std::int64_t amount) { return wallet.Add(amount); }
    std::int64_t GetMoney() const { return wallet.GetBalance(); }

private:
    void LoadMap();
    void SetupCustomers();
    // 손님이 걷는 경로(들어오는 길·나가는 길)가 벽·가구 충돌 박스를 지나가면 콘솔에 경고한다
    void CheckCustomerPaths(const CustomerLayout& layout, const std::vector<Seat>& seats) const;
    void SetupIngredientBoxes();
    void SetupTrayStack();
    void SetupDrinkShelf();
    void SetupPrepTable();
    void SetupCoralFryer();
    // 메뉴 해금: 해금했는데 아직 맵에 없는 조리 기구·재료를 놓는다 (맵을 읽을 때, 해금 창에서 산 직후)
    void ApplyUnlocks();
    void SetupFrySupplies(IngredientType type); // 튀김 재료 상자 + 봉투·상자 더미
    void SetupPrettyBurgerMaker();
    void SetupColaStation(); // 콜라 기계 + 음료 선반 (컵·뚜껑·빨대)
    void AddCrateCollision(const glm::vec3& objPosition); // 바닥에 놓인 재료 상자 크기의 충돌
    void OpenUnlockMenu();
    void CloseUnlockMenu();
    void BuyUnlock(int index);
    void SyncOrderMenu(); // 해금한 메뉴를 손님 주문에 알려 준다
    void SetupPlateStack();
    void SetupCollisions();
    void LoadMapDoors(); // SetupCollisions 뒤에 부른다 (막는 문의 충돌을 더한다)
    void DispenseTray();
    // 손님에게 건넨 트레이를 그 자리 앞 테이블에 내려놓는다 (손님이 나갈 때 치운다)
    void PutTrayOnTable(int seatIndex, TrayPickup& tray);
    void ClearLeftTrays(); // 손님이 일어났거나 떠난 자리의 트레이를 치운다
    std::vector<TrayPickup*> servedTrays; // 자리마다 테이블에 놓인 트레이 (상호작용 배열이 소유한다)
    void DispenseCup();
    void DispenseCupAccessory(CupAccessory type);
    void DispenseFryBag(const char* path);
    void DispensePlate();
    void DispenseIngredient(IngredientType type);
    void DispenseBundle(IngredientType type); // 창고 상자에서 재료 10개 묶음을 꺼내 손에 든다
    glm::vec3 MapToWorld(const glm::vec3& objPosition) const; // 맵 OBJ 좌표 → 월드 좌표
    void DrawOrderTickets(int width, int height);
    // 들고 있는 트레이를 그대로 건네면 받을 손님의 주문 (여럿이면 남은 시간이 가장 적은 손님). 없으면 nullptr
    const Order* ServeHighlightOrder() const;
    static float ServeHighlightPulse(); // 0~1로 깜빡이는 값 (머리 위 표시·주문표 강조가 함께 쓴다)
    // 불판 위에서 구워지는 패티마다 머리 위에 굽기 타이머 바를 띄운다 ("map" 셰이더가 Use된 상태에서 부른다)
    void DrawGrillTimers(ShaderManager& shaders, const glm::mat4& view);
    void DrawShiftHud(int width, int height);
    PlayScene(int slot, const SaveData& saved);
    void SaveDayStart();
    // 영업 도중 상태(시각·물건·손님)를 슬롯 옆 .state 파일에 저장한다 (Exit). 그날이 끝나 씬을 떠나면 지운다
    void SaveProgress();
    bool resumeFromSlot = false; // 슬롯을 골라 들어왔다: 맵을 읽은 뒤 저장된 도중 상태가 있으면 되살린다
    // 점검용 세이브 왕복 시험: CGFP_SNAPSHOT_TEST=<폴더>, CGFP_SNAPSHOT_PHASE=save|load.
    // save는 물건·손님을 만들어 두고 <폴더>/a.state에 저장한 뒤 화면을 찍고, load는 맵을 읽자마자 a.state를 되살려
    // 곧바로 b.state로 다시 저장하고 같은 시점에서 화면을 찍는다 (두 파일·두 그림이 같아야 한다)
    std::string snapshotTestDir;
    bool snapshotTestLoad = false;
    float snapshotTestClock = 0.0f;
    float snapshotTestDropAt = -1.0f;
    int snapshotTestShot = 0; // 0 아직, 1 플레이어 시점, 2 홀 시점 찍을 차례
    void UpdateSnapshotTestShots(int width, int height); // Render 끝에서 부른다
    bool dayEnded = false;       // 그날이 끝나서(정산·날짜 이동) 씬을 떠난다: 도중 상태를 지운다
    void DrawCrosshair(int width, int height);
    // 점검용 캡처 모드: 환경 변수 CGFP_CAPTURE=<폴더>로 실행하면 플레이어를 앞·뒤에서 정해 둔 자세로 찍어
    // <폴더>/player_*.ppm으로 저장하고 종료한다 (팔 자세 같은 걸 실제 렌더링으로 확인할 때)
    void UpdateCapture(float deltaTime);
    void SaveCapture(int width, int height);
    // 오프닝 컷신: 그릴에서 일하는 스폰지밥 → 오른쪽 사장실 문에서 집게사장이 나와 할당량을 못 채우면 해고라고 호통
    // → 1인칭으로 이어진다 (기획서 "오프닝 컷신"). 새 게임(세이브의 intro_seen이 false)일 때만 튼다
    void SetupIntro();
    void UpdateIntro(float deltaTime);
    // step: 컷신이 진행한 시간 (빨리 감기 중엔 커진다), realDelta: 실제 프레임 시간
    void UpdateIntroActors(float step, float realDelta);
    void FrameIntroActors(); // 샷 2·3에서 카메라 시선을 스폰지밥과 집게사장 사이에 맞춘다
    void EndIntro();
    void DrawIntroOverlay(int width, int height);
    void DrawStartBanner(int width, int height);
    // 집게사장은 영업 중 내내 사장실 책상 뒤 의자에 앉아 있다 (오프닝 컷신에서만 걸어 나온다)
    void SeatKrabs();
    // 퇴근 정산: 영업 시간이 끝나면 사장실에서 집게사장에게 E로 오늘 번 돈을 낸다
    // → 책상 앞 컷신(매출 보고, 할당량 달성이면 기뻐하고 못 채우면 호통) → 정산 화면
    std::int64_t TodaySales() const;
    void SetupPayday();
    void UpdatePaydayActors(float step, float realDelta);
    void EndPayday();
    void DrawPaydayHint(int width, int height);
    enum class CutsceneKind { Opening, Payday };
    CutsceneKind cutsceneKind = CutsceneKind::Opening; // intro(Cutscene)·대사 상자를 두 컷신이 같이 쓴다
    bool shiftOver = false;         // 영업 시간이 끝났다 (집게사장에게 돈을 낼 때까지 정산 화면으로 안 넘어간다)
    std::int64_t paydaySales = 0;   // 정산 컷신을 시작할 때 센 오늘 매출
    // 손님이 음식을 받을 때 돈 칸 아래에 잠깐 떠오르는 "+$금액" (번 돈, 뜬 시각 glfwGetTime)
    struct MoneyPopup { std::int64_t amount; double start; };
    std::vector<MoneyPopup> moneyPopups;
    bool paydayPassed = false;      // 할당량을 채웠다
    bool paydayCoinsPlayed = false, paydayVerdictPlayed = false;
    glm::vec3 paydaySpongeFeet{ 0.0f };
    Texture paydayHintText;
    Texture debugBadgeText; // 디버그 모드 표시 (DrawDebugBadge가 처음 그릴 때 만든다)
    void DrawDebugBadge(int width, int height);
    // 정산 점검용 캡처: CGFP_CAPTURE=<폴더>와 CGFP_CAPTURE_PAYDAY=pass|fail을 주면 사장실의 집게사장 →
    // 영업 끝 안내 → 정산 컷신을 찍고 종료한다
    bool paydayCapture = false;
    bool paydayCaptureFail = false;
    bool krabsCapture = false;          // CGFP_CAPTURE_KRABS: 사장실 집게사장의 앉은 대기·돈 세기를 찍고 시각을 적는다
    float krabsCaptureClock = 0.0f;
    bool krabsCaptureCounting = false;
    float krabsCaptureCountStart = 0.0f;
    int krabsCaptureCounts = 0;
    void ShowBanner(bool dayStart); // true: "N일차 시작!", false: "영업 시작!"
    Cutscene intro;
    Camera introCamera;
    bool introActive = false;
    Spline::Path krabsPath;        // 사장실 안 → 문 → 스폰지밥 옆 (돌아갈 땐 거꾸로)
    float introActorYaw = -90.0f;  // 스폰지밥이 보는 방향 (Player 규칙)
    bool krabsDoorPlayed = false, krabsLeftPlayed = false;
    glm::vec3 introSpawn{ 0.0f };
    const Cutscene::Line* introShownLine = nullptr; // 지금 글자 텍스처로 만들어 둔 대사
    Texture introSpeakerText, introLineText, introHintText, introNextText;
    std::vector<float> introLineEdges; // 대사 글자마다 오른쪽 끝 (텍스처 u). 한 글자씩 보여 줄 때 쓴다
    float startBannerTime = -1.0f; // 글자 그림을 띄운 뒤 지난 시간 (음수면 안 띄움)
    bool startBannerDay = false;   // 지금 띄운 게 "N일차 시작!"인가 ("영업 시작!"이 아니라)
    bool wasShopOpen = false;      // 간판을 뒤집어 영업을 시작한 순간을 알아채려고
    // 컷신 점검용 캡처: CGFP_CAPTURE=<폴더>와 CGFP_CAPTURE_CUTSCENE=1을 같이 주면 컷신을 고정 30fps로 돌리며
    // 정해 둔 시각마다 <폴더>/cutscene_NN.ppm으로 저장하고 종료한다
    bool cutsceneCapture = false;
    bool kitchenCapture = false; // CGFP_CAPTURE_KITCHEN: 주방 배치를 1인칭으로 몇 장 찍는다
    bool captureInteract = false; // 캡처 중에도 조준·외곽선을 켠다 (orders_serve 장면)
    bool unlockCapture = false;  // CGFP_CAPTURE_UNLOCK: 잠긴 주방 → 해금 창 → 산 뒤 주방을 찍는다
    bool ordersCapture = false;  // CGFP_CAPTURE_ORDERS: 손님 주문이 쌓일 때까지 기다리며 홀을 몇 장 찍는다
    // CGFP_CAPTURE_EATING: 앉은 손님에게 주문대로 만든 트레이를 건네고, 테이블 위 음식과 먹는 모습 → 떠난 뒤 빈 테이블을 찍는다
    bool eatingCapture = false;
    int eatingCaptureSeat = -1;      // 음식을 건넨 자리
    float eatingCaptureServedAt = -1.0f;
    float eatingCaptureLeftAt = -1.0f;
    void UpdateEatingCapture(float deltaTime);
    size_t cutsceneCaptureIndex = 0;
    float cutsceneCaptureClock = 0.0f;
    float cutsceneHoldClock = 0.0f; // 대사 끝에서 기다린 시간 (캡처 모드에서 자동으로 넘길 때)
    int cutsceneHoldIndex = 0;
    std::string captureName;
    std::string captureDir;
    size_t captureShot = 0;
    float captureTimer = 0.0f;
    bool captureSaveThisFrame = false;

    std::unique_ptr<Model> map;
    std::vector<std::unique_ptr<Model>> mapDoors; // kMapDoorFiles 순서. 못 읽은 문은 nullptr
    std::array<Door*, 4> swingDoors{};  // 여닫는 문 (홀·창고·사장실·사장실 앞문, interactions 소유). mapDoors 앞 네 개를 돌려 그린다
    std::array<size_t, 4> doorGates{};  // 그 문들의 문 자리 (collisions의 gate 번호)
    std::unique_ptr<Model> hatModel; // 스폰지밥 머리에 쓴 집게리아 모자
    std::unique_ptr<Model> sodaDispenser;
    glm::mat4 sodaDispenserMatrix{1.0f};
    std::unique_ptr<Model> drinkShelf;
    glm::mat4 drinkShelfMatrix{1.0f};
    std::unique_ptr<Model> prepTable; // 주방 가운데 조리대
    glm::mat4 prepTableMatrix{1.0f};
    std::unique_ptr<Mesh> ingredientBoxMesh;
    glm::mat4 mapMatrix{ 1.0f };
    glm::vec3 mapCenter{ 0.0f };
    float mapScale = 1.0f;
    CollisionWorld collisions;
    std::vector<Collider> pickingWalls;
    Player player;
    Squidward squidward;
    Krabs krabs;
    bool krabsLoaded = false;
    int saveSlot = 0;
    SaveData saveData;
    OrderManager orderManager;
    Wallet wallet;
    std::int64_t openingBalance; // 그날 영업을 시작할 때 잔액 (세이브에서 도중 상태를 되살리면 바뀐다)
    DayManager dayManager;
    double lastClockUpdate = 0.0;
    CustomerManager customerManager;
    UI ui;
    OrderBurgerView orderBurgerView; // 주문 버거를 재료 모델로 그린다 (주문표·손님 머리 위)
    MenuIconView menuIcons;          // 콜라·튀김·이쁜이 기계를 모델로 그린 아이콘 (주문표·해금 창)
    PauseMenu pauseMenu;
    SettingsMenu settingsMenu;
    UnlockMenu unlockMenu;
    bool unlockOpen = false;
    bool cursorCapturedBeforeUnlock = true;
    UnlockFlags unlocks{};                 // 해금한 메뉴 (MenuUnlock 순서). Enter가 세이브에서 읽는다
    UnlockFlags unlocksPlaced{};           // 그중 맵에 이미 놓은 것
    bool fryerPlaced = false;              // 튀김기 기름칸·바구니·밸브 (해금과 상관없이 늘 놓는다)
    std::int64_t spentToday = 0;           // 오늘 해금에 쓴 돈 (오늘 매출 계산에서 빼지 않는다)
    std::int64_t bonusToday = 0;           // 오늘 ] 키로 받은 돈 (매출로도 치지만, 그날을 다시 해도 이 돈은 남긴다)
    InteractionSystem interactions;
    PickupObject* spatulaPickup = nullptr; // interactables가 소유하는 동안에만 유효
    std::optional<IngredientType> pendingIngredient;
    std::optional<IngredientType> pendingBundle;
    bool pendingTray = false;
    bool pendingCup = false;
    const char* pendingFryBag = nullptr; // 다음 프레임에 꺼낼 봉투·상자 모델 경로
    std::optional<CupAccessory> pendingCupAccessory;
    bool pendingPlate = false;
    bool squidwardLoaded = false;
    bool customersLoaded = false;
    bool loadRequested = false; // 첫 프레임은 화면을 먼저 그리고, 다음 Update에서 맵을 읽는다
    bool loadAttempted = false;
    bool paused = false;
    bool pauseSettingsOpen = false;
    bool cursorCapturedBeforePause = true;
};
