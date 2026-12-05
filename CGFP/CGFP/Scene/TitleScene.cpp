#include <Windows.h> // GetEnvironmentVariableA (GL 헤더보다 먼저)
#include "Scene/TitleScene.h"

#include "Character/Player.h"
#include "Core/GL.h"
#include "Core/InputManager.h"
#include "Core/SoundManager.h"
#include "Render/ResourceManager.h"
#include "Render/Texture.h"
#include "Render/TextTexture.h"
#include "Scene/PlayScene.h"
#include "Scene/SceneManager.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>
#include <memory>

namespace {
const char* kBackgroundPath = "ui/title_background.png";
// 타이틀 버튼 그림은 tools/make_title_ui.py가 만든다 (글자까지 그림에 들어 있다)
const char* kStartButtonPath = "ui/title_start.png";
const char* kSettingsButtonPath = "ui/title_settings.png";
const char* kQuitButtonPath = "ui/title_quit.png";
// 설정 창 음량 막대 (아이콘은 볼륨이 0이면 빗금 그림)
const char* kMusicOnPath = "ui/title_music.png";
const char* kMusicOffPath = "ui/title_music_off.png";
const char* kSoundOnPath = "ui/title_sound.png";
const char* kSoundOffPath = "ui/title_sound_off.png";
const char* kSliderGroovePath = "ui/title_slider_groove.png";
const char* kSliderFillPath = "ui/title_slider_fill.png";
const char* kSliderKnobPath = "ui/title_slider_knob.png";
const char* kSettingsPanelPath = "ui/title_settings_panel.png"; // '설정' 글자와 음량 줄 바탕까지 그려져 있다
const char* kMusicLabelPath = "ui/title_label_music.png";
const char* kSoundLabelPath = "ui/title_label_sound.png";
const char* kMouseIconPath = "ui/title_mouse.png";
const char* kSensitivityLabelPath = "ui/title_label_sensitivity.png";
const char* kCloseButtonPath = "ui/title_close.png";

// 1280x720 기준 배치. 창 크기가 바뀌면 높이 비율로 같이 늘린다.
constexpr float kReferenceHeight = 720.0f;
// 왼쪽 세로 줄: 로고 → 게임 시작 → 설정 → 종료. x는 화면 비율이 달라도 왼쪽에서 같은 비율 위치
const glm::vec4 kStartButtonRect(115.0f, 370.0f, 420.0f, 100.0f);    // 이미지(840x200)와 같은 비율
const glm::vec4 kSettingsButtonRect(150.0f, 485.0f, 350.0f, 75.0f);  // 이미지(700x150)와 같은 비율
const glm::vec4 kQuitButtonRect(150.0f, 572.0f, 350.0f, 75.0f);
const glm::vec4 kStartButtonColor(1.0f, 1.0f, 1.0f, 1.0f);
// 게임 로고 (tools/cut_title_logo.py가 원본 그림의 배경을 지워 만든다). 버튼 위 왼쪽 빈 하늘에 놓는다
const char* kLogoPath = "ui/title_logo.png";
// 로고 칸 (x, 위, 최대 가로, 최대 세로). 그림 비율은 텍스처 크기에서 읽어, 이 칸 안에 비율을 지킨 채 가로 가운데·위쪽에 맞춘다
const glm::vec4 kLogoBox(40.0f, 24.0f, 640.0f, 335.0f);
// 설정 창 (1280x720 기준, 화면 가운데)
constexpr float kPopupWidth = 760.0f, kPopupHeight = 530.0f, kPopupTop = 95.0f;
constexpr float kSliderX = 290.0f, kSliderWidth = 320.0f, kSliderHeight = 28.0f; // kSliderX: 창 왼쪽 끝에서부터
// 창 위에서 막대 가운데까지 (판 그림의 줄 바탕과 같은 위치): 배경음악, 효과음, 마우스 감도
constexpr float kSliderRow1 = 160.0f, kSliderRow2 = 250.0f, kSliderRow3 = 340.0f;
constexpr float kCloseWidth = 220.0f, kCloseHeight = 60.0f, kCloseTop = 410.0f; // 닫기 버튼 (이미지 440x120 비율)
// 마우스 감도 막대: 가운데가 기본 감도(×1), 왼쪽 끝 ×0.25, 오른쪽 끝 ×4 (배율은 막대 위치에 대해 지수로 바뀐다)
constexpr float kSensitivityRange = 4.0f;

// 슬롯 선택 화면 (1280x720 기준, 화면 가운데). 그림은 tools/make_slot_ui.py가 일시정지 메뉴와 같은 느낌으로 만든다
const char* kSlotPanelPath = "ui/slot_panel.png";
const char* kSlotCardPath = "ui/slot_card.png";
const char* kSlotCardEmptyPath = "ui/slot_card_empty.png";
const char* kSlotDeletePath = "ui/slot_delete.png";
const char* kSlotButtonPath = "ui/slot_button.png";
constexpr float kPanelWidth = 720.0f, kPanelHeight = 600.0f, kPanelTop = 60.0f;
constexpr float kSlotWidth = 600.0f, kSlotHeight = 100.0f, kSlotGap = 16.0f, kSlotTop = 130.0f; // kSlotTop: 패널 위에서부터
constexpr float kDeleteWidth = 104.0f, kDeleteHeight = 52.0f, kDeleteMargin = 22.0f;
constexpr float kBackWidth = 200.0f, kBackHeight = 64.0f;
constexpr float kConfirmWidth = 520.0f, kConfirmHeight = 300.0f; // 삭제 확인 팝업
constexpr float kConfirmButtonWidth = 160.0f, kConfirmButtonHeight = 62.0f;
constexpr float kTextSupersample = 2.0f; // 글자 텍스처를 720p 기준의 몇 배로 그려 둘까
const glm::vec4 kTextFill(1.0f, 1.0f, 1.0f, 1.0f);
const glm::vec4 kTextOutline(0.29f, 0.13f, 0.04f, 1.0f); // 일시정지 메뉴 글자와 같은 진한 갈색
const glm::vec4 kDetailColor(0.36f, 0.18f, 0.05f, 1.0f);

bool GetScreenSize(int& width, int& height) {
    glfwGetFramebufferSize(glfwGetCurrentContext(), &width, &height);
    return width > 0 && height > 0; // 최소화 상태면 false
}

int Pixels(float size) { return static_cast<int>(size * kTextSupersample); }

// 1200 → "1,200"
std::string WithCommas(int value) {
    std::string digits = std::to_string(value < 0 ? -value : value);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<size_t>(i), ",");
    return (value < 0 ? "-" : "") + digits;
}

