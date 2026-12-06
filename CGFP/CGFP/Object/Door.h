#pragma once
#include "Object/InteractableObject.h"

#include <cstddef>

class CollisionWorld;
class Model;

// 경첩을 지나는 세로축(Y)으로 돌아 여닫는 문의 배치. 모두 문 모델 공간 기준이다
struct DoorSwing {
    glm::mat4 base{ 1.0f };   // 문 모델을 그리는 행렬 (맵에서 떼어 낸 문이면 맵 행렬)
    glm::vec3 hinge{ 0.0f };  // 경첩 위치
    float openDegrees = 90.0f; // 다 열렸을 때 각도 (부호로 여는 방향을 정한다)
    // 반대쪽(-openDegrees)으로 열 때의 경첩. 문틀이 두꺼우면 여는 쪽 면 모서리를 축으로 돌아야 문짝이 틀을 뚫지 않는다
    bool hasBackHinge = false;
    glm::vec3 backHinge{ 0.0f };
};

// 맵에 고정된 출입문. E로 상호작용하면 열리고 다시 누르면 닫힌다.
// 문짝 모델이 있으면 조준 판정과 충돌(CollisionWorld의 gate)이 문짝을 따라 돈다.
// 모델이 없으면 닫혀 있는 동안에만 문 자리(pickingBounds)가 막힌다
class Door : public InteractableObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    explicit Door(const Collider& pickingBounds, const Model* model = nullptr, const DoorSwing& swing = DoorSwing(),
                  CollisionWorld* world = nullptr, size_t gate = 0);

    Collider GetWorldCollider() const override; // 지금 각도의 문짝을 감싸는 상자
    bool IntersectsPickingRay(const glm::vec3& origin, const glm::vec3& direction,
                              float distance, float& hit) const override;
    bool UsesInteractKey() const override { return true; }
    void OnInteract(Player& player) override;
    void Update(float deltaTime) override; // 열림 정도를 목표 쪽으로 움직인다

    void SetOpen(bool open); // 소리 없이 바로 목표를 바꾼다 (컷신용)
    bool IsOpen() const { return open; }
    float GetAngle() const;     // 지금 돌아간 각도(도)
    glm::mat4 GetMatrix() const; // 문 모델을 그릴 행렬
    const Model* GetModel() const { return model; }

    static constexpr float kSwingSeconds = 0.5f; // 다 열리거나 닫히는 데 걸리는 시간
    static constexpr float kLeafPadding = 0.15f; // 문짝 모델 공간에서 판정을 넓히는 양 (얇은 판도 잘 맞게)

private:
    Collider pickingBounds;
    const Model* model = nullptr; // PlayScene이 소유하며 Door보다 오래 유지된다
    DoorSwing swing;
    CollisionWorld* world = nullptr;
    size_t gate = 0;
    bool open = false;
    float progress = 0.0f; // 0 닫힘 → 1 다 열림
    float direction = 1.0f; // 1이면 openDegrees 쪽, -1이면 반대쪽으로 연다 (플레이어 반대편으로 밀어 연다)

    glm::mat4 MatrixAt(float degrees) const;

    void UpdateGate(); // 문짝이 돈 만큼 막는 범위를 옮긴다
};
