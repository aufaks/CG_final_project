#pragma once
#include "Cooking/IngredientBox.h"
#include "Cooking/IngredientBundle.h"
#include <algorithm>
#include <vector>

class SpatulaPickup;

// 불판은 빈 조리 위치에 패티를 배치한다.
class Grill : public InteractableObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    Grill(const Collider& bounds, std::vector<glm::vec3> positions)
        : bounds(bounds), positions(std::move(positions)), patties(this->positions.size(), nullptr) {}
    Collider GetWorldCollider() const override { return bounds; }
    bool CanFocus(const Player& player) const override;
    bool HasFreeSlot() const {
        return std::any_of(patties.begin(), patties.end(),
            [](const IngredientPickup* patty) { return !patty || !patty->IsOnGrill(); });
    }
    bool CanReceiveItem(const PickupObject& item) const override {
        const auto* ingredient = dynamic_cast<const IngredientPickup*>(&item);
        return ingredient && ingredient->GetType() == IngredientType::Patty && HasFreeSlot();
    }
    bool PlacePatty(IngredientPickup& patty) {
        // 이전에 꺼낸 패티의 오래된 슬롯 참조를 정리한다.
        for (auto& existing : patties) if (existing == &patty && !patty.IsOnGrill()) existing = nullptr;
        for (size_t i = 0; i < patties.size(); ++i) {
            if (patties[i] && patties[i]->IsOnGrill()) continue;
            patties[i] = &patty;
            patty.PlaceOnGrill(positions[i]);
            SoundManager::PlaySFX("patty_place", 0.6f, 0.08f); // 닿는 퍽 + 지글
            SoundManager::PlaySFX("sizzle", 0.8f, 0.08f);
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

// 뒤집개는 재료 하나(안 익은 패티·소스통 제외)를 떠서 접시나 그릴로 옮긴다.
class SpatulaPickup : public PickupObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    SpatulaPickup(std::unique_ptr<Model> model, const glm::mat4& matrix)
        : PickupObject(std::move(model), matrix) {}
    bool CanUseOn(const Player&, const InteractableObject& target) const override {
        if (!patty) {
            // 생패티 묶음에서는 맨 위 한 장을 떠낸다
            if (const auto* bundle = dynamic_cast<const IngredientBundle*>(&target))
                return bundle->GetType() == IngredientType::Patty && bundle->GetCount() > 0;
            const auto* selected = dynamic_cast<const IngredientPickup*>(&target);
            return selected && selected->CanLoadOnSpatula();
        }
        if (const auto* grill = dynamic_cast<const Grill*>(&target))
            return patty->GetType() == IngredientType::Patty && grill->HasFreeSlot();
        const auto* plate = dynamic_cast<const PlatePickup*>(&target);
        return plate && plate->CanAddIngredient(patty->GetIngredient());
    }
    void UseOn(Player& player, InteractableObject* target) override {
        if (!target || !CanUseOn(player, *target)) return;
        if (!patty) {
            // 묶음에서 꺼낸 패티는 다음 프레임에 씬이 만들어 Load로 얹는다
            if (auto* bundle = dynamic_cast<IngredientBundle*>(target)) { bundle->TakeOne(); return; }
            Load(*static_cast<IngredientPickup*>(target));
        } else if (auto* grill = dynamic_cast<Grill*>(target)) {
            if (grill->PlacePatty(*patty)) patty = nullptr;
        } else if (auto* plate = dynamic_cast<PlatePickup*>(target)) {
            patty->AttachToPlate(*plate);
            patty = nullptr;
        }
    }
    // 패티를 실은 채 쓰레기통에 넣으면 패티만 버리고 뒤집개는 손에 남는다
    bool DiscardContents() override {
        if (!patty) return false;
        patty->Destroy();
        patty = nullptr;
        return true;
    }
    void Discard() override {
        if (patty) {
            patty->Destroy();
            patty = nullptr;
        }
        PickupObject::Discard();
    }
    void Drop(Player& player) override {
        if (patty) {
            patty->DropFromSpatula(player, PattyMatrix());
            patty = nullptr;
        } else {
            PickupObject::Drop(player);
        }
    }
    const IngredientPickup* GetPatty() const { return patty; } // 실린 재료 (패티가 아닐 수도 있다)
    // 묶음에서 생패티를 꺼낼 때는 패티가 아직 없으므로 뒤집개 행렬을 초기 위치로 쓴다.
    std::unique_ptr<IngredientPickup> CreateRawPatty(std::unique_ptr<Model> model) {
        if (patty || !model) return nullptr;
        auto ingredient = std::make_unique<IngredientPickup>(IngredientType::Patty, std::move(model), GetMatrix());
        Load(*ingredient);
        return ingredient;
    }
    void Load(IngredientPickup& ingredient) {
        patty = &ingredient;
        patty->LoadOnSpatula();
        SoundManager::PlaySFX("spatula_lift", 0.8f, 0.06f);
    }
    void OnObjectRemoving(const InteractableObject* object) override {
        if (patty == object) patty = nullptr;
    }
    void OnRemoved(Player& player) override {
        if (patty) { patty->DropFromSpatula(player, PattyMatrix()); patty = nullptr; }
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
    glm::mat4 RestOrientation() const override {
        // 뒤집개 날은 모델의 XY 평면에 있어 바닥에 평행하게 돌린다.
        return glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1, 0, 0));
    }
    glm::quat LandingRotation(const glm::quat& initial, const glm::quat& preferred) const override {
        // 손잡이 방향을 바닥에 투영해 원래 기울어진 쪽으로 쓰러지게 한다.
        const glm::vec3 up(0, 1, 0);
        const glm::vec3 longAxis = initial * glm::vec3(0, 1, 0);
        glm::vec3 flat(longAxis.x, 0, longAxis.z);
        if (glm::length(flat) < 0.0001f) return preferred;
        flat = glm::normalize(flat);
        // 날의 앞뒷면도 가능한 한 뒤집히지 않게 유지한다.
        const glm::vec3 normal = glm::dot(initial * glm::vec3(0, 0, 1), up) >= 0.0f ? up : -up;
        const glm::vec3 right = glm::normalize(glm::cross(flat, normal));
        return glm::normalize(glm::quat_cast(glm::mat3(right, flat, normal)));
    }
    IngredientPickup* patty = nullptr; // 씬의 상호작용 배열이 소유한다.
};

inline bool Grill::CanFocus(const Player& player) const {
    const auto* ingredient = dynamic_cast<const IngredientPickup*>(player.heldObject);
    if (ingredient && ingredient->GetType() == IngredientType::Patty) return true;
    const auto* spatula = dynamic_cast<const SpatulaPickup*>(player.heldObject);
    return spatula && spatula->GetPatty() && spatula->GetPatty()->GetType() == IngredientType::Patty;
}