// 마우스 감도 배율 ↔ 막대 위치(0~1)
float SensitivityMultiplier() { return Player::mouseSensitivity / Player::kDefaultMouseSensitivity; }
float SensitivityToSlider(float multiplier) {
    return std::clamp(0.5f + 0.5f * std::log(multiplier) / std::log(kSensitivityRange), 0.0f, 1.0f);
}
void SetSensitivityFromSlider(float value) {
    Player::mouseSensitivity = Player::kDefaultMouseSensitivity * std::pow(kSensitivityRange, value * 2.0f - 1.0f);
}
} // namespace

void TitleScene::Enter() {
    ui.Init();
    startButton.SetImage(kStartButtonPath);
    startButton.SetColor(kStartButtonColor);
    settingsButton.SetImage(kSettingsButtonPath);
    quitButton.SetImage(kQuitButtonPath);
    settingsOpen = false;
    popupClose.SetImage(kCloseButtonPath);
    musicSlider.shownPercent = soundSlider.shownPercent = sensitivitySlider.shownPercent = -1;
    musicSlider.dragging = soundSlider.dragging = sensitivitySlider.dragging = false;
    for (Slot& slot : slots) slot.deleteButton.SetImage(kSlotDeletePath);
    backButton.SetImage(kSlotButtonPath);
    TextTexture::Create(headingText, "세이브 슬롯", Pixels(40.0f), true);
    TextTexture::Create(backText, "뒤로", Pixels(28.0f), true);
    TextTexture::Create(hintText, "빈 슬롯은 새 게임, 저장된 슬롯은 이어 하기      Esc  뒤로", Pixels(16.0f));
    choosingSlot = false;
    SoundManager::PlayBGM("bgm_title");
    char path[512] = {};
    if (GetEnvironmentVariableA("CGFP_CAPTURE_TITLE", path, sizeof(path)) > 0) {
        capturePath = path;
        captureFrames = 0;
        // CGFP_CAPTURE_TITLE_MAIN이 있으면 슬롯 화면 대신 로고·시작 버튼이 있는 첫 화면을 찍는다
        choosingSlot = GetEnvironmentVariableA("CGFP_CAPTURE_TITLE_MAIN", nullptr, 0) == 0;
        // CGFP_CAPTURE_TITLE_SETTINGS가 있으면 첫 화면에서 설정 창을 연 채로 찍는다
        settingsOpen = !choosingSlot && GetEnvironmentVariableA("CGFP_CAPTURE_TITLE_SETTINGS", nullptr, 0) > 0;
        RefreshSlots();
        char slot[8] = {};
        if (GetEnvironmentVariableA("CGFP_CAPTURE_TITLE_CONFIRM", slot, sizeof(slot)) > 0) OpenDeleteConfirm(std::atoi(slot));
    }
    confirmYes.SetImage(kSlotDeletePath);
    confirmNo.SetImage(kSlotButtonPath);
    TextTexture::Create(confirmTitle, "정말 삭제하시겠습니까?", Pixels(30.0f), true);
    TextTexture::Create(confirmYesText, "삭제", Pixels(26.0f), true);
    TextTexture::Create(confirmNoText, "취소", Pixels(26.0f), true);
}

