#pragma once
#include "Object/PickupObject.h"
#include "Render/ShaderManager.h"
#include <functional>

// 탁자에 쌓인 쟁반 더미. 빈손으로 선택하면 쟁반 하나를 꺼낸다.
class TrayStack : public InteractableObject {
public:
    TrayStack(std::unique_ptr<Model> tray, const glm::mat4& base, std::function<void()> dispense,
              int count = 4, float spacing = 0.051f, glm::vec3 stackDirection = glm::vec3(0, 1, 0))
        : tray(std::move(tray)), base(base), dispense(std::move(dispense)), count(count),
          layerStep(stackDirection * spacing) {}

    Collider GetWorldCollider() const override {
        const glm::vec3 end = static_cast<float>(count - 1) * layerStep;
        const glm::vec3 padding(0.04f, 0.03f, 0.04f);
        const glm::vec3 min = tray->GetBoundsMin() + glm::min(end, glm::vec3(0.0f)) - padding;
        const glm::vec3 max = tray->GetBoundsMax() + glm::max(end, glm::vec3(0.0f)) + padding;
        return Collider::FromLocalBounds(min, max, base);
    }
    bool CanPrimaryInteract() const override { return static_cast<bool>(dispense); }
    void OnPrimaryInteract(Player&) override { if (dispense) dispense(); }
    // 이 더미에서 꺼낸 것과 같은 빈 물건을 들고 좌클릭하면 도로 넣는다
    void SetReturnFilter(std::function<bool(const PickupObject&)> filter) { accepts = std::move(filter); }
    bool CanReceiveItem(const PickupObject& item) const override { return accepts && accepts(item); }
    bool ReceiveItem(Player& player, PickupObject& item) override {
        if (!CanReceiveItem(item)) return false;
        if (player.heldObject == &item) player.heldObject = nullptr;
        item.Destroy();
        return true;
    }
    const Model& GetModel() const { return *tray; }
    const glm::mat4& GetMatrix() const { return base; }
    void Draw(ShaderManager& shaders, const glm::vec3& camera) const {
        for (int i = 0; i < count; ++i)
            tray->Draw(shaders, Layer(i), camera);
    }
    void DrawGeometry(ShaderManager& shaders, const glm::mat4& transform) const {
        for (int i = 0; i < count; ++i) {
            shaders.SetMat4("uModel", transform * glm::translate(glm::mat4(1.0f), static_cast<float>(i) * layerStep));
            tray->DrawGeometry();
        }
    }
private:
    glm::mat4 Layer(int i) const { return base * glm::translate(glm::mat4(1.0f), static_cast<float>(i) * layerStep); }
    std::unique_ptr<Model> tray;
    glm::mat4 base{1.0f};
    std::function<void()> dispense;
    std::function<bool(const PickupObject&)> accepts;
    int count;
    glm::vec3 layerStep;
};

class TrayPickup;

// 탁자 전체를 조준할 수 있고, 트레이는 윗면 중앙에 놓는다.
class TrayPlacementSurface : public InteractableObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    TrayPlacementSurface(const Collider& bounds, const glm::vec3& topCenter)
        : bounds(bounds), topCenter(topCenter) {}
    Collider GetWorldCollider() const override { return bounds; }
    bool CanFocus(const Player& player) const override;
    glm::mat4 Placement(const Model& tray) const {
        return glm::translate(glm::mat4(1.0f), topCenter + glm::vec3(0, 0.005f - tray.GetBoundsMin().y, 0));
    }
    void SetPlaced(TrayPickup* tray) { placed = tray; }
    void OnObjectRemoving(const InteractableObject* object) override;
private:
    Collider bounds;
    glm::vec3 topCenter;
    TrayPickup* placed = nullptr; // 상호작용 배열이 소유하고, 씬 종료까지 유지된다.
};

// 트레이의 넓은 윗면이 1인칭 화면에서 보이도록 기울인다.
class TrayPickup : public PickupObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    // 트레이 기준으로 버거는 왼쪽, 음료는 오른쪽 위에 둔다.
    static constexpr float kBurgerOffsetX = -0.06f;
    static constexpr float kCupOffsetX = 0.13f;
    static constexpr float kCupOffsetZ = -0.065f;
    explicit TrayPickup(std::unique_ptr<Model> model) : PickupObject(std::move(model), glm::mat4(1.0f)) {}
    PickupObject* GetCup() const { return cup; }
    bool SetCup(PickupObject* value) {
        if (!value || cup) return false;
        cup = value;
        return true;
    }
    void RemoveCup(const PickupObject* value) { if (cup == value) cup = nullptr; }
    const PickupObject* GetFryBag() const { return fryBag; }
    bool SetFryBag(PickupObject* value) {
        if (!value || fryBag) return false;
        fryBag = value;
        return true;
    }
    void RemoveFryBag(const PickupObject* value) { if (fryBag == value) fryBag = nullptr; }
    const PickupObject* GetPlate() const { return plate; }
    bool SetPlate(PickupObject* value) {
        if (!value || plate) return false;
        plate = value;
        return true;
    }
    void RemovePlate(const PickupObject* value) { if (plate == value) plate = nullptr; }
    void OnObjectRemoving(const InteractableObject* object) override {
        if (cup == object) cup = nullptr;
        if (plate == object) plate = nullptr;
        if (fryBag == object) fryBag = nullptr;
    }
    bool CanUseOn(const Player& player, const InteractableObject& target) const override {
        const auto* surface = dynamic_cast<const TrayPlacementSurface*>(&target);
        return surface && surface->CanFocus(player);
    }
    void UseOn(Player& player, InteractableObject* target) override {
        auto* surface = dynamic_cast<TrayPlacementSurface*>(target);
        if (!surface || !surface->CanFocus(player)) return;
        SetWorldMatrix(surface->Placement(GetModel()));
        surface->SetPlaced(this);
        SoundManager::PlaySFX("tray", 0.8f, 0.05f);
        player.heldObject = nullptr;
    }
    void Discard() override {
        if (plate) plate->Discard();
        if (cup) cup->Discard();
        if (fryBag) fryBag->Discard();
        PickupObject::Discard();
    }
    void UpdateHeld(const Player& player) override { UpdateHeldFlatItem(player); }
    // 손님에게 건넨다: 테이블 위에 내려놓고, 손님이 나갈 때(씬이 Discard할 때)까지 아무도 집지 못한다
    void HandOver(const glm::mat4& tableMatrix) { SetWorldMatrix(tableMatrix); handedOver = true; }
    bool IsHandedOver() const override { return handedOver; }
private:
    bool handedOver = false;
    PickupObject* cup = nullptr; // 상호작용 배열이 소유한다.
    PickupObject* plate = nullptr;
    PickupObject* fryBag = nullptr;
};

inline bool TrayPlacementSurface::CanFocus(const Player& player) const {
    if (!dynamic_cast<TrayPickup*>(player.heldObject)) return false;
    return !placed || placed == player.heldObject || !placed->GetWorldCollider().Intersects(bounds);
}

inline void TrayPlacementSurface::OnObjectRemoving(const InteractableObject* object) {
    if (placed == object) placed = nullptr;
}
