#pragma once
#include "Core/GL.h"
#include "Order/Order.h"
#include "Core/SoundManager.h"

#include <algorithm>
#include <memory>
#include <random>
#include <vector>

// 주문 관리: 진행 중인 주문 목록. Order는 unique_ptr로 들고 있어서 손님·징징이가 가진 포인터가 바뀌지 않는다.
class OrderManager {
public:
    void Update(float deltaTime) {
        time += deltaTime;
        // 주문을 마치고(징징이가 다 받음) 음식을 받기 전까지 대기 시간이 흐른다
        for (const auto& order : orders)
            if (order->state != OrderState::Taking && !order->served) order->waitTime += deltaTime;
    }

    // 남은 대기 시간(초)과 비율(1 → 0)
    float GetTimeLeft(const Order& order) const { return std::max(0.0f, timeLimit - order.waitTime); }
    float GetTimeLeftRatio(const Order& order) const { return timeLimit > 0.0f ? GetTimeLeft(order) / timeLimit : 0.0f; }

    // 남은 시간에 따른 카운트 색: 20초 넘게 남으면 초록, 20초부터 노랑에서 시작해 10초에 빨강이 되고 그 뒤로 빨강.
    // 초록 → 노랑은 1초 동안 섞어서 갑자기 바뀌지 않게 한다
    static glm::vec3 TimerColor(float timeLeft) {
        const glm::vec3 green(0.30f, 0.80f, 0.30f), yellow(1.00f, 0.85f, 0.10f), red(0.90f, 0.20f, 0.15f);
        if (timeLeft > kYellowAt + 1.0f) return green;
        if (timeLeft > kYellowAt) return glm::mix(yellow, green, timeLeft - kYellowAt);
        if (timeLeft > kRedAt) return glm::mix(red, yellow, (timeLeft - kRedAt) / (kYellowAt - kRedAt));
        return red;
    }
    static constexpr float kYellowAt = 20.0f; // 이만큼 남으면 노랑
    static constexpr float kRedAt = 10.0f;    // 이만큼 남으면 빨강

    float timeLimit = 120.0f; // 주문 뒤 음식을 기다리는 제한 시간 (임시)

    Order* CreateOrder(Customer* customer) {
        auto order = std::make_unique<Order>();
        order->id = nextId++;
        order->customer = customer;
        order->recipe = MakeRandomBurger();
        orders.push_back(std::move(order));
        return orders.back().get();
    }

    // 징징이가 주방 창구에 영수증을 넣으면 부른다 → 주문표가 화면에 뜬다
    void Submit(Order& order) {
        order.state = OrderState::Submitted;
        SoundManager::PlaySFX("ticket", 0.7f);
        order.submittedTime = time;
    }

    // 다 끝난 주문을 지운다 (손님이 식사를 마치고 나갈 때). 화면의 주문표도 사라진다
    void Remove(const Order* order) {
        orders.erase(std::remove_if(orders.begin(), orders.end(),
                                    [order](const std::unique_ptr<Order>& o) { return o.get() == order; }),
                     orders.end());
    }

    float GetTime() const { return time; }

    // 그날 손님이 고를 수 있는 속재료 (빵 제외). 쌓는 순서대로 적는다:
    // 아래 빵 - 패티 - 치즈 - 피클 - 양파 - 토마토 - 양상추 - 위 빵. 날이 지나면 소스 등을 여기 더한다
    static std::vector<IngredientType> AvailableFillings(int /*day*/) {
        return { IngredientType::Patty, IngredientType::Cheese, IngredientType::Pickle,
                 IngredientType::Onion, IngredientType::Tomato, IngredientType::Lettuce };
    }
    static constexpr int kMaxPerFilling = 2; // 빵을 뺀 재료는 종류마다 2개까지

    // 손님이 고르는 버거: 아래 빵 + 패티(1~2) + 고른 속재료(종류마다 0~2개) + 위 빵. 순서는 AvailableFillings 순서로 고정.
    // 최소 구성은 아래 빵·패티·위 빵이다
    Recipe MakeRandomBurger() {
        Recipe recipe;
        recipe.name = "Order";
        recipe.unlocked = true;
        std::vector<IngredientType> fillings;
        std::uniform_real_distribution<float> chance(0.0f, 1.0f);
        for (IngredientType type : AvailableFillings(day)) {
            int count = 0;
            if (type == IngredientType::Patty) {
                count = chance(random) < 0.3f ? 2 : 1; // 패티는 반드시 하나, 가끔 더블
            } else {
                const float roll = chance(random);
                count = roll < 0.45f ? 0 : (roll < 0.85f ? 1 : 2);
            }
            for (int i = 0; i < std::min(count, kMaxPerFilling); ++i) fillings.push_back(type);
        }
        recipe.ingredients.push_back(IngredientType::Bottom_Bun);
        recipe.ingredients.insert(recipe.ingredients.end(), fillings.begin(), fillings.end());
        recipe.ingredients.push_back(IngredientType::Top_Bun);
        return recipe;
    }

    int day = 1; // PlayScene이 그날 날짜를 넣는다 (고를 수 있는 재료가 날마다 다르다)

    std::vector<std::unique_ptr<Order>> orders;

private:
    int nextId = 1;
    float time = 0.0f;
    std::mt19937 random{ std::random_device{}() };
};
