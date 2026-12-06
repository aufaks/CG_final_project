#include "Order/CustomerManager.h"

#include "Character/Squidward.h"
#include "Core/SoundManager.h"
#include "Order/OrderBurgerView.h"
#include "Order/OrderManager.h"
#include "Render/ResourceManager.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
// 손님 물고기 모델들. Mixamo에서 자동 리깅·애니메이션하고 tools/mixamo_to_gltf.py로 합친 glTF.
// 만드는 방법은 obj/mixamo/README.md 참고. 파일이 없는 모델은 건너뛴다.
std::vector<CustomerModelDesc> MakeModelDescs() {
    return {
        { "obj/mixamo/anim/FishG.gltf", 1.45f },
        { "obj/mixamo/anim/FishH.gltf", 1.15f },
        { "obj/mixamo/anim/Fred.gltf", 1.3f },
        { "obj/mixamo/anim/Morty.gltf", 1.0f },
    };
}

// 주문 완료 표시: 하얀 둥근 카드 + 남은 시간 카드(같은 그림에 색을 곱함) + 재료 모델로 쌓은 주문 버거
const char* kOrderCardTexture = "ui/order_card.png";
constexpr float kOrderBurgerFit = 0.78f;    // 카드 한 변 대비 버거가 차지하는 크기
constexpr float kOrderBurgerTilt = 20.0f;   // 버거 윗면이 보이게 카메라 쪽으로 숙이는 각도(도)
constexpr float kOrderLayerGap = 0.002f;    // 겹친 장끼리 카메라 쪽으로 띄우는 거리(월드). 깊이 깜빡임 방지
const glm::vec3 kTicketLightDirection(-0.4f, -1.0f, -0.7f); // 주문표 속 버거를 비추는 빛 (PlayScene::DrawOrderTickets와 같게)
// 들고 있는 트레이를 받을 손님의 표시: 카드보다 이만큼 큰 노란 테두리 카드. 투명과 불투명 사이로 천천히 반짝인다
constexpr float kOrderHighlightRim = 1.22f;
const glm::vec3 kOrderHighlightColor(1.0f, 0.85f, 0.2f);

float YawOf(const glm::vec3& direction) {
    return glm::degrees(std::atan2(direction.x, direction.z));
}
} // namespace

CustomerManager::CustomerManager() = default;
CustomerManager::~CustomerManager() = default;

bool CustomerManager::LoadModels() {
    models.clear();
    for (const CustomerModelDesc& desc : MakeModelDescs()) {
        auto model = std::make_unique<CustomerModel>();
        if (model->Load(desc)) {
            models.push_back(std::move(model));
        } else {
            std::cerr << "[CustomerManager] 손님 모델을 불러오지 못했습니다: " << desc.gltfPath << "\n";
        }
    }
    return !models.empty();
}

void CustomerManager::Setup(const CustomerLayout& value, std::vector<Seat> seatList, Squidward* squidwardPtr, OrderManager* orders) {
    layout = value;
    if (glm::length(layout.queueDirection) > 0.0f) layout.queueDirection = glm::normalize(layout.queueDirection);
    seats = std::move(seatList);
    // 좌석은 모두 같은 통이라 첫 좌석 크기로 모델마다 앉는 자세(무릎 각도)를 맞춘다
    if (!seats.empty())
        for (auto& model : models) model->FitSeat(seats.front().seatHeight, seats.front().seatRadius);
    squidward = squidwardPtr;
    orderManager = orders;
    customers.clear();
    queue.clear();
    spawnTimer = RandomRange(minSpawnSeconds, maxSpawnSeconds);
    ready = !models.empty() && orderManager != nullptr;
}

float CustomerManager::RandomRange(float minValue, float maxValue) {
    return std::uniform_real_distribution<float>(minValue, maxValue)(random);
}

