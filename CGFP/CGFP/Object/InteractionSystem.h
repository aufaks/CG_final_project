#pragma once
#include "Object/PickupObject.h"
#include "Object/Ray.h"
#include "Core/InputManager.h"
#include "Core/SoundManager.h"
#include <algorithm>
#include <limits>
#include <memory>
#include <vector>

// 상호작용 대상의 소유권과 조준·입력 처리를 관리한다.
class InteractionSystem {
public:
    void Add(std::unique_ptr<InteractableObject> object) { objects.push_back(std::move(object)); }
    void Clear(Player& player) {
        for (auto& object : objects) object->Destroy();
        RemoveDestroyed(player);
    }
    bool Contains(const InteractableObject* object) const {
        return object && std::any_of(objects.begin(), objects.end(),
            [object](const auto& entry) { return entry.get() == object && !entry->IsDestroyed(); });
    }
    // 모든 참조에 삭제를 먼저 알린 뒤 실제 메모리를 해제한다.
    void RemoveDestroyed(Player& player) {
        for (const auto& removed : objects) {
            if (!removed->IsDestroyed()) continue;
            if (focused == removed.get()) focused = nullptr;
            if (player.heldObject == removed.get()) player.heldObject = nullptr;
            for (const auto& observer : objects) observer->OnObjectRemoving(removed.get());
        }
        for (const auto& removed : objects) if (removed->IsDestroyed()) removed->OnRemoved(player);
        objects.erase(std::remove_if(objects.begin(), objects.end(),
            [](const auto& object) { return object->IsDestroyed(); }), objects.end());
    }
    enum class Hint { None, InteractKey, LeftClick };

    InteractableObject* Focused() const { return focused; }
    Hint GetHint(const Player& player) const {
        if (!focused || focused->IsDestroyed() || !focused->CanFocus(player)) return Hint::None;
        if (focused->UsesInteractKey()) return Hint::InteractKey;
        const auto* held = dynamic_cast<const PickupObject*>(player.heldObject);
        const bool canClick = held ? (focused->CanReceiveItem(*held) || held->CanUseOn(player, *focused))
            : !player.heldObject && focused->CanPrimaryInteract();
        return canClick ? Hint::LeftClick : Hint::None;
    }
    // 조준한 대상에 우클릭 상호작용이 가능하면 좌클릭 아이콘 옆에 우클릭 아이콘도 띄운다.
    bool HasSecondaryHint(const Player& player) const {
        return focused && !focused->IsDestroyed() && focused->CanFocus(player) && focused->CanSecondaryInteract(player);
    }
    const std::vector<std::unique_ptr<InteractableObject>>& Objects() const { return objects; }
    void Update(Player& player, bool active, float distance, const std::vector<Collider>& walls = {}) {
        RemoveDestroyed(player);
        focused = nullptr;
        if (!active) return;
        const Ray ray = Ray::FromCamera(player.camera);
        float wallDistance = std::numeric_limits<float>::infinity();
        for (const Collider& wall : walls) {
            float hit = 0.0f;
            if (wall.IntersectsRay(ray.origin, ray.direction, std::min(distance, wallDistance), hit))
                wallDistance = hit;
        }
        const float visibleDistance = std::min(distance, wallDistance);
        float nearest = visibleDistance;
        const auto canTarget = [&player](const InteractableObject& object) {
            return !object.IsDestroyed() && &object != player.heldObject &&
                (!player.heldObject || object.GetSupport() != player.heldObject) && !object.IsHandedOver() &&
                !(object.GetSupport() && object.GetSupport()->IsHandedOver()) && object.CanFocus(player);
        };
        for (const auto& object : objects) {
            if (!canTarget(*object)) continue;
            float hit = 0.0f;
            if (object->IntersectsPickingRay(ray.origin, ray.direction, nearest, hit) && hit < wallDistance) {
                nearest = hit;
                focused = object.get();
            }
        }
        // 트레이의 피킹 범위가 윗면의 접시나 컵을 덮으면 조준한 내용물을 우선한다.
        if (const auto* support = focused) {
            float nearestContent = visibleDistance;
            for (const auto& object : objects) {
                if (object->GetSupport() != support || !canTarget(*object)) continue;
                float hit = 0.0f;
                if (object->IntersectsPickingRay(ray.origin, ray.direction, nearestContent, hit) && hit < wallDistance) {
                    nearestContent = hit;
                    focused = object.get();
                }
            }
        }
        auto* held = dynamic_cast<PickupObject*>(player.heldObject);
        if (held && InputManager::GetKeyDown(GLFW_KEY_Q)) {
            held->UpdateHeld(player);
            held->Drop(player);
            SoundManager::PlaySFX("drop", 0.6f, 0.06f);
            focused = nullptr;
            RemoveDestroyed(player);
            return;
        }
        if (focused && focused->UsesInteractKey() && InputManager::GetKeyDown(GLFW_KEY_E)) focused->OnInteract(player);
        if (InputManager::GetMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
            if (held) {
                if (!focused || !focused->ReceiveItem(player, *held)) held->UseOn(player, focused);
            } else if (!player.heldObject && focused) {
                focused->OnPrimaryInteract(player);
                if (player.heldObject) {
                    focused = nullptr;
                    SoundManager::PlaySFX("pickup", 0.7f, 0.08f);
                }
            }
        } else if (InputManager::GetMouseButtonDown(GLFW_MOUSE_BUTTON_RIGHT) && focused &&
                 focused->CanSecondaryInteract(player)) {
            focused->OnSecondaryInteract(player);
        }
        held = dynamic_cast<PickupObject*>(player.heldObject);
        if (held) held->UpdateHeld(player);
        RemoveDestroyed(player);
    }
private:
    std::vector<std::unique_ptr<InteractableObject>> objects;
    InteractableObject* focused = nullptr;
};