void TitleScene::Exit() {
    ui.Release();
}

void TitleScene::RefreshSlots() {
    for (int i = 0; i < SaveManager::kSlotCount; ++i) {
        Slot& slot = slots[i];
        slot.exists = SaveManager::Load(i + 1, slot.data);
        slot.button.SetImage(slot.exists ? kSlotCardPath : kSlotCardEmptyPath);
        slot.deleteButton.SetEnabled(slot.exists);
        TextTexture::Create(slot.title, "슬롯 " + std::to_string(i + 1) +
                                        (slot.exists ? "   " + std::to_string(slot.data.day) + "일차" : "   비어 있음"),
                            Pixels(28.0f), true);
        TextTexture::Create(slot.detail, slot.exists
                                ? "모은 돈 " + WithCommas(slot.data.money) + "원   ·   " + slot.data.savedAt + " 저장"
                                : "새 게임을 시작합니다",
                            Pixels(18.0f), true);
        TextTexture::Create(slot.deleteText, "삭제", Pixels(20.0f), true);
    }
}

void TitleScene::StartSlot(int slot) {
    SoundManager::PlaySFX("click");
    SaveData data;
    if (!SaveManager::Load(slot, data)) {
        data = SaveData{};
        SaveManager::Save(slot, data); // 빈 슬롯은 고르는 순간 세이브 파일을 만든다
    }
    if (sceneManager) sceneManager->ChangeScene(std::make_unique<PlayScene>(slot));
}

