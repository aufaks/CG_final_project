#pragma once
#include "Cooking/TrayStack.h"

// 빈 컵을 포개어 놓고, 빈손으로 선택하면 하나를 꺼낸다.
class CupStack : public TrayStack {
public:
    CupStack(std::unique_ptr<Model> cup, const glm::mat4& base, std::function<void()> dispense)
        : TrayStack(std::move(cup), base, std::move(dispense), 4, 0.04f) {}
};

class CupPickup : public PickupObject {
public:
    explicit CupPickup(std::unique_ptr<Model> cup) : PickupObject(std::move(cup), glm::mat4(1.0f)) {}

    bool CanFocus(const Player& player) const override { return !tray || !player.heldObject; }
    const TrayPickup* GetTray() const { return tray; }
    const InteractableObject* GetSupport() const override { return tray; }
    Collider GetWorldCollider() const override {
        if (!tray) return PickupObject::GetWorldCollider();
        return Collider::FromLocalBounds(GetModel().GetBoundsMin() - glm::vec3(0.01f), GetModel().GetBoundsMax() + glm::vec3(0.01f), GetMatrix());
    }
    bool CanUseOn(const Player&, const InteractableObject& target) const override {
        const auto* selected = dynamic_cast<const TrayPickup*>(&target);
        return selected && !selected->GetCup();
    }
    void UseOn(Player& player, InteractableObject* target) override {
        auto* selected = dynamic_cast<TrayPickup*>(target);
        if (!selected || !selected->SetCup(this)) return;
        tray = selected;
        player.heldObject = nullptr;
    }
    void OnInteract(Player& player) override {
        if (player.heldObject) return;
        if (tray) { tray->RemoveCup(this); tray = nullptr; }
        PickupObject::OnInteract(player);
    }
    void OnObjectRemoving(const InteractableObject* object) override {
        if (tray == object) {
            SetWorldMatrix(GetMatrix());
            tray = nullptr;
        }
    }

    void UpdateHeld(const Player& player) override {
        const glm::vec3 forward = player.camera.GetForward();
        const glm::vec3 right = player.camera.GetRight();
        const glm::vec3 up = glm::normalize(glm::cross(right, forward));
        glm::mat4 held(1.0f);
        held[0] = glm::vec4(right, 0.0f);
        held[1] = glm::vec4(up, 0.0f);
        held[2] = glm::vec4(-forward, 0.0f);
        held[3] = glm::vec4(player.camera.position + forward * 0.60f + right * 0.34f - up * 0.25f, 1.0f);
        held = glm::scale(held, glm::vec3(1.5f));
        const glm::vec3 center = (GetModel().GetBoundsMin() + GetModel().GetBoundsMax()) * 0.5f;
        SetHeldMatrix(glm::translate(held, -center));
    }
    glm::mat4 GetMatrix() const override {
        if (!tray) return PickupObject::GetMatrix();
        // 버거를 피해 쟁반 안쪽 오른쪽 위에 놓는다.
        const glm::vec3 min = GetModel().GetBoundsMin();
        const glm::vec3 max = GetModel().GetBoundsMax();
        const glm::vec3 offset(TrayPickup::kCupOffsetX - (min.x + max.x) * 0.5f, 0.019f - min.y,
                               TrayPickup::kCupOffsetZ - (min.z + max.z) * 0.5f);
        return glm::translate(tray->GetMatrix(), offset);
    }
private:
    glm::mat4 RestOrientation() const override {
        return glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0, 0, 1));
    }
    TrayPickup* tray = nullptr; // 상호작용 배열이 소유한다.
};