void CustomerManager::Update(float deltaTime, bool acceptNewCustomers) {
    if (!ready) return;

    // 테이블의 팀 + 줄·주문 중인 팀이 maxTeams 미만일 때만 다음 손님 시계가 흐른다
    if (acceptNewCustomers && GetTeamCount() < maxTeams) {
        spawnTimer -= deltaTime;
        if (spawnTimer <= 0.0f) {
            Spawn();
            spawnTimer = RandomRange(minSpawnSeconds, maxSpawnSeconds);
        }
    }

    UpdateQueue();
    for (const auto& customer : customers) {
        if (customer->state == CustomerState::Ordering) UpdateOrdering(*customer);
        if (customer->state == CustomerState::ToSeat && !customer->IsMoving()) {
            const Seat& seat = seats[customer->seatIndex];
            customer->SitDown(seat.transform.position, seat.transform.rotation.y, seat.seatHeight);
            customer->state = CustomerState::Waiting;
            customer->stateTime = 0.0f;
        }
        customer->Update(deltaTime);
    }

    // 입구까지 나간 손님을 지운다: 자리를 비우고 주문(화면의 주문표)도 지운다
    for (auto it = customers.begin(); it != customers.end();) {
        Customer& customer = **it;
        if (!UpdateLeaving(customer)) {
            ++it;
            continue;
        }
        if (customer.seatIndex >= 0 && customer.seatIndex < static_cast<int>(seats.size()) &&
            seats[customer.seatIndex].customer == &customer)
            seats[customer.seatIndex].customer = nullptr;
        it = customers.erase(it);
    }
}

bool CustomerManager::UpdateLeaving(Customer& customer) {
    // 징징이가 영수증을 들고 가는 중이면(주문 포인터를 갖고 있음) 창구에 넣을 때까지 기다렸다 나간다
    const bool orderDone = !customer.order || customer.order->state == OrderState::Submitted;
    // 다 먹었다
    const bool finishedEating = customer.state == CustomerState::Eating && customer.stateTime >= customer.eatDuration;
    // 제한 시간 안에 음식을 못 받았다: 앉아서 기다리던 손님, 또는 빈자리가 없어 계산대 앞에서 기다리던 손님.
    // 자리로 걸어가는 중(ToSeat)이면 앉은 뒤(Waiting) 바로 일어난다
    const bool timedOut = customer.order && !customer.order->served &&
                          customer.order->state != OrderState::Taking &&
                          orderManager->GetTimeLeft(*customer.order) <= 0.0f &&
                          (customer.state == CustomerState::Waiting || customer.state == CustomerState::Ordering);
    if ((finishedEating || timedOut) && orderDone) {
        // 일어나서 나간다. 주문은 끝났으니 주문표를 지운다
        if (customer.state == CustomerState::Ordering)
            queue.erase(std::remove(queue.begin(), queue.end(), &customer), queue.end()); // 계산대 줄에서 빠진다
        if (timedOut && !finishedEating) { // 못 먹고 화나서 나간다
            SoundManager::PlaySFX("angry", 0.8f, 0.08f);
            if (onCustomerMissed) onCustomerMissed();
        }
        customer.state = CustomerState::Leaving;
        customer.stateTime = 0.0f;
        if (customer.order) {
            orderManager->Remove(customer.order);
            customer.order = nullptr;
        }
        customer.StandUp(); // 서 있으면 아무것도 안 한다
        return false;
    }
    if (customer.state != CustomerState::Leaving || customer.IsSitting() || customer.IsMoving()) return false;

    // 다 일어났거나 입구에 닿았다
    glm::vec3 toEntrance = layout.entrance - customer.transform.position;
    toEntrance.y = 0.0f;
    if (glm::length(toEntrance) < 0.05f) return true;
    // 자리마다 정해 둔 나가는 길로 입구까지 간다 (없으면 왔던 길을 거꾸로)
    std::vector<glm::vec3> path;
    if (customer.seatIndex >= 0 && customer.seatIndex < static_cast<int>(seats.size())) {
        const Seat& seat = seats[customer.seatIndex];
        if (!seat.exitPath.empty()) path = seat.exitPath;
        else path.assign(seat.approachPath.rbegin(), seat.approachPath.rend());
    }
    path.push_back(layout.entrance);
    customer.SetPath(path);
    return false;
}

void CustomerManager::Spawn() {
    const CustomerModel& model = *models[std::uniform_int_distribution<size_t>(0, models.size() - 1)(random)];
    auto customer = std::make_unique<Customer>(model);
    customer->transform.position = layout.entrance;
    customer->transform.rotation.y = YawOf(-layout.queueDirection);
    customer->FaceYaw(customer->transform.rotation.y);
    customer->state = CustomerState::Entering;
    SoundManager::PlaySFX("bell", 0.6f);
    queue.push_back(customer.get());
    customers.push_back(std::move(customer));
}

