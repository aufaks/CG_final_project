#include "Object/Door.h"
#include "Core/SoundManager.h"
#include "Object/CollisionWorld.h"
#include "Render/Model.h"

#include <algorithm>

Door::Door(const Collider& bounds, const Model* doorModel, const DoorSwing& doorSwing,
           CollisionWorld* collisionWorld, size_t gateIndex)
    : pickingBounds(bounds), model(doorModel), swing(doorSwing), world(collisionWorld), gate(gateIndex) {
    UpdateGate();
}

Collider Door::GetWorldCollider() const {
    if (!model) return pickingBounds;
    const glm::vec3 padding(kLeafPadding);
    return Collider::FromLocalBounds(model->GetBoundsMin() - padding, model->GetBoundsMax() + padding, GetMatrix());
}

bool Door::IntersectsPickingRay(const glm::vec3& origin, const glm::vec3& direction, float distance, float& hit) const {
    if (!model) return pickingBounds.IntersectsRay(origin, direction, distance, hit);
    // 광선을 문짝 모델 공간으로 옮겨 돌아간 문짝 그대로 판정한다 (방향을 정규화하지 않아 거리 t는 월드와 같다)
    const glm::mat4 toLocal = glm::inverse(GetMatrix());
    const glm::vec3 localOrigin(toLocal * glm::vec4(origin, 1.0f));
    const glm::vec3 localDirection(toLocal * glm::vec4(direction, 0.0f));
    const glm::vec3 padding(kLeafPadding);
    return Collider(model->GetBoundsMin() - padding, model->GetBoundsMax() + padding)
        .IntersectsRay(localOrigin, localDirection, distance, hit);
}

void Door::UpdateGate() {
    if (!world || !model) return;
    // 문짝을 감싸는 상자로 막는다. 아래는 바닥 밑까지 (모델 단위 1) 늘려 문 아래로 빠지지 않게 한다
    const glm::vec3 padding(kLeafPadding);
    const glm::vec3 localMin = model->GetBoundsMin() - padding - glm::vec3(0.0f, 1.0f, 0.0f);
    world->SetGateCollider(gate, Collider::FromLocalBounds(localMin, model->GetBoundsMax() + padding, GetMatrix()));
    world->SetGateOpen(gate, false);
}

void Door::OnInteract(Player&) {
    SetOpen(!open);
    SoundManager::PlaySFX("door", 0.7f, 0.05f);
}

void Door::SetOpen(bool value) {
    open = value;
    if (world && !model) world->SetGateOpen(gate, open);
}

void Door::Update(float deltaTime) {
    const float step = deltaTime / kSwingSeconds;
    const float before = progress;
    progress = std::clamp(progress + (open ? step : -step), 0.0f, 1.0f);
    if (progress != before) UpdateGate();
}

float Door::GetAngle() const {
    const float eased = progress * progress * (3.0f - 2.0f * progress); // 처음과 끝을 부드럽게
    return swing.openDegrees * eased;
}

glm::mat4 Door::GetMatrix() const {
    return swing.base * glm::translate(glm::mat4(1.0f), swing.hinge) *
           glm::rotate(glm::mat4(1.0f), glm::radians(GetAngle()), glm::vec3(0.0f, 1.0f, 0.0f)) *
           glm::translate(glm::mat4(1.0f), -swing.hinge);
}
