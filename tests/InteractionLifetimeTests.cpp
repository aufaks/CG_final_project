#include "Object/InteractionSystem.h"
#include "Cooking/Grill.h"
#include "Cooking/CupStack.h"
#include "Object/Door.h"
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
    assert(cupTray.GetBurgerData().IsEmpty());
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
    // 사장실 문 하나를 양쪽에서 사용하면 반대편으로 이동한다.
    const auto& office = KrustyKrabLayout::kOfficeDoor;
    Door officeDoor(Collider(office.min, office.max), office.first, office.second, nullptr);
    player.transform.position = office.first;
    officeDoor.OnInteract(player);
    assert(player.transform.position == office.second);
    officeDoor.OnInteract(player);
    assert(player.transform.position == office.first);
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

    // 트레이에 재료를 올린 뒤 재료 오브젝트를 정리해도 모델과 버거 데이터가 유지된다.
    auto tray = std::make_unique<TrayPickup>(std::make_unique<Model>());
    auto ingredient = std::make_unique<IngredientPickup>(IngredientType::Lettuce, std::make_unique<Model>());
    TrayPickup* trayPtr = tray.get();
    IngredientPickup* ingredientPtr = ingredient.get();
    std::weak_ptr<const Model> ingredientModel = ingredientPtr->GetSharedModel();
    interactions.Add(std::move(tray));
    interactions.Add(std::move(ingredient));
    player.heldObject = ingredientPtr;
    ingredientPtr->UseOn(player, trayPtr);
    interactions.RemoveDestroyed(player);
    assert(!ingredientModel.expired());
    assert(player.heldObject == nullptr);
    assert(trayPtr->GetBurgerData().GetIngredients().size() == 1);
    assert(trayPtr->GetBurgerData().GetIngredients()[0].type == IngredientType::Lettuce);
    trayPtr->Destroy();
    interactions.RemoveDestroyed(player);
    assert(ingredientModel.expired());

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
}
