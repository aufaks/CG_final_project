#pragma once
#include "Object/InteractableObject.h"
#include "Character/Player.h"
#include "Render/Model.h"
#include "Core/SoundManager.h"
#include <GL/glm/gtc/quaternion.hpp>
#include <memory>
#include <optional>

// 집을 수 있는 물건의 모델, 배치와 피킹 범위를 함께 관리한다.
class PickupObject : public InteractableObject {
public:
    PickupObject(std::unique_ptr<Model> model, const glm::mat4& matrix, float dropScale = 1.0f)
        : model(std::move(model)), matrix(matrix), dropScale(dropScale) { UpdateBounds(); }

    bool CanPickUp() const override { return true; }
    Collider GetWorldCollider() const override { return pickingBounds; }
    const Model& GetModel() const { return *model; }
    Model& GetModel() { return *model; }
    std::shared_ptr<const Model> GetSharedModel() const { return model; }
    virtual glm::mat4 GetMatrix() const { return matrix; }
    virtual void DrawModel(ShaderManager& shaders, const glm::mat4& transform,
                           const glm::vec3& camera, float opacity = 1.0f) const {
        model->Draw(shaders, transform, camera, opacity);
    }

    virtual bool CanUseOn(const Player&, const InteractableObject&) const { return false; }
    virtual void Use(Player&) {} // 도구별 사용 동작은 파생 클래스에서 구현한다.
    virtual void UseOn(Player& player, InteractableObject*) { Use(player); }
    virtual void UpdateHeld(const Player& player) {
        const glm::vec3 forward = player.camera.GetForward();
        const glm::vec3 right = player.camera.GetRight();
        const glm::vec3 up = glm::normalize(glm::cross(right, forward));
        matrix = glm::mat4(1.0f);
        matrix[0] = glm::vec4(right, 0.0f);
        matrix[1] = glm::vec4(up, 0.0f);
        matrix[2] = glm::vec4(-forward, 0.0f);
        matrix[3] = glm::vec4(player.camera.position + forward * 0.55f + right * 0.44f - up * 0.42f, 1.0f);
        matrix = glm::rotate(matrix, glm::radians(25.0f), glm::vec3(0, 0, 1));
        matrix = glm::rotate(matrix, glm::radians(-50.0f), glm::vec3(1, 0, 0));
    }
protected:
    void UpdateHeldFlatItem(const Player& player) {
        const glm::vec3 forward = player.camera.GetForward();
        const glm::vec3 right = player.camera.GetRight();
        const glm::vec3 up = glm::normalize(glm::cross(right, forward));
        glm::mat4 matrix(1.0f);
        matrix[0] = glm::vec4(right, 0.0f);
        matrix[1] = glm::vec4(up, 0.0f);
        matrix[2] = glm::vec4(-forward, 0.0f);
        matrix[3] = glm::vec4(player.camera.position + forward * 0.75f + right * 0.27f - up * 0.20f, 1.0f);
        matrix = glm::rotate(matrix, glm::radians(55.0f), glm::vec3(1, 0, 0));
        const glm::vec3 center = (GetModel().GetBoundsMin() + GetModel().GetBoundsMax()) * 0.5f;
        SetHeldMatrix(glm::translate(matrix, -center));
    }
    void SetHeldMatrix(const glm::mat4& heldMatrix) { matrix = heldMatrix; }
    void SetWorldMatrix(const glm::mat4& worldMatrix) { matrix = worldMatrix; falling = false; settling = false; UpdateBounds(); }
    virtual glm::mat4 RestOrientation() const { return glm::mat4(1.0f); }
    virtual glm::quat LandingRotation(const glm::quat&, const glm::quat& preferred) const { return preferred; }

public:
    void ReturnHereOnDiscard() { discardReturn = matrix; }

    virtual void Discard() {
        if (discardReturn) SetWorldMatrix(*discardReturn);
        else Destroy();
    }

    virtual void Drop(Player& player) {
        StartFalling(matrix, player.transform.position.y, player.GetCollisionWorld(),
                     player.camera.position, player.camera.GetFlatForward());
        player.heldObject = nullptr;
    }

    // 화면에 보이던 변환에서 출발하고, 낙하하면서 월드 크기로 돌아간다.
    void StartFalling(const glm::mat4& start, float floorY, const CollisionWorld* world,
                      const glm::vec3& anchor = glm::vec3(0), const glm::vec3& forward = glm::vec3(0, 0, -1)) {
        matrix = start;
        fallAnchor = anchor;
        if (world) {
            const Collider bounds = Collider::FromLocalBounds(model->GetBoundsMin(), model->GetBoundsMax(), matrix);
            matrix[3] += glm::vec4(world->ResolveDrop(bounds, anchor, true), 0.0f);
        }
        fallStart = matrix;
        const float initialScale = glm::length(glm::vec3(fallStart[0]));
        glm::mat3 rotation(fallStart);
        if (initialScale > 0.00001f) rotation /= initialScale;
        fallRotation = glm::normalize(glm::quat_cast(rotation));
        const float yaw = std::atan2(-forward.x, -forward.z);
        const glm::mat4 rest = glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * RestOrientation();
        restRotation = glm::normalize(glm::quat_cast(glm::mat3(rest)));
        fallFloor = floorY;
        fallWorld = world;
        fallVelocity = 0.0f;
        fallDistance = 0.0f;
        fallTime = 0.0f;
        falling = true;
        settling = false;
        UpdateBounds();
    }

