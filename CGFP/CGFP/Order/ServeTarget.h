#pragma once
#include "Cooking/Plate.h"
#include "Order/Serving.h"

#include <functional>

// 자리 하나에 앉은 손님을 조준하는 대상. 트레이를 든 채 좌클릭하면 트레이를 건넨다.
// 트레이에 접시가 있고 그 위 버거 재료가 손님 주문과 같아야 받는다 (순서는 달라도 된다). 아니면 트레이를 그대로 든다.
// 손님·주문은 씬이 콜백으로 알려 준다 (그래픽 없이 테스트할 수 있게).
class ServeTarget : public InteractableObject {
public:
    struct Hooks {
        std::function<const Recipe*()> waitingOrder; // 이 자리에서 음식을 기다리는 손님의 주문. 없으면 nullptr
        std::function<Collider()> bounds;            // 조준 범위 (앉은 손님 몸)
        // 손님이 음식을 받아 먹기 시작한다 (Perfect면 팁도 준다). 트레이를 테이블에 내려놓았으면 true,
        // false면 트레이를 바로 없앤다
        std::function<bool(ServeResult, TrayPickup&)> serve;
        std::function<void(ServeResult)> feedback;   // 판정 결과 안내 (효과음)
        std::function<TrayExtras(const TrayPickup&)> trayExtras; // 트레이 위 콜라·튀김·이쁜이 색. 없으면 아무것도 없는 것으로 본다
    };

    explicit ServeTarget(Hooks hooks, int seat = -1) : hooks(std::move(hooks)), seat(seat) {}
    int GetSeat() const { return seat; } // 씬이 정한 자리 번호 (조준한 손님 외곽선을 그릴 때 쓴다)

    bool CanFocus(const Player& player) const override {
        return dynamic_cast<const TrayPickup*>(player.heldObject) && WaitingOrder();
    }
    Collider GetWorldCollider() const override { return hooks.bounds ? hooks.bounds() : Collider(); }
    bool CanReceiveItem(const PickupObject& item) const override {
        return dynamic_cast<const TrayPickup*>(&item) && WaitingOrder();
    }
    bool ReceiveItem(Player& player, PickupObject& item) override {
        auto* tray = dynamic_cast<TrayPickup*>(&item);
        const Recipe* recipe = WaitingOrder();
        if (!tray || !recipe) return false;
        const auto* plate = dynamic_cast<const PlatePickup*>(tray->GetPlate());
        const TrayExtras extras = hooks.trayExtras ? hooks.trayExtras(*tray) : TrayExtras{};
        const ServeResult result = JudgeTray(plate ? &plate->GetBurgerData() : nullptr,
                                             plate && plate->IsBunBase(), extras, *recipe);
        if (hooks.feedback) hooks.feedback(result);
        if (!IsServed(result)) return true; // 틀리면 트레이를 계속 든다
        // 손님이 트레이째 받아 테이블에 둔다. 내려놓지 못했으면 접시·컵·봉지와 함께 없앤다
        const bool onTable = hooks.serve && hooks.serve(result, *tray);
        if (!onTable) tray->Discard();
        player.heldObject = nullptr;
        return true;
    }

private:
    const Recipe* WaitingOrder() const { return hooks.waitingOrder ? hooks.waitingOrder() : nullptr; }
    Hooks hooks;
    int seat = -1;
};
