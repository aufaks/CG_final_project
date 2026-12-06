#include "Object/InteractionSystem.h"
#include "Cooking/Grill.h"
#include "Cooking/CupStack.h"
#include "Cooking/CoralFryer.h"
#include "Cooking/SodaNozzle.h"
#include "Cooking/Plate.h"
#include "Cooking/PrettyBurgerMaker.h"
#include "Object/Door.h"
#include "Object/TrashBin.h"
#include "Object/ShopSign.h"
#include "Scene/KrustyKrabLayout.h"

#include <cassert>
#include <memory>

// 그래픽 문맥 없이 정리 규칙을 검증하기 위한 게임 외부 의존성 대체 구현.
Player::Player() = default;
Player::~Player() = default;
void Player::Update(float) {}
void Player::Teleport(const glm::vec3& feetPosition) { transform.position = feetPosition; }
void Player::Render(ShaderManager&) const {}
void Object::Render(ShaderManager&) const {}
Collider Object::GetWorldCollider() const { return {}; }
Mesh::~Mesh() = default;
SkinnedModel::~SkinnedModel() = default;
bool Model::LoadObj(const std::string&, bool) { return false; }
void Model::Draw(ShaderManager&, const glm::mat4&, const glm::vec3&, float) const {}
void ShaderManager::SetBool(const char*, bool) const {}
void ShaderManager::SetVec3(const char*, const glm::vec3&) const {}

namespace {
bool leftClick = false;
bool dropKey = false;
bool interactKey = false;
}

bool InputManager::GetMouseButtonDown(int button) { return button == GLFW_MOUSE_BUTTON_LEFT && leftClick; }
bool InputManager::GetKeyDown(int key) { return (key == GLFW_KEY_Q && dropKey) || (key == GLFW_KEY_E && interactKey); }

class TestTray : public TrayPickup {
public:
    using TrayPickup::TrayPickup;

    Collider GetWorldCollider() const override {
        return Collider::FromLocalBounds(glm::vec3(-0.225f, -0.06f, -0.16f),
            glm::vec3(0.225f, 0.11f, 0.16f), GetMatrix());
    }
};

class TestObject : public InteractableObject {
public:
    explicit TestObject(int& destroyedCount) : destroyedCount(destroyedCount) {}
    ~TestObject() override { assert(watched == nullptr); ++destroyedCount; }
    void OnObjectRemoving(const InteractableObject* object) override {
        if (watched == object) { watched = nullptr; ++notifications; }
    }
    void OnRemoved(Player& player) override {
        heldWasCleared = player.heldObject != this;
        assert(heldWasCleared);
        ++removedCalls;
    }
    const InteractableObject* watched = nullptr;
    int notifications = 0;
    int removedCalls = 0;
    bool heldWasCleared = false;
private:
    int& destroyedCount;
};

