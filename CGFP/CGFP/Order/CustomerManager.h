#pragma once
#include "Character/Customer.h"
#include "Cooking/Seat.h"

#include <functional>
#include <memory>
#include <random>
#include <vector>

class OrderBurgerView;
class OrderManager;
class ShaderManager;
class Squidward;

// 손님 동선 (월드 좌표). PlayScene이 맵 좌표에서 계산해 넘긴다.
struct CustomerLayout {
    glm::vec3 entrance{ 0.0f };      // 손님이 생기는 곳 (집게리아 입구 안쪽)
    glm::vec3 counterFront{ 0.0f };  // 계산대 앞. 맨 앞 손님의 앞면이 여기 닿는다
    glm::vec3 queueDirection{ 0.0f, 0.0f, -1.0f }; // 줄이 늘어나는 방향 (계산대 → 입구 쪽 단위 벡터)
    float queueGap = 0.15f;          // 앞사람과 뒷사람 사이 간격(월드)
};

// 손님 관리: 스폰, 줄서기, 주문, 빈자리 배정, 경유점 이동
// 임시 스폰 규칙: 테이블에 앉은 팀 + 줄 서거나 주문 중인 팀(일행이면 1팀)이 maxTeams 미만이면
// 10~20초마다 입구에서 한 팀(지금은 손님 한 명)을 만든다.
// TODO: 나중에는 밖에서 돌아다니다가 집게리아로 들어오는 연출로 바꾼다.
class CustomerManager {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    CustomerManager();
    ~CustomerManager();

    bool LoadModels(); // 손님 모델들을 읽는다. 하나라도 읽으면 true
    void Setup(const CustomerLayout& layout, std::vector<Seat> seats, Squidward* squidward, OrderManager* orders);

    void Update(float deltaTime, bool acceptNewCustomers);
    void Render(ShaderManager& shaders) const;
    // 주문을 마친 손님 머리 위에 주문 표시를 빌보드(시점 방향: 카메라 위치를 바라봄)로 그린다.
    // 하얀 둥근 카드 → 남은 시간만큼 높이가 줄어드는 색 카드(초록·노랑·빨강)를 겹치고,
    // 그 앞에 손님이 주문한 버거를 실제 재료 모델로 쌓아 카메라 쪽으로 세워 그린다.
    // "map" 셰이더가 Use되고 uView·uProjection이 설정된 상태에서 부른다 (카드는 uUnlit으로 조명을 끈다)
    // highlight: 들고 있는 트레이를 받을 손님의 주문. 그 표시는 노란 테두리를 두르고 pulse(0~1)에 맞춰 반짝인다
    void RenderOrderMarkers(ShaderManager& shaders, const glm::mat4& view, OrderBurgerView& burgerView,
                            const Order* highlight = nullptr, float pulse = 0.0f) const;

    float orderMarkerSize = 0.3f;  // 카드 한 변(월드)
    float orderMarkerGap = 0.12f;  // 정수리와 카드 아랫변 사이 간격(월드)
    // 앉아서 기다리는 손님을 모두 밥 먹게 한다. 디버그용 (PlayScene F 키)
    int StartEatingAll();
    // 이 자리에 앉아 음식을 기다리는 손님 (주문을 마쳤고 아직 못 받음). 없으면 nullptr
    Customer* GetServableCustomer(int seatIndex) const;
    // 음식을 받은 손님이 먹기 시작한다. 앉아서 기다리는 손님이 아니면 false
    bool Serve(Customer& customer);
    int GetSeatCount() const { return static_cast<int>(seats.size()); }
    // 이 자리에서 기다리는 손님을 조준했을 때 흰 외곽선을 그린다
    // ("skinned_outline" 셰이더가 Use되고 uView·uProjection이 설정된 상태에서 부른다)
    void RenderOutline(ShaderManager& shaders, int seatIndex) const;

    int GetTeamCount() const { return static_cast<int>(customers.size()); }
    const std::vector<Seat>& GetSeats() const { return seats; }

    // 제한 시간 안에 음식을 못 받고 화나서 나가는 손님이 생길 때 한 번 부른다 (PlayScene이 벌금을 뗀다)
    std::function<void()> onCustomerMissed;

    int maxTeams = 6;
    // 다음 손님까지의 간격(초). SetDay가 날짜에 맞춰 정한다 (기본값은 1일차)
    float minSpawnSeconds = 25.0f;
    float maxSpawnSeconds = 40.0f;
    // 날이 갈수록 손님이 자주 온다: 1일차 25~40초(하루 약 13팀) → 7일차 12~20초(약 26팀).
    // Setup보다 먼저 불러야 첫 손님 시계에도 맞는 간격이 쓰인다
    void SetDay(int day) {
        struct Interval { float min, max; };
        static constexpr Interval kIntervals[] = {
            { 25.0f, 40.0f }, // 1일차
            { 23.0f, 37.0f }, // 2일차
            { 21.0f, 34.0f }, // 3일차
            { 19.0f, 31.0f }, // 4일차
            { 17.0f, 28.0f }, // 5일차
            { 14.0f, 24.0f }, // 6일차
            { 12.0f, 20.0f }, // 7일차
        };
        constexpr int count = static_cast<int>(sizeof(kIntervals) / sizeof(kIntervals[0]));
        const Interval& interval = kIntervals[(day < 1 ? 1 : day > count ? count : day) - 1];
        minSpawnSeconds = interval.min;
        maxSpawnSeconds = interval.max;
    }
    float minOrderDelay = 1.5f; // 계산대 맨 앞에 서서 메뉴 고민하는 시간
    float maxOrderDelay = 3.0f;
    float minEatSeconds = 8.0f;  // 밥 먹는 시간. 지나면 일어나서 입구로 나간다
    float maxEatSeconds = 12.0f;

    std::vector<std::unique_ptr<Customer>> customers;

private:
    void Spawn();
    void UpdateQueue();
    void UpdateOrdering(Customer& customer);
    // 식사 → 일어나기 → 왔던 길을 거슬러 입구로. 입구에 닿으면 true (지워도 된다)
    bool UpdateLeaving(Customer& customer);
    Seat* PickEmptySeat();
    float RandomRange(float minValue, float maxValue);

    std::vector<std::unique_ptr<CustomerModel>> models;
    std::vector<Seat> seats;
    std::vector<Customer*> queue; // 계산대 줄. [0]이 맨 앞(주문하는 손님)
    CustomerLayout layout;
    Squidward* squidward = nullptr;
    OrderManager* orderManager = nullptr;
    float spawnTimer = 0.0f;
    bool ready = false;
    std::mt19937 random{ std::random_device{}() };
};
