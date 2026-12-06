#pragma once
#include "Render/SkinnedModel.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

// SkinnedModel의 애니메이션 클립을 재생한다. 캐릭터 인스턴스마다 하나씩 갖는다.
// Play로 클립을 바꾸면 fadeSeconds 동안 이전 클립과 섞어서 자세가 튀지 않게 넘어간다.
class Animator {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    void SetModel(const SkinnedModel* value);

    // 같은 클립이 이미 재생 중이면 아무것도 안 한다 (restart면 처음부터). 클립이 없으면 false.
    bool Play(const std::string& clipName, bool loop, float fadeSeconds = 0.25f, bool restart = false);
    // 반복하지 않는 클립을 끝에서 처음으로 거꾸로 재생한다 (앉기 클립으로 일어나기). 클립이 없으면 false.
    bool PlayReverse(const std::string& clipName, float fadeSeconds = 0.25f);
    void Update(float deltaTime);

    const std::vector<glm::mat4>& GetBones() const { return bones; }
    const std::string& GetClipName() const;
    float GetTime() const { return current.time; }
    float GetDuration() const;
    float GetProgress() const; // 0~1 (클립 안의 위치. 거꾸로 재생하면 1 → 0)
    bool IsFinished() const;   // 반복하지 않는 클립이 끝까지(거꾸로면 처음까지) 재생됨
    bool IsReversed() const { return current.reverse; }
    glm::vec3 GetNodePosition(int node) const; // 마지막 Update 기준 모델 공간 위치
    glm::mat4 GetNodeMatrix(int node) const;   // 마지막 Update 기준 모델 공간 전역 행렬

    // 클립 자세 위에 더하는 노드 로컬 회전 (클립 회전 뒤에 곱한다). 앉았을 때 무릎 펴기처럼 클립을 조금 고칠 때 쓴다.
    void SetExtraRotation(int node, const glm::quat& rotation);
    void ClearExtraRotations() { extraRotations.clear(); }
    // 매 프레임 클립 자세(노드 로컬)를 만든 뒤, 전역 행렬을 계산하기 전에 부른다. 자세를 직접 고칠 때 쓴다 (스폰지밥 팔)
    std::function<void(std::vector<NodePose>& pose)> postProcess;
    float speed = 1.0f; // 재생 속도 배율

private:
    struct Layer {
        const SkinnedModel::Clip* clip = nullptr;
        float time = 0.0f;
        bool loop = true;
        bool reverse = false;
    };
    void Advance(Layer& layer, float deltaTime) const;

    const SkinnedModel* model = nullptr;
    Layer current;
    Layer previous;
    float fade = 0.0f;
    float fadeDuration = 0.0f;
    std::vector<NodePose> pose;
    std::vector<NodePose> previousPose;
    std::vector<glm::mat4> globals;
    std::vector<glm::mat4> bones;
    std::vector<std::pair<int, glm::quat>> extraRotations;
};
