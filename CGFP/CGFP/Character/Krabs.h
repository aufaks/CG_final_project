#pragma once
#include "Character/Animator.h"
#include "Object/Object.h"
#include "Render/SkinnedModel.h"

#include <memory>
#include <string>

// 집게사장. 지금은 오프닝 컷신에만 나온다 (사장실 문에서 나와 스폰지밥을 채근하고 돌아간다).
// 동작은 전부 glTF 파일(obj/mixamo/anim/Krabs.gltf, Blender에서 만든다)의 클립이고, 여기서는 클립만 고른다.
// 클립: Idle(서 있기), Walk(제자리 걷기), Scold(집게발을 흔들며 호통치기)
// 모델은 발이 원점, 정면이 +Z. transform.rotation.y가 0이면 +Z를 본다 (징징이와 같다).
class Krabs : public Object {
public:
    Krabs();
    ~Krabs() override;

    bool LoadModel(const std::string& gltfPath, float height);
    void Unload(); // GL 버퍼를 지운다 (컨텍스트가 살아 있을 때)
    bool IsLoaded() const { return skinned != nullptr; }

    void Place(const glm::vec3& feetPosition, float yawDegrees);
    // 클립 이름(Idle, Walk, Scold). 이미 재생 중이면 그대로 둔다. 클립이 없으면 Idle을 튼다
    void Play(const std::string& clip, bool loop = true);

    void Update(float deltaTime) override;
    void Render(ShaderManager& shaders) const override; // "skinned" 셰이더가 Use된 상태에서 부른다

private:
    std::unique_ptr<SkinnedModel> skinned;
    Animator animator;
    glm::mat4 modelOffset{ 1.0f }; // 모델 좌표 → 발 원점·키 height
};