void TitleScene::Update(float deltaTime) {
    int width = 0;
    int height = 0;
    if (!GetScreenSize(width, height)) return;
    LayoutButtons(width, height);

    if (!capturePath.empty() && GetEnvironmentVariableA("CGFP_CAPTURE_TITLE_HOVER", nullptr, 0) > 0) {
        // 점검용: 첫 번째 슬롯 카드 위에 커서를 올려 호버 모습을 찍는다 (창 좌표 = 프레임버퍼 좌표라고 본다)
        const glm::vec4 card = slots[0].button.GetRect();
        glfwSetCursorPos(glfwGetCurrentContext(), card.x + card.z * 0.3f, card.y + card.w * 0.5f);
    }
    if (!choosingSlot) {
        if (settingsOpen) {
            UpdateSettings();
            return;
        }
        startButton.Update();
        settingsButton.Update();
        quitButton.Update();
        if (startButton.IsClicked()) {
            SoundManager::PlaySFX("click");
            choosingSlot = true;
            RefreshSlots();
        } else if (settingsButton.IsClicked()) {
            SoundManager::PlaySFX("click");
            settingsOpen = true;
            // 창이 열린 순간의 클릭이 닫기 버튼까지 눌리지 않게 상태를 비운다
            popupClose.SetEnabled(false);
            popupClose.SetEnabled(true);
        } else if (quitButton.IsClicked()) {
            if (sceneManager) sceneManager->RequestQuit();
        }
        return;
    }

    if (confirmSlot > 0) {
        confirmYes.Update();
        confirmNo.Update();
        if (confirmYes.IsClicked()) {
            SoundManager::PlaySFX("click");
            SaveManager::Delete(confirmSlot);
            confirmSlot = 0;
            RefreshSlots();
        } else if (confirmNo.IsClicked() || InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) {
            SoundManager::PlaySFX("click");
            confirmSlot = 0;
        }
        return;
    }

    backButton.Update();
    if (backButton.IsClicked() || InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) {
        SoundManager::PlaySFX("click");
        choosingSlot = false;
        return;
    }
    for (int i = 0; i < SaveManager::kSlotCount; ++i) {
        Slot& slot = slots[i];
        slot.button.Update();
        slot.deleteButton.Update();
        if (slot.deleteButton.IsClicked()) {
            SoundManager::PlaySFX("click");
            OpenDeleteConfirm(i + 1);
            return;
        }
        if (slot.button.IsClicked()) {
            StartSlot(i + 1);
            return;
        }
    }
}

void TitleScene::Render() {
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    int width = 0;
    int height = 0;
    if (!GetScreenSize(width, height)) return;

    ui.Begin(width, height);
    ui.DrawImageCover(kBackgroundPath);
    if (!choosingSlot) {
        const float scale = static_cast<float>(height) / kReferenceHeight;
        const float xScale = static_cast<float>(width) / (kReferenceHeight * 16.0f / 9.0f); // 버튼과 같은 가로 맞춤
        glm::vec2 logoSize(kLogoBox.z, kLogoBox.w);
        if (const Texture* logo = ResourceManager::Get().GetTexture(kLogoPath); logo && logo->GetHeight() > 0) {
            const float aspect = static_cast<float>(logo->GetWidth()) / static_cast<float>(logo->GetHeight());
            logoSize = aspect >= kLogoBox.z / kLogoBox.w ? glm::vec2(kLogoBox.z, kLogoBox.z / aspect)
                                                         : glm::vec2(kLogoBox.w * aspect, kLogoBox.w);
        }
        const float logoCenterX = (kLogoBox.x + kLogoBox.z * 0.5f) * xScale; // 칸 가운데는 버튼처럼 가로 비율로 옮긴다
        ui.DrawImage(kLogoPath, glm::vec4(logoCenterX - logoSize.x * scale * 0.5f, kLogoBox.y * scale, logoSize * scale));
        startButton.Draw(ui);
        settingsButton.Draw(ui);
        quitButton.Draw(ui);
    }
    ui.End();
    if (!choosingSlot && settingsOpen) DrawSettings(width, height);
    if (choosingSlot) DrawSlotPanel(width, height);
    if (choosingSlot && confirmSlot > 0) DrawDeleteConfirm(width, height);
    if (!capturePath.empty() && ++captureFrames == 3) SaveCapture(width, height); // 이미지가 다 읽힌 뒤에 찍는다
}

void TitleScene::SaveCapture(int width, int height) {
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    std::ofstream file(capturePath, std::ios::binary);
    if (file) {
        file << "P6 " << width << " " << height << " 255" << '\n';
        for (int y = height - 1; y >= 0; --y) // OpenGL은 아래 줄부터 읽는다
            file.write(reinterpret_cast<const char*>(pixels.data() + static_cast<size_t>(y) * width * 3),
                       static_cast<std::streamsize>(width) * 3);
        std::cout << "[TitleScene] 캡처 저장: " << capturePath << std::endl;
    }
    if (sceneManager) sceneManager->RequestQuit();
}

