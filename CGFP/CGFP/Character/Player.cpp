#include "Character/Player.h"

#include "Core/InputManager.h"
#include "Render/Mesh.h"
#include "Render/ResourceManager.h"
#include "Render/ShaderManager.h"
#include "Render/Texture.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
constexpr float kEyeHeightRatio = 0.88f;     // 키 대비 카메라 높이 (모델의 실제 눈 0.78보다 조금 높게)
constexpr float kEyeForwardMargin = 0.02f;   // 코끝보다 키 대비 이만큼 더 앞에 카메라를 둔다
constexpr float kThirdPersonDistance = 3.0f; // V로 바꾸는 3인칭 확인용 카메라 거리
constexpr float kThirdPersonHeight = 0.6f;
// 1인칭 near plane(키 대비). 코(키의 0.68~0.75)는 카메라 바로 아래·뒤에 있어서 내려다봐도 깊이가
// 이 값보다 작아 잘린다. 눈 높이를 올리면 코까지 거리가 늘어나므로 같이 키워야 한다.
// 몸통 앞면(0.55 아래)·바지·다리는 더 멀리 있어서 그대로 보인다.
constexpr float kFirstPersonNearRatio = 0.21f;
constexpr float kThirdPersonNear = 0.05f;

// 걷기 애니메이션 (각도는 도, 길이는 OBJ 좌표 = 모델 키 약 1)
constexpr float kWalkCycleSpeed = 9.0f;  // 걸음 주기 속도(라디안/초). 클수록 종종걸음
constexpr float kWalkBlendSpeed = 8.0f;  // 걷기↔서기 전환 속도
constexpr float kArmDropAngle = 70.0f;   // OBJ는 T포즈라 팔을 이만큼 내린 것이 기본 자세
constexpr float kArmSwingAngle = 40.0f;
constexpr float kLegSwingAngle = 35.0f;
constexpr float kBodyBobHeight = 0.03f;  // 한 걸음마다 통통 튀는 높이
constexpr float kBodySwayAngle = 4.0f;   // 좌우로 기우뚱
constexpr float kBodyTwistAngle = 6.0f;  // 걸을 때 몸통 비틀기
constexpr float kHipHeightRatio = 0.24f; // 바지 아랫단 높이(키 대비). 이보다 아래 삼각형은 다리

// Idle 애니메이션: 숨 쉬듯 몸이 살짝 오르내리고, 팔이 느리게 흔들리고, 몸이 조금 기우뚱한다
constexpr float kIdleBreathSpeed = 2.4f;  // 라디안/초 (약 2.6초에 한 번 숨)
constexpr float kIdleBreathHeight = 0.012f;
constexpr float kIdleArmSwayAngle = 6.0f;
constexpr float kIdleArmSwaySpeed = 1.3f;
constexpr float kIdleBodySwayAngle = 2.0f;
constexpr float kIdleBodySwaySpeed = 0.9f;

// glTF(Mixamo) 팔 보정 (FitArmsOutsideBody)
constexpr float kArmOutwardAngle = 20.0f;     // 서 있을 때: 소매와 팔을 일직선으로 펴고, 수직에서 바깥쪽으로 벌리는 각도(도). 작을수록 차렷 자세
constexpr float kArmOutwardWalkAngle = 24.0f; // 걸을 때 (walkBlend로 섞는다). 걷기 클립은 몸을 낮춰서 조금 더 벌린다
constexpr float kArmWalkSwingAngle = 30.0f;   // 걸을 때 팔을 앞뒤로 흔드는 최대 각도(도). 다리와 반대로

