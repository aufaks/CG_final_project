#pragma once
#include "Cooking/CupStack.h"
#include "Cooking/IngredientTypes.h"

#include <string>

// 플레이 중에 꺼내는 물건(트레이·접시·컵·봉투·재료)의 모델 경로.
// PlayScene이 물건을 꺼낼 때와 PlaySnapshot이 세이브에서 물건을 다시 만들 때 함께 쓴다
namespace PlayAssets {
inline const char* const kTrayPath = "obj/imported/fast-food-tray/FastFoodTray.obj";
inline const char* const kPlatePath = "obj/props/plate/plate.obj";
inline const char* const kCupPath = "obj/props/coke/coke-cup.obj";
inline const char* const kColaSurfacePath = "obj/props/coke/cola-surface.obj";
inline const char* const kFryBagPath = "obj/props/coral-fryer/fry-bag.obj";
inline const char* const kCoralBagPath = "obj/props/coral-fryer/coral-bag.obj";

inline const char* CupAccessoryPath(CupAccessory type) {
    return type == CupAccessory::Lid ? "obj/props/coke/cup-lid.obj" : "obj/props/coke/cup-straw.obj";
}

inline std::string IngredientModelPath(IngredientType type) {
    static const char* const kIngredientModels[] = {
        "BottomBun.obj", "Patty.obj", "Lettuce.obj", "Cheese.obj", "Pickle.obj",
        "Tomato.obj", "Onion.obj", "KetchupBottle.obj", "MustardBottle.obj", "TopBun.obj"
    };
    if (type == IngredientType::Coral) return "obj/props/coral-fryer/coral.obj";
    if (type == IngredientType::Potato) return "obj/props/coral-fryer/fries.obj";
    return std::string("obj/imported/burger-ingredients/") + kIngredientModels[static_cast<int>(type)];
}

// 접시 위에 뿌린 소스 모양 (PlatePickup::AddSauce와 같다)
inline const char* SaucePouredPath(IngredientType type) {
    return type == IngredientType::Ketchup ? "obj/imported/burger-ingredients/KetchupPoured.obj"
                                           : "obj/imported/burger-ingredients/MustardPoured.obj";
}
} // namespace PlayAssets
