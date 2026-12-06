#pragma once
#include "Cooking/IngredientTypes.h"
#include <optional>

// 렌더링과 분리된 재료의 종류와 조리 데이터.
class Ingredient {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    static constexpr float kCookedSeconds = 10.0f;
    static constexpr float kBurntSeconds = 18.0f;

    explicit Ingredient(IngredientType type = IngredientType::Bottom_Bun) : type(type) {}
    IngredientType GetType() const { return type; }
    std::optional<CookState> GetCookState() const {
        return IsCookable() ? std::optional<CookState>(cookState) : std::nullopt;
    }
    float GetCookTime() const { return cookTime; }

    // 그릴 위에서만 호출한다. 상태가 바뀌면 true를 반환한다.
    bool AdvanceCooking(float deltaTime) {
        if (!IsCookable() || deltaTime <= 0.0f) return false;
        cookTime += deltaTime;
        const CookState next = cookTime >= kBurntSeconds ? CookState::Burnt :
            (cookTime >= kCookedSeconds ? CookState::Cooked : CookState::Raw);
        if (next == cookState) return false;
        cookState = next;
        return true;
    }

private:
    bool IsCookable() const { return type == IngredientType::Patty || type == IngredientType::Coral ||
                                     type == IngredientType::Potato; }
    IngredientType type;
    float cookTime = 0.0f;
    CookState cookState = CookState::Raw;
};
