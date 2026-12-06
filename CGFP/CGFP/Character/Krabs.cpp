#include "Character/Krabs.h"

#include "Render/ShaderManager.h"

namespace {
const char* kIdleClip = "Idle";
const char* kSitIdleClip = "SitIdle";
const char* kCountMoneyClip = "CountMoney";
constexpr float kClipFade = 0.25f;
constexpr float kCountMoneyMinInterval = 7.0f;  // 앉은 대기에서 돈 세기 사이 간격 (초)
constexpr float kCountMoneyMaxInterval = 10.0f;
} // namespace

Krabs::Krabs() = default;
Krabs::~Krabs() = default;

bool Krabs::LoadModel(const std::string& gltfPath, float height) {
    auto model = std::make_unique<SkinnedModel>();
    if (!model->Load(gltfPath) || !model->FindClip(kIdleClip)) return false;
    skinned = std::move(model);

    // 발이 원점, 가로·앞뒤 중심이 원점에 오게 옮기고 키를 height로 맞춘다 (바인드 자세 기준)
    const glm::vec3 boundsMin = skinned->GetBoundsMin();
    const glm::vec3 boundsMax = skinned->GetBoundsMax();
    const float modelHeight = boundsMax.y - boundsMin.y;
    const float scale = modelHeight > 0.0f ? height / modelHeight : 1.0f;
    const glm::vec3 pivot((boundsMin.x + boundsMax.x) * 0.5f, boundsMin.y, (boundsMin.z + boundsMax.z) * 0.5f);
    modelOffset = glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -pivot);

    animator.SetModel(skinned.get());
    animator.Play(kIdleClip, true, 0.0f);
    animator.Update(0.0f);
    return true;
}

void Krabs::Unload() {
    animator.SetModel(nullptr);
    skinned.reset();
}

void Krabs::Place(const glm::vec3& feetPosition, float yawDegrees) {
    transform.position = feetPosition;
    transform.rotation.y = yawDegrees;
}

void Krabs::Play(const std::string& clip, bool loop) {
    state = State::Scripted;
    if (!skinned) return;
    if (!skinned->FindClip(clip)) {
        animator.Play(kIdleClip, true, kClipFade);
        return;
    }
    animator.Play(clip, loop, kClipFade);
}

void Krabs::StartSeatedIdle() {
    EnterSeatedIdle();
}

void Krabs::EnterSeatedIdle() {
    state = State::SeatedIdle;
    std::uniform_real_distribution<float> interval(kCountMoneyMinInterval, kCountMoneyMaxInterval);
    countMoneyTimer = interval(random);
    if (skinned) animator.Play(kSitIdleClip, true, kClipFade);
}

void Krabs::Update(float deltaTime) {
    if (!skinned) return;
    switch (state) {
    case State::Scripted:
        break;
    case State::SeatedIdle:
        countMoneyTimer -= deltaTime;
        if (countMoneyTimer <= 0.0f) {
            if (animator.Play(kCountMoneyClip, false, kClipFade, true)) state = State::CountingMoney;
            else EnterSeatedIdle(); // 클립이 없는 옛 모델이면 계속 앉아 있는다
        }
        break;
    case State::CountingMoney:
        if (animator.IsFinished()) EnterSeatedIdle();
        break;
    }
    animator.Update(deltaTime);
}

void Krabs::Render(ShaderManager& shaders) const {
    if (!visible || !skinned) return;
    skinned->Draw(shaders, transform.GetMatrix() * modelOffset, animator.GetBones());
}