// glTF 클립 (tools/mixamo_to_gltf.py가 FBX 파일 이름을 클립 이름으로 쓴다)
const char* kIdleClip = "Idle";
const char* kWalkClip = "Walk";
constexpr float kClipFade = 0.2f;
const char* kHoldClip = "HoldSpatula";  // Blender에서 만든 뒤집개 쥐기 클립 (obj/mixamo/blend/SpongeBob.blend)
constexpr float kGripLength = 0.417f;   // 손에 쥔 뒤집개 길이 (키 대비). Blender에서 맞춘 크기
// 모자를 쓴 자리 (바인드 자세 모델 공간, Blender에서 머리 윗면에 맞춰 잰 값): 모자 바닥 중심과 높이
const glm::vec3 kHatBase(0.0f, 1.64f, -0.03f);
constexpr float kHatHeight = 0.72f;
constexpr float kGripHandleOut = 0.12f; // 손잡이 끝이 주먹 뒤로 나오는 길이 (뒤집개 길이 대비)
// 손잡이 중심을 주먹 구멍으로 옮기는 거리 (키 대비). Blender에서 HoldSpatula 주먹의 손가락 정점 중심을 재서 맞춘 값
constexpr float kGripSide = -0.008f;    // side 방향 (-: 몸 쪽, 주먹 안으로)
constexpr float kGripAlong = 0.0105f;   // 뒤집개 축(약지 → 검지) 방향
constexpr float kGripNormal = 0.010f;   // normal 방향 (+: 손바닥 쪽, 주먹 안으로)
// Mixamo 제자리 Walk를 1배속으로 틀 때 키 1 모델이 나아가야 하는 속도. 이동 속도에 맞춰 재생 속도를 바꾼다.
constexpr float kWalkClipSpeedPerHeight = 1.2f;
constexpr float kMinWalkClipRate = 0.6f;
constexpr float kMaxWalkClipRate = 2.2f; // 너무 빨리 돌리면 종종걸음이 어색하다

// spongebob_bind.obj의 그룹: 3D_Object_32 = -X 쪽 팔(오른팔), 3D_Object_42 = +X 쪽 팔(왼팔), 3D_Object_52 = 몸통+다리
constexpr const char* kRightArmGroup = "3D_Object_32";
constexpr const char* kLeftArmGroup = "3D_Object_42";

glm::mat4 RotateAround(const glm::vec3& pivot, float degrees, const glm::vec3& axis) {
    return glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(degrees), axis) *
           glm::translate(glm::mat4(1.0f), -pivot);
}
} // namespace

Player::Player() = default;
Player::~Player() = default;

bool Player::LoadModel(const std::string& objPath, const std::string& texturePath, float height) {
    mesh = ResourceManager::Get().GetMesh(objPath);
    if (!mesh) return false;
    texture = ResourceManager::Get().GetTexture(texturePath);
    color = glm::vec3(1.0f);

    // 발이 원점, 가로·앞뒤 중심이 원점에 오게 옮기고 키를 height로 맞춘다
    const glm::vec3 boundsMin = mesh->GetBoundsMin();
    const glm::vec3 boundsMax = mesh->GetBoundsMax();
    const float modelHeight = boundsMax.y - boundsMin.y;
    const float scale = modelHeight > 0.0f ? height / modelHeight : 1.0f;
    const glm::vec3 pivot((boundsMin.x + boundsMax.x) * 0.5f, boundsMin.y, (boundsMin.z + boundsMax.z) * 0.5f);
    modelOffset = glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -pivot);

    // 관절 애니메이션용으로 부위를 나눠 읽는다. 다리는 몸통과 한 덩어리라 높이(골반 아래)와 좌우로 자른다.
    const float hipY = boundsMin.y + modelHeight * kHipHeightRatio;
    const float centerX = pivot.x;
    parts = Mesh::LoadObjParts(objPath, PartCount, [&](const std::string& group, const glm::vec3& c) {
        if (group == kRightArmGroup) return static_cast<int>(RightArm);
        if (group == kLeftArmGroup) return static_cast<int>(LeftArm);
        if (c.y < hipY) return static_cast<int>(c.x < centerX ? RightLeg : LeftLeg);
        return static_cast<int>(Body);
    });
    bool partsOk = parts.size() == PartCount;
    for (const auto& part : parts) partsOk = partsOk && !part->IsEmpty();
    if (partsOk) {
        // 어깨: 팔에서 몸통 쪽 끝. 골반: 다리 윗면 중앙.
        const Mesh& rArm = *parts[RightArm];
        const Mesh& lArm = *parts[LeftArm];
        const glm::vec3 rMid = (rArm.GetBoundsMin() + rArm.GetBoundsMax()) * 0.5f;
        const glm::vec3 lMid = (lArm.GetBoundsMin() + lArm.GetBoundsMax()) * 0.5f;
        joints[RightArm] = glm::vec3(rArm.GetBoundsMax().x, rMid.y, rMid.z);
        joints[LeftArm] = glm::vec3(lArm.GetBoundsMin().x, lMid.y, lMid.z);
        for (Part leg : { RightLeg, LeftLeg }) {
            const Mesh& m = *parts[leg];
            const glm::vec3 mid = (m.GetBoundsMin() + m.GetBoundsMax()) * 0.5f;
            joints[leg] = glm::vec3(mid.x, m.GetBoundsMax().y, mid.z);
        }
        joints[Body] = (joints[RightLeg] + joints[LeftLeg]) * 0.5f;
    } else {
        parts.clear(); // 나누기 실패 → 통짜 메시로 그린다
    }

    eyeHeight = height * kEyeHeightRatio;
    // 1인칭 카메라를 얼굴 앞(코끝 바로 앞)에 둔다. 몸 안에 두면 내려다볼 때 몸 안쪽 면이 보인다.
    eyeForward = (boundsMax.z - pivot.z) * scale + height * kEyeForwardMargin;
    firstPersonNear = height * kFirstPersonNearRatio;
    return true;
}

