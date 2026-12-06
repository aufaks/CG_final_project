#include "Order/ServeTarget.h"

#include <cassert>
#include <memory>
#include <vector>

// 그래픽 문맥 없이 서빙 판정을 검증하기 위한 게임 외부 의존성 대체 구현.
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
// 아랫번 - 패티 - 치즈 - 윗번, 케첩 한 번
const Recipe kRecipe{"치즈 버거", {IngredientType::Bottom_Bun, IngredientType::Patty, IngredientType::Cheese,
                                  IngredientType::Top_Bun}, true, 1, 0};

enum class PattyState { Cooked, Burnt };

// 주문대로 쌓는다. 아랫번 받침이면 아랫번은 이미 있다
void StackBurger(PlatePickup& plate, PattyState pattyState = PattyState::Cooked, bool withCheese = true) {
    const auto model = std::make_shared<Model>();
    if (!plate.IsBunBase()) plate.AddIngredient(model, Ingredient(IngredientType::Bottom_Bun));
    Ingredient patty(IngredientType::Patty);
    patty.AdvanceCooking(pattyState == PattyState::Cooked ? 10.0f : 100.0f);
    plate.AddIngredient(model, patty);
    if (withCheese) plate.AddIngredient(model, Ingredient(IngredientType::Cheese));
    plate.AddIngredient(model, Ingredient(IngredientType::Ketchup));
    plate.AddIngredient(model, Ingredient(IngredientType::Top_Bun));
}

// 손님 한 명이 앉은 자리 하나를 흉내 낸다
struct FakeSeat {
    bool waiting = true;
    const Recipe* recipe = &kRecipe;
    int served = 0;
    std::vector<ServeResult> results;

    ServeTarget MakeTarget() {
        ServeTarget::Hooks hooks;
        hooks.waitingOrder = [this]() { return waiting ? recipe : nullptr; };
        hooks.bounds = [] { return Collider(glm::vec3(-0.2f), glm::vec3(0.2f)); };
        hooks.serve = [this](ServeResult, TrayPickup&) { ++served; waiting = false; return false; }; // false: 트레이를 테이블에 놓지 않고 없앤다
        hooks.feedback = [this](ServeResult result) { results.push_back(result); };
        return ServeTarget(std::move(hooks));
    }
};

// 트레이를 손에 들고, 접시가 있으면 트레이에 올려 둔다
void HoldTray(Player& player, TrayPickup& tray, PlatePickup* plate) {
    player.heldObject = nullptr;
    if (plate) {
        plate->OnInteract(player);
        plate->UseOn(player, &tray);
        assert(tray.GetPlate() == plate && !player.heldObject);
    }
    tray.OnInteract(player);
    assert(player.heldObject == &tray);
}
} // namespace

