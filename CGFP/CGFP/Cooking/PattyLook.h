#pragma once
#include "Cooking/Ingredient.h"
#include "Render/Model.h"
#include "Render/ResourceManager.h"

// 패티 겉모습: 굽기 상태마다 다른 텍스처 (핏빛 생고기 → 구운 고기 → 탄 고기).
// 그림은 tools/make_ingredient_textures.py가 그리고, 색은 그림 그대로 쓰도록 Kd를 1로 둔다
inline void ApplyPattyLook(Model& model, CookState state) {
    const char* path = "obj/imported/burger-ingredients/tex_patty_raw.png";
    if (state == CookState::Cooked) path = "obj/imported/burger-ingredients/tex_patty_cooked.png";
    else if (state == CookState::Burnt) path = "obj/imported/burger-ingredients/tex_patty_burnt.png";
    model.SetColor(glm::vec3(1.0f));
    if (Texture* texture = ResourceManager::Get().GetTexture(path)) model.SetTexture(texture);
}