bool Player::LoadSkinnedModel(const std::string& gltfPath, float height) {
    auto model = std::make_unique<SkinnedModel>();
    if (!model->Load(gltfPath) || !model->FindClip(kIdleClip)) return false;
    skinned = std::move(model);
    bodyHeight = height;
    animator.SetModel(skinned.get());
    animator.Play(kIdleClip, true, 0.0f);
    animator.Update(0.0f);
    FitArmsOutsideBody();

    // 발이 원점, 가로·앞뒤 중심이 원점에 오게 옮기고 키를 height로 맞춘다 (바인드 자세 기준)
    const glm::vec3 boundsMin = skinned->GetBoundsMin();
    const glm::vec3 boundsMax = skinned->GetBoundsMax();
    const float modelHeight = boundsMax.y - boundsMin.y;
    const float scale = modelHeight > 0.0f ? height / modelHeight : 1.0f;
    const glm::vec3 pivot((boundsMin.x + boundsMax.x) * 0.5f, boundsMin.y, (boundsMin.z + boundsMax.z) * 0.5f);
    modelOffset = glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -pivot);
    walkClipSpeed = kWalkClipSpeedPerHeight * height;

    eyeHeight = height * kEyeHeightRatio;
    eyeForward = (boundsMax.z - pivot.z) * scale + height * kEyeForwardMargin;
    firstPersonNear = height * kFirstPersonNearRatio;
    return true;
}

