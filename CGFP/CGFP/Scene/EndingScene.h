#pragma once
#include "Core/Wallet.h"
#include "Render/Button.h"
#include "Render/Texture.h"
#include "Render/UI.h"
#include "Scene/Scene.h"

#include <string>

// 하루 결과 화면. 타이틀의 세이브 슬롯 화면과 같은 그림(노란 패널, 노란 카드, 갈색 외곽선 글자)으로 그린다.
// 할당량을 채웠으면 다음 날(마지막 날이면 타이틀)로,
// 마지막 날까지 채웠으면 엔딩: 패널 위에 금색 "게임 클리어!"를 띄운다.
// 못 채웠으면 GAME OVER를 띄우고 "다시 시작"(그 일차 처음부터) / "타이틀" 버튼을 보여 준다.
class EndingScene : public Scene {
public:
    EndingScene(int day, std::int64_t sales, std::int64_t quota, Wallet wallet, int saveSlot = 0);
    void Enter() override;
    void Exit() override;
    void Update(float deltaTime) override;
    void Render() override;

private:
    bool CanAdvance() const;
    bool IsGameOver() const { return !passed; }
    bool IsEnding() const;     // 마지막 날 할당량까지 채웠다
    bool HasTitle() const { return IsGameOver() || IsEnding(); } // 패널 위에 큰 제목(GAME OVER / 엔딩)이 있다
    void Layout(int width, int height);
    void Restart();
    // rect 안 세로 가운데에 글자를 놓는다. x < 0이면 가로 가운데, 아니면 왼쪽(alignRight면 오른쪽)에서 x(720p 기준).
    // outline > 0이면 갈색 외곽선, zoom은 버튼 호버 배율
    void DrawLabel(const Texture& text, const glm::vec4& rect, float x, const glm::vec4& color, float outline,
                  float zoom = 1.0f, bool alignRight = false);
    void DrawButton(const Button& button, const Texture& label);
    void SaveCapture(int width, int height);

    int day;
    std::int64_t sales;
    std::int64_t quota;
    Wallet wallet;
    int saveSlot; // 다음 날 PlayScene에 그대로 넘긴다
    bool passed;
    UI ui;
    Button resultButton;  // 다음 날 / 타이틀
    Button restartButton; // 게임오버일 때만: 다시 시작
    Texture gameOverText;
    Texture endingTitleText; // 엔딩: 금색 제목
    Texture headingText, dayText, salesLabel, quotaLabel, salesAmount, quotaAmount, statusText;
    Texture resultText, restartText;
    glm::vec4 panel{};
    float scale = 1.0f;
    std::string capturePath; // 점검용 캡처 (CGFP_CAPTURE_ENDING)
    int captureFrames = 0;
    float clock = 0.0f; // 화면이 뜬 뒤 흐른 시간 (GAME OVER 글자가 내려앉는 연출)
};
