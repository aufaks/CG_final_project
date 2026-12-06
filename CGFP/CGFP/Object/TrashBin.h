#pragma once
#include "Object/PickupObject.h"

class TrashBin : public InteractableObject {
public:
    TrashBin(std::unique_ptr<Model> model, const glm::mat4& matrix)
        : model(std::move(model)), matrix(matrix),
          bounds(Collider::FromLocalBounds(this->model->GetBoundsMin(), this->model->GetBoundsMax(), matrix)) {}

    bool CanFocus(const Player& player) const override {
        return dynamic_cast<const PickupObject*>(player.heldObject) != nullptr;
    }
    bool CanReceiveItem(const PickupObject&) const override { return true; }
    bool ReceiveItem(Player& player, PickupObject& item) override {
        SoundManager::PlaySFX("trash", 0.75f, 0.08f); // 비닐봉지에 떨어지는 바스락
        if (item.DiscardContents()) return true; // 실린 것만 버리고 도구는 계속 든다
        item.Discard();
        player.heldObject = nullptr;
        return true;
    }
    Collider GetWorldCollider() const override { return bounds; }
    const Model& GetModel() const { return *model; }
    const glm::mat4& GetMatrix() const { return matrix; }

private:
    std::unique_ptr<Model> model;
    glm::mat4 matrix;
    Collider bounds;
};
