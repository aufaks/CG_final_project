#pragma once
#include "Cooking/Plate.h"

class PrettyBurgerMaker : public InteractableObject {
public:
    PrettyBurgerMaker(std::unique_ptr<Model> model, const glm::mat4& matrix)
        : model(std::move(model)), matrix(matrix),
          bounds(Collider::FromLocalBounds(this->model->GetBoundsMin(), this->model->GetBoundsMax(), matrix)) {}

    Collider GetWorldCollider() const override { return bounds; }
    const Model& GetModel() const { return *model; }
    const glm::mat4& GetMatrix() const { return matrix; }

    bool CanFocus(const Player& player) const override {
        const auto* item = dynamic_cast<const PickupObject*>(player.heldObject);
        return item && CanReceiveItem(*item);
    }
    bool CanReceiveItem(const PickupObject& item) const override {
        const auto* plate = dynamic_cast<const PlatePickup*>(&item);
        return plate && plate->HasBurger();
    }
    bool ReceiveItem(Player&, PickupObject& item) override {
        auto* plate = dynamic_cast<PlatePickup*>(&item);
        return plate && plate->RecolorBurger();
    }

private:
    std::unique_ptr<Model> model;
    glm::mat4 matrix;
    Collider bounds;
};
