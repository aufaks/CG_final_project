#pragma once
#include "Object/InteractableObject.h"
#include "Character/Player.h"
#include "Order/DayManager.h"
#include "Render/Model.h"

class ShopSign : public InteractableObject {
public:
    ShopSign(std::unique_ptr<Model> model, const glm::mat4& matrix, DayManager& day)
        : model(std::move(model)), matrix(matrix), day(day),
          bounds(Collider::FromLocalBounds(this->model->GetBoundsMin(), this->model->GetBoundsMax(), matrix)) {}

    bool CanFocus(const Player& player) const override {
        return day.CanOpen() && player.camera.position.z > bounds.max.z;
    }
    bool UsesInteractKey() const override { return true; }
    void OnInteract(Player& player) override {
        if (CanFocus(player)) day.Open();
    }

    Collider GetWorldCollider() const override { return bounds; }
    const Model& GetModel() const { return *model; }
    glm::mat4 GetMatrix() const {
        return day.IsOpen() ? glm::rotate(matrix, glm::radians(180.0f), glm::vec3(0, 1, 0)) : matrix;
    }

private:
    std::unique_ptr<Model> model;
    glm::mat4 matrix;
    DayManager& day;
    Collider bounds;
};