int main() {
    // 기름이 찬 동안에만 익고, 뜰채를 들면 조리가 멈춘다. 트레이 위 봉지에 익힘 상태를 보존한다.
    {
        Player player;
        const Collider bounds(glm::vec3(-0.1f), glm::vec3(0.1f));
        Fryer fryer(bounds, std::make_unique<Model>(), glm::mat4(1.0f));
        FryerValve valve(std::make_unique<Model>(), glm::mat4(1.0f), fryer);
        FryerBasket basket(std::make_unique<Model>(), glm::mat4(1.0f), fryer);
        Fryer otherWell(bounds, std::make_unique<Model>(), glm::mat4(1.0f));
        FryerValve otherValve(std::make_unique<Model>(), glm::mat4(1.0f), otherWell);
        FryerBasket otherBasket(std::make_unique<Model>(), glm::mat4(1.0f), otherWell);
        CoralPickup otherCoral(std::make_unique<Model>());
        otherCoral.OnInteract(player);
        assert(otherWell.ReceiveItem(player, otherCoral));
        otherValve.OnInteract(player);
        otherWell.Update(10.0f);
        assert(!fryer.HasOil() && otherWell.HasOil() && otherBasket.GetFryState() == CookState::Cooked);
        otherValve.OnInteract(player);
        CoralPickup coral(std::make_unique<Model>());
        coral.OnInteract(player);
        assert(fryer.CanReceiveItem(coral));
        assert(fryer.ReceiveItem(player, coral));
        assert(coral.IsDestroyed() && !player.heldObject && basket.HasCoral());
        assert(!fryer.CanReceiveItem(coral));
        fryer.Update(30.0f);
        assert(basket.GetFryState() == CookState::Raw);
        valve.OnInteract(player);
        assert(fryer.HasOil());
        fryer.Update(6.0f);
        valve.OnInteract(player);
        assert(!fryer.HasOil());
        fryer.Update(30.0f);
        assert(basket.GetFryState() == CookState::Raw);
        valve.OnInteract(player);
        fryer.Update(4.0f);
        assert(basket.GetFryState() == CookState::Cooked);

        basket.OnPrimaryInteract(player);
        assert(player.heldObject == &basket && !fryer.GetBasket() && basket.HasCoral());
        fryer.Update(30.0f);
        assert(basket.GetFryState() == CookState::Cooked);
        FryBag bag(std::make_unique<Model>());
        assert(basket.CanUseOn(player, bag)); // 트레이에 올리지 않은 봉투에도 담을 수 있다
        TrayPickup tray(std::make_unique<Model>());
        player.heldObject = nullptr;
        bag.OnInteract(player);
        bag.UseOn(player, &tray);
        assert(tray.GetFryBag() == &bag && !player.heldObject);

        basket.OnInteract(player);
        assert(basket.CanUseOn(player, bag) && bag.CanFocus(player));
        basket.UseOn(player, &bag);
        assert(!basket.HasCoral() && player.heldObject == &basket && bag.GetFryState() == CookState::Cooked);
        assert(!basket.CanUseOn(player, bag));
        assert(fryer.ReceiveItem(player, basket) && !player.heldObject && fryer.GetBasket() == &basket);

        CoralPickup nextCoral(std::make_unique<Model>());
        nextCoral.OnInteract(player);
        assert(fryer.ReceiveItem(player, nextCoral));
        fryer.Update(18.0f);
        assert(basket.GetFryState() == CookState::Burnt);
        basket.OnInteract(player);
        basket.Discard();
        assert(!basket.HasCoral() && fryer.GetBasket() == &basket);
    }

    // 이쁜이 버거로 바꿔도 접시와 재료를 유지하고 매번 새 색을 고른다.
    {
        Player player;
        player.camera.position = glm::vec3(-1, 0, 0);
        player.camera.yaw = 0.0f;
        InteractionSystem interactions;
        interactions.Add(std::make_unique<PrettyBurgerMaker>(std::make_unique<Model>(), glm::mat4(1.0f)));

        PlatePickup plate(std::make_unique<Model>());
        plate.OnInteract(player);
        interactions.Update(player, true, 1.5f);
        assert(interactions.GetHint(player) == InteractionSystem::Hint::None);
        assert(!plate.RecolorBurger());

        const auto model = std::make_shared<Model>();
        plate.AddIngredient(model, Ingredient(IngredientType::Bottom_Bun));
        Ingredient patty(IngredientType::Patty);
        patty.AdvanceCooking(Ingredient::kCookedSeconds);
        plate.AddIngredient(model, patty);
        assert(!plate.HasBurger());
        plate.AddIngredient(model, Ingredient(IngredientType::Top_Bun));
        assert(plate.HasBurger() && !plate.GetPrettyColor());
        interactions.Update(player, true, 1.5f);
        assert(interactions.GetHint(player) == InteractionSystem::Hint::LeftClick);

        leftClick = true;
        interactions.Update(player, true, 1.5f);
        const auto firstColor = plate.GetPrettyColor();
        assert(firstColor && player.heldObject == &plate);
        interactions.Update(player, true, 1.5f);
        leftClick = false;
        assert(plate.GetPrettyColor() && plate.GetPrettyColor() != firstColor);
        const auto& ingredients = plate.GetBurgerData().GetIngredients();
        assert(ingredients.size() == 3 && ingredients[1].cookState == CookState::Cooked);
    }

    // 빈 컵에만 콜라를 담을 수 있고 컵을 버리거나 내려놓기 전까지 손에 남는다.
    {
        using Hint = InteractionSystem::Hint;
        Player player;
        player.camera.position = glm::vec3(-1, 0, 0);
        player.camera.yaw = 0.0f;
        InteractionSystem interactions;
        interactions.Add(std::make_unique<SodaNozzle>(Collider(glm::vec3(-0.1f), glm::vec3(0.1f)),
            std::make_shared<Model>()));

        interactions.Update(player, true, 1.5f);
        assert(interactions.GetHint(player) == Hint::None);
        CupPickup cup(std::make_unique<Model>());
        cup.OnInteract(player);
        interactions.Update(player, true, 1.5f);
        assert(interactions.GetHint(player) == Hint::LeftClick && !cup.HasCola());

        leftClick = true;
        interactions.Update(player, true, 1.5f);
        leftClick = false;
        assert(cup.HasCola() && player.heldObject == &cup);
        assert(interactions.GetHint(player) == Hint::None);

        TrayPickup tray(std::make_unique<Model>());
        auto lid = std::make_unique<CupAccessoryPickup>(CupAccessory::Lid, std::make_unique<Model>());
        auto straw = std::make_unique<CupAccessoryPickup>(CupAccessory::Straw, std::make_unique<Model>());
        assert(cup.CanReceiveItem(*lid)); // 트레이 밖에서도 뚜껑을 끼울 수 있다
        assert(!cup.CanReceiveItem(*straw));
        cup.UseOn(player, &tray);
        assert(cup.HasCola() && tray.GetCup() == &cup && player.heldObject == nullptr);
        assert(!cup.IsDrinkComplete() && !cup.CanReceiveItem(*straw));

        lid->OnInteract(player);
        assert(cup.CanFocus(player) && cup.CanReceiveItem(*lid));
        assert(cup.ReceiveItem(player, *lid) && lid->IsDestroyed() && !player.heldObject);
        assert(!cup.IsDrinkComplete() && cup.CanReceiveItem(*straw));

        straw->OnInteract(player);
        assert(cup.CanFocus(player) && cup.ReceiveItem(player, *straw));
        assert(straw->IsDestroyed() && !player.heldObject && cup.IsDrinkComplete());
        assert(!cup.CanReceiveItem(*lid) && !cup.CanReceiveItem(*straw));

        cup.OnInteract(player);
        assert(player.heldObject == &cup && !tray.GetCup() && cup.IsDrinkComplete());
    }

    // 조준점 안내는 현재 손 상태에서 실행할 수 있는 입력만 알려 준다.
    {
        using Hint = InteractionSystem::Hint;
        Player player;
        player.camera.position = glm::vec3(-1, 0, 0);
        player.camera.yaw = 0.0f;
        InteractionSystem interactions;
        interactions.Add(std::make_unique<Door>(Collider(glm::vec3(-0.1f), glm::vec3(0.1f))));
        const auto hint = [&] {
            interactions.Update(player, true, 1.5f);
            return interactions.GetHint(player);
        };
        assert(hint() == Hint::InteractKey);
        interactions.Clear(player);
        assert(hint() == Hint::None);

        interactions.Add(std::make_unique<TrayStack>(std::make_unique<Model>(), glm::mat4(1.0f), [] {}));
        assert(hint() == Hint::LeftClick);
        CupPickup cup(std::make_unique<Model>());
        player.heldObject = &cup;
        assert(hint() == Hint::None);

        interactions.Clear(player);
        auto tray = std::make_unique<TrayPickup>(std::make_unique<Model>());
        auto* trayPtr = tray.get();
        interactions.Add(std::move(tray));
        assert(hint() == Hint::LeftClick);
        assert(trayPtr->SetCup(&cup));
        assert(hint() == Hint::None);

        player.heldObject = nullptr;
        interactions.Clear(player);
        auto patty = std::make_unique<IngredientPickup>(IngredientType::Patty, std::make_unique<Model>());
        patty->PlaceOnGrill(glm::vec3(0.0f));
        interactions.Add(std::move(patty));
        assert(hint() == Hint::None);
        SpatulaPickup spatula(std::make_unique<Model>(), glm::mat4(1.0f));
        player.heldObject = &spatula;
        assert(hint() == Hint::LeftClick);
        player.heldObject = nullptr;
        interactions.Clear(player);
    }

    // 영업 표지판은 안쪽에서 열고, 영업 중에 다시 뒤집으면 일찍 마감한다. 마감 시각에도 자동으로 닫힌다.
    {
        DayManager day;
        Player player;
        InteractionSystem interactions;
        auto sign = std::make_unique<ShopSign>(std::make_unique<Model>(), glm::mat4(1.0f), day);
        auto* signPtr = sign.get();
        interactions.Add(std::move(sign));
        const auto pressE = [&] {
            interactKey = true;
            interactions.Update(player, true, 1.5f);
            interactKey = false;
        };

        player.camera.position = glm::vec3(0, 0, -1);
        player.camera.yaw = 90.0f;
        pressE();
        day.Update(60);
        assert(!day.IsOpen() && day.GetClockText() == "AM 09:00");
        assert(signPtr->GetMatrix() == glm::mat4(1.0f));

        player.camera.position.z = 1.0f;
        player.camera.yaw = -90.0f;
        pressE();
        assert(day.IsOpen() && signPtr->GetMatrix()[2].z < -0.99f);
        day.Update(30);
        assert(day.GetClockText() == "AM 10:00");

        pressE(); // 영업 중에 다시 뒤집으면 일찍 마감: 시계가 멈추고 그날은 다시 열 수 없다
        assert(!day.IsOpen() && day.IsFinished() && signPtr->GetMatrix() == glm::mat4(1.0f));
        day.Update(60);
        assert(day.GetClockText() == "AM 10:00");
        pressE();
        assert(!day.IsOpen() && interactions.Focused() == nullptr);
        day.Open();
        assert(!day.IsOpen());
    }
    {
        DayManager day;
        day.Open();
        day.Update(DayManager::kShiftSeconds);
        assert(!day.IsOpen() && day.IsFinished() && day.GetClockText() == "PM 09:00");
        day.Open();
        day.Update(60);
        assert(!day.IsOpen() && day.GetClockText() == "PM 09:00");
    }

    // 벽 뒤의 오브젝트와 트레이 내용물은 선택할 수 없고 벽 앞의 대상은 집을 수 있다.
    {
        Player player;
        player.camera.position = glm::vec3(0.0f);
        player.camera.yaw = 0.0f;
        InteractionSystem interactions;

        const std::vector<Collider> walls{Collider(glm::vec3(0.6f, -0.5f, -0.5f),
            glm::vec3(0.7f, 0.5f, 0.5f))};
        const auto position = [](float x, float y = 0.0f) {
            return glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f));
        };
        auto hidden = std::make_unique<PickupObject>(std::make_unique<Model>(), position(1.0f));
        auto* hiddenPtr = hidden.get();
        interactions.Add(std::move(hidden));
        leftClick = true;
        interactions.Update(player, true, 1.5f, walls);
        assert(interactions.Focused() == nullptr && player.heldObject == nullptr);

        auto tray = std::make_unique<TestTray>(std::make_unique<Model>());
        auto* trayPtr = tray.get();
        TrayPlacementSurface surface(Collider{}, glm::vec3(0.65f, -0.024f, 0.0f));
        player.heldObject = trayPtr;
        trayPtr->UseOn(player, &surface);
        auto cup = std::make_unique<CupPickup>(std::make_unique<Model>());
        player.heldObject = cup.get();
        cup->UseOn(player, trayPtr);

        player.camera.position.z = TrayPickup::kCupOffsetZ;
        interactions.Add(std::move(tray));
        interactions.Add(std::move(cup));
        interactions.Update(player, true, 1.5f, walls);
        assert(player.heldObject == trayPtr);
        player.heldObject = nullptr;

        player.camera.position = glm::vec3(0.0f);
        auto visible = std::make_unique<PickupObject>(std::make_unique<Model>(), position(0.25f));
        auto* visiblePtr = visible.get();
        interactions.Add(std::move(visible));
        interactions.Update(player, true, 1.5f, walls);
        assert(player.heldObject == visiblePtr);
        leftClick = false;
        player.heldObject = nullptr;
        interactions.Update(player, true, 1.5f);
        assert(interactions.Focused() != nullptr && interactions.Contains(hiddenPtr));
    }

    // 실제 홀·창고·사장실 문 피킹 범위는 양쪽 모두 벽보다 먼저 맞는다.
    {
        using namespace KrustyKrabLayout;
        const auto checkDoor = [](const DoorLayout& layout, const CollisionRect& wall, bool alongX) {
            constexpr float scale = 0.2f;
            const glm::vec3 center = (layout.min + layout.max) * 0.5f;
            const auto local = [&](const glm::vec3& point) { return (point - center) * scale; };
            const std::vector<Collider> walls{Collider(local(glm::vec3(wall.minX, kFloorY, wall.minZ)),
                local(glm::vec3(wall.maxX, -109.0f, wall.maxZ)))};
            Player player;
            InteractionSystem interactions;
            auto door = std::make_unique<Door>(Collider(local(layout.min), local(layout.max)));
            auto* doorPtr = door.get();
            interactions.Add(std::move(door));
            const glm::vec3 axis = alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
            bool expectedOpen = false;
            for (float side : {-1.0f, 1.0f}) { // 양쪽에서 E를 누를 때마다 열림·닫힘이 바뀐다
                player.camera.position = axis * side;
                player.camera.yaw = alongX ? (side < 0 ? 0.0f : 180.0f) : (side < 0 ? 90.0f : -90.0f);
                interactKey = true;
                interactions.Update(player, true, 1.5f, walls);
                interactKey = false;
                expectedOpen = !expectedOpen;
                assert(interactions.Focused() == doorPtr && doorPtr->IsOpen() == expectedOpen);
            }
        };
        checkDoor(kHallDoor, kCollisionRects[3], false);
        checkDoor(kStorageDoor, kCollisionRects[6], false);
        checkDoor(kOfficeDoor, kCollisionRects[5], true);
    }

    // 쓰레기통으로 버리면 소모품은 제거되고 하나뿐인 도구는 제자리로 돌아간다.
    {
        Player player;
        player.camera.position = glm::vec3(-1.0f, 0.0f, 0.0f);
        player.camera.yaw = 0.0f;
        InteractionSystem interactions;
        interactions.Add(std::make_unique<TrashBin>(std::make_unique<Model>(), glm::mat4(1.0f)));
        auto discard = [&](PickupObject& item) {
            item.OnPrimaryInteract(player);
            assert(player.heldObject == &item);
            item.UpdateHeld(player);
            leftClick = true;
            interactions.Update(player, true, 1.5f);
            leftClick = false;
            assert(player.heldObject == nullptr);
        };

        auto tray = std::make_unique<TrayPickup>(std::make_unique<Model>());
        auto plate = std::make_unique<PlatePickup>(std::make_unique<Model>());
        auto cup = std::make_unique<CupPickup>(std::make_unique<Model>());
        auto* trayPtr = tray.get();
        auto* platePtr = plate.get();
        auto* cupPtr = cup.get();
        platePtr->OnPrimaryInteract(player);
        platePtr->UseOn(player, trayPtr);
        cupPtr->OnPrimaryInteract(player);
        cupPtr->UseOn(player, trayPtr);
        assert(trayPtr->GetPlate() == platePtr && trayPtr->GetCup() == cupPtr);

        auto lettuce = std::make_unique<IngredientPickup>(IngredientType::Lettuce, std::make_unique<Model>());
        auto* lettucePtr = lettuce.get();
        std::weak_ptr<const Model> plateIngredient = lettucePtr->GetSharedModel();
        lettucePtr->OnPrimaryInteract(player);
        lettucePtr->UseOn(player, platePtr);
        interactions.Add(std::move(lettuce));
        interactions.Add(std::move(tray));
        interactions.Add(std::move(plate));
        interactions.Add(std::move(cup));
        discard(*trayPtr);
        assert(interactions.Objects().size() == 1 && plateIngredient.expired());

        const glm::mat4 home = glm::translate(glm::mat4(1.0f), glm::vec3(3.0f, 2.0f, -4.0f));
        auto spatula = std::make_unique<SpatulaPickup>(std::make_unique<Model>(), home);
        auto sauce = std::make_unique<IngredientPickup>(IngredientType::Ketchup, std::make_unique<Model>(), home);
        auto* spatulaPtr = spatula.get();
        auto* saucePtr = sauce.get();
        spatulaPtr->ReturnHereOnDiscard();
        saucePtr->ReturnHereOnDiscard();
        interactions.Add(std::move(spatula));
        interactions.Add(std::move(sauce));

        auto patty = std::make_unique<IngredientPickup>(IngredientType::Patty, std::make_unique<Model>());
        auto* pattyPtr = patty.get();
        pattyPtr->PlaceOnGrill(glm::vec3(0.0f));
        spatulaPtr->UseOn(player, pattyPtr);
        assert(spatulaPtr->GetPatty() == pattyPtr);
        interactions.Add(std::move(patty));
        discard(*spatulaPtr);
        assert(spatulaPtr->GetPatty() == nullptr && interactions.Objects().size() == 3);
        assert(spatulaPtr->GetMatrix() == home);

        discard(*saucePtr);
        assert(saucePtr->GetMatrix() == home && interactions.Contains(saucePtr));
        discard(*saucePtr);
        assert(saucePtr->GetMatrix() == home && interactions.Objects().size() == 3);
    }

    {
        Player player;
        InteractionSystem interactions;
        const glm::vec3 inReach = player.camera.position + player.camera.GetForward();
        const glm::mat4 stackPosition = glm::translate(glm::mat4(1.0f), inReach);
        bool plateRequested = false;
        interactions.Add(std::make_unique<TrayStack>(std::make_unique<Model>(), stackPosition,
            [&] { plateRequested = true; }, 4, 0.024f));

        leftClick = true;
        interactions.Update(player, true, 1.5f);
        leftClick = false;
        assert(plateRequested);

        auto plate = std::make_unique<PlatePickup>(std::make_unique<Model>());
        auto* heldPlate = plate.get();
        plate->OnInteract(player);
        interactions.Add(std::move(plate));
        interactions.Update(player, true, 1.5f);
        assert(player.heldObject == heldPlate);

        const glm::vec4 screen = player.camera.GetProjectionMatrix(16.0f / 9.0f) *
            player.camera.GetViewMatrix() * heldPlate->GetMatrix()[3];
        assert(screen.w > 0.0f && std::abs(screen.x) < screen.w && std::abs(screen.y) < screen.w);

        dropKey = true;
        interactions.Update(player, true, 1.5f);
        dropKey = false;
        assert(player.heldObject == nullptr);

        int cupsRequested = 0;
        interactions.Add(std::make_unique<CupStack>(std::make_unique<Model>(), stackPosition,
            [&] { ++cupsRequested; }));
        leftClick = true;
        interactions.Update(player, true, 1.5f);
        leftClick = false;
        assert(cupsRequested == 1);
    }
    Player player;
    // 컵 더미는 트레이처럼 선택하면 꺼내기 요청을 보내고, 컵은 들 수 있다.
    int cupsRequested = 0;
    CupStack cupStack(std::make_unique<Model>(), glm::mat4(1.0f), [&] { ++cupsRequested; });
    cupStack.OnPrimaryInteract(player);
    assert(cupsRequested == 1);
    CupPickup cup(std::make_unique<Model>());
    cup.OnInteract(player);
    assert(player.heldObject == &cup);
    TrayPickup cupTray(std::make_unique<Model>());
    cup.UseOn(player, &cupTray);
    assert(player.heldObject == nullptr);
    assert(cup.GetTray() == &cupTray && cupTray.GetCup() == &cup);
    assert(std::abs(cup.GetMatrix()[3].x - TrayPickup::kCupOffsetX) < 0.001f);
    assert(std::abs(cup.GetMatrix()[3].z - TrayPickup::kCupOffsetZ) < 0.001f);
    assert(TrayPickup::kBurgerOffsetX < 0 && TrayPickup::kCupOffsetZ < 0);
    TrayPlacementSurface cupSurface(Collider(glm::vec3(-10), glm::vec3(10)), glm::vec3(2, 0, 0));
    player.heldObject = &cupTray;
    cupTray.UseOn(player, &cupSurface);
    cup.Update(0.01f);
    assert(player.heldObject == nullptr && std::abs(cup.GetMatrix()[3].x - (2.0f + TrayPickup::kCupOffsetX)) < 0.001f);
    CupPickup secondCup(std::make_unique<Model>());
    player.heldObject = &secondCup;
    secondCup.UseOn(player, &cupTray);
    assert(player.heldObject == &secondCup && cupTray.GetCup() == &cup);
    assert(!cup.CanFocus(player));
    player.heldObject = nullptr;
    cup.OnInteract(player);
    assert(player.heldObject == &cup && cup.GetTray() == nullptr && cupTray.GetCup() == nullptr);
    player.heldObject = nullptr;
    // 사장실 문: E로 열면 경첩을 축으로 돌고 문 자리가 뚫리며, 다시 누르면 닫혀 막힌다.
    {
        const auto& office = KrustyKrabLayout::kOfficeDoor;
        CollisionWorld doorWorld;
        const size_t gate = doorWorld.AddGate(Collider(office.min, office.max));
        DoorSwing swing;
        swing.hinge = glm::vec3(office.hinge.x, 0.0f, office.hinge.y);
        swing.openDegrees = office.openDegrees;
        Door officeDoor(Collider(office.min, office.max), nullptr, swing, &doorWorld, gate);
        const glm::vec3 kitchenSide = office.first;
        const glm::vec3 through(office.second.x - office.first.x, 0.0f, 0.0f);
        assert(doorWorld.Move(kitchenSide, through, 0.5f, 1.0f).x < office.min.x); // 닫힘: 막힌다
        const glm::vec3 position = player.transform.position;
        officeDoor.OnInteract(player);
        assert(officeDoor.IsOpen() && player.transform.position == position); // 순간이동하지 않는다
        assert(doorWorld.Move(kitchenSide, through, 0.5f, 1.0f).x > office.max.x); // 열림: 지나간다
        officeDoor.Update(Door::kSwingSeconds * 0.5f);
        assert(officeDoor.GetAngle() > 0.0f && officeDoor.GetAngle() < office.openDegrees);
        officeDoor.Update(Door::kSwingSeconds);
        assert(std::abs(officeDoor.GetAngle() - office.openDegrees) < 0.001f);
        // 경첩은 돌아도 제자리에 있다
        const glm::vec3 hinge = glm::vec3(officeDoor.GetMatrix() * glm::vec4(swing.hinge, 1.0f));
        assert(glm::length(hinge - swing.hinge) < 0.001f);
        officeDoor.OnInteract(player);
        assert(!officeDoor.IsOpen());
        assert(doorWorld.Move(kitchenSide, through, 0.5f, 1.0f).x < office.min.x);
        officeDoor.Update(Door::kSwingSeconds);
        assert(std::abs(officeDoor.GetAngle()) < 0.001f);
    }
    // 놓은 위치에서 낙하하고 바닥에 멈추며 다시 집을 수 있다.
    auto fallingItem = std::make_unique<PickupObject>(std::make_unique<Model>(), glm::mat4(1.0f));
    const glm::mat4 hand = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    fallingItem->StartFalling(hand, 0.0f, nullptr);
    assert(std::abs(fallingItem->GetMatrix()[3].y - 1.0f) < 0.001f);
    fallingItem->Update(0.1f);
    assert(fallingItem->GetMatrix()[3].y < 1.0f && fallingItem->GetMatrix()[3].y > 0.9f);
    fallingItem->Update(1.0f);
    assert(std::abs(fallingItem->GetMatrix()[3].y) < 0.001f);
    fallingItem->OnInteract(player);
    assert(player.heldObject == fallingItem.get());
    player.heldObject = nullptr;
    // 낙하와 충돌 직후에는 각도를 유지하고, 충돌 후에 뒤집개가 눕는다.
    SpatulaPickup fallingSpatula(std::make_unique<Model>(), glm::mat4(1.0f));
    const glm::mat4 tilted = hand * glm::rotate(glm::mat4(1.0f), glm::radians(30.0f), glm::vec3(0, 0, 1));
    fallingSpatula.StartFalling(tilted, 0.0f, nullptr);
    fallingSpatula.Update(0.1f);
    assert(std::abs(fallingSpatula.GetMatrix()[0].y - tilted[0].y) < 0.001f);
    fallingSpatula.Update(1.0f);
    assert(std::abs(fallingSpatula.GetMatrix()[0].y - tilted[0].y) < 0.001f);
    fallingSpatula.Update(0.15f);
    assert(std::abs(fallingSpatula.GetMatrix()[2].y) > 0.01f);
    assert(fallingSpatula.GetMatrix()[1].x * tilted[1].x > 0.0f);
    assert(std::abs(fallingSpatula.GetMatrix()[1].y) < std::abs(tilted[1].y));
    fallingSpatula.Update(0.3f);
    assert(std::abs(std::abs(fallingSpatula.GetMatrix()[2].y) - 1.0f) < 0.001f);
    assert(fallingSpatula.GetMatrix()[1].x * tilted[1].x > 0.0f);
    // 반대로 기울어진 경우에도 기울어진 쪽으로 쓰러진다.
    const glm::mat4 tiltedOther = hand * glm::rotate(glm::mat4(1.0f), glm::radians(-30.0f), glm::vec3(0, 0, 1));
    fallingSpatula.StartFalling(tiltedOther, 0.0f, nullptr);
    fallingSpatula.Update(1.0f);
    fallingSpatula.Update(0.4f);
    assert(fallingSpatula.GetMatrix()[1].x * tiltedOther[1].x > 0.0f);
    CollisionWorld fallingWorld;
    const Collider counter(glm::vec3(-1, 0, -1), glm::vec3(1, 0.5f, 1));
    fallingWorld.AddSupport(counter);
    fallingWorld.AddDropObstacle(counter);
    fallingItem->StartFalling(hand, 0.0f, &fallingWorld, glm::vec3(0, 1.2f, 0));
    fallingItem->Update(1.0f);
    assert(std::abs(fallingItem->GetMatrix()[3].y - 0.5f) < 0.001f);
    InteractionSystem interactions;
    int destroyed = 0;
    auto owner = std::make_unique<TestObject>(destroyed);
    auto target = std::make_unique<TestObject>(destroyed);
    TestObject* ownerPtr = owner.get();
    TestObject* targetPtr = target.get();
    ownerPtr->watched = targetPtr;
    player.heldObject = targetPtr;
    interactions.Add(std::move(owner));
    interactions.Add(std::move(target));

    targetPtr->Destroy();
    interactions.RemoveDestroyed(player);
    assert(destroyed == 1);
    assert(player.heldObject == nullptr);
    assert(ownerPtr->watched == nullptr);
    assert(ownerPtr->notifications == 1);
    assert(interactions.Objects().size() == 1);
    assert(interactions.Contains(ownerPtr));

    // 전체 정리 때도 서로의 참조를 먼저 끊고 파괴한다.
    auto second = std::make_unique<TestObject>(destroyed);
    ownerPtr->watched = second.get();
    second->watched = ownerPtr;
    interactions.Add(std::move(second));
    interactions.Clear(player);
    assert(destroyed == 3);
    assert(interactions.Objects().empty());
    assert(player.heldObject == nullptr);

    // 재료는 접시에만 올릴 수 있고, 접시가 트레이에서 분리되어도 재료가 유지된다.
    auto tray = std::make_unique<TestTray>(std::make_unique<Model>());
    auto plate = std::make_unique<PlatePickup>(std::make_unique<Model>());
    auto drink = std::make_unique<CupPickup>(std::make_unique<Model>());
    auto ingredient = std::make_unique<IngredientPickup>(IngredientType::Lettuce, std::make_unique<Model>());
    auto* trayPtr = tray.get();
    auto* platePtr = plate.get();
    auto* drinkPtr = drink.get();
    auto* ingredientPtr = ingredient.get();
    std::weak_ptr<const Model> ingredientModel = ingredientPtr->GetSharedModel();
    interactions.Add(std::move(tray));
    interactions.Add(std::move(plate));
    interactions.Add(std::move(drink));
    interactions.Add(std::move(ingredient));

    player.heldObject = ingredientPtr;
    ingredientPtr->UseOn(player, trayPtr);
    assert(player.heldObject == ingredientPtr && !ingredientPtr->IsDestroyed());

    player.heldObject = platePtr;
    platePtr->UseOn(player, trayPtr);
    assert(player.heldObject == nullptr && trayPtr->GetPlate() == platePtr);
    player.heldObject = drinkPtr;
    drinkPtr->UseOn(player, trayPtr);
    assert(player.heldObject == nullptr && trayPtr->GetCup() == drinkPtr);

    player.heldObject = ingredientPtr;
    ingredientPtr->UseOn(player, platePtr);
    interactions.RemoveDestroyed(player);
    assert(player.heldObject == nullptr && !ingredientModel.expired());
    assert(platePtr->GetBurgerData().GetIngredients().size() == 1);
    assert(platePtr->GetBurgerData().GetIngredients()[0].type == IngredientType::Lettuce);

    Grill plateGrill(Collider{}, {glm::vec3(0)});
    SpatulaPickup plateSpatula(std::make_unique<Model>(), glm::mat4(1.0f));
    auto cookedPatty = std::make_unique<IngredientPickup>(IngredientType::Patty, std::make_unique<Model>());
    auto* cookedPattyPtr = cookedPatty.get();
    interactions.Add(std::move(cookedPatty));
    assert(plateGrill.PlacePatty(*cookedPattyPtr));
    cookedPattyPtr->Update(10.0f);
    plateSpatula.UseOn(player, cookedPattyPtr);
    plateSpatula.UseOn(player, trayPtr);
    assert(plateSpatula.GetPatty() == cookedPattyPtr);
    plateSpatula.UseOn(player, platePtr);
    assert(plateSpatula.GetPatty() == nullptr);
    assert(platePtr->GetBurgerData().GetIngredients().size() == 2);
    assert(platePtr->GetBurgerData().GetIngredients()[1].type == IngredientType::Patty);
    interactions.RemoveDestroyed(player);

    const glm::mat4 plateOffset = glm::inverse(trayPtr->GetMatrix()) * platePtr->GetMatrix();
    const glm::mat4 drinkOffset = glm::inverse(trayPtr->GetMatrix()) * drinkPtr->GetMatrix();
    trayPtr->OnPrimaryInteract(player);
    trayPtr->UpdateHeld(player);
    assert(player.heldObject == trayPtr);
    trayPtr->Drop(player);
    trayPtr->Update(0.1f);
    assert(player.heldObject == nullptr);
    assert(glm::distance(platePtr->GetMatrix()[3], (trayPtr->GetMatrix() * plateOffset)[3]) < 0.001f);
    assert(glm::distance(drinkPtr->GetMatrix()[3], (trayPtr->GetMatrix() * drinkOffset)[3]) < 0.001f);

    // 조준점이 트레이와 내용물에 모두 닿으면 접시나 컵을 먼저 집는다.
    player.camera.yaw = -90.0f;
    player.camera.pitch = 0.0f;
    player.camera.useLookAt = false;
    auto clickAt = [&](const glm::vec3& target) {
        player.camera.position = target - player.camera.GetForward() * 0.8f;
        leftClick = true;
        interactions.Update(player, true, 1.5f);
        leftClick = false;
    };
    clickAt(glm::vec3(platePtr->GetMatrix()[3]));
    assert(player.heldObject == platePtr && trayPtr->GetPlate() == nullptr);
    assert(trayPtr->GetCup() == drinkPtr && !ingredientModel.expired());
    dropKey = true;
    interactions.Update(player, true, 1.5f);
    dropKey = false;
    platePtr->Update(0.1f);
    assert(player.heldObject == nullptr && !ingredientModel.expired());
    clickAt(glm::vec3(drinkPtr->GetMatrix()[3]));
    assert(player.heldObject == drinkPtr && trayPtr->GetCup() == nullptr);
    player.heldObject = nullptr;
    clickAt(glm::vec3(trayPtr->GetMatrix()[3]));
    assert(player.heldObject == trayPtr);
    player.heldObject = nullptr;

    player.heldObject = platePtr;
    platePtr->UseOn(player, trayPtr);
    trayPtr->Destroy();
    interactions.RemoveDestroyed(player);
    assert(platePtr->GetSupport() == nullptr && !ingredientModel.expired());
    platePtr->Destroy();
    interactions.RemoveDestroyed(player);
    assert(ingredientModel.expired());
    interactions.Clear(player);

    // 그릴과 뒤집개가 참조하는 패티가 제거되면 두 참조가 모두 안전하게 해제된다.
    auto grill = std::make_unique<Grill>(Collider{}, std::vector<glm::vec3>{glm::vec3(0)});
    auto spatula = std::make_unique<SpatulaPickup>(std::make_unique<Model>(), glm::mat4(1.0f));
    auto patty = std::make_unique<IngredientPickup>(IngredientType::Patty, std::make_unique<Model>());
    Grill* grillPtr = grill.get();
    SpatulaPickup* spatulaPtr = spatula.get();
    IngredientPickup* pattyPtr = patty.get();
    interactions.Add(std::move(grill));
    interactions.Add(std::move(spatula));
    interactions.Add(std::move(patty));
    assert(grillPtr->PlacePatty(*pattyPtr));
    spatulaPtr->UseOn(player, pattyPtr);
    assert(spatulaPtr->GetPatty() == pattyPtr);
    pattyPtr->Destroy();
    interactions.RemoveDestroyed(player);
    assert(spatulaPtr->GetPatty() == nullptr);
    auto replacement = std::make_unique<IngredientPickup>(IngredientType::Patty, std::make_unique<Model>());
    IngredientPickup* replacementPtr = replacement.get();
    interactions.Add(std::move(replacement));
    assert(grillPtr->PlacePatty(*replacementPtr));
    spatulaPtr->UseOn(player, replacementPtr);
    assert(replacementPtr->IsOnSpatula());
    player.heldObject = spatulaPtr;
    spatulaPtr->Destroy();
    interactions.RemoveDestroyed(player);
    assert(player.heldObject == nullptr);
    assert(!replacementPtr->IsOnSpatula());
    assert(!replacementPtr->IsOnGrill());
    assert(interactions.Contains(replacementPtr));
    interactions.Clear(player);

    // 設置されたトレイの削除後は、同じ作業台に別のトレイを置ける。
    auto surface = std::make_unique<TrayPlacementSurface>(
        Collider(glm::vec3(-1.0f), glm::vec3(1.0f)), glm::vec3(0.0f));
    auto firstTray = std::make_unique<TrayPickup>(std::make_unique<Model>());
    auto nextTray = std::make_unique<TrayPickup>(std::make_unique<Model>());
    TrayPlacementSurface* surfacePtr = surface.get();
    TrayPickup* firstTrayPtr = firstTray.get();
    TrayPickup* nextTrayPtr = nextTray.get();
    interactions.Add(std::move(surface));
    interactions.Add(std::move(firstTray));
    interactions.Add(std::move(nextTray));
    player.heldObject = firstTrayPtr;
    firstTrayPtr->UseOn(player, surfacePtr);
    assert(player.heldObject == nullptr);
    player.heldObject = nextTrayPtr;
    assert(!surfacePtr->CanFocus(player));
    firstTrayPtr->Destroy();
    interactions.RemoveDestroyed(player);
    assert(surfacePtr->CanFocus(player));
    interactions.Clear(player);

    // 접시 없이 아랫번 위에 바로 재료를 쌓고, 빈 아랫번은 접시에 올릴 수도 있다.
    auto bun = PlatePickup::MakeBottomBun(std::make_unique<Model>());
    auto lettuce = std::make_unique<IngredientPickup>(IngredientType::Lettuce, std::make_unique<Model>());
    auto* bunPtr = bun.get();
    auto* lettucePtr = lettuce.get();
    interactions.Add(std::move(bun));
    interactions.Add(std::move(lettuce));
    assert(bunPtr->IsBareBun() && bunPtr->GetBurgerData().GetIngredients().size() == 1);
    player.heldObject = lettucePtr;
    assert(lettucePtr->CanUseOn(player, *bunPtr));
    lettucePtr->UseOn(player, bunPtr);
    assert(!player.heldObject && !bunPtr->IsBareBun());
    assert(bunPtr->GetBurgerData().GetIngredients().size() == 2);
    assert(bunPtr->GetBurgerData().GetIngredients()[0].type == IngredientType::Bottom_Bun);
    assert(bunPtr->CanSecondaryInteract(player));
    bunPtr->OnSecondaryInteract(player);
    assert(player.heldObject == lettucePtr && bunPtr->IsBareBun());
    player.heldObject = nullptr;

    auto realPlate = std::make_unique<PlatePickup>(std::make_unique<Model>());
    auto* realPlatePtr = realPlate.get();
    interactions.Add(std::move(realPlate));
    player.heldObject = bunPtr;
    assert(bunPtr->CanUseOn(player, *realPlatePtr));
    bunPtr->UseOn(player, realPlatePtr);
    interactions.RemoveDestroyed(player);
    assert(!player.heldObject && !interactions.Contains(bunPtr));
    assert(realPlatePtr->GetBurgerData().GetIngredients().size() == 1);
    assert(realPlatePtr->GetBurgerData().GetIngredients()[0].type == IngredientType::Bottom_Bun);
    interactions.Clear(player);
}
