#pragma once
#include "Object/InteractableObject.h"
#include "Character/Player.h"
#include "Render/Model.h"
#include "Core/SoundManager.h"
#include <GL/glm/gtc/quaternion.hpp>
#include <array>
#include <memory>
#include <optional>

// 집을 수 있는 물건의 모델, 배치와 피킹 범위를 함께 관리한다.
class PickupObject : public InteractableObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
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
    // 낙하·착지·피킹에 쓰는 모델 공간 경계. 여러 개를 쌓아 그리는 물건은 전체 범위로 바꾼다.
    virtual glm::vec3 LocalBoundsMin() const { return model->GetBoundsMin(); }
    virtual glm::vec3 LocalBoundsMax() const { return model->GetBoundsMax(); }
    void RefreshBounds() { UpdateBounds(); }
    void SetWorldMatrix(const glm::mat4& worldMatrix) { matrix = worldMatrix; falling = false; toppling = false; UpdateBounds(); }
    virtual glm::mat4 RestOrientation() const { return glm::mat4(1.0f); }
    virtual glm::quat LandingRotation(const glm::quat&, const glm::quat& preferred) const { return preferred; }

public:
    void ReturnHereOnDiscard() { discardReturn = matrix; }

    virtual void Discard() {
        if (discardReturn) SetWorldMatrix(*discardReturn);
        else Destroy();
    }
    // 쓰레기통에 넣을 때 먼저 부른다. 도구에 실린 것(뒤집개 위 패티 등)만 버렸으면 true: 도구는 계속 손에 든다
    virtual bool DiscardContents() { return false; }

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
            const Collider bounds = Collider::FromLocalBounds(LocalBoundsMin(), LocalBoundsMax(), matrix);
            matrix[3] += glm::vec4(world->ResolveDrop(bounds, anchor, true), 0.0f);
        }
        fallStart = matrix;
        const float initialScale = glm::length(glm::vec3(fallStart[0]));
        glm::mat3 rotation(fallStart);
        if (initialScale > 0.00001f) rotation /= initialScale;
        fallRotation = glm::normalize(glm::quat_cast(rotation));
        fallFloor = floorY;
        fallWorld = world;
        fallVelocity = 0.0f;
        fallDistance = 0.0f;
        fallTime = 0.0f;
        falling = true;
        toppling = false;
        UpdateBounds();
    }

    void Update(float deltaTime) override {
        if (deltaTime <= 0.0f) return;
        if (toppling) { UpdateTopple(deltaTime); return; }
        if (!falling) return;
        const Collider before = Collider::FromLocalBounds(LocalBoundsMin(), LocalBoundsMax(), matrix);
        constexpr float gravity = 9.8f;
        fallDistance += fallVelocity * deltaTime + 0.5f * gravity * deltaTime * deltaTime;
        fallVelocity += gravity * deltaTime;
        fallTime += deltaTime;
        const float initialScale = glm::length(glm::vec3(fallStart[0]));
        // 공중에서는 들던 자세 그대로 떨어지고, 크기만 0.2초 동안 월드 크기로 돌아온다.
        const float progress = glm::min(fallTime / 0.2f, 1.0f);
        const float scale = glm::mix(initialScale, dropScale, progress);
        const glm::quat rotation = fallRotation;
        const glm::vec3 center = (LocalBoundsMin() + LocalBoundsMax()) * 0.5f;
        glm::vec3 position = glm::vec3(fallStart * glm::vec4(center, 1.0f));
        position.y -= fallDistance;
        auto makeMatrix = [&](const glm::quat& rotation, float size) {
            return glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation) *
                glm::scale(glm::mat4(1.0f), glm::vec3(size)) * glm::translate(glm::mat4(1.0f), -center);
        };
        matrix = makeMatrix(rotation, scale);
        Collider bounds = Collider::FromLocalBounds(LocalBoundsMin(), LocalBoundsMax(), matrix);
        const float landing = fallWorld ? fallWorld->LandingHeight(before, bounds, fallFloor) : fallFloor;
        if (bounds.min.y <= landing) {
            // 0.2초 안에 닿았더라도 월드 크기로 바로 놓는다.
            matrix = makeMatrix(fallRotation, dropScale);
            bounds = Collider::FromLocalBounds(LocalBoundsMin(), LocalBoundsMax(), matrix);
            matrix[3].y += landing - bounds.min.y;
            bounds = Collider::FromLocalBounds(LocalBoundsMin(), LocalBoundsMax(), matrix);
            matrix[3] += glm::vec4(ResolveResting(bounds), 0.0f);
            // 닿은 모서리를 받침점으로 중력에 의해 넘어지기 시작한다.
            falling = false;
            toppling = true;
            toppleSurface = landing;
            toppleOmega = glm::vec3(0.0f);
            toppleTime = 0.0f;
            SoundManager::PlaySFX("thud", 0.55f, 0.1f);
        } else if (fallWorld) {
            const glm::vec3 correction = fallWorld->ResolveDrop(bounds, fallAnchor, false);
            matrix[3] += glm::vec4(correction, 0.0f);
            fallStart[3] += glm::vec4(correction, 0.0f);
        }
        UpdateBounds();
    }

    void OnInteract(Player& player) override {
        if (!player.heldObject) { falling = false; toppling = false; player.heldObject = this; }
    }