void Player::FitArmsOutsideBody() {
    // 스폰지밥은 Mixamo에서 팔꿈치 마커가 소매 끝에 찍혀서, 위팔 뼈(LeftArm)는 짧은 소매만,
    // 아래팔 뼈(LeftForeArm)는 가느다란 팔 전체를 움직인다. 사람용 클립의 팔 동작을 그대로 쓰면 소매 끝에서 꺾이고(ㄱ자),
    // 좌우 팔·손목 동작이 달라 비대칭이 되고, 척추를 굽히고 기울여서 상자 몸통이 꺾인다.
    // → 상체는 클립을 쓰지 않고 매 프레임 직접 정한다 (AdjustArmPose):
    //   (1) 몸통·어깨 뼈는 바인드 자세 그대로 똑바로 (단단한 스펀지 몸통, 어깨 높이 좌우 같음)
    //   (2) 소매와 팔은 일직선으로, 수직에서 바깥쪽으로 벌리고, 걸을 때는 다리와 반대로 앞뒤로 흔든다
    //   (3) 손목·손가락은 바인드 자세 그대로 (꺾이지 않게)
    //   팔 방향은 각 팔의 바인드 자세에서 출발해 돌리므로, 바인드가 거울 대칭인 이 모델에서는 양팔이 정확히 대칭이 된다.
    //   양팔 메시와 가중치는 모델 데이터에서 맞춘다 (tools/mirror_arm_gltf.py)
    //   몸통·다리 메시는 뼈대 중심선(x = 0)에 맞춰 둔다 (Blender에서 수정). 어긋나 있으면 팔이 대칭이어도 몸통 기준으로 비대칭으로 보인다
    const std::vector<NodePose>& rest = skinned->GetRestPose();
    std::vector<glm::mat4> restGlobals;
    skinned->ComputeGlobalMatrices(rest, restGlobals);
    auto restRotation = [&](int node) {
        const glm::mat3 m(restGlobals[node]);
        return glm::mat3(glm::normalize(m[0]), glm::normalize(m[1]), glm::normalize(m[2]));
    };

    torsoNodes.clear();
    torsoRest.clear();
    for (const char* name : { "Spine", "Spine1", "Spine2", "Neck", "Head", "LeftShoulder", "RightShoulder" }) { // 부모부터
        const int node = skinned->FindNode(name);
        if (node < 0) continue;
        torsoNodes.push_back(node);
        torsoRest.push_back(restRotation(node));
    }
    const char* sides[2] = { "Left", "Right" };
    for (int side = 0; side < 2; ++side) {
        const std::string prefix = sides[side];
        ArmRig& arm = arms[side];
        arm.upper = skinned->FindNode(prefix + "Arm");
        arm.lower = skinned->FindNode(prefix + "ForeArm");
        if (arm.upper < 0 || arm.lower < 0) return; // 뼈 이름이 다른 모델은 손대지 않는다
        arm.upperRest = restRotation(arm.upper);
        arm.lowerRest = restRotation(arm.lower);
        arm.keepRest.clear();
        for (const char* part : { "Hand", "HandIndex1", "HandIndex2", "HandIndex3", "HandMiddle1", "HandMiddle2", "HandMiddle3",
                                  "HandRing1", "HandRing2", "HandRing3", "HandThumb1", "HandThumb2", "HandThumb3" })
            if (const int node = skinned->FindNode(prefix + part); node >= 0) arm.keepRest.push_back(node);
        footNodes[side] = skinned->FindNode(prefix + "Foot");
    }

    // 걷기 클립에서 두 발이 앞뒤로 가장 멀어지는 거리. 팔 흔들기를 발 위치에 맞추는 기준
    walkStride = 0.0f;
    if (const SkinnedModel::Clip* walk = skinned->FindClip(kWalkClip); walk && footNodes[0] >= 0 && footNodes[1] >= 0) {
        std::vector<NodePose> pose;
        std::vector<glm::mat4> globals;
        for (int i = 0; i < 48; ++i) {
            pose = rest;
            skinned->SampleClip(*walk, walk->duration * static_cast<float>(i) / 48.0f, pose);
            skinned->ComputeGlobalMatrices(pose, globals);
            walkStride = std::max(walkStride, std::abs(globals[footNodes[1]][3].z - globals[footNodes[0]][3].z));
        }
    }
    const char* gripNames[7] = { "RightHand", "RightHandIndex1", "RightHandMiddle1", "RightHandRing1",
                                 "RightHandIndex3", "RightHandMiddle3", "RightHandRing3" };
    for (int i = 0; i < 7; ++i) gripNodes[i] = skinned->FindNode(gripNames[i]);
    hatNode = skinned->FindNode("Spine2");
    if (hatNode >= 0) {
        std::vector<glm::mat4> restGlobals;
        skinned->ComputeGlobalMatrices(skinned->GetRestPose(), restGlobals);
        hatNodeRestInverse = glm::inverse(restGlobals[hatNode]);
    }
    animator.postProcess = [this](std::vector<NodePose>& pose) { AdjustArmPose(pose); };
    animator.Update(0.0f);
}

