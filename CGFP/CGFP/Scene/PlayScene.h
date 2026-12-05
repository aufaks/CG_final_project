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
#include "Render/Model.h"
#include "Render/UI.h"
#include "Scene/Scene.h"
#include "Scene/PauseMenu.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Ray;
class PickupObject;
class Door;
enum class CupAccessory;

class PlayScene : public Scene {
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
    void SetupCupStack();
    void SetupDrinkShelf();
    void SetupPrepTable();
    void SetupCoralFryer();
    void SetupPlateStack();
    void SetupCollisions();
    void LoadMapDoors(); // SetupCollisions 뒤에 부른다 (막는 문의 충돌을 더한다)
    void DispenseTray();
    void DispenseCup();
    void DispenseCupAccessory(CupAccessory type);
    void DispenseFryBag(const char* path);
    void DispensePlate();
    void DispenseIngredient(IngredientType type);
    void DispenseBundle(IngredientType type); // 창고 상자에서 재료 10개 묶음을 꺼내 손에 든다
    glm::vec3 MapToWorld(const glm::vec3& objPosition) const; // 맵 OBJ 좌표 → 월드 좌표
    void DrawOrderTickets(int width, int height);
    // 불판 위에서 구워지는 패티마다 머리 위에 굽기 타이머 바를 띄운다 ("map" 셰이더가 Use된 상태에서 부른다)
    void DrawGrillTimers(ShaderManager& shaders, const glm::mat4& view);
    void DrawShiftHud(int width, int height);
    PlayScene(int slot, const SaveData& saved);
    void SaveDayStart();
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
    float startBannerTime = -1.0f; // 컷신이 끝난 뒤 "영업 시작!"을 띄운 시간 (음수면 안 띄움)
    // 컷신 점검용 캡처: CGFP_CAPTURE=<폴더>와 CGFP_CAPTURE_CUTSCENE=1을 같이 주면 컷신을 고정 30fps로 돌리며
    // 정해 둔 시각마다 <폴더>/cutscene_NN.ppm으로 저장하고 종료한다
    bool cutsceneCapture = false;
    bool kitchenCapture = false; // CGFP_CAPTURE_KITCHEN: 주방 배치를 1인칭으로 몇 장 찍는다
    bool captureInteract = false; // 캡처 중에도 조준·외곽선을 켠다 (orders_serve 장면)
    bool ordersCapture = false;  // CGFP_CAPTURE_ORDERS: 손님 주문이 쌓일 때까지 기다리며 홀을 몇 장 찍는다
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
    std::array<Door*, 3> swingDoors{};  // 여닫는 문 (홀·창고·사장실, interactions 소유). mapDoors 앞 세 개를 돌려 그린다
    std::array<size_t, 3> doorGates{};  // 그 문들의 문 자리 (collisions의 gate 번호)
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
    const std::int64_t openingBalance;
    DayManager dayManager;
    double lastClockUpdate = 0.0;
    CustomerManager customerManager;
    UI ui;
    OrderBurgerView orderBurgerView; // 주문 버거를 재료 모델로 그린다 (주문표·손님 머리 위)
    PauseMenu pauseMenu;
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
    bool cursorCapturedBeforePause = true;
};