void TitleScene::DrawSlotPanel(int width, int height) {
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float scale = h / kReferenceHeight;
    const float textScale = scale / kTextSupersample;
    // 글자를 rect 안에 놓는다. x < 0이면 가로 가운데. outline > 0이면 갈색 외곽선을 두른다 (일시정지 메뉴 글자처럼)
    // zoom: 버튼이 호버로 커진 배율. 글자 크기·여백·외곽선도 같이 키운다
    const auto drawText = [&](const Texture& t, const glm::vec4& rect, float x, float yRatio, const glm::vec4& color,
                              float outline = 0.0f, float zoom = 1.0f) {
        if (!t.IsLoaded()) return;
        const glm::vec2 size = glm::vec2(t.GetWidth(), t.GetHeight()) * textScale * zoom;
        const glm::vec2 pos(x < 0.0f ? rect.x + (rect.z - size.x) * 0.5f : rect.x + x * scale * zoom,
                            rect.y + rect.w * yRatio - size.y * 0.5f);
        if (outline > 0.0f) {
            const float o = outline * scale * zoom;
            for (int i = 0; i < 12; ++i) {
                const float a = i * 3.14159265f / 6.0f;
                ui.DrawTexture(t, glm::vec4(pos + glm::vec2(std::cos(a), std::sin(a)) * o, size),
                               glm::vec4(glm::vec3(kTextOutline), color.a));
            }
            ui.DrawTexture(t, glm::vec4(pos + glm::vec2(0.0f, o), size), glm::vec4(glm::vec3(kTextOutline), color.a));
        }
        ui.DrawTexture(t, glm::vec4(pos, size), color);
    };

    ui.Begin(width, height);
    ui.DrawRect(glm::vec4(0.0f, 0.0f, w, h), glm::vec4(0.0f, 0.05f, 0.12f, 0.45f));
    const glm::vec4 panel(w * 0.5f - kPanelWidth * 0.5f * scale, kPanelTop * scale, kPanelWidth * scale,
                          kPanelHeight * scale);
    ui.DrawImage(kSlotPanelPath, panel);
    drawText(headingText, glm::vec4(panel.x, panel.y + 52.0f * scale, panel.z, 60.0f * scale), -1.0f, 0.5f,
             glm::vec4(1.0f, 0.88f, 0.35f, 1.0f), 3.0f);

    const auto zoomOf = [](const Button& b) { return b.GetDrawRect().z / std::max(1.0f, b.GetRect().z); };
    for (const Slot& slot : slots) {
        slot.button.Draw(ui);
        const glm::vec4 card = slot.button.GetDrawRect();
        const float cardZoom = zoomOf(slot.button);
        drawText(slot.title, card, 40.0f, 0.40f, kTextFill, 2.5f, cardZoom);
        drawText(slot.detail, card, 42.0f, 0.73f, kDetailColor, 0.0f, cardZoom);
        if (slot.exists) {
            // 삭제 버튼은 카드 안에 있으니 카드가 커지면 같이 (카드 가운데 기준으로) 커진다
            const glm::vec4 base = slot.button.GetRect();
            const glm::vec2 center(base.x + base.z * 0.5f, base.y + base.w * 0.5f);
            glm::vec4 del = slot.deleteButton.GetDrawRect();
            del = glm::vec4(center + (glm::vec2(del.x, del.y) - center) * cardZoom, glm::vec2(del.z, del.w) * cardZoom);
            const float deleteZoom = zoomOf(slot.deleteButton) * cardZoom;
            const bool pushed = slot.deleteButton.IsPressed() && slot.deleteButton.IsHovered();
            ui.DrawImage(kSlotDeletePath, del, glm::vec4(glm::vec3(pushed ? 0.8f : 1.0f), 1.0f));
            drawText(slot.deleteText, del, -1.0f, 0.5f, kTextFill, 2.0f, deleteZoom);
        }
    }

    backButton.Draw(ui);
    drawText(backText, backButton.GetDrawRect(), -1.0f, 0.5f, kTextFill, 2.5f, zoomOf(backButton));
    drawText(hintText, glm::vec4(0.0f, panel.y + panel.w + 6.0f * scale, w, 30.0f * scale), -1.0f, 0.5f, kTextFill,
             1.5f);
    ui.End();
}