void CustomerManager::UpdateQueue() {
    // 맨 앞 손님의 앞면이 계산대 앞에 닿고, 뒷사람은 앞사람 두께 + 간격만큼 뒤에 선다
    const float faceCounter = YawOf(-layout.queueDirection);
    float distance = 0.0f;
    for (size_t i = 0; i < queue.size(); ++i) {
        Customer& customer = *queue[i];
        distance += (i == 0 ? 0.0f : queue[i - 1]->GetDepth() * 0.5f + layout.queueGap) + customer.GetDepth() * 0.5f;
        glm::vec3 slot = layout.counterFront + layout.queueDirection * distance;
        slot.y = layout.counterFront.y;

        if (glm::length(customer.GetDestination() - slot) > 0.01f) customer.MoveTo(slot);
        if (customer.IsMoving()) continue;

        customer.FaceYaw(faceCounter);
        if (customer.state == CustomerState::Entering) {
            customer.state = CustomerState::Queueing;
            customer.stateTime = 0.0f;
        }
        if (i == 0 && customer.state == CustomerState::Queueing) {
            customer.state = CustomerState::Ordering;
            customer.stateTime = 0.0f;
            customer.orderDelay = RandomRange(minOrderDelay, maxOrderDelay);
        }
    }
}

void CustomerManager::UpdateOrdering(Customer& customer) {
    if (!customer.order) {
        // 메뉴를 다 고르면 징징이에게 주문한다. 징징이가 한숨 쉬는 중이면 끝날 때까지 기다린다.
        if (customer.stateTime < customer.orderDelay) return;
        if (squidward) {
            if (!squidward->CanTakeOrder()) return;
            customer.order = orderManager->CreateOrder(&customer);
            squidward->TakeOrder(customer.order);
        } else { // 징징이 모델이 없으면 바로 주문 완료
            customer.order = orderManager->CreateOrder(&customer);
            customer.order->state = OrderState::Taken;
            orderManager->Submit(*customer.order);
        }
        return;
    }
    if (customer.order->state == OrderState::Taking) return;

    // 주문이 끝났다 → 빈 자리로 간다
    Seat* seat = PickEmptySeat();
    if (!seat) return; // 자리가 날 때까지 계산대 앞에서 기다린다
    seat->customer = &customer;
    customer.seatIndex = static_cast<int>(seat - seats.data());
    customer.order->seatNumber = seat->number;
    std::vector<glm::vec3> path = seat->approachPath;
    path.push_back(seat->transform.position);
    customer.SetPath(path);
    customer.state = CustomerState::ToSeat;
    customer.stateTime = 0.0f;
    queue.erase(std::remove(queue.begin(), queue.end(), &customer), queue.end());
}

Seat* CustomerManager::PickEmptySeat() {
    // 한 팀이 테이블 하나를 쓴다: 아무도 없는 테이블을 랜덤으로 고르고, 그 테이블의 의자 중 하나를 랜덤으로 고른다
    auto tableEmpty = [&](int number) {
        return std::all_of(seats.begin(), seats.end(), [&](const Seat& s) { return s.number != number || s.IsEmpty(); });
    };
    std::vector<Seat*> candidates;
    for (Seat& seat : seats) {
        if (tableEmpty(seat.number)) candidates.push_back(&seat);
    }
    if (candidates.empty()) return nullptr;
    return candidates[std::uniform_int_distribution<size_t>(0, candidates.size() - 1)(random)];
}

Customer* CustomerManager::GetServableCustomer(int seatIndex) const {
    if (seatIndex < 0 || seatIndex >= static_cast<int>(seats.size())) return nullptr;
    Customer* customer = seats[seatIndex].customer;
    if (!customer || customer->state != CustomerState::Waiting || !customer->IsSitting()) return nullptr;
    const Order* order = customer->order;
    if (!order || order->state == OrderState::Taking || order->served) return nullptr;
    return customer;
}

bool CustomerManager::Serve(Customer& customer) {
    if (customer.state != CustomerState::Waiting || !customer.StartEating()) return false;
    customer.eatDuration = RandomRange(minEatSeconds, maxEatSeconds);
    if (customer.order) customer.order->served = true; // 화면 위 주문표를 바로 숨긴다
    return true;
}

