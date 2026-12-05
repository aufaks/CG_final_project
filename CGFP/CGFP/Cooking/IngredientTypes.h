#pragma once

// 버거 재료 종류(아래쪽 빵부터 위쪽 빵까지)
enum class IngredientType {
    Bottom_Bun, Patty, Lettuce, Cheese, Pickle, Tomato, Onion, Ketchup, Mustard, Top_Bun, Coral, Potato
};

enum class CookState { Raw, Cooked, Burnt }; // 생 / 익음 / 탐