void TitleScene::LayoutButtons(int screenWidth, int screenHeight) {
    const float scale = static_cast<float>(screenHeight) / kReferenceHeight;
    // 가로는 화면 비율이 달라도 왼쪽에서 같은 비율 위치에 오도록 맞춘다
    const float xScale = static_cast<float>(screenWidth) / (kReferenceHeight * 16.0f / 9.0f);
    const auto leftColumn = [&](Button& b, const glm::vec4& r) {
        b.SetRect(glm::vec4(r.x * xScale, r.y * scale, r.z * scale, r.w * scale));
    };
    leftColumn(startButton, kStartButtonRect);
    leftColumn(settingsButton, kSettingsButtonRect);
    leftColumn(quitButton, kQuitButtonRect);

    // 설정 창 안: 음량 막대 두 줄, 감도 막대, 닫기 버튼
    const float popupLeft = screenWidth * 0.5f - kPopupWidth * 0.5f * scale;
    const float popupTop = kPopupTop * scale;
    popupClose.SetRect(glm::vec4(screenWidth * 0.5f - kCloseWidth * 0.5f * scale, popupTop + kCloseTop * scale,
                                 kCloseWidth * scale, kCloseHeight * scale));
    const auto groove = [&](float row) {
        return glm::vec4(popupLeft + kSliderX * scale, popupTop + (row - kSliderHeight * 0.5f) * scale,
                         kSliderWidth * scale, kSliderHeight * scale);
    };
    musicSlider.groove = groove(kSliderRow1);
    soundSlider.groove = groove(kSliderRow2);
    sensitivitySlider.groove = groove(kSliderRow3);

    // 슬롯 카드는 패널 가운데, 삭제 버튼은 카드 안 오른쪽 끝
    const float centerX = screenWidth * 0.5f;
    const float left = centerX - kSlotWidth * 0.5f * scale;
    for (int i = 0; i < SaveManager::kSlotCount; ++i) {
        const float y = (kPanelTop + kSlotTop + i * (kSlotHeight + kSlotGap)) * scale;
        slots[i].button.SetRect(glm::vec4(left, y, kSlotWidth * scale, kSlotHeight * scale));
        slots[i].deleteButton.SetRect(glm::vec4(left + (kSlotWidth - kDeleteMargin - kDeleteWidth) * scale,
                                                y + (kSlotHeight - kDeleteHeight) * 0.5f * scale,
                                                kDeleteWidth * scale, kDeleteHeight * scale));
    }
    const float backY = kPanelTop + kSlotTop + SaveManager::kSlotCount * (kSlotHeight + kSlotGap) + 6.0f;
    backButton.SetRect(glm::vec4(centerX - kBackWidth * 0.5f * scale, backY * scale, kBackWidth * scale,
                                 kBackHeight * scale));

    // 삭제 확인 팝업: 왼쪽 삭제(빨강), 오른쪽 취소(노랑)
    const float buttonY = screenHeight * 0.5f + (kConfirmHeight * 0.5f - 40.0f - kConfirmButtonHeight) * scale;
    confirmYes.SetRect(glm::vec4(centerX - (kConfirmButtonWidth + 14.0f) * scale, buttonY,
                                 kConfirmButtonWidth * scale, kConfirmButtonHeight * scale));
    confirmNo.SetRect(glm::vec4(centerX + 14.0f * scale, buttonY, kConfirmButtonWidth * scale,
                                kConfirmButtonHeight * scale));
}

void TitleScene::OpenDeleteConfirm(int slot) {
    if (slot < 1 || slot > SaveManager::kSlotCount || !slots[slot - 1].exists) return;
    confirmSlot = slot;
    const SaveData& data = slots[slot - 1].data;
    TextTexture::Create(confirmDetail, "슬롯 " + std::to_string(slot) + " (" + std::to_string(data.day) +
                                           "일차) 기록이 사라지고 되돌릴 수 없어요.",
                        Pixels(18.0f), true);
    // 팝업이 열린 순간의 클릭이 팝업 버튼까지 눌리지 않게 상태를 비운다
    confirmYes.SetEnabled(false);
    confirmYes.SetEnabled(true);
    confirmNo.SetEnabled(false);
    confirmNo.SetEnabled(true);
}