void CustomerManager::RenderOutline(ShaderManager& shaders, int seatIndex) const {
    const Customer* customer = GetServableCustomer(seatIndex);
    if (!customer) return;
    constexpr float kOutlineWidth = 0.012f; // 외곽선 두께(월드)
    glEnable(GL_STENCIL_TEST);
    glStencilMask(0xFF);
    glClear(GL_STENCIL_BUFFER_BIT);
    // 1) 몸 그대로 스텐실에만 표시한다. 이미 그린 손님과 같은 표면이라 깊이 오차로 구멍이 나지 않게 살짝 당긴다
    glStencilFunc(GL_ALWAYS, 1, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-0.5f, -1.0f);
    shaders.SetFloat("uExpand", 0.0f);
    customer->Render(shaders);
    glDisable(GL_POLYGON_OFFSET_FILL);
    // 2) 법선 방향으로 부풀린 몸을 스텐실 밖에만 흰색으로 그린다
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
    glStencilMask(0x00);
    shaders.SetFloat("uExpand", kOutlineWidth);
    customer->Render(shaders);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glStencilMask(0xFF);
    glDisable(GL_STENCIL_TEST);
}

int CustomerManager::StartEatingAll() {
    int count = 0;
    for (const auto& customer : customers)
        if (Serve(*customer)) ++count;
    if (count > 0) SoundManager::PlaySFX("register", 0.8f);
    return count;
}

void CustomerManager::Render(ShaderManager& shaders) const {
    for (const auto& customer : customers) customer->Render(shaders);
}

