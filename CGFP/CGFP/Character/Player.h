#pragma once
#include "Character/Animator.h"
#include "Character/Camera.h"
#include "Object/Object.h"
#include "Object/CollisionWorld.h"
#include "Render/SkinnedModel.h"

#include <memory>
#include <string>
#include <vector>

class InteractableObject;

// 플레이어(스폰지밥): WASD 이동, 마우스 시점. 카메라는 눈 위치에 붙어 있는 1인칭.
// transform.position은 발 위치. 모델은 발이 원점, 정면이 +Z가 되도록 LoadModel에서 맞춘다.
// 걷기 애니메이션: OBJ를 몸통·팔·다리로 나눠 읽고 어깨·골반을 축으로 돌린다(Mesh::LoadObjParts).
class Player : public Object {
public:
    Player();
    ~Player() override;

    bool LoadModel(const std::string& objPath, const std::string& texturePath, float height);
    // 뼈대 애니메이션 glTF(tools/mixamo_to_gltf.py, 클립 Idle·Walk)를 읽는다. 성공하면 OBJ 대신 이것을 그린다.
    bool LoadSkinnedModel(const std::string& gltfPath, float height);
    bool HasSkinnedModel() const { return skinned && skinned->IsLoaded(); }
    void Spawn(const glm::vec3& feetPosition, float yawDegrees);
    void Teleport(const glm::vec3& feetPosition);
    void SetCollisionWorld(const CollisionWorld* world) { collisionWorld = world; }
    const CollisionWorld* GetCollisionWorld() const { return collisionWorld; }

    void Update(float deltaTime) override;
    // 컷신용: 입력 없이 발 위치·방향을 정해 준다. 위치가 움직였으면 Walk, 아니면 Idle 클립을 튼다
    void UpdateScripted(float deltaTime, const glm::vec3& feetPosition, float yawDegrees);
    void Render(ShaderManager& shaders) const override;        // OBJ 모델 ("map" 셰이더). glTF를 쓰면 아무것도 안 한다
    void RenderSkinned(ShaderManager& shaders) const;          // glTF 모델 ("skinned" 셰이더)

    enum class State { Idle, Walk }; // 기본 Idle, 움직이는 동안 Walk

    // 시점: V 키로 1인칭 → 3인칭 후방 → 3인칭 전방 → 1인칭 순서로 바뀐다
    enum class View { FirstPerson, ThirdBack, ThirdFront };
    bool IsFirstPerson() const { return view == View::FirstPerson; }
    View GetView() const { return view; }
    void SetView(View value) { view = value; SyncCamera(); }
    // 점검용(캡처 모드): 비어 있지 않으면 이동과 상관없이 이 클립을 재생한다
    std::string debugClip;
    bool debugRestart = false;   // true면 debugClip을 처음부터 다시 튼다 (한 번 쓰고 false)
    float debugYawOffset = 0.0f; // 점검용: 몸만 이만큼(도) 더 돌린다. 전방 카메라로 옆모습을 찍을 때
    State GetState() const { return state; }
    // 비어 있지 않으면 서 있을 때 Idle 대신 이 클립을 튼다 (컷신에서 뒤집개 쥐기: "HoldSpatula")
    std::string idleClipOverride;
    // 오른손에 쥔 뒤집개 모델 행렬 (월드). 모델은 손잡이 끝이 원점, 길이 modelLength가 +Y 방향인 OBJ.
    // 손가락 뼈 위치로 주먹 가운데와 손가락 방향을 구해, 손잡이가 주먹을 관통하게 놓는다. 뼈가 없으면 false
    bool GetRightHandGrip(float modelLength, glm::mat4& out) const;
    // 머리에 쓴 집게리아 모자 모델 행렬 (월드). 모델은 바닥 중심이 원점, 높이 modelHeight가 +Y, 챙이 +Z인 OBJ.
    // 몸통(Spine2 뼈)을 따라 움직인다. glTF 모델이 없으면 false
    bool GetHatMatrix(float modelHeight, glm::mat4& out) const;

    Camera camera;
    InteractableObject* heldObject = nullptr;