    void Update(float deltaTime) override {
        if (deltaTime <= 0.0f) return;
        if (settling) {
            // 착지한 모서리를 축으로 회전하고 표면 아래로 파고들지 않게 높이를 맞춘다.
            settleTime += deltaTime;
            const float t = glm::min(settleTime / 0.35f, 1.0f);
            const float smooth = t * t * (3.0f - 2.0f * t);
            const glm::quat rotation = glm::slerp(fallRotation, restRotation, smooth);
            const float scale = glm::mix(settleScale, dropScale, smooth);
            matrix = glm::translate(glm::mat4(1.0f), settlePivotWorld) * glm::mat4_cast(rotation) *
                glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -settlePivotLocal);
            Collider bounds = Collider::FromLocalBounds(model->GetBoundsMin(), model->GetBoundsMax(), matrix);
            matrix[3].y += settleHeight - bounds.min.y;
            bounds = Collider::FromLocalBounds(model->GetBoundsMin(), model->GetBoundsMax(), matrix);
            if (fallWorld) {
                const glm::vec3 correction = fallWorld->ResolveDrop(bounds, fallAnchor, false);
                matrix[3] += glm::vec4(correction, 0.0f);
                settlePivotWorld += correction;
            }
            if (t >= 1.0f) settling = false;
            UpdateBounds();
            return;
        }
        if (!falling) return;
        const Collider before = Collider::FromLocalBounds(model->GetBoundsMin(), model->GetBoundsMax(), matrix);
        constexpr float gravity = 9.8f;
        fallDistance += fallVelocity * deltaTime + 0.5f * gravity * deltaTime * deltaTime;
        fallVelocity += gravity * deltaTime;
        fallTime += deltaTime;
        const float initialScale = glm::length(glm::vec3(fallStart[0]));
        const float progress = glm::min(fallTime / 0.2f, 1.0f);
        const float scale = glm::mix(initialScale, dropScale, progress);
        const glm::vec3 center = (model->GetBoundsMin() + model->GetBoundsMax()) * 0.5f;
        glm::vec3 position = glm::vec3(fallStart * glm::vec4(center, 1.0f));
        position.y -= fallDistance;
        auto makeMatrix = [&](const glm::quat& rotation, float size) {
            return glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation) *
                glm::scale(glm::mat4(1.0f), glm::vec3(size)) * glm::translate(glm::mat4(1.0f), -center);
        };
        matrix = makeMatrix(fallRotation, scale);
        Collider bounds = Collider::FromLocalBounds(model->GetBoundsMin(), model->GetBoundsMax(), matrix);
        const float landing = fallWorld ? fallWorld->LandingHeight(before, bounds, fallFloor) : fallFloor;
        if (bounds.min.y <= landing) {
            matrix[3].y += landing - bounds.min.y;
            bounds = Collider::FromLocalBounds(model->GetBoundsMin(), model->GetBoundsMax(), matrix);
            if (fallWorld) {
                matrix[3] += glm::vec4(fallWorld->ResolveDrop(bounds, fallAnchor, false), 0.0f);
            }
            const glm::vec3 min = model->GetBoundsMin(), max = model->GetBoundsMax();
            float lowest = 1e30f;
            for (int i = 0; i < 8; ++i) {
                const glm::vec3 corner((i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y, (i & 4) ? max.z : min.z);
                const glm::vec3 world = glm::vec3(matrix * glm::vec4(corner, 1.0f));
                if (world.y < lowest) { lowest = world.y; settlePivotLocal = corner; settlePivotWorld = world; }
            }
            settleHeight = landing;
            settleScale = scale;
            settleTime = 0.0f;
            restRotation = LandingRotation(fallRotation, restRotation);
            settling = true;
            falling = false;
            SoundManager::PlaySFX("thud", 0.55f, 0.1f);
        } else if (fallWorld) {
            const glm::vec3 correction = fallWorld->ResolveDrop(bounds, fallAnchor, false);
            matrix[3] += glm::vec4(correction, 0.0f);
            fallStart[3] += glm::vec4(correction, 0.0f);
        }
        UpdateBounds();
    }

    void OnInteract(Player& player) override {
        if (!player.heldObject) { falling = false; settling = false; player.heldObject = this; }
    }

private:
    void UpdateBounds() {
        pickingBounds = Collider::FromLocalBounds(model->GetBoundsMin(), model->GetBoundsMax(), matrix);
        pickingBounds.min -= glm::vec3(0.01f, 0.06f, 0.01f);
        pickingBounds.max += glm::vec3(0.01f, 0.06f, 0.01f);
    }
    std::shared_ptr<Model> model;
    glm::mat4 matrix{1.0f};
    float dropScale = 1.0f;
    std::optional<glm::mat4> discardReturn;
    glm::mat4 fallStart{1.0f};
    glm::quat fallRotation{1, 0, 0, 0};
    glm::quat restRotation{1, 0, 0, 0};
    glm::vec3 fallAnchor{0.0f};
    glm::vec3 settlePivotLocal{0.0f};
    glm::vec3 settlePivotWorld{0.0f};
    float settleHeight = 0.0f;
    float settleScale = 1.0f;
    float settleTime = 0.0f;
    float fallFloor = 0.0f;
    float fallVelocity = 0.0f;
    float fallDistance = 0.0f;
    float fallTime = 0.0f;
    const CollisionWorld* fallWorld = nullptr; // 씬이 소유하며 물건보다 오래 유지된다.
    bool falling = false;
    bool settling = false;
    Collider pickingBounds;
};
