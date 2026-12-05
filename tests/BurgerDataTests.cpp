#include "Cooking/BurgerData.h"

#include <cassert>

int main() {
    Ingredient patty(IngredientType::Patty);
    assert(patty.GetCookState() == CookState::Raw);
    assert(!patty.AdvanceCooking(9.9f));
    assert(patty.GetCookState() == CookState::Raw);
    assert(patty.AdvanceCooking(0.1f));
    assert(patty.GetCookState() == CookState::Cooked);
    BurgerData cookedSnapshot;
    cookedSnapshot.AddIngredient(patty);
    // 그릴 밖에서는 시간을 진행시키지 않으므로 값을 그대로 유지한다.
    assert(patty.GetCookTime() >= 10.0f);
    assert(!patty.AdvanceCooking(7.9f));
    assert(patty.AdvanceCooking(0.1f));
    assert(patty.GetCookState() == CookState::Burnt);
    assert(cookedSnapshot.GetIngredients()[0].cookState == CookState::Cooked);
    assert(!patty.AdvanceCooking(-1.0f));

    Ingredient lettuce(IngredientType::Lettuce);
    assert(!lettuce.GetCookState());
    assert(!lettuce.AdvanceCooking(100.0f));
    assert(lettuce.GetCookTime() == 0.0f);

    const Recipe recipe{"기본 버거", {IngredientType::Bottom_Bun, IngredientType::Patty,
                                    IngredientType::Ketchup, IngredientType::Top_Bun}, true};
    BurgerData burger;
    assert(burger.IsEmpty());
    assert(!burger.MatchesRecipe(recipe));

    burger.AddIngredient(IngredientType::Bottom_Bun);
    burger.AddIngredient(IngredientType::Patty, CookState::Cooked);
    burger.AddIngredient(IngredientType::Ketchup);
    burger.AddIngredient(IngredientType::Top_Bun);
    assert(burger.MatchesRecipe(recipe));
    assert(burger.GetIngredients()[1].cookState == CookState::Cooked);
    assert(!burger.GetIngredients()[2].cookState.has_value());

    BurgerData raw;
    raw.AddIngredient(IngredientType::Bottom_Bun);
    raw.AddIngredient(IngredientType::Patty);
    raw.AddIngredient(IngredientType::Ketchup);
    raw.AddIngredient(IngredientType::Top_Bun);
    assert(raw.GetIngredients()[1].cookState == CookState::Raw);
    assert(!raw.MatchesRecipe(recipe));

    BurgerData burnt;
    burnt.AddIngredient(IngredientType::Bottom_Bun);
    burnt.AddIngredient(IngredientType::Patty, CookState::Burnt);
    burnt.AddIngredient(IngredientType::Ketchup);
    burnt.AddIngredient(IngredientType::Top_Bun);
    assert(!burnt.MatchesRecipe(recipe));

    Recipe wrongOrder = recipe;
    wrongOrder.ingredients[0] = IngredientType::Top_Bun;
    assert(!burger.MatchesRecipe(wrongOrder));
    Recipe missing = recipe;
    missing.ingredients.pop_back();
    assert(!burger.MatchesRecipe(missing));
    assert(!BurgerData().MatchesRecipe(Recipe{}));

    const Recipe doublePatty{"더블", {IngredientType::Patty, IngredientType::Patty}, true};
    BurgerData mixedPatties;
    mixedPatties.AddIngredient(IngredientType::Patty, CookState::Cooked);
    mixedPatties.AddIngredient(IngredientType::Patty, CookState::Raw);
    assert(!mixedPatties.MatchesRecipe(doublePatty));
    assert(mixedPatties.GetIngredients()[0].cookState == CookState::Cooked);
    assert(mixedPatties.GetIngredients()[1].cookState == CookState::Raw);

    BurgerData repeatedSauce;
    repeatedSauce.AddIngredient(IngredientType::Ketchup);
    repeatedSauce.AddIngredient(IngredientType::Ketchup);
    assert(repeatedSauce.MatchesRecipe(Recipe{"소스 두 번", {IngredientType::Ketchup, IngredientType::Ketchup}, true}));
    assert(!repeatedSauce.MatchesRecipe(Recipe{"소스 한 번", {IngredientType::Ketchup}, true}));

    // 주문표 소스(x n)는 빵 사이 어디에 뿌려도 횟수만 맞으면 된다
    Recipe saucy{"소스 주문", {IngredientType::Bottom_Bun, IngredientType::Patty, IngredientType::Top_Bun}, true};
    saucy.ketchup = 2;
    saucy.mustard = 1;
    BurgerData anywhere;
    anywhere.AddIngredient(IngredientType::Bottom_Bun);
    anywhere.AddIngredient(IngredientType::Ketchup);
    anywhere.AddIngredient(IngredientType::Patty, CookState::Cooked);
    anywhere.AddIngredient(IngredientType::Mustard);
    anywhere.AddIngredient(IngredientType::Ketchup);
    anywhere.AddIngredient(IngredientType::Top_Bun);
    assert(anywhere.MatchesRecipe(saucy));
    saucy.mustard = 0;
    assert(!anywhere.MatchesRecipe(saucy));

    BurgerData copied = burger;
    burger.AddIngredient(IngredientType::Patty, CookState::Burnt);
    assert(copied.MatchesRecipe(recipe));
    assert(!burger.MatchesRecipe(recipe));
}
