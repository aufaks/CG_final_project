#pragma once
#include "Cooking/TrayStack.h"

// 빈 컵을 포개어 놓고, 빈손으로 선택하면 하나를 꺼낸다.
class CupStack : public TrayStack {
public:
    CupStack(std::unique_ptr<Model> cup, const glm::mat4& base, std::function<void()> dispense)
        : TrayStack(std::move(cup), base, std::move(dispense), 4, 0.04f) {}
};

enum class CupAccessory { Lid, Straw };

class CupPickup : public PickupObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    explicit CupPickup(std::unique_ptr<Model> cup) : PickupObject(std::move(cup), glm::mat4(1.0f)) {}

    bool HasCola() const { return static_cast<bool>(colaSurface); }
    bool IsDrinkComplete() const { return HasCola() && lid && straw; }
    bool CanReceiveItem(const PickupObject& item) const override;
    bool ReceiveItem(Player& player, PickupObject& item) override;
    bool FillWithCola(const std::shared_ptr<const Model>& surface) {
        if (HasCola() || !surface) return false;
        colaSurface = surface;
        return true;
    }
    void DrawModel(ShaderManager& shaders, const glm::mat4& transform,
                   const glm::vec3& camera, float opacity = 1.0f) const override {
        PickupObject::DrawModel(shaders, transform, camera, opacity);
        if (colaSurface) colaSurface->Draw(shaders, transform, camera, opacity);
        const float rimHeight = GetModel().GetBoundsMax().y;
        if (lid) lid->Draw(shaders, glm::translate(transform, glm::vec3(0, rimHeight, 0)), camera, opacity);
        if (straw) straw->Draw(shaders, glm::translate(transform, glm::vec3(0, rimHeight - 0.075f, 0)), camera, opacity);
    }

    bool CanFocus(const Player& player) const override {
        if (!tray || !player.heldObject) return true;
        const auto* item = dynamic_cast<const PickupObject*>(player.heldObject);
        return item && CanReceiveItem(*item);
    }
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
        SoundManager::PlaySFX("cup", 0.8f, 0.05f);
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
        held = glm::rotate(held, glm::radians(34.0f), glm::vec3(1.0f, 0.0f, 0.0f));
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
    static std::shared_ptr<const Model> BentStrawModel(std::shared_ptr<const Model> fallback) {
        // 프로그램이 끝날 때 GL 컨텍스트가 먼저 사라질 수 있으니 일부러 해제하지 않는다.
        static const std::shared_ptr<const Model> bent = []() -> std::shared_ptr<const Model> {
            auto* model = new Model();
            if (model->LoadObj("obj/props/coke/cup-straw-bent.obj")) return {model, [](const Model*) {}};
            delete model;
            return nullptr;
        }();
        return bent ? bent : std::move(fallback);
    }
    glm::mat4 RestOrientation() const override {
        return glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0, 0, 1));
    }
    std::shared_ptr<const Model> colaSurface;
    std::shared_ptr<const Model> lid;
    std::shared_ptr<const Model> straw;
    TrayPickup* tray = nullptr; // 상호작용 배열이 소유한다.
};

class CupAccessoryPickup : public PickupObject {
public:
    CupAccessoryPickup(CupAccessory type, std::unique_ptr<Model> model)
        : PickupObject(std::move(model), glm::mat4(1.0f)), type(type) {}

    CupAccessory GetType() const { return type; }
    void UpdateHeld(const Player& player) override { UpdateHeldFlatItem(player); }

private:
    CupAccessory type;
};

inline bool CupPickup::CanReceiveItem(const PickupObject& item) const {
    const auto* accessory = dynamic_cast<const CupAccessoryPickup*>(&item);
    if (!HasCola() || !accessory) return false; // 트레이 밖에서도 뚜껑·빨대를 끼운다
    return accessory->GetType() == CupAccessory::Lid ? !lid : lid && !straw;
}

inline bool CupPickup::ReceiveItem(Player& player, PickupObject& item) {
    if (!CanReceiveItem(item)) return false;
    const auto& accessory = static_cast<const CupAccessoryPickup&>(item);
    if (accessory.GetType() == CupAccessory::Lid) lid = item.GetSharedModel();
    else straw = BentStrawModel(item.GetSharedModel()); // 꽂으면 주름 부분이 접힌다
    item.Destroy();
    player.heldObject = nullptr;
    return true;
}