    float moveSpeed = 3.0f;
    float sprintMultiplier = 1.7f; // Shift를 누르고 있으면 이 배수로 달린다
    // 마우스 감도 (픽셀당 도). 타이틀 설정 창의 감도 막대가 바꾸고, 모든 플레이어가 같이 쓴다
    static constexpr float kDefaultMouseSensitivity = 0.05f;
    inline static float mouseSensitivity = kDefaultMouseSensitivity;

private:
    void UpdateLook();
    void UpdateMovement(float deltaTime);
    float CurrentMoveSpeed() const; // Shift를 누르면 달리기 속도
    void SyncCamera();
    void UpdateWalkAnimation(float deltaTime, bool moving, float speed); // speed: 걷기 클립 배속을 맞출 이동 속도
    glm::mat4 GetPartMatrix(int part) const; // OBJ 좌표계에서 부위의 관절 회전

    enum Part { Body, RightArm, LeftArm, RightLeg, LeftLeg, PartCount };
    std::vector<std::unique_ptr<Mesh>> parts; // 비어 있으면 통짜 mesh로 그린다
    glm::vec3 joints[PartCount]{};             // 부위별 회전 중심(OBJ 좌표). Body는 골반 중심
    float walkPhase = 0.0f; // 걸음 주기(라디안)
    float walkBlend = 0.0f; // 0 = 서 있음, 1 = 걷는 중. 멈추거나 출발할 때 부드럽게 바뀐다
    State state = State::Idle;
    float stateTime = 0.0f; // 현재 상태에 들어온 뒤 지난 시간
    float idleTime = 0.0f;  // Idle 동작(숨쉬기·팔 흔들기) 시계

    // glTF 뼈대 애니메이션 모델 (있으면 위의 OBJ 부위 애니메이션 대신 클립을 재생한다)
    std::unique_ptr<SkinnedModel> skinned;
    void FitArmsOutsideBody(); // 매 프레임 몸통을 똑바로 세우고 소매와 팔을 일직선으로 맞추도록 Animator에 연결한다
    void AdjustArmPose(std::vector<NodePose>& pose) const;
    std::vector<int> torsoNodes;        // Spine, Spine1, Spine2, Neck, Head, 양쪽 Shoulder (부모부터)
    std::vector<glm::mat3> torsoRest;   // 위 뼈들의 바인드 자세 전역 회전
    struct ArmRig {
        int upper = -1, lower = -1;      // Arm(소매), ForeArm(가는 팔)
        glm::mat3 upperRest{ 1.0f }, lowerRest{ 1.0f }; // 바인드 자세 전역 회전
        std::vector<int> keepRest;       // 바인드 자세로 고정하는 손목·손가락
    };
    ArmRig arms[2];                     // [0] 왼팔, [1] 오른팔
    int footNodes[2] = { -1, -1 };      // LeftFoot, RightFoot
    // 쥐기 클립: 재생 중이면 팔·손목은 Idle과 같고, 오른손 손가락만 클립의 쥔 자세를 쓴다
    int gripNodes[7] = { -1, -1, -1, -1, -1, -1, -1 }; // RightHand, Index1, Middle1, Ring1, Index3, Middle3, Ring3
    int hatNode = -1;                   // 모자가 따라가는 Spine2 (스폰지밥은 몸통이 곧 머리)
    glm::mat4 hatNodeRestInverse{ 1.0f }; // 위 뼈의 바인드 자세 전역 행렬의 역행렬
    float walkStride = 0.0f;            // 걷기 클립에서 두 발의 앞뒤 최대 거리 (모델 공간)
    Animator animator;
    float walkClipSpeed = 1.0f; // Walk 클립 1배속일 때 발이 미끄러지지 않는 이동 속도(월드/초)

    glm::mat4 modelOffset{ 1.0f }; // 모델 좌표 → 발 원점·정면 +Z·키 height
    float bodyHeight = 1.0f;       // LoadSkinnedModel에 준 키 (월드)
    float eyeHeight = 1.3f;
    float eyeForward = 0.0f; // 발 중심에서 얼굴 앞까지 수평 거리
    float firstPersonNear = 0.12f;
    View view = View::FirstPerson;
    const CollisionWorld* collisionWorld = nullptr; // 플레이 장면이 소유한다.
    float collisionRadius = 0.20f;
    float collisionHeight = 1.0f;
};