void Player::AdjustArmPose(std::vector<NodePose>& pose) const {
    std::vector<glm::mat4> globals;
    skinned->ComputeGlobalMatrices(pose, globals);
    auto rotationOf = [&](int node) { // 전역 회전 (크기 성분 제거)
        const glm::mat3 m(globals[node]);
        return glm::mat3(glm::normalize(m[0]), glm::normalize(m[1]), glm::normalize(m[2]));
    };
    // node의 전역 회전이 desired가 되도록 로컬 회전을 바꾸고 전역 행렬을 다시 계산한다
    auto setGlobalRotation = [&](int node, const glm::mat3& desired) {
        const int parent = skinned->GetParent(node);
        const glm::mat3 parentRotation = parent >= 0 ? rotationOf(parent) : glm::mat3(1.0f);
        pose[node].rotation = glm::normalize(glm::quat_cast(glm::transpose(parentRotation) * desired));
        skinned->ComputeGlobalMatrices(pose, globals);
    };
    // 방향 a를 방향 b로 돌리는 가장 작은 회전
    auto rotationBetween = [](glm::vec3 a, glm::vec3 b) {
        a = glm::normalize(a);
        b = glm::normalize(b);
        const glm::vec3 axis = glm::cross(a, b);
        const float c = glm::dot(a, b);
        if (glm::length(axis) < 1e-6f) return glm::mat3(1.0f);
        const glm::mat3 k(0.0f, axis.z, -axis.y, -axis.z, 0.0f, axis.x, axis.y, -axis.x, 0.0f); // 외적 행렬 (열 우선)
        return glm::mat3(1.0f) + k + k * k * (1.0f / (1.0f + c));
    };

    // (1) 몸통·어깨를 바인드 자세로 (다리·엉덩이 움직임과 위아래 출렁임은 그대로)
    for (size_t i = 0; i < torsoNodes.size(); ++i) setGlobalRotation(torsoNodes[i], torsoRest[i]);

    // (2) 걸음에 맞춘 팔 흔들기: 오른발이 앞(+Z)에 있을수록 왼팔이 앞으로, 오른팔이 뒤로 간다 (-1 ~ 1)
    float swing = 0.0f;
    if (walkStride > 1e-4f && footNodes[0] >= 0 && footNodes[1] >= 0) {
        const float ahead = globals[footNodes[1]][3].z - globals[footNodes[0]][3].z;
        swing = glm::clamp(ahead / walkStride, -1.0f, 1.0f) * walkBlend;
    }
    const float outwardAngle = glm::radians(glm::mix(kArmOutwardAngle, kArmOutwardWalkAngle, walkBlend));
    // 쥐기 클립은 Idle과 같은 팔·손목에 오른손 손가락만 Blender에서 잡은 쥔 자세를 쓴다
    const bool holding = animator.GetClipName() == kHoldClip;
    for (int side = 0; side < 2; ++side) {
        const ArmRig& arm = arms[side];
        if (arm.upper < 0 || arm.lower < 0) return;
        const float outward = side == 0 ? 1.0f : -1.0f; // 왼팔은 +X, 오른팔은 -X 쪽이 바깥
        const float swingAngle = glm::radians(kArmWalkSwingAngle) * swing * (side == 0 ? 1.0f : -1.0f);
        // 아래로 늘어진 방향(바깥쪽 outwardAngle)을 X축 둘레로 swingAngle만큼 앞(+Z)으로 돌린 방향
        const glm::vec3 direction(outward * std::sin(outwardAngle), -std::cos(outwardAngle) * std::cos(swingAngle),
                                  std::cos(outwardAngle) * std::sin(swingAngle));
        // 소매와 팔을 같은 방향으로 (일직선). 각 뼈의 바인드 자세에서 출발해 돌린다
        setGlobalRotation(arm.upper, rotationBetween(arm.upperRest[1], direction) * arm.upperRest);
        setGlobalRotation(arm.lower, rotationBetween(arm.lowerRest[1], direction) * arm.lowerRest);
        // (3) 손목·손가락은 바인드 자세 그대로. 쥐기 클립의 오른손은 손목만 (keepRest의 첫 항목이 Hand)
        const size_t keepCount = side == 1 && holding ? 1 : arm.keepRest.size();
        for (size_t i = 0; i < keepCount; ++i) pose[arm.keepRest[i]].rotation = skinned->GetRestPose()[arm.keepRest[i]].rotation;
    }
}

