#pragma once
#include "Cooking/BurgerData.h"
#include "Order/Recipe.h"

// 트레이를 손님에게 건넸을 때의 판정 결과
enum class ServeResult {
    Perfect,     // 트레이 + 접시 + 주문과 같은 재료를 주문 순서 그대로 쌓았다 (팁을 더 받는다)
    Served,      // 트레이 + 접시 + 주문과 같은 재료 (쌓은 순서는 달라도 된다)
    NoPlate,     // 트레이에 접시가 없다 (아랫번만 받침으로 올린 버거도 접시가 없는 것으로 본다)
    EmptyPlate,  // 접시에 아무것도 없다
    WrongBurger, // 재료 종류·개수, 패티 익힘, 소스 횟수 중 하나라도 주문과 다르다
    NotPretty,   // 이쁜이 버거를 시켰는데 색을 입히지 않았다
    MissingDrink,// 콜라를 시켰는데 트레이에 뚜껑·빨대까지 끼운 콜라가 없다
    WrongSide,   // 시킨 튀김이 없거나, 다른 튀김이거나, 덜 익었거나 탔다
};

// 트레이에 버거 말고 함께 올린 것 (씬이 트레이를 보고 채운다)
struct TrayExtras {
    bool pretty = false;              // 접시 위 버거에 이쁜이 색을 입혔다
    bool cola = false;                // 뚜껑·빨대까지 끼운 콜라 컵
    SideOrder side = SideOrder::None; // 봉투·상자에 담긴 튀김 종류
    bool sideCooked = false;          // 그 튀김이 알맞게 익었다
};

// plateBurger: 트레이 위 접시의 버거 (접시가 없으면 nullptr). plateIsBunBase: 접시 대신 아랫번을 받침으로 쓴 것
inline ServeResult JudgeServing(const BurgerData* plateBurger, bool plateIsBunBase, const Recipe& recipe) {
    if (!plateBurger || plateIsBunBase) return ServeResult::NoPlate;
    if (plateBurger->IsEmpty()) return ServeResult::EmptyPlate;
    if (plateBurger->MatchesRecipe(recipe)) return ServeResult::Perfect;
    return plateBurger->HasRecipeIngredients(recipe) ? ServeResult::Served : ServeResult::WrongBurger;
}

// 버거를 먼저 보고, 맞으면 이쁜이 색 → 콜라 → 튀김 순으로 본다. 시키지 않은 걸 더 올린 건 상관없다
inline ServeResult JudgeTray(const BurgerData* plateBurger, bool plateIsBunBase, const TrayExtras& extras,
                             const Recipe& recipe) {
    const ServeResult burger = JudgeServing(plateBurger, plateIsBunBase, recipe);
    if (burger != ServeResult::Perfect && burger != ServeResult::Served) return burger;
    if (recipe.pretty && !extras.pretty) return ServeResult::NotPretty;
    if (recipe.cola && !extras.cola) return ServeResult::MissingDrink;
    if (recipe.side != SideOrder::None && (extras.side != recipe.side || !extras.sideCooked)) return ServeResult::WrongSide;
    return burger;
}

inline bool IsServed(ServeResult result) { return result == ServeResult::Perfect || result == ServeResult::Served; }

// 주문 순서 그대로 쌓았을 때 더 받는 팁: 버거 값의 30% (올림)
inline int TipFor(int price) { return (price * 3 + 9) / 10; }

// 재료 하나의 값(달러). 패티가 가장 비싸다
inline int IngredientPrice(IngredientType type) {
    switch (type) {
    case IngredientType::Patty: return 5;
    case IngredientType::Cheese: return 2;
    case IngredientType::Bottom_Bun:
    case IngredientType::Top_Bun:
    case IngredientType::Lettuce:
    case IngredientType::Tomato:
    case IngredientType::Pickle:
    case IngredientType::Onion:
    case IngredientType::Ketchup:
    case IngredientType::Mustard: return 1;
    case IngredientType::Coral:
    case IngredientType::Potato: return 0; // 버거 재료가 아니다
    }
    return 0;
}

// 버거 말고 함께 시킨 것의 값 (달러)
inline constexpr int kPrettyPrice = 5;
inline constexpr int kColaPrice = 3;
inline constexpr int kFriesPrice = 4;
inline constexpr int kCoralFriesPrice = 6;

// 주문 값 = 재료 값의 합 (소스는 뿌린 횟수만큼) + 이쁜이·콜라·튀김 값
inline int RecipePrice(const Recipe& recipe) {
    int price = (recipe.ketchup + recipe.mustard) * IngredientPrice(IngredientType::Ketchup);
    for (IngredientType type : recipe.ingredients) price += IngredientPrice(type);
    if (recipe.pretty) price += kPrettyPrice;
    if (recipe.cola) price += kColaPrice;
    if (recipe.side == SideOrder::Fries) price += kFriesPrice;
    if (recipe.side == SideOrder::CoralFries) price += kCoralFriesPrice;
    return price;
}

// 손님이 기다려 주는 시간(초): 기본 + 속재료(빵 제외) 하나마다 + 소스 한 번마다 + 이쁜이·콜라·튀김마다.
// 만들 게 많을수록 오래 기다린다
inline constexpr float kWaitBaseSeconds = 60.0f;
inline constexpr float kWaitPerFillingSeconds = 10.0f;
inline constexpr float kWaitPerSauceSeconds = 4.0f;
inline constexpr float kWaitPrettySeconds = 15.0f;
inline constexpr float kWaitColaSeconds = 20.0f;
inline constexpr float kWaitSideSeconds = 30.0f;

inline float OrderWaitSeconds(const Recipe& recipe) {
    float seconds = kWaitBaseSeconds + kWaitPerSauceSeconds * static_cast<float>(recipe.ketchup + recipe.mustard);
    for (IngredientType type : recipe.ingredients)
        if (type != IngredientType::Bottom_Bun && type != IngredientType::Top_Bun) seconds += kWaitPerFillingSeconds;
    if (recipe.pretty) seconds += kWaitPrettySeconds;
    if (recipe.cola) seconds += kWaitColaSeconds;
    if (recipe.side != SideOrder::None) seconds += kWaitSideSeconds;
    return seconds;
}
