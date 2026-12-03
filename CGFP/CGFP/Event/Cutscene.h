#pragma once
#include "Character/Camera.h"
#include "Core/Spline.h"

#include <string>
#include <vector>

// 컷신 타임라인: 카메라 샷(스플라인 경로) + 대사.
// 시간은 컷신 시작부터 지난 초. 캐릭터 움직임은 이 시간(GetTime)을 보고 장면 쪽에서 맞춘다.
// Enter: 대사가 다 나오기 전이면 한 번에 다 보여 주고, 다 나왔으면 다음 대사까지 빨리 감는다 (카메라도 같이 빨리 움직인다).
// waitForInput이 켜져 있으면 대사가 끝나는 곳에서 시간이 멈추고, Enter를 눌러야 다음으로 넘어간다.
class Cutscene {
public:
    // 한 샷 = 카메라 위치 곡선 + 바라보는 점 곡선. 키 시간은 컷신 전체 기준이고, 샷이 바뀌면 화면이 바로 넘어간다(컷).
    struct Shot {
        std::vector<Spline::TimedKey> position;
        std::vector<Spline::TimedKey> target;
        float fovDegrees = 50.0f;
        float StartTime() const { return position.empty() ? 0.0f : position.front().time; }
    };
    struct Line {
        float start = 0.0f;
        float end = 0.0f;
        std::string speaker; // UTF-8
        std::string text;    // UTF-8
        glm::vec3 speakerColor{ 1.0f };
        bool revealed = false; // Enter로 글자를 한 번에 다 보여 줬다
        bool passed = false;   // Enter로 넘겼다 (이 대사 끝에서 더는 기다리지 않는다)
    };

    void Clear();
    void AddShot(Shot shot) { shots.push_back(std::move(shot)); }
    void AddLine(Line line) { lines.push_back(std::move(line)); }
    void SetDuration(float seconds) { duration = seconds; }
    // 샷·대사·길이의 모든 시간을 factor배 한다 (Start 전에). 1보다 크면 전체가 느려진다
    void ScaleTime(float factor);

    void Start();
    // 진행한 컷신 시간을 돌려준다 (빨리 감기 중이면 deltaTime보다 크다). 캐릭터 애니메이션도 이만큼 돌린다
    float Update(float deltaTime);
    void Advance();  // Enter
    void Skip();     // 전체 건너뛰기
    bool IsPlaying() const { return playing; }
    bool IsFinished() const { return started && !playing; }
    bool IsHolding() const { return holding >= 0; } // 대사 끝에서 Enter를 기다리는 중

    float GetTime() const { return time; }
    float GetDuration() const { return duration; }
    // 지금 샷의 카메라를 camera에 적용한다
    void ApplyCamera(Camera& camera) const;

    // 지금 보여 줄 대사 (없으면 nullptr)와 글자가 나온 비율(0~1)
    const Line* CurrentLine() const;
    float RevealRatio(const Line& line) const;
    // 지금까지 나온 글자 수 (소수 부분 = 다음 글자가 나오는 중인 정도). 다 보여 줬으면 아주 큰 값
    float RevealedCharacters(const Line& line) const;

    float charactersPerSecond = 10.0f; // 글자가 나오는 속도
    float fastForwardScale = 6.0f;     // 빨리 감기 배속
    bool waitForInput = true;          // 대사 끝에서 Enter를 기다린다 (점검용 캡처에서는 끈다)
    static constexpr float kHoldMargin = 0.2f; // 대사 끝나기 이만큼 전에서 멈춘다 (대사 상자가 사라지기 전)

private:
    std::vector<Shot> shots;
    std::vector<Line> lines;
    float duration = 0.0f;
    float time = 0.0f;
    float fastForwardUntil = -1.0f; // 이 시간까지 빨리 감는다
    int holding = -1;               // Enter를 기다리고 있는 대사 번호 (-1이면 진행 중)
    float holdClock = 0.0f;         // 기다리기 시작한 뒤 흐른 시간 (덜 나온 글자는 기다리는 동안에도 계속 나온다)
    float RevealTime(const Line& line) const;
    void FastForwardToNextLine();
    bool playing = false;
    bool started = false;
};