void Player::Spawn(const glm::vec3& feetPosition, float yawDegrees) {
    transform.position = feetPosition;
    camera.yaw = yawDegrees;
    camera.pitch = 0.0f;
    SyncCamera();
}

void Player::Teleport(const glm::vec3& feetPosition) {
    transform.position = feetPosition;
    SyncCamera();
}

void Player::Update(float deltaTime) {
    if (InputManager::GetKeyDown(GLFW_KEY_V)) { // 1인칭 → 후방 → 전방 → 1인칭
        view = view == View::FirstPerson ? View::ThirdBack
             : view == View::ThirdBack   ? View::ThirdFront
                                         : View::FirstPerson;
    }
    UpdateLook();
    const glm::vec3 before = transform.position;
    UpdateMovement(deltaTime);
    UpdateWalkAnimation(deltaTime, transform.position != before, CurrentMoveSpeed());
    SyncCamera();
}

float Player::CurrentMoveSpeed() const {
    const bool sprinting = InputManager::GetKey(GLFW_KEY_LEFT_SHIFT) || InputManager::GetKey(GLFW_KEY_RIGHT_SHIFT);
    return sprinting ? moveSpeed * sprintMultiplier : moveSpeed;
}

void Player::UpdateScripted(float deltaTime, const glm::vec3& feetPosition, float yawDegrees) {
    const float distance = glm::distance(feetPosition, transform.position);
    const float speed = deltaTime > 0.0f ? distance / deltaTime : 0.0f;
    const bool moving = distance > 1e-5f;
    transform.position = feetPosition;
    camera.yaw = yawDegrees;
    camera.pitch = 0.0f;
    UpdateWalkAnimation(deltaTime, moving, moving ? speed : moveSpeed);
    SyncCamera();
}

void Player::UpdateLook() {
    if (!InputManager::IsCursorCaptured()) return;
    const glm::vec2 delta = InputManager::GetMouseDelta();
    camera.AddRotation(delta.x * mouseSensitivity, -delta.y * mouseSensitivity);
}

void Player::UpdateMovement(float deltaTime) {
    glm::vec3 move(0.0f);
    if (InputManager::GetKey(GLFW_KEY_W)) move += camera.GetFlatForward();
    if (InputManager::GetKey(GLFW_KEY_S)) move -= camera.GetFlatForward();
    if (InputManager::GetKey(GLFW_KEY_D)) move += camera.GetRight();
    if (InputManager::GetKey(GLFW_KEY_A)) move -= camera.GetRight();
    if (glm::length(move) > 0.0f) {
        const glm::vec3 delta = glm::normalize(move) * CurrentMoveSpeed() * deltaTime;
        transform.position = collisionWorld ? collisionWorld->Move(transform.position, delta, collisionRadius, collisionHeight)
                                            : transform.position + delta;
    }
}

