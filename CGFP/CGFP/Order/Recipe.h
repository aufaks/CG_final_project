#pragma once
#include "Cooking/IngredientTypes.h"

#include <string>
#include <vector>

// 주문에 붙는 사이드 메뉴 (튀김 봉투·상자 하나)
enum class SideOrder { None, Fries, CoralFries };

// 손님이 고를 수 있는 메뉴: 해금한 것만 주문에 나온다 (PlayScene이 해금 상태로 채운다)
struct MenuOptions {
    bool cola = false;
    bool fries = false;
    bool coralFries = false;
    bool prettyBurger = false;
};

// 메뉴 정의: 재료 종류와 쌓는 순서, 해금 여부
struct Recipe {
    std::string name;
    std::vector<IngredientType> ingredients; // 아래부터 쌓는 순서
    bool unlocked = false;
    // 빵 사이 아무 자리에 뿌리면 되는 소스 횟수 (주문표에 소스통 x n으로 보인다)
    int ketchup = 0;
    int mustard = 0;
    // 버거 말고 함께 시킨 것. 트레이에 같이 올려야 받는다
    bool pretty = false;                 // 이쁜이 버거 (버거를 이쁜이 기계에 넣어 색을 입힌다)
    bool cola = false;                   // 콜라 (뚜껑·빨대까지 끼운 컵)
    SideOrder side = SideOrder::None;    // 감자 튀김·산호 튀김 (잘 익은 것을 봉투·상자에 담아서)
};
