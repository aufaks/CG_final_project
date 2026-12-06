#pragma once
#include "Character/Player.h"
#include "Object/InteractableObject.h"

#include <functional>

// 사장실 책상에 앉은 집게사장. 영업이 끝난 뒤 빈손으로 조준하고 E를 누르면 오늘 번 돈을 낸다.
// 정산 컷신·결과는 씬이 콜백으로 처리한다.
class PaydayTarget : public InteractableObject {
public:
    struct Hooks {
        std::function<bool()> ready; // 돈을 낼 수 있는가 (영업이 끝났고 아직 내지 않았다)
        std::function<void()> pay;   // 정산 컷신을 시작한다
    };

    PaydayTarget(const Collider& bounds, Hooks hooks) : bounds(bounds), hooks(std::move(hooks)) {}

    Collider GetWorldCollider() const override { return bounds; }
    bool CanFocus(const Player& player) const override { return !player.heldObject && hooks.ready && hooks.ready(); }
    bool UsesInteractKey() const override { return true; }
    void OnInteract(Player& player) override {
        if (CanFocus(player) && hooks.pay) hooks.pay();
    }

private:
    Collider bounds;
    Hooks hooks;
};