void Player::UpdateWalkAnimation(float deltaTime, bool moving, float speed) {
    // 상태 머신: 움직이면 Walk, 멈추면 Idle. 자세는 walkBlend로 두 상태 사이를 부드럽게 섞는다.
    const State next = moving ? State::Walk : State::Idle;
    if (next != state) {
        state = next;
        stateTime = 0.0f;
    }
    stateTime += deltaTime;
    idleTime += deltaTime;

    const float target = moving ? 1.0f : 0.0f;
    walkBlend += (target - walkBlend) * glm::min(1.0f, deltaTime * kWalkBlendSpeed);
    if (moving) walkPhase = std::fmod(walkPhase + kWalkCycleSpeed * deltaTime, 6.28318531f);

    // glTF 모델: 상태에 맞는 클립을 재생한다 (Animator가 바뀔 때 섞어 준다)
    if (HasSkinnedModel()) {
        if (!debugClip.empty()) {
            walkBlend = debugClip == kWalkClip ? 1.0f : 0.0f;
            animator.Play(debugClip, true, 0.0f, debugRestart);
            debugRestart = false;
            animator.speed = 1.0f;
        } else if (moving) {
            animator.Play(kWalkClip, true, kClipFade);
            animator.speed = glm::clamp(speed / walkClipSpeed, kMinWalkClipRate, kMaxWalkClipRate);
        } else {
            const std::string& idle = idleClipOverride.empty() || !skinned->FindClip(idleClipOverride)
                                          ? std::string(kIdleClip) : idleClipOverride;
            animator.Play(idle, true, kClipFade);
            animator.speed = 1.0f;
        }
        animator.Update(deltaTime);
    }
}

glm::mat4 Player::GetPartMatrix(int part) const {
    const float s = std::sin(walkPhase) * walkBlend;
    const glm::vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

    // Idle 동작은 서 있을수록(1 - walkBlend) 크게 섞인다
    const float idle = 1.0f - walkBlend;
    const float breath = kIdleBreathHeight * idle * (0.5f + 0.5f * std::sin(idleTime * kIdleBreathSpeed));
    const float idleArm = kIdleArmSwayAngle * idle * std::sin(idleTime * kIdleArmSwaySpeed);
    const float idleSway = kIdleBodySwayAngle * idle * std::sin(idleTime * kIdleBodySwaySpeed);

    // 다리가 모일 때(phase 0, π) 가장 높이 뜬다 → 한 걸음에 두 번 통통
    const float bob = kBodyBobHeight * walkBlend * (0.5f + 0.5f * std::cos(2.0f * walkPhase));
    const glm::mat4 root = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, bob, 0.0f));
    const glm::mat4 upper = root * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, breath, 0.0f)) *
                            RotateAround(joints[Body], kBodySwayAngle * s + idleSway, Z) *
                            RotateAround(joints[Body], kBodyTwistAngle * s, Y);

    // X축 +회전은 아래로 뻗은 팔다리를 뒤로 보낸다. 오른다리가 앞으로 갈 때 오른팔은 뒤로.
    // Idle에서는 두 팔이 같은 방향으로 살짝 앞뒤로 흔들린다.
    switch (part) {
    case RightLeg: return root * RotateAround(joints[RightLeg], -kLegSwingAngle * s, X);
    case LeftLeg: return root * RotateAround(joints[LeftLeg], kLegSwingAngle * s, X);
    case RightArm: // -X 쪽 팔: Z축 +회전이 아래로 내림
        return upper * RotateAround(joints[RightArm], kArmSwingAngle * s + idleArm, X) * RotateAround(joints[RightArm], kArmDropAngle, Z);
    case LeftArm:
        return upper * RotateAround(joints[LeftArm], -kArmSwingAngle * s + idleArm, X) * RotateAround(joints[LeftArm], -kArmDropAngle, Z);
    default: return upper;
    }
}

void Player::SyncCamera() {
    // 모델 정면(+Z)이 카메라의 수평 전방(cos yaw, 0, sin yaw)을 보도록 Y축 회전
    transform.rotation.y = 90.0f - camera.yaw + debugYawOffset;

    const glm::vec3 eye = transform.position + glm::vec3(0.0f, eyeHeight, 0.0f);
    camera.useLookAt = false;
    switch (view) {
    case View::FirstPerson:
        camera.position = eye + camera.GetFlatForward() * eyeForward;
        camera.nearPlane = firstPersonNear;
        if (collisionWorld) {
            camera.position = collisionWorld->ClipCamera(eye, camera.position);
            int width = 0, height = 0;
            if (InputManager::GetWindow()) glfwGetFramebufferSize(InputManager::GetWindow(), &width, &height);
            const float aspect = height > 0 ? static_cast<float>(width) / height : 16.0f / 9.0f;
            camera.nearPlane = collisionWorld->CameraNearPlane(camera.position, firstPersonNear, camera.fovDegrees, aspect);
        }
        break;
    case View::ThirdBack:
        camera.nearPlane = kThirdPersonNear;
        camera.position = eye - camera.GetForward() * kThirdPersonDistance + glm::vec3(0.0f, kThirdPersonHeight, 0.0f);
        break;
    case View::ThirdFront:
        // 플레이어 앞에서 얼굴을 바라본다. 마우스로 위아래를 움직이면 앞쪽에서 위아래로 돈다. 이동 방향은 그대로 플레이어 정면.
        camera.nearPlane = kThirdPersonNear;
        camera.position = eye + camera.GetForward() * kThirdPersonDistance + glm::vec3(0.0f, kThirdPersonHeight, 0.0f);
        camera.useLookAt = true;
        camera.lookAt = eye;
        break;
    }
}

