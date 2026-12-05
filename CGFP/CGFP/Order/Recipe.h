#pragma once
#include "Cooking/IngredientTypes.h"

#include <string>
#include <vector>

// 메뉴 정의: 재료 종류와 쌓는 순서, 해금 여부
struct Recipe {
    std::string name;
    std::vector<IngredientType> ingredients; // 아래부터 쌓는 순서
    bool unlocked = false;
    // 빵 사이 아무 자리에 뿌리면 되는 소스 횟수 (주문표에 소스통 x n으로 보인다)
    int ketchup = 0;
    int mustard = 0;
};
