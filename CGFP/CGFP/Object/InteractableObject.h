#pragma once
#include "Object/Object.h"

class Player;
class PickupObject;

// 상호작용 부모. E·F 상호작용 대상(요리 오브젝트)은 전부 상속한다.
class InteractableObject : public Object {
public:
    virtual void OnInteract(Player& player) {}
    virtual void OnPrimaryInteract(Player& player) { if (CanPickUp()) OnInteract(player); }
    virtual const InteractableObject* GetSupport() const { return nullptr; }
    virtual bool CanPickUp() const { return false; }
    virtual bool CanFocus(const Player&) const { return true; }
    virtual bool ReceiveItem(Player&, PickupObject&) { return false; }
    // 삭제 직전 관리자가 호출해 다른 오브젝트를 가리키는 참조를 해제한다.
    virtual void OnObjectRemoving(const InteractableObject*) {}
    virtual void OnRemoved(Player&) {}
};