private:
    // 받침면(조리대·테이블)은 장애물로도 등록돼 있어, 윗면에 딱 붙은 물건이 계산 오차로 조금만 파고들어도
    // 옆으로 밀려난다. 바닥 쪽을 살짝 띄운 상자로 벽·가구 옆면만 검사한다.
    glm::vec3 ResolveResting(Collider bounds) const {
        if (!fallWorld) return glm::vec3(0.0f);
        bounds.min.y = glm::min(bounds.min.y + 0.01f, bounds.max.y);
        return fallWorld->ResolveDrop(bounds, fallAnchor, false);
    }

    std::array<glm::vec3, 8> WorldCorners() const {
        const glm::vec3 min = LocalBoundsMin(), max = LocalBoundsMax();
        std::array<glm::vec3, 8> corners;
        for (int i = 0; i < 8; ++i) {
            const glm::vec3 local((i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y, (i & 4) ? max.z : min.z);
            corners[i] = glm::vec3(matrix * glm::vec4(local, 1.0f));
        }
        return corners;
    }

    // 경계 상자를 강체로 보고, 표면에 닿은 모서리(점 또는 선)를 축으로 중력 돌림힘만큼 회전시킨다.
    // 면이 닿으면(모서리 3개 이상) 무게중심이 그 면 위에 있으므로 멈춘다.
    void UpdateTopple(float deltaTime) {
        constexpr float gravity = 9.8f;
        constexpr float contactEpsilon = 0.003f;
        constexpr float impactDamping = 0.3f;
        constexpr int substeps = 8;
        const glm::vec3 center = (LocalBoundsMin() + LocalBoundsMax()) * 0.5f;
        const float step = deltaTime / substeps;
        toppleTime += deltaTime;
        for (int s = 0; s < substeps && toppling; ++s) {
            std::array<glm::vec3, 8> corners = WorldCorners();
            int contacts[8];
            int count = 0;
            for (int i = 0; i < 8; ++i)
                if (corners[i].y <= toppleSurface + contactEpsilon) contacts[count++] = i;
            if (count >= 3 || count == 0 || toppleTime > 4.0f) { toppling = false; break; }

            const glm::vec3 com(matrix * glm::vec4(center, 1.0f));
            glm::vec3 pivot = corners[contacts[0]];
            if (count == 2) {
                // 모서리 선이 닿아 있으면 그 선을 축으로만 돈다.
                glm::vec3 edge = corners[contacts[1]] - corners[contacts[0]];
                const float length = glm::length(edge);
                if (length > 0.00001f) {
                    edge /= length;
                    pivot += edge * glm::dot(com - pivot, edge);
                    toppleOmega = edge * glm::dot(toppleOmega, edge);
                }
                const glm::vec3 r = com - pivot;
                glm::vec3 torque = glm::cross(r, glm::vec3(0.0f, -gravity, 0.0f));
                if (length > 0.00001f) torque = edge * glm::dot(torque, edge);
                // 모서리 위에서 균형이 잡혀 거의 움직이지 않으면 그대로 둔다.
                if (glm::length(torque) < 0.0005f && glm::length(toppleOmega) < 0.05f) { toppling = false; break; }
                toppleOmega += torque / glm::max(glm::dot(r, r) * (4.0f / 3.0f), 0.000001f) * step;
            } else {
                const glm::vec3 r = com - pivot;
                const glm::vec3 torque = glm::cross(r, glm::vec3(0.0f, -gravity, 0.0f));
                toppleOmega += torque / glm::max(glm::dot(r, r) * (4.0f / 3.0f), 0.000001f) * step;
            }

            const float speed = glm::length(toppleOmega);
            if (speed > 0.000001f) {
                matrix = glm::translate(glm::mat4(1.0f), pivot) *
                    glm::rotate(glm::mat4(1.0f), speed * step, toppleOmega / speed) *
                    glm::translate(glm::mat4(1.0f), -pivot) * matrix;
            }
            // 새 모서리가 표면 아래로 들어가면 부딪힌 것이므로 올려 주고 회전을 줄인다.
            float lowest = 1e30f;
            for (const glm::vec3& corner : WorldCorners()) lowest = glm::min(lowest, corner.y);
            if (lowest < toppleSurface - 0.0001f) {
                matrix[3].y += toppleSurface - lowest;
                toppleOmega *= impactDamping;
            }
            matrix[3] += glm::vec4(ResolveResting(
                Collider::FromLocalBounds(LocalBoundsMin(), LocalBoundsMax(), matrix)), 0.0f);
        }
        UpdateBounds();
    }

    void UpdateBounds() {
        pickingBounds = Collider::FromLocalBounds(LocalBoundsMin(), LocalBoundsMax(), matrix);
        pickingBounds.min -= glm::vec3(0.01f, 0.06f, 0.01f);
        pickingBounds.max += glm::vec3(0.01f, 0.06f, 0.01f);
    }
    std::shared_ptr<Model> model;
    glm::mat4 matrix{1.0f};
    float dropScale = 1.0f;
    std::optional<glm::mat4> discardReturn;
    glm::mat4 fallStart{1.0f};
    glm::quat fallRotation{1, 0, 0, 0};
    glm::vec3 fallAnchor{0.0f};
    float fallFloor = 0.0f;
    float fallVelocity = 0.0f;
    float fallDistance = 0.0f;
    float fallTime = 0.0f;
    const CollisionWorld* fallWorld = nullptr; // 씬이 소유하며 물건보다 오래 유지된다.
    bool falling = false;
    bool toppling = false;
    float toppleSurface = 0.0f;
    float toppleTime = 0.0f;
    glm::vec3 toppleOmega{0.0f};
    Collider pickingBounds;
};