void TitleScene::DrawDeleteConfirm(int width, int height) {
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float scale = h / kReferenceHeight;
    const float textScale = scale / kTextSupersample;
    // rect 가운데에 글자를 놓는다. outline > 0이면 갈색 외곽선, zoom은 버튼 호버 배율
    const auto drawText = [&](const Texture& t, const glm::vec4& rect, const glm::vec4& color, float outline,
                              float zoom = 1.0f) {
        if (!t.IsLoaded()) return;
        const glm::vec2 size = glm::vec2(t.GetWidth(), t.GetHeight()) * textScale * zoom;
        const glm::vec2 pos(rect.x + (rect.z - size.x) * 0.5f, rect.y + (rect.w - size.y) * 0.5f);
        const float o = outline * scale * zoom;
        if (o > 0.0f) {
            for (int i = 0; i < 12; ++i) {
                const float a = i * 3.14159265f / 6.0f;
                ui.DrawTexture(t, glm::vec4(pos + glm::vec2(std::cos(a), std::sin(a)) * o, size),
                               glm::vec4(glm::vec3(kTextOutline), color.a));
            }
            ui.DrawTexture(t, glm::vec4(pos + glm::vec2(0.0f, o), size), glm::vec4(glm::vec3(kTextOutline), color.a));
        }
        ui.DrawTexture(t, glm::vec4(pos, size), color);
    };
    const auto zoomOf = [](const Button& b) { return b.GetDrawRect().z / std::max(1.0f, b.GetRect().z); };

    ui.Begin(width, height);
    ui.DrawRect(glm::vec4(0.0f, 0.0f, w, h), glm::vec4(0.0f, 0.02f, 0.06f, 0.55f));
    const glm::vec4 popup(w * 0.5f - kConfirmWidth * 0.5f * scale, h * 0.5f - kConfirmHeight * 0.5f * scale,
                          kConfirmWidth * scale, kConfirmHeight * scale);
    ui.DrawImage(kSlotPanelPath, popup);
    drawText(confirmTitle, glm::vec4(popup.x, popup.y + 56.0f * scale, popup.z, 50.0f * scale),
             glm::vec4(1.0f, 0.88f, 0.35f, 1.0f), 2.5f);
    drawText(confirmDetail, glm::vec4(popup.x, popup.y + 112.0f * scale, popup.z, 36.0f * scale),
             glm::vec4(1.0f, 0.95f, 0.85f, 1.0f), 0.0f);
    confirmYes.Draw(ui);
    drawText(confirmYesText, confirmYes.GetDrawRect(), glm::vec4(1.0f), 2.2f, zoomOf(confirmYes));
    confirmNo.Draw(ui);
    drawText(confirmNoText, confirmNo.GetDrawRect(), glm::vec4(1.0f), 2.2f, zoomOf(confirmNo));
    ui.End();
}

void TitleScene::UpdateSettings() {
    // 음량 막대: 막대(손잡이 포함 위아래 넉넉히)를 누르면 그 자리로 옮기고, 누른 채 끌면 따라간다
    const glm::vec2 mouse = InputManager::GetMousePosition();
    const auto drag = [&](VolumeSlider& slider, float current, auto setVolume) {
        const glm::vec4& g = slider.groove;
        if (InputManager::GetMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
            const float pad = g.w * 0.9f;
            slider.dragging = mouse.x >= g.x - pad && mouse.x <= g.x + g.z + pad && mouse.y >= g.y - pad &&
                              mouse.y <= g.y + g.w + pad;
        }
        if (!slider.dragging) return false;
        if (!InputManager::GetMouseButton(GLFW_MOUSE_BUTTON_LEFT)) {
            slider.dragging = false;
            return true; // 손을 뗀 순간
        }
        const float value = std::clamp((mouse.x - g.x) / std::max(1.0f, g.z), 0.0f, 1.0f);
        if (value != current) setVolume(value);
        return false;
    };
    drag(musicSlider, SoundManager::GetBGMVolume(), SoundManager::SetBGMVolume);
    // 효과음은 손을 뗄 때 한 번 울려서 고른 크기를 들려준다
    if (drag(soundSlider, SoundManager::GetSFXVolume(), SoundManager::SetSFXVolume)) SoundManager::PlaySFX("click");
    drag(sensitivitySlider, SensitivityToSlider(SensitivityMultiplier()), SetSensitivityFromSlider);

    if (musicSlider.dragging || soundSlider.dragging || sensitivitySlider.dragging) return;
    popupClose.Update();
    if (popupClose.IsClicked() || InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) {
        SoundManager::PlaySFX("click");
        settingsOpen = false;
    }
}

