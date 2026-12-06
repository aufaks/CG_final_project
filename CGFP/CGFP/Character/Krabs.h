#pragma once
#include "Character/Animator.h"
#include "Object/Object.h"
#include "Render/SkinnedModel.h"

#include <memory>
#include <random>
#include <string>

// 집게사장. 영업 중엔 사장실 책상 뒤 의자에 앉아 있고(SitIdle), 퇴근 정산 컷신에서 할당량을 따진다.
// 오프닝 컷신에서는 사장실 문에서 나와 스폰지밥을 채근하고 돌아간다.
// 동작은 전부 glTF 파일(obj/mixamo/anim/Krabs.gltf, Blender에서 만든다)의 클립이고, 여기서는 클립만 고른다.
// 클립: Idle(서 있기), Walk(제자리 걷기), Scold(집게발을 흔들며 호통치기),
//       SitIdle(앉아 숨쉬기), SitHappy(앉아서 집게발 비비며 기뻐하기), SitScold(앉아서 호통치기).
//       CountMoney(앉아서 집게발을 배 앞에 모으고 오른 집게로 지폐를 넘기듯 세는 손짓. 돈 모델은 없다),
//       Sit* 클립은 발 원점을 의자 앉는 면 높이에 놓으면 몸통 아래가 그 면에 닿게 Root를 내려 둔다
// 모델은 발이 원점, 정면이 +Z. transform.rotation.y가 0이면 +Z를 본다 (징징이와 같다).
class Krabs : public Object {
public:
    Krabs();
    ~Krabs() override;

    bool LoadModel(const std::string& gltfPath, float height);
    void Unload(); // GL 버퍼를 지운다 (컨텍스트가 살아 있을 때)
    bool IsLoaded() const { return skinned != nullptr; }

    void Place(const glm::vec3& feetPosition, float yawDegrees);
    // 클립 이름(Idle, Walk, Scold). 이미 재생 중이면 그대로 둔다. 클립이 없으면 Idle을 튼다.
    // 컷신이 직접 클립을 고르는 것이라 앉은 대기 상태머신은 멈춘다
    void Play(const std::string& clip, bool loop = true);
    // 앉은 대기 상태머신을 시작한다: SitIdle로 앉아 있다가 7~10초마다 한 번 CountMoney로 돈을 세고 다시 SitIdle.
    void StartSeatedIdle();
    bool IsCountingMoney() const { return state == State::CountingMoney; }

    void Update(float deltaTime) override;
    void Render(ShaderManager& shaders) const override; // "skinned" 셰이더가 Use된 상태에서 부른다

private:
    enum class State {
        Scripted,      // 컷신이 Play로 클립을 고른다
        SeatedIdle,    // SitIdle로 앉아 숨쉬며 다음 돈 세기까지 기다린다
        CountingMoney, // CountMoney를 한 번 틀고 끝나면 SeatedIdle로 돌아간다
    };
    void EnterSeatedIdle();

    std::unique_ptr<SkinnedModel> skinned;
    State state = State::Scripted;
    float countMoneyTimer = 0.0f; // SeatedIdle에서 다음 돈 세기까지 남은 초
    std::mt19937 random{ std::random_device{}() };
    Animator animator;
    glm::mat4 modelOffset{ 1.0f }; // 모델 좌표 → 발 원점·키 height
};
