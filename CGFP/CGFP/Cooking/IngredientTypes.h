#pragma once
#include <GL/glm/glm.hpp>

// 버거 재료 종류(아래쪽 빵부터 위쪽 빵까지)
enum class IngredientType {
    Bottom_Bun, Patty, Lettuce, Cheese, Pickle, Tomato, Onion, Ketchup, Mustard, Top_Bun, Coral, Potato
};

enum class CookState { Raw, Cooked, Burnt }; // 생 / 익음 / 탐

// 튀김이 알맞게 익었을 때 입히는 색 (uPrettyBurgerTint). 셰이더 밝기 0.964를 보정해서
// 화면에 감자는 #D2AB50(노릇한 금색), 산호는 #DB7CB4(분홍)에 가깝게 보이게 한다 (그늘에서 어두워지는 걸 감안해 조금 밝게)
inline const glm::vec3 kCookedPotatoTint(0.855f, 0.696f, 0.326f);
inline const glm::vec3 kCookedCoralTint(0.98f, 0.56f, 0.80f);