int main() {
    // 판정 함수: 접시 → 빈 접시 → 재료 순서·익힘·소스까지 본다
    {
        BurgerData burger;
        assert(JudgeServing(nullptr, false, kRecipe) == ServeResult::NoPlate);
        assert(JudgeServing(&burger, false, kRecipe) == ServeResult::EmptyPlate);
        burger.AddIngredient(IngredientType::Bottom_Bun);
        burger.AddIngredient(IngredientType::Patty, CookState::Cooked);
        burger.AddIngredient(IngredientType::Cheese);
        burger.AddIngredient(IngredientType::Top_Bun);
        assert(JudgeServing(&burger, false, kRecipe) == ServeResult::WrongBurger); // 케첩이 빠졌다
        BurgerData saucy = burger;
        saucy.RemoveLast();
        saucy.AddIngredient(IngredientType::Ketchup);
        saucy.AddIngredient(IngredientType::Top_Bun);
        assert(JudgeServing(&saucy, false, kRecipe) == ServeResult::Perfect); // 주문 순서 그대로
        assert(JudgeServing(&saucy, true, kRecipe) == ServeResult::NoPlate); // 아랫번 받침은 접시가 아니다

        // 순서가 뒤죽박죽이어도 재료가 같으면 받는다 (팁은 없다)
        BurgerData mixed;
        mixed.AddIngredient(IngredientType::Bottom_Bun);
        mixed.AddIngredient(IngredientType::Cheese);
        mixed.AddIngredient(IngredientType::Ketchup);
        mixed.AddIngredient(IngredientType::Patty, CookState::Cooked);
        mixed.AddIngredient(IngredientType::Top_Bun);
        assert(JudgeServing(&mixed, false, kRecipe) == ServeResult::Served);
        BurgerData extra = mixed;
        extra.RemoveLast();
        extra.AddIngredient(IngredientType::Cheese); // 치즈가 하나 더
        extra.AddIngredient(IngredientType::Top_Bun);
        assert(JudgeServing(&extra, false, kRecipe) == ServeResult::WrongBurger);
        BurgerData raw;
        raw.AddIngredient(IngredientType::Bottom_Bun);
        raw.AddIngredient(IngredientType::Cheese);
        raw.AddIngredient(IngredientType::Ketchup);
        raw.AddIngredient(IngredientType::Patty, CookState::Raw);
        raw.AddIngredient(IngredientType::Top_Bun);
        assert(JudgeServing(&raw, false, kRecipe) == ServeResult::WrongBurger);

        // 함께 시킨 것: 버거가 맞아야 그다음 이쁜이 색 → 콜라 → 튀김을 본다. 안 시킨 걸 더 올린 건 괜찮다
        Recipe full = kRecipe;
        full.pretty = true;
        full.cola = true;
        full.side = SideOrder::CoralFries;
        TrayExtras extras;
        assert(JudgeTray(&mixed, false, extras, full) == ServeResult::NotPretty);
        assert(JudgeTray(&raw, false, extras, full) == ServeResult::WrongBurger); // 버거가 먼저
        extras.pretty = true;
        assert(JudgeTray(&mixed, false, extras, full) == ServeResult::MissingDrink);
        extras.cola = true;
        assert(JudgeTray(&mixed, false, extras, full) == ServeResult::WrongSide);
        extras.side = SideOrder::Fries; // 다른 튀김
        extras.sideCooked = true;
        assert(JudgeTray(&mixed, false, extras, full) == ServeResult::WrongSide);
        extras.side = SideOrder::CoralFries;
        extras.sideCooked = false; // 덜 익었거나 탔다
        assert(JudgeTray(&mixed, false, extras, full) == ServeResult::WrongSide);
        extras.sideCooked = true;
        assert(JudgeTray(&mixed, false, extras, full) == ServeResult::Served);
        assert(JudgeTray(&saucy, false, extras, full) == ServeResult::Perfect);
        assert(JudgeTray(&saucy, false, extras, kRecipe) == ServeResult::Perfect); // 더 올린 건 상관없다

        // 값과 기다리는 시간: 함께 시킨 게 많고 속재료가 많을수록 오른다
        assert(RecipePrice(full) == RecipePrice(kRecipe) + kPrettyPrice + kColaPrice + kCoralFriesPrice);
        // kRecipe: 속재료 2개(패티·치즈) + 소스 1번
        assert(OrderWaitSeconds(kRecipe) == kWaitBaseSeconds + 2 * kWaitPerFillingSeconds + kWaitPerSauceSeconds);
        assert(OrderWaitSeconds(full) == OrderWaitSeconds(kRecipe) + kWaitPrettySeconds + kWaitColaSeconds + kWaitSideSeconds);
        Recipe bigger = kRecipe;
        bigger.ingredients.insert(bigger.ingredients.begin() + 1, IngredientType::Lettuce);
        assert(OrderWaitSeconds(bigger) > OrderWaitSeconds(kRecipe));
    }

    // 값: 재료 값의 합(패티가 가장 비싸다), 순서까지 맞으면 30% 팁(올림)
    {
        assert(IngredientPrice(IngredientType::Patty) > IngredientPrice(IngredientType::Cheese));
        for (IngredientType type : {IngredientType::Bottom_Bun, IngredientType::Lettuce, IngredientType::Cheese,
                                    IngredientType::Pickle, IngredientType::Tomato, IngredientType::Onion,
                                    IngredientType::Ketchup, IngredientType::Mustard, IngredientType::Top_Bun})
            assert(IngredientPrice(IngredientType::Patty) > IngredientPrice(type));
        assert(RecipePrice(kRecipe) == 1 + 5 + 2 + 1 + 1); // 빵 둘 + 패티 + 치즈 + 케첩 한 번
        assert(TipFor(10) == 3 && TipFor(11) == 4 && TipFor(0) == 0);
    }

    // 트레이 + 접시 + 주문과 같은 버거를 건네면 손님이 받고, 트레이째 사라진다
    {
        Player player;
        FakeSeat seat;
        ServeTarget target = seat.MakeTarget();
        TrayPickup tray(std::make_unique<Model>());
        PlatePickup plate(std::make_unique<Model>());
        StackBurger(plate);
        HoldTray(player, tray, &plate);
        assert(target.CanFocus(player) && target.CanReceiveItem(tray));
        assert(target.ReceiveItem(player, tray));
        assert(seat.served == 1 && seat.results == std::vector<ServeResult>{ServeResult::Perfect});
        assert(!player.heldObject && tray.IsDestroyed() && plate.IsDestroyed());
        assert(!target.CanFocus(player)); // 받은 손님은 더 조준되지 않는다
    }

    // 틀린 버거·탄 패티·접시 없음·빈 접시는 거절하고 트레이를 계속 든다
    {
        Player player;
        FakeSeat seat;
        ServeTarget target = seat.MakeTarget();

        TrayPickup emptyTray(std::make_unique<Model>());
        HoldTray(player, emptyTray, nullptr);
        assert(target.ReceiveItem(player, emptyTray));

        TrayPickup plainTray(std::make_unique<Model>());
        PlatePickup emptyPlate(std::make_unique<Model>());
        HoldTray(player, plainTray, &emptyPlate);
        assert(target.ReceiveItem(player, plainTray));

        TrayPickup noCheeseTray(std::make_unique<Model>());
        PlatePickup noCheese(std::make_unique<Model>());
        StackBurger(noCheese, PattyState::Cooked, false);
        HoldTray(player, noCheeseTray, &noCheese);
        assert(target.ReceiveItem(player, noCheeseTray));

        TrayPickup burntTray(std::make_unique<Model>());
        PlatePickup burnt(std::make_unique<Model>());
        StackBurger(burnt, PattyState::Burnt);
        HoldTray(player, burntTray, &burnt);
        assert(target.ReceiveItem(player, burntTray));

        TrayPickup bunTray(std::make_unique<Model>());
        auto bun = PlatePickup::MakeBottomBun(std::make_unique<Model>());
        StackBurger(*bun);
        HoldTray(player, bunTray, bun.get());
        assert(target.ReceiveItem(player, bunTray));

        assert(seat.served == 0);
        assert((seat.results == std::vector<ServeResult>{ServeResult::NoPlate, ServeResult::EmptyPlate,
            ServeResult::WrongBurger, ServeResult::WrongBurger, ServeResult::NoPlate}));
        assert(player.heldObject == &bunTray && !bunTray.IsDestroyed() && !bun->IsDestroyed());
    }

    // 아랫번 위에 다 쌓은 버거는 빈 접시에 통째로 옮겨 담을 수 있고, 그 접시로 서빙된다
    {
        Player player;
        auto bun = PlatePickup::MakeBottomBun(std::make_unique<Model>());
        StackBurger(*bun);
        PlatePickup plate(std::make_unique<Model>());
        PlatePickup filled(std::make_unique<Model>());
        StackBurger(filled);
        bun->OnInteract(player);
        assert(bun->CanUseOn(player, plate) && !bun->CanUseOn(player, filled)); // 빈 접시에만
        bun->UseOn(player, &plate);
        assert(bun->IsDestroyed() && !player.heldObject);
        assert(plate.GetBurgerData().MatchesRecipe(kRecipe) && !plate.CanStack());

        FakeSeat seat;
        ServeTarget target = seat.MakeTarget();
        TrayPickup tray(std::make_unique<Model>());
        HoldTray(player, tray, &plate);
        assert(target.ReceiveItem(player, tray) && seat.served == 1);
        assert(seat.results == std::vector<ServeResult>{ServeResult::Perfect});

        // 빈 아랫번은 예전처럼 접시 위 재료로 올라간다
        auto bareBun = PlatePickup::MakeBottomBun(std::make_unique<Model>());
        PlatePickup emptyPlate(std::make_unique<Model>());
        bareBun->OnInteract(player);
        assert(bareBun->CanUseOn(player, emptyPlate));
        bareBun->UseOn(player, &emptyPlate);
        assert(emptyPlate.GetBurgerData().GetIngredients().size() == 1);
    }

    // 트레이가 아니거나 기다리는 손님이 없으면 조준·건네기가 안 된다
    {
        Player player;
        FakeSeat seat;
        ServeTarget target = seat.MakeTarget();
        PlatePickup plate(std::make_unique<Model>());
        StackBurger(plate);
        plate.OnInteract(player);
        assert(!target.CanFocus(player) && !target.CanReceiveItem(plate));

        TrayPickup tray(std::make_unique<Model>());
        HoldTray(player, tray, nullptr);
        seat.waiting = false;
        assert(!target.CanFocus(player) && !target.CanReceiveItem(tray) && !target.ReceiveItem(player, tray));
        assert(seat.results.empty());
    }
    return 0;
}
