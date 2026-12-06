#pragma once
#include "Order/Recipe.h"

class Customer;

// 주문 진행 단계: 징징이가 받는 중 → 다 받음(영수증 들고 감) → 주방 창구에 넣음(플레이어 화면에 주문표 표시)
enum class OrderState {
    Taking,
    Taken,
    Submitted,
};

// 주문서 한 장: 손님, 메뉴, 자리 번호
struct Order {
    int id = 0;
    OrderState state = OrderState::Taking;
    Customer* customer = nullptr;
    Recipe recipe; // 손님이 고른 버거: 아래 빵부터 위 빵까지 쌓는 순서 (OrderManager::CreateOrder가 채운다)
    int seatNumber = -1;
    float submittedTime = 0.0f; // 주문표가 뜬 시각 (UI 등장 애니메이션용)
    // 음식을 받았다 (손님이 먹기 시작). 화면 위 주문표를 바로 숨긴다.
    // 주문 자체는 손님이 나갈 때 지운다 (징징이가 아직 영수증을 들고 있을 수 있어서)
    bool served = false;
    float waitTime = 0.0f; // 주문을 마친 뒤 음식을 받기까지 기다린 시간 (OrderManager::Update가 늘린다)
    float timeLimit = 120.0f; // 기다려 주는 시간. 주문이 복잡할수록 길다 (OrderWaitSeconds)
};
