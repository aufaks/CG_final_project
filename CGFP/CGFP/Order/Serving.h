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
};

// plateBurger: 트레이 위 접시의 버거 (접시가 없으면 nullptr). plateIsBunBase: 접시 대신 아랫번을 받침으로 쓴 것
inline ServeResult JudgeServing(const BurgerData* plateBurger, bool plateIsBunBase, const Recipe& recipe) {
    if (!plateBurger || plateIsBunBase) return ServeResult::NoPlate;
    if (plateBurger->IsEmpty()) return ServeResult::EmptyPlate;
    if (plateBurger->MatchesRecipe(recipe)) return ServeResult::Perfect;
    return plateBurger->HasRecipeIngredients(recipe) ? ServeResult::Served : ServeResult::WrongBurger;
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

// 주문 버거 값 = 재료 값의 합 (소스는 뿌린 횟수만큼)
inline int RecipePrice(const Recipe& recipe) {
    int price = (recipe.ketchup + recipe.mustard) * IngredientPrice(IngredientType::Ketchup);
    for (IngredientType type : recipe.ingredients) price += IngredientPrice(type);
    return price;
}
