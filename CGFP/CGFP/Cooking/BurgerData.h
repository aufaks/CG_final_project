#pragma once
#include "Cooking/Ingredient.h"
#include "Order/Recipe.h"

#include <optional>
#include <cstddef>
#include <vector>

// 조립 시점의 재료 정보. 패티에만 조리 상태를 기록한다.
struct BurgerIngredient {
    IngredientType type;
    std::optional<CookState> cookState;
};

// 화면의 메시와 독립적인 트레이 위 버거의 재료 목록이다.
class BurgerData {
public:
    void AddIngredient(IngredientType type, std::optional<CookState> cookState = std::nullopt) {
        // 조리 상태가 지정되지 않은 패티도 안전하게 생패티로 취급한다.
        ingredients.push_back({type, type == IngredientType::Patty
            ? std::optional<CookState>(cookState.value_or(CookState::Raw)) : std::nullopt});
    }
    // 트레이에 올리는 시점의 상태를 복사해 조립 결과를 고정한다.
    void AddIngredient(const Ingredient& ingredient) {
        AddIngredient(ingredient.GetType(), ingredient.GetCookState());
    }

    void RemoveLast() { if (!ingredients.empty()) ingredients.pop_back(); }
    const std::vector<BurgerIngredient>& GetIngredients() const { return ingredients; }
    bool IsEmpty() const { return ingredients.empty(); }

    // 현재 기준은 정확한 재료 순서·개수와 모든 패티의 익은 상태다.
    // 해금 여부와 판매·서빙 가능 여부는 주문 시스템에서 별도로 판단한다.
    bool MatchesRecipe(const Recipe& recipe) const {
        if (recipe.ingredients.empty() || recipe.ingredients.size() != ingredients.size()) return false;
        for (std::size_t i = 0; i < ingredients.size(); ++i) {
            const BurgerIngredient& ingredient = ingredients[i];
            if (ingredient.type != recipe.ingredients[i]) return false;
            if (ingredient.type == IngredientType::Patty && ingredient.cookState != CookState::Cooked) return false;
        }
        return true;
    }

private:
    std::vector<BurgerIngredient> ingredients;
};
