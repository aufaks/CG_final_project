#pragma once
#include "Object/Object.h"

class Player;
class PickupObject;

// 조준해서 상호작용할 수 있는 오브젝트의 공통 인터페이스.
class InteractableObject : public Object {
public:
    virtual void OnInteract(Player& player) {}
    virtual void OnPrimaryInteract(Player& player) { if (CanPickUp()) OnInteract(player); }
    virtual const InteractableObject* GetSupport() const { return nullptr; }
    virtual bool CanPickUp() const { return false; }
    virtual bool CanFocus(const Player&) const { return true; }
    // 손님에게 건넨 물건 (테이블 위 트레이). 이 물건과 그 위에 올린 것은 조준하지 않는다
    virtual bool IsHandedOver() const { return false; }
    virtual bool IntersectsPickingRay(const glm::vec3& origin, const glm::vec3& direction,
                                      float distance, float& hit) const {
        return GetWorldCollider().IntersectsRay(origin, direction, distance, hit);
    }
    virtual bool UsesInteractKey() const { return false; }
    virtual bool CanPrimaryInteract() const { return CanPickUp(); }
    // 우클릭 상호작용 (예: 재료 묶음에서 하나 꺼내기)
    virtual bool CanSecondaryInteract(const Player&) const { return false; }
    virtual void OnSecondaryInteract(Player&) {}
    virtual bool CanReceiveItem(const PickupObject&) const { return false; }
    virtual bool ReceiveItem(Player&, PickupObject&) { return false; }
    // 삭제 직전 관리자가 호출해 다른 오브젝트를 가리키는 참조를 해제한다.
    virtual void OnObjectRemoving(const InteractableObject*) {}
    virtual void OnRemoved(Player&) {}
    // 맵을 읽을 때 놓는 물건 중 상태가 바뀌는 것(뒤집개·소스통·문·그릴·튀김기 등)에 붙이는 고정 번호.
    // 세이브에서 영업 도중 상태를 되살릴 때 같은 물건을 찾는 데 쓴다 (-1이면 없음)
    int saveKey = -1;
};