bool Player::GetRightHandGrip(float modelLength, glm::mat4& out) const {
    if (!HasSkinnedModel()) return false;
    for (int node : gripNodes) if (node < 0) return false;
    const glm::mat4 model = transform.GetMatrix() * modelOffset;
    glm::vec3 p[7];
    for (int i = 0; i < 7; ++i) p[i] = glm::vec3(model * glm::vec4(animator.GetNodePosition(gripNodes[i]), 1.0f));
    const glm::vec3 knuckles = (p[1] + p[2] + p[3]) / 3.0f;
    const glm::vec3 tips = (p[4] + p[5] + p[6]) / 3.0f;
    const glm::vec3 along = glm::normalize(p[1] - p[3]); // 약지 → 검지 방향 = 뒤집개 날 쪽
    glm::vec3 side = glm::cross(along, glm::vec3(0.0f, 1.0f, 0.0f));
    side = glm::length(side) > 1e-4f ? glm::normalize(side) : glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 normal = glm::normalize(glm::cross(side, along));
    const glm::vec3 center = knuckles * 0.35f + tips * 0.35f + p[0] * 0.3f + // 손바닥 안 손가락 사이 (주먹 구멍)
                             (side * kGripSide + along * kGripAlong + normal * kGripNormal) * bodyHeight;
    const float length = kGripLength * bodyHeight;
    const float scale = length / modelLength;
    out = glm::mat4(glm::vec4(side * scale, 0.0f), glm::vec4(along * scale, 0.0f), glm::vec4(normal * scale, 0.0f),
                    glm::vec4(center - along * (kGripHandleOut * length), 1.0f));
    return true;
}

bool Player::GetHatMatrix(float modelHeight, glm::mat4& out) const {
    if (!HasSkinnedModel() || hatNode < 0 || modelHeight <= 0.0f) return false;
    const glm::mat4 rest = glm::translate(glm::mat4(1.0f), kHatBase) *
                           glm::scale(glm::mat4(1.0f), glm::vec3(kHatHeight / modelHeight));
    out = transform.GetMatrix() * modelOffset * animator.GetNodeMatrix(hatNode) * hatNodeRestInverse * rest;
    return true;
}

void Player::RenderSkinned(ShaderManager& shaders) const {
    if (!visible || !HasSkinnedModel()) return;
    skinned->Draw(shaders, transform.GetMatrix() * modelOffset, animator.GetBones());
}

void Player::Render(ShaderManager& shaders) const {
    if (!visible || !mesh || HasSkinnedModel()) return;
    shaders.SetMat4("uModel", transform.GetMatrix() * modelOffset);
    shaders.SetVec3("uColor", color);
    shaders.SetFloat("uOpacity", 1.0f);
    const bool useTexture = texture && texture->IsLoaded();
    shaders.SetBool("uUseTexture", useTexture);
    if (useTexture) texture->Bind(0);

    if (parts.empty()) {
        mesh->Draw();
        return;
    }
    const glm::mat4 base = transform.GetMatrix() * modelOffset;
    for (int i = 0; i < PartCount; ++i) {
        shaders.SetMat4("uModel", base * GetPartMatrix(i));
        parts[i]->Draw();
    }
}
