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

    // 현재 기준은 소스를 뺀 재료의 정확한 순서·개수, 모든 패티의 익은 상태, 케첩·머스타드 횟수다.
    // 소스는 쌓인 자리와 상관없이 횟수만 본다 (recipe.ingredients에 든 소스와 recipe.ketchup/mustard를 합친 수).
    // 해금 여부와 판매·서빙 가능 여부는 주문 시스템에서 별도로 판단한다.
    bool MatchesRecipe(const Recipe& recipe) const {
        if (recipe.ingredients.empty() && recipe.ketchup + recipe.mustard == 0) return false;
        int ketchup = recipe.ketchup, mustard = recipe.mustard;
        std::vector<IngredientType> expected;
        for (IngredientType type : recipe.ingredients) {
            if (type == IngredientType::Ketchup) ++ketchup;
            else if (type == IngredientType::Mustard) ++mustard;
            else expected.push_back(type);
        }
        std::size_t next = 0;
        for (const BurgerIngredient& ingredient : ingredients) {
            if (ingredient.type == IngredientType::Ketchup) { --ketchup; continue; }
            if (ingredient.type == IngredientType::Mustard) { --mustard; continue; }
            if (next >= expected.size() || ingredient.type != expected[next++]) return false;
            if (ingredient.type == IngredientType::Patty && ingredient.cookState != CookState::Cooked) return false;
        }
        return next == expected.size() && ketchup == 0 && mustard == 0;
    }

    // 순서는 따지지 않고 재료 종류별 개수, 모든 패티의 익은 상태, 소스 횟수만 본다 (서빙 통과 기준).
    // 순서까지 같으면 MatchesRecipe도 참이다 (팁 기준)
    bool HasRecipeIngredients(const Recipe& recipe) const {
        if (recipe.ingredients.empty() && recipe.ketchup + recipe.mustard == 0) return false;
        constexpr std::size_t kTypes = static_cast<std::size_t>(IngredientType::Potato) + 1;
        int counts[kTypes] = {};
        for (IngredientType type : recipe.ingredients) ++counts[static_cast<std::size_t>(type)];
        counts[static_cast<std::size_t>(IngredientType::Ketchup)] += recipe.ketchup;
        counts[static_cast<std::size_t>(IngredientType::Mustard)] += recipe.mustard;
        for (const BurgerIngredient& ingredient : ingredients) {
            if (ingredient.type == IngredientType::Patty && ingredient.cookState != CookState::Cooked) return false;
            --counts[static_cast<std::size_t>(ingredient.type)];
        }
        for (int count : counts) if (count != 0) return false;
        return true;
    }

private:
    std::vector<BurgerIngredient> ingredients;
};