void CustomerManager::RenderOrderMarkers(ShaderManager& shaders, const glm::mat4& view, OrderBurgerView& burgerView,
                                         const Order* highlight, float pulse) const {
    ResourceManager& resources = ResourceManager::Get();
    Mesh* quad = resources.GetQuad();
    Texture* card = resources.GetTexture(kOrderCardTexture);
    if (!quad || !card || !card->IsLoaded() || !orderManager) return;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // 시점 방향 빌보드: 빌보드마다 자기 위치에서 카메라 위치를 향하는 방향을 정면으로 삼는다.
    // 월드 위(0,1,0)는 그림이 옆으로 기울지 않게 가로 축을 정하는 데만 쓴다. 카메라 위치 = 뷰 행렬 역행렬의 이동 부분
    const glm::vec3 cameraPosition = glm::vec3(glm::inverse(view)[3]);
    const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    const glm::vec3 cameraRight(view[0][0], view[1][0], view[2][0]); // 바로 위·아래에서 볼 때 대신 쓴다
    for (const auto& customer : customers) {
        if (!customer->visible || !customer->HasPlacedOrder() || !customer->order) continue;
        const bool highlighted = highlight && customer->order == highlight;
        const glm::vec3 center =
            customer->GetHeadTop() + glm::vec3(0.0f, orderMarkerGap + orderMarkerSize * 0.5f, 0.0f);
        const glm::vec3 offset = cameraPosition - center;
        if (glm::length(offset) < 1e-4f) continue;
        const glm::vec3 forward = glm::normalize(offset); // 사각형 정면(+Z)이 카메라를 향한다
        glm::vec3 right = glm::cross(worldUp, forward);
        right = glm::length(right) > 1e-4f ? glm::normalize(right) : cameraRight;
        const glm::vec3 up = glm::cross(forward, right);
        // layer번째 장: 가로·세로 크기, 카메라 쪽으로 띄우는 정도
        auto draw = [&](float width, float height, int layer) {
            glm::mat4 model(1.0f);
            model[0] = glm::vec4(right * width, 0.0f);
            model[1] = glm::vec4(up * height, 0.0f);
            model[2] = glm::vec4(forward, 0.0f);
            model[3] = glm::vec4(center + forward * (kOrderLayerGap * static_cast<float>(layer)), 1.0f);
            shaders.SetMat4("uModel", model);
            quad->Draw();
        };

        shaders.SetBool("uUnlit", true);
        shaders.SetBool("uUseTexture", true);
        shaders.SetFloat("uOpacity", 1.0f);
        card->Bind(0);
        // 0) 받을 손님이면 카드 뒤에 조금 더 큰 노란 카드를 깔아 테두리처럼 보이게 한다 (pulse로 투명 ↔ 불투명이 오간다)
        if (highlighted) {
            shaders.SetVec3("uColor", kOrderHighlightColor);
            shaders.SetFloat("uFillTop", 1.0f);
            shaders.SetFloat("uOpacity", pulse);
            glDepthMask(GL_FALSE); // 투명할 때 뒤의 다른 표시를 가리지 않게 깊이를 쓰지 않는다
            const float rim = orderMarkerSize * kOrderHighlightRim;
            draw(rim, rim, -1);
            glDepthMask(GL_TRUE);
            shaders.SetFloat("uOpacity", 1.0f);
        }
        // 1) 하얀 둥근 카드 (깊이를 쓴다: 뒤의 다른 물체를 가린다)
        shaders.SetVec3("uColor", glm::vec3(1.0f));
        shaders.SetFloat("uFillTop", 1.0f);
        draw(orderMarkerSize, orderMarkerSize, 0);
        // 2) 남은 시간 카드: 같은 평면 위에 겹치므로 깊이를 쓰지 않고 덮는다. 같은 하얀 카드 그림에 색을 곱해서 초록~빨강.
        //    남은 비율만큼 아래에서부터만 그려서 물이 빠지듯 높이가 줄어든다
        const Order& order = *customer->order;
        const float ratio = orderManager->GetTimeLeftRatio(order);
        if (ratio > 0.0f) {
            glDepthMask(GL_FALSE);
            glDepthFunc(GL_LEQUAL);
            shaders.SetVec3("uColor", OrderManager::TimerColor(orderManager->GetTimeLeft(order)));
            shaders.SetFloat("uFillTop", ratio);
            draw(orderMarkerSize, orderMarkerSize, 1);
            shaders.SetFloat("uFillTop", 1.0f);
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
        }
        shaders.SetBool("uUnlit", false);

        // 3) 주문 버거: 실제 재료 모델을 쌓아 카드 앞에 세운다. 카드 평면과 같은 방향으로 돌리고
        //    윗면이 보이게 카메라 쪽으로 조금 숙인다. 버거가 카드에 파묻히지 않게 반지름만큼 앞으로 뺀다
        const OrderBurgerView::Stack stack = burgerView.Build(order.recipe.ingredients);
        if (stack.layers.empty()) continue;
        const float extent = std::max(2.0f * stack.radius, OrderBurgerView::ProjectedHeight(stack, kOrderBurgerTilt));
        const float burgerScale = orderMarkerSize * kOrderBurgerFit / extent;
        glm::mat4 base(1.0f);
        base[0] = glm::vec4(right, 0.0f);
        base[1] = glm::vec4(up, 0.0f);
        base[2] = glm::vec4(forward, 0.0f);
        const float behind = stack.radius + stack.height * 0.5f * std::sin(glm::radians(kOrderBurgerTilt)); // 숙인 뒤 뒤로 가장 튀어나온 거리
        base[3] = glm::vec4(center + forward * ((behind + 0.01f) * burgerScale), 1.0f);
        base = base * glm::rotate(glm::mat4(1.0f), glm::radians(kOrderBurgerTilt), glm::vec3(1.0f, 0.0f, 0.0f)) *
               glm::scale(glm::mat4(1.0f), glm::vec3(burgerScale)) *
               glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -stack.height * 0.5f, 0.0f));
        // 가게 조명만 받으면 어둡다. 주문표 속 버거와 똑같이 보이게, 버거 자신의 좌표계(세운 버거를 카메라가
        // 조금 내려다보는 모습 = 주문표와 같은 구도)로 법선을 돌려 주문표와 같은 빛으로 그린다
        glm::mat3 frame(base);
        for (int axis = 0; axis < 3; ++axis) frame[axis] = glm::normalize(frame[axis]);
        shaders.SetBool("uUseLightFrame", true);
        shaders.SetMat4("uLightFrame", glm::mat4(glm::transpose(frame)));
        shaders.SetVec3("uLightDirection", glm::normalize(kTicketLightDirection));
        shaders.SetBool("uReferenceLighting", true);
        burgerView.Draw(shaders, stack, base, cameraPosition);
        shaders.SetBool("uUseLightFrame", false);
    }

    glDisable(GL_BLEND);
    shaders.SetBool("uUnlit", false); // 같은 셰이더로 그리는 다른 물체는 조명을 받는다
    shaders.SetFloat("uOpacity", 1.0f);
}
