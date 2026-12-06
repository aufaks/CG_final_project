#pragma once
#include "Core/GL.h"
#include "Order/Order.h"
#include "Order/Serving.h"
#include "Core/SoundManager.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <random>
#include <vector>

// 주문 관리: 진행 중인 주문 목록. Order는 unique_ptr로 들고 있어서 손님·징징이가 가진 포인터가 바뀌지 않는다.
class OrderManager {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    void Update(float deltaTime) {
        time += deltaTime;
        // 주문을 마치고(징징이가 다 받음) 음식을 받기 전까지 대기 시간이 흐른다
        for (const auto& order : orders)
            if (order->state != OrderState::Taking && !order->served) order->waitTime += deltaTime;
    }

    // 남은 대기 시간(초)과 비율(1 → 0)
    float GetTimeLeft(const Order& order) const { return std::max(0.0f, order.timeLimit - order.waitTime); }
    float GetTimeLeftRatio(const Order& order) const {
        return order.timeLimit > 0.0f ? GetTimeLeft(order) / order.timeLimit : 0.0f;
    }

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

    // 해금한 메뉴를 주문에 붙일 확률
    static constexpr float kPrettyChance = 0.35f;
    static constexpr float kColaChance = 0.5f;
    static constexpr float kSideChance = 0.5f;

    Order* CreateOrder(Customer* customer) {
        auto order = std::make_unique<Order>();
        order->id = nextId++;
        order->customer = customer;
        order->recipe = MakeRandomBurger();
        AddExtras(order->recipe);
        order->timeLimit = OrderWaitSeconds(order->recipe); // 만들 게 많을수록 오래 기다린다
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
    // 날짜별 주문 난이도: 빵 사이에 들어가는 속재료(패티 포함) 최대 개수와 한 종류를 몇 개까지 넣을 수 있는지
    struct DayRule {
        int maxFillings;
        int maxPerFilling;
        int maxSauces; // 케첩 + 머스타드 횟수 합의 최대
    };
    // 1일차 4개·중복 없음·소스 1번 → 7일차 8개·종류마다 2개까지·소스 3번
    static DayRule GetDayRule(int day) {
        static constexpr DayRule kRules[] = {
            { 4, 1, 1 }, // 1일차
            { 5, 1, 1 }, // 2일차
            { 5, 2, 2 }, // 3일차: 중복 시작
            { 6, 2, 2 }, // 4일차
            { 6, 2, 2 }, // 5일차
            { 7, 2, 3 }, // 6일차
            { 8, 2, 3 }, // 7일차
        };
        constexpr int count = static_cast<int>(std::size(kRules));
        return kRules[std::clamp(day, 1, count) - 1];
    }

    // 손님이 고르는 버거: 아래 빵 + 패티(최소 1) + 고른 속재료 + 위 빵. 순서는 AvailableFillings 순서로 고정.
    // 속재료 수는 1 ~ 그날 최대 개수 중에서 고르고, 한 종류는 그날 허용 개수까지만 넣는다.
    // 최소 구성은 아래 빵·패티·위 빵이다
    Recipe MakeRandomBurger() {
        Recipe recipe;
        recipe.name = "Order";
        recipe.unlocked = true;

        const DayRule rule = GetDayRule(day);
        const std::vector<IngredientType> available = AvailableFillings(day);
        std::vector<int> counts(available.size(), 0);
        const auto patty = std::find(available.begin(), available.end(), IngredientType::Patty);
        if (patty != available.end()) counts[patty - available.begin()] = 1; // 패티는 반드시 하나

        const int maxTotal = std::min(rule.maxFillings, static_cast<int>(available.size()) * rule.maxPerFilling);
        const int target = std::uniform_int_distribution<int>(1, std::max(1, maxTotal))(random);
        int total = 1;
        while (total < target) {
            std::vector<size_t> open; // 아직 더 넣을 수 있는 종류
            for (size_t i = 0; i < available.size(); ++i)
                if (counts[i] < rule.maxPerFilling) open.push_back(i);
            if (open.empty()) break;
            ++counts[open[std::uniform_int_distribution<size_t>(0, open.size() - 1)(random)]];
            ++total;
        }

        recipe.ingredients.push_back(IngredientType::Bottom_Bun);
        for (size_t i = 0; i < available.size(); ++i)
            for (int n = 0; n < counts[i]; ++n) recipe.ingredients.push_back(available[i]);
        recipe.ingredients.push_back(IngredientType::Top_Bun);

        // 소스: 0 ~ 그날 최대 횟수 중에서 고르고, 한 번마다 케첩·머스타드 중 하나
        const int sauces = std::uniform_int_distribution<int>(0, std::max(0, rule.maxSauces))(random);
        for (int i = 0; i < sauces; ++i)
            ++(std::uniform_int_distribution<int>(0, 1)(random) == 0 ? recipe.ketchup : recipe.mustard);
        return recipe;
    }

    // 해금한 메뉴 중에서 이쁜이 버거·콜라·튀김을 확률로 붙인다
    void AddExtras(Recipe& recipe) {
        std::uniform_real_distribution<float> roll(0.0f, 1.0f);
        if (menu.prettyBurger && roll(random) < kPrettyChance) recipe.pretty = true;
        if (menu.cola && roll(random) < kColaChance) recipe.cola = true;
        std::vector<SideOrder> sides;
        if (menu.fries) sides.push_back(SideOrder::Fries);
        if (menu.coralFries) sides.push_back(SideOrder::CoralFries);
        if (!sides.empty() && roll(random) < kSideChance)
            recipe.side = sides[std::uniform_int_distribution<size_t>(0, sides.size() - 1)(random)];
    }

    MenuOptions menu; // 해금한 메뉴 (PlayScene이 채운다)
    int day = 1; // PlayScene이 그날 날짜를 넣는다 (고를 수 있는 재료가 날마다 다르다)

    std::vector<std::unique_ptr<Order>> orders;

private:
    int nextId = 1;
    float time = 0.0f;
    std::mt19937 random{ std::random_device{}() };
};
