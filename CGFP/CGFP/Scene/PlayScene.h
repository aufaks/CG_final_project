#pragma once
#include "Character/Player.h"
#include "Core/Wallet.h"
#include "Object/InteractableObject.h"
#include "Object/InteractionSystem.h"
#include "Cooking/Ingredient.h"
#include "Character/Squidward.h"
#include "Order/CustomerManager.h"
#include "Order/DayManager.h"
#include "Order/OrderManager.h"
#include "Render/Model.h"
#include "Render/UI.h"
#include "Scene/Scene.h"
#include "Scene/PauseMenu.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

class Ray;
class PickupObject;
enum class CupAccessory;

class PlayScene : public Scene {
public:
    explicit PlayScene(int day = DayManager::kFirstDay, Wallet carriedWallet = {});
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
    void SetupCoralFryer();
    void SetupPlateStack();
    void SetupCollisions();
    void DispenseTray();
    void DispenseCup();
    void DispenseCupAccessory(CupAccessory type);
    void DispenseFryBag();
    void DispensePlate();
    void DispenseIngredient(IngredientType type);
    glm::vec3 MapToWorld(const glm::vec3& objPosition) const; // 맵 OBJ 좌표 → 월드 좌표
    void DrawOrderTickets(int width, int height);
    void DrawShiftHud(int width, int height);
    void DrawCrosshair(int width, int height);
    // 점검용 캡처 모드: 환경 변수 CGFP_CAPTURE=<폴더>로 실행하면 플레이어를 앞·뒤에서 정해 둔 자세로 찍어
    // <폴더>/player_*.ppm으로 저장하고 종료한다 (팔 자세 같은 걸 실제 렌더링으로 확인할 때)
    void UpdateCapture(float deltaTime);
    void SaveCapture(int width, int height);
    std::string captureDir;
    size_t captureShot = 0;
    float captureTimer = 0.0f;
    bool captureSaveThisFrame = false;

    std::unique_ptr<Model> map;
    std::unique_ptr<Model> sodaDispenser;
    glm::mat4 sodaDispenserMatrix{1.0f};
    std::unique_ptr<Model> drinkShelf;
    glm::mat4 drinkShelfMatrix{1.0f};
    std::unique_ptr<Mesh> ingredientBoxMesh;
    glm::mat4 mapMatrix{ 1.0f };
    glm::vec3 mapCenter{ 0.0f };
    float mapScale = 1.0f;
    CollisionWorld collisions;
    std::vector<Collider> pickingWalls;
    Player player;
    Squidward squidward;
    OrderManager orderManager;
    Wallet wallet;
    const std::int64_t openingBalance;
    DayManager dayManager;
    double lastClockUpdate = 0.0;
    CustomerManager customerManager;
    UI ui;
    PauseMenu pauseMenu;
    InteractionSystem interactions;
    PickupObject* spatulaPickup = nullptr; // interactables가 소유하는 동안에만 유효
    std::optional<IngredientType> pendingIngredient;
    bool pendingTray = false;
    bool pendingCup = false;
    bool pendingFryBag = false;
    std::optional<CupAccessory> pendingCupAccessory;
    bool pendingPlate = false;
    bool squidwardLoaded = false;
    bool customersLoaded = false;
    bool loadRequested = false; // 첫 프레임은 화면을 먼저 그리고, 다음 Update에서 맵을 읽는다
    bool loadAttempted = false;
    bool paused = false;
    bool cursorCapturedBeforePause = true;
};
