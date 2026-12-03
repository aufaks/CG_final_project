#pragma once
#include "Core/GL.h"
#include "Order/Order.h"
#include "Core/SoundManager.h"

#include <algorithm>
#include <memory>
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

    std::vector<std::unique_ptr<Order>> orders;

private:
    int nextId = 1;
    float time = 0.0f;
};
