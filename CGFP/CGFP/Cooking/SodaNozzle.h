#pragma once
#include "Cooking/CupStack.h"

class SodaNozzle : public InteractableObject {
public:
    SodaNozzle(const Collider& bounds, std::shared_ptr<const Model> cola)
        : bounds(bounds), cola(std::move(cola)) {}

    Collider GetWorldCollider() const override { return bounds; }
    bool CanFocus(const Player& player) const override {
        const auto* item = dynamic_cast<const PickupObject*>(player.heldObject);
        return item && CanReceiveItem(*item);
    }
    bool CanReceiveItem(const PickupObject& item) const override {
        const auto* cup = dynamic_cast<const CupPickup*>(&item);
        return cup && !cup->HasCola() && cola;
    }
    bool ReceiveItem(Player&, PickupObject& item) override {
        auto* cup = dynamic_cast<CupPickup*>(&item);
        if (!cup || !cup->FillWithCola(cola)) return false;
        SoundManager::PlaySFX("pour", 0.8f, 0.05f);
        return true;
    }

private:
    Collider bounds;
    std::shared_ptr<const Model> cola;
};
