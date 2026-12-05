#pragma once
#include "Core/SaveManager.h"
#include "Render/Button.h"
#include "Render/Texture.h"
#include "Render/UI.h"
#include "Scene/Scene.h"

#include <string>

// 타이틀: 로고 + 게임 시작 / 설정 / 종료 버튼. 설정 창에서 배경음악·효과음 음량을 바로 조절한다.
// 게임 시작 → 세이브 슬롯 3개 중 하나를 고른다.
// 빈 슬롯을 고르면 새 게임(오프닝 컷신부터), 저장된 슬롯이면 이어 하기. 삭제 버튼을 누르면 확인 팝업을 띄운다.
class TitleScene : public Scene {
public:
    void Enter() override;
    void Exit() override;
    void Update(float deltaTime) override;
    void Render() override;

private:
    void LayoutButtons(int screenWidth, int screenHeight);
    void RefreshSlots(); // 세이브 파일을 다시 읽고 슬롯 글자를 새로 만든다
    void StartSlot(int slot);
    void DrawSlotPanel(int width, int height);
    // 점검용: CGFP_CAPTURE_TITLE=<파일.ppm>으로 실행하면 슬롯 화면을 바로 열어 찍고 종료한다
    void SaveCapture(int width, int height);
    std::string capturePath;
    int captureFrames = 0;

    UI ui;
    Button startButton, settingsButton, quitButton;

    // 설정 창 (슬롯 화면과 같은 판): 배경음악·효과음 음량 막대와 마우스 감도 막대. 열려 있으면 뒤 버튼은 안 눌린다
    bool settingsOpen = false;
    void UpdateSettings();
    void DrawSettings(int width, int height);
    struct VolumeSlider {
        glm::vec4 groove{ 0.0f }; // 막대 홈 (화면 픽셀)
        bool dragging = false;
        int shownPercent = -1;    // percentText가 지금 보여 주는 값
        Texture percentText;
    };
    VolumeSlider musicSlider, soundSlider;
    VolumeSlider sensitivitySlider; // 마우스 감도. shownPercent에는 배율×10을 넣는다
    Button popupClose;

    bool choosingSlot = false;
    struct Slot {
        Button button, deleteButton;
        bool exists = false;
        SaveData data;
        Texture title, detail, deleteText;
    };
    Slot slots[SaveManager::kSlotCount];
    Button backButton;

    // 삭제 확인 팝업 ("정말 삭제하시겠습니까?"). confirmSlot이 0이 아니면 열려 있고, 그동안 다른 버튼은 안 눌린다
    void OpenDeleteConfirm(int slot);
    void DrawDeleteConfirm(int width, int height);
    int confirmSlot = 0;
    Button confirmYes, confirmNo;
    Texture confirmTitle, confirmDetail, confirmYesText, confirmNoText;
    Texture headingText, backText, hintText;
};