void TitleScene::DrawSettings(int width, int height) {
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float scale = h / kReferenceHeight;
    const float textScale = scale / kTextSupersample;
    const glm::vec4 brown(0.29f, 0.13f, 0.04f, 1.0f);

    ui.Begin(width, height);
    ui.DrawRect(glm::vec4(0.0f, 0.0f, w, h), glm::vec4(0.0f, 0.04f, 0.1f, 0.6f));
    const glm::vec4 panel(w * 0.5f - kPopupWidth * 0.5f * scale, kPopupTop * scale, kPopupWidth * scale, kPopupHeight * scale);
    ui.DrawImage(kSettingsPanelPath, panel);

    // value: 막대 위치(0~1). shown/text: 오른쪽에 보여 줄 값과 글자 (값이 바뀔 때만 글자를 새로 만든다)
    const auto row = [&](VolumeSlider& slider, float value, const char* iconPath, const char* label, int shown,
                         const std::string& text) {
        const glm::vec4& g = slider.groove;
        const float cy = g.y + g.w * 0.5f;
        const float icon = 56.0f * scale;
        ui.DrawImage(iconPath, glm::vec4(panel.x + 64.0f * scale, cy - icon * 0.5f, icon, icon));
        ui.DrawImage(label, glm::vec4(panel.x + 128.0f * scale, cy - 18.0f * scale, 120.0f * scale, 36.0f * scale));
        ui.DrawImage(kSliderGroovePath, g);
        if (value > 0.0f) // 채움은 왼쪽부터 값만큼만 잘라서 그린다 (오른쪽 끝은 손잡이가 덮는다)
            ui.DrawImageRegion(kSliderFillPath, glm::vec4(g.x, g.y, g.z * value, g.w), glm::vec4(0.0f, 0.0f, value, 1.0f));
        const float knob = 46.0f * scale * (slider.dragging ? 1.1f : 1.0f);
        ui.DrawImage(kSliderKnobPath, glm::vec4(g.x + g.z * value - knob * 0.5f, cy - knob * 0.5f, knob, knob));
        if (shown != slider.shownPercent) {
            TextTexture::Create(slider.percentText, text, Pixels(22.0f), true);
            slider.shownPercent = shown;
        }
        const Texture& t = slider.percentText;
        if (t.IsLoaded()) {
            const glm::vec2 size = glm::vec2(t.GetWidth(), t.GetHeight()) * textScale;
            ui.DrawTexture(t, glm::vec4(g.x + g.z + 26.0f * scale, cy - size.y * 0.5f, size.x, size.y), brown);
        }
    };
    const auto volumeRow = [&](VolumeSlider& slider, float volume, const char* onIcon, const char* offIcon,
                               const char* label) {
        const int percent = static_cast<int>(std::lround(volume * 100.0f));
        row(slider, volume, volume > 0.0f ? onIcon : offIcon, label, percent, std::to_string(percent) + "%");
    };
    volumeRow(musicSlider, SoundManager::GetBGMVolume(), kMusicOnPath, kMusicOffPath, kMusicLabelPath);
    volumeRow(soundSlider, SoundManager::GetSFXVolume(), kSoundOnPath, kSoundOffPath, kSoundLabelPath);
    // 감도는 기본 대비 배율로 보여 준다 (×0.3 ~ ×4.0)
    const float multiplier = SensitivityMultiplier();
    const int tenths = static_cast<int>(std::lround(multiplier * 10.0f));
    row(sensitivitySlider, SensitivityToSlider(multiplier), kMouseIconPath, kSensitivityLabelPath, tenths,
        "x" + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10));

    popupClose.Draw(ui);
    ui.End();
}
