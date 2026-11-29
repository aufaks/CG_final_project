#pragma once
#include "Cooking/IngredientBox.h"
#include <vector>

class SpatulaPickup;

// 불판은 빈 조리 위치에 패티를 배치한다.
class Grill : public InteractableObject {
public:
    Grill(const Collider& bounds, std::vector<glm::vec3> positions)
        : bounds(bounds), positions(std::move(positions)), patties(this->positions.size(), nullptr) {}
    Collider GetWorldCollider() const override { return bounds; }
    bool CanFocus(const Player& player) const override;
    bool PlacePatty(IngredientPickup& patty) {
        // 이전에 꺼낸 패티의 오래된 슬롯 참조를 정리한다.
        for (auto& existing : patties) if (existing == &patty && !patty.IsOnGrill()) existing = nullptr;
        for (size_t i = 0; i < patties.size(); ++i) {
            if (patties[i] && patties[i]->IsOnGrill()) continue;
            patties[i] = &patty;
            patty.PlaceOnGrill(positions[i]);
            return true;
        }
        return false;
    }
    bool ReceiveItem(Player& player, PickupObject& item) override {
        auto* patty = dynamic_cast<IngredientPickup*>(&item);
        if (!patty || patty->GetType() != IngredientType::Patty) return false;
        if (PlacePatty(*patty)) player.heldObject = nullptr;
        return true; // 그릴이 가득 차면 패티를 계속 들고 있는다.
    }
    void OnObjectRemoving(const InteractableObject* object) override {
        for (auto& patty : patties) if (patty == object) patty = nullptr;
    }
private:
    Collider bounds;
    std::vector<glm::vec3> positions;
    std::vector<IngredientPickup*> patties; // 씬의 상호작용 배열이 소유한다.
};

// 뒤집개는 그릴 위 패티 하나만 싣고 트레이로 옮긴다.
class SpatulaPickup : public PickupObject {
public:
    SpatulaPickup(std::unique_ptr<Model> model, const glm::mat4& matrix)
        : PickupObject(std::move(model), matrix) {}
    void UseOn(Player&, InteractableObject* target) override {
        if (!patty) {
            auto* selected = dynamic_cast<IngredientPickup*>(target);
            if (selected && selected->GetType() == IngredientType::Patty && selected->IsOnGrill()) {
                patty = selected;
                patty->TakeFromGrill();
            }
        } else if (auto* grill = dynamic_cast<Grill*>(target)) {
            if (grill->PlacePatty(*patty)) patty = nullptr;
        } else if (auto* tray = dynamic_cast<TrayPickup*>(target)) {
            tray->AddIngredient(patty->GetSharedModel(), patty->GetIngredient());
            patty->AttachToTray();
            patty = nullptr;
        }
    }
    void Drop(Player& player) override {
        if (patty) {
            patty->DropFromSpatula(player);
            patty = nullptr;
        } else {
            PickupObject::Drop(player);
        }
    }
    const IngredientPickup* GetPatty() const { return patty; }
    void OnObjectRemoving(const InteractableObject* object) override {
        if (patty == object) patty = nullptr;
    }
    void OnRemoved(Player& player) override {
        if (patty) { patty->DropFromSpatula(player); patty = nullptr; }
    }
    glm::mat4 PattyMatrix() const {
        const glm::vec3 min = patty->GetModel().GetBoundsMin();
        const glm::vec3 max = patty->GetModel().GetBoundsMax();
        const glm::vec3 center = (min + max) * 0.5f;
        // 날은 뒤집개의 XY 평면이므로 패티의 XZ 윗면을 같은 평면에 맞춘다.
        const float offset = 0.005f + (max.y - min.y) * 0.5f;
        return GetMatrix() * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.41f, offset)) *
            glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1, 0, 0)) *
            glm::translate(glm::mat4(1.0f), -center);
    }
private:
    IngredientPickup* patty = nullptr; // 씬의 상호작용 배열이 소유한다.
};

inline bool Grill::CanFocus(const Player& player) const {
    const auto* ingredient = dynamic_cast<const IngredientPickup*>(player.heldObject);
    if (ingredient && ingredient->GetType() == IngredientType::Patty) return true;
    const auto* spatula = dynamic_cast<const SpatulaPickup*>(player.heldObject);
    return spatula && spatula->GetPatty();
}
