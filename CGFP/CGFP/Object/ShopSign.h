#pragma once
#include "Object/InteractableObject.h"
#include "Character/Player.h"
#include "Order/DayManager.h"
#include "Render/Model.h"

// 가게 안쪽에서 E로 뒤집는 영업 표지판. 닫힘 → 영업 시작, 영업 중 → 영업 종료(그날은 다시 못 연다)
class ShopSign : public InteractableObject {
public:
    ShopSign(std::unique_ptr<Model> model, const glm::mat4& matrix, DayManager& day)
        : model(std::move(model)), matrix(matrix), day(day),
          bounds(Collider::FromLocalBounds(this->model->GetBoundsMin(), this->model->GetBoundsMax(), matrix)) {}

    bool CanFocus(const Player& player) const override {
        return (day.CanOpen() || day.IsOpen()) && player.camera.position.z > bounds.max.z;
    }
    bool UsesInteractKey() const override { return true; }
    void OnInteract(Player& player) override {
        if (!CanFocus(player)) return;
        if (day.IsOpen()) day.Close();
        else day.Open();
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
