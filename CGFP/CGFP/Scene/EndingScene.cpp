#include <Windows.h> // GetEnvironmentVariableA (GL 헤더보다 먼저)
#include "Scene/EndingScene.h"

#include "Core/InputManager.h"
#include "Core/SaveManager.h"
#include "Render/TextTexture.h"
#include "Scene/PlayScene.h"
#include "Scene/SceneManager.h"
#include "Scene/TitleScene.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <vector>

namespace {
// 그림은 타이틀의 세이브 슬롯 화면과 같은 것을 쓴다 (tools/make_slot_ui.py)
const char* kBackgroundPath = "ui/title_background.png";
const char* kPanelPath = "ui/slot_panel.png";
const char* kCardPath = "ui/slot_card.png";
const char* kButtonPath = "ui/slot_button.png";

// 1280x720 기준 크기. 패널은 화면 가로 가운데
constexpr float kPanelWidth = 600.0f, kPanelHeight = 500.0f;
constexpr float kPanelTop = 110.0f, kGameOverPanelTop = 140.0f; // 게임오버면 위에 GAME OVER 글자 자리를 낸다
constexpr float kCardX = 50.0f, kCardWidth = 500.0f, kCardHeight = 82.0f; // 매출·목표 금액 카드 (패널 기준)
constexpr float kSalesCardY = 132.0f, kQuotaCardY = 228.0f;
constexpr float kStatusY = 322.0f, kStatusHeight = 52.0f;
constexpr float kButtonY = 392.0f, kButtonWidth = 200.0f, kButtonHeight = 64.0f, kButtonGap = 24.0f;

constexpr float kTextSupersample = 2.0f; // 글자 텍스처를 720p 기준의 몇 배로 그려 둘까
const glm::vec4 kTextFill(1.0f);
const glm::vec4 kTextOutline(0.29f, 0.13f, 0.04f, 1.0f); // 일시정지 메뉴 글자와 같은 진한 갈색
const glm::vec4 kHeadingColor(1.0f, 0.88f, 0.35f, 1.0f); // 세이브 슬롯 제목과 같은 노랑
const glm::vec4 kCreamColor(1.0f, 0.95f, 0.85f, 1.0f);
const glm::vec4 kPassColor(0.62f, 0.96f, 0.42f, 1.0f);
const glm::vec4 kFailColor(1.0f, 0.40f, 0.33f, 1.0f);
const glm::vec4 kEndingColor(1.0f, 0.82f, 0.25f, 1.0f);   // 엔딩 제목: 금색
int Pixels(float size) { return static_cast<int>(size * kTextSupersample); }
} // namespace

EndingScene::EndingScene(int day, std::int64_t sales, std::int64_t quota, Wallet wallet, int saveSlot)
    : day(day), sales(sales), quota(quota), wallet(wallet), saveSlot(saveSlot), passed(sales >= quota) {}

bool EndingScene::IsEnding() const {
    return passed && day >= DayManager::kLastDay;
}

bool EndingScene::CanAdvance() const {
    return passed && day < DayManager::kLastDay;
}

void EndingScene::Enter() {
    ui.Init();
    // 게임을 깼다: 슬롯을 이 결과(엔딩) 화면으로 저장한다. 타이틀에서 슬롯을 다시 고르면 이 화면이 뜬다
    if (IsEnding() && saveSlot > 0) {
        SaveData data;
        SaveManager::Load(saveSlot, data);
        data.day = day;
        data.money = static_cast<int>(std::clamp<std::int64_t>(wallet.GetBalance(), 0, (std::numeric_limits<int>::max)()));
        data.cleared = true;
        data.clearSales = sales;
        data.clearQuota = quota;
        data.inProgress = false;
        data.resumeClock.clear();
        data.resumeMoney = 0;
        SaveManager::DeleteState(saveSlot);
        SaveManager::Save(saveSlot, data);
    }
    InputManager::SetCursorCaptured(false);
    resultButton.SetImage(kButtonPath);
    restartButton.SetImage(kButtonPath);
    TextTexture::Create(headingText, "결과", Pixels(40.0f), true);
    TextTexture::Create(dayText, std::to_string(day) + "일차", Pixels(20.0f), true);
    TextTexture::Create(salesLabel, "오늘 매출", Pixels(26.0f), true);
    TextTexture::Create(quotaLabel, "목표 금액", Pixels(26.0f), true);
    TextTexture::Create(salesAmount, Wallet::FormatAmount(sales), Pixels(30.0f), true);
    TextTexture::Create(quotaAmount, Wallet::FormatAmount(quota), Pixels(30.0f), true);
    TextTexture::Create(statusText, passed ? "목표 달성!" : "목표 미달성", Pixels(34.0f), true);
    TextTexture::Create(resultText, CanAdvance() ? "다음 날" : "타이틀", Pixels(28.0f), true);
    if (IsGameOver()) {
        TextTexture::Create(gameOverText, "GAME OVER", Pixels(80.0f), true);
        TextTexture::Create(restartText, "다시 시작", Pixels(28.0f), true);
    }
    if (IsEnding()) {
        TextTexture::Create(endingTitleText, "게임 클리어!", Pixels(72.0f), true);
    }
    clock = 0.0f;
    char path[512] = {};
    if (GetEnvironmentVariableA("CGFP_CAPTURE_ENDING", path, sizeof(path)) > 0) capturePath = path;
}

void EndingScene::Exit() {
    ui.Release();
}

void EndingScene::Restart() {
    // 그 일차를 처음부터 다시 한다. 슬롯에는 PlayScene::Exit가 저장한 "그날 영업 시작 때" 상태
    // (날짜, 시작 잔액, 해금)가 들어 있으니 그대로 불러온다
    if (saveSlot > 0) {
        sceneManager->ChangeScene(std::make_unique<PlayScene>(saveSlot));
    } else { // 세이브 없이 하는 중(점검용)이면 오늘 번 돈만 빼고 같은 날로 돌아간다
        sceneManager->ChangeScene(std::make_unique<PlayScene>(saveSlot, day, Wallet(wallet.GetBalance() - sales)));
    }
}

void EndingScene::Update(float deltaTime) {
    clock += deltaTime;
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(glfwGetCurrentContext(), &width, &height);
    if (width <= 0 || height <= 0) return;

    Layout(width, height);
    resultButton.Update();
    if (IsGameOver()) restartButton.Update();
    if (!sceneManager) return;
    if (IsGameOver() && restartButton.IsClicked()) {
        Restart();
        return;
    }
    if (!resultButton.IsClicked()) return;
    if (CanAdvance()) sceneManager->ChangeScene(std::make_unique<PlayScene>(saveSlot, day + 1, wallet));
    else sceneManager->ChangeScene(std::make_unique<TitleScene>());
}

void EndingScene::DrawLabel(const Texture& text, const glm::vec4& rect, float x, const glm::vec4& color, float outline,
                           float zoom, bool alignRight) {
    if (!text.IsLoaded()) return;
    const glm::vec2 size = glm::vec2(text.GetWidth(), text.GetHeight()) * (scale / kTextSupersample) * zoom;
    float left = rect.x + (rect.z - size.x) * 0.5f;
    if (x >= 0.0f) left = alignRight ? rect.x + rect.z - x * scale * zoom - size.x : rect.x + x * scale * zoom;
    const glm::vec2 pos(left, rect.y + (rect.w - size.y) * 0.5f);
    const float o = outline * scale * zoom;
    if (o > 0.0f) {
        const glm::vec4 outlineColor(glm::vec3(kTextOutline), color.a);
        for (int i = 0; i < 12; ++i) {
            const float a = i * 3.14159265f / 6.0f;
            ui.DrawTexture(text, glm::vec4(pos + glm::vec2(std::cos(a), std::sin(a)) * o, size), outlineColor);
        }
        ui.DrawTexture(text, glm::vec4(pos + glm::vec2(0.0f, o), size), outlineColor);
    }
    ui.DrawTexture(text, glm::vec4(pos, size), color);
}

void EndingScene::DrawButton(const Button& button, const Texture& label) {
    button.Draw(ui);
    const float zoom = button.GetDrawRect().z / std::max(1.0f, button.GetRect().z);
    DrawLabel(label, button.GetDrawRect(), -1.0f, kTextFill, 2.5f, zoom);
}

void EndingScene::Render() {
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(glfwGetCurrentContext(), &width, &height);
    if (width <= 0 || height <= 0) return;
    const float w = static_cast<float>(width), h = static_cast<float>(height);

    Layout(width, height);
    ui.Begin(width, height);
    // 바탕은 타이틀 그림을 어둡게 깔고, 게임오버면 붉게 물들인다
    ui.DrawImageCover(kBackgroundPath);
    ui.DrawRect(glm::vec4(0.0f, 0.0f, w, h),
                IsGameOver() ? glm::vec4(0.22f, 0.0f, 0.02f, 0.68f) : glm::vec4(0.0f, 0.05f, 0.12f, 0.45f));
    if (IsEnding()) {
        // 엔딩 제목: 작게 시작해 튕기듯 커지고, 그 뒤엔 천천히 출렁인다
        const float t = std::min(clock / 0.5f, 1.0f);
        const float pop = t < 1.0f ? 0.6f + 0.55f * t - 0.15f * t * t : 1.0f;
        const float pulse = pop * (1.0f + 0.03f * std::sin(clock * 2.5f) * t);
        const float alpha = std::min(clock / 0.3f, 1.0f);
        const glm::vec4 titleRect(0.0f, 30.0f * scale, w, 100.0f * scale);
        DrawLabel(endingTitleText, titleRect, -1.0f, glm::vec4(glm::vec3(kEndingColor), alpha), 4.0f, pulse);
    }

    if (IsGameOver()) {
        // GAME OVER: 위에서 떨어져 살짝 튕기며 자리 잡고, 그 뒤엔 천천히 숨 쉬듯 커졌다 작아진다
        const float t = std::min(clock / 0.6f, 1.0f);
        const float drop = (1.0f - t) * (1.0f - t) * -120.0f + std::sin(t * 3.14159265f) * 10.0f * (1.0f - t);
        const float pulse = 1.0f + 0.03f * std::sin(clock * 2.5f) * t;
        const float alpha = std::min(clock / 0.3f, 1.0f);
        const glm::vec4 titleRect(0.0f, (18.0f + drop) * scale, w, 110.0f * scale);
        DrawLabel(gameOverText, titleRect, -1.0f, glm::vec4(glm::vec3(kFailColor), alpha), 4.5f, pulse);
    }

    ui.DrawImage(kPanelPath, panel);
    const auto inPanel = [&](float y, float height) { return glm::vec4(panel.x, panel.y + y * scale, panel.z, height * scale); };
    DrawLabel(headingText, inPanel(44.0f, 56.0f), -1.0f, kHeadingColor, 3.0f);
    DrawLabel(dayText, inPanel(96.0f, 28.0f), -1.0f, kCreamColor, 0.0f);

    const auto drawRow = [&](float y, const Texture& label, const Texture& amount) {
        const glm::vec4 card(panel.x + kCardX * scale, panel.y + y * scale, kCardWidth * scale, kCardHeight * scale);
        ui.DrawImage(kCardPath, card);
        DrawLabel(label, card, 34.0f, kTextFill, 2.5f);
        DrawLabel(amount, card, 34.0f, kTextFill, 2.5f, 1.0f, true);
    };
    drawRow(kSalesCardY, salesLabel, salesAmount);
    drawRow(kQuotaCardY, quotaLabel, quotaAmount);

    // 판정: 달성은 초록, 미달성은 빨강. 처음 뜰 때 크게 찍혔다가 제 크기로 줄어든다
    const float stamp = 1.0f + 0.35f * std::max(0.0f, 1.0f - clock / 0.35f);
    DrawLabel(statusText, inPanel(kStatusY, kStatusHeight), -1.0f, passed ? kPassColor : kFailColor, 3.0f, stamp);

    if (IsGameOver()) DrawButton(restartButton, restartText);
    DrawButton(resultButton, resultText);
    ui.End();
    // GAME OVER 글자가 다 내려앉은 뒤(약 1초)에 찍는다
    if (!capturePath.empty() && ++captureFrames == 60) SaveCapture(width, height);
}

void EndingScene::SaveCapture(int width, int height) {
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    std::ofstream file(capturePath, std::ios::binary);
    if (file) {
        file << "P6 " << width << " " << height << " 255" << '\n';
        for (int y = height - 1; y >= 0; --y) // OpenGL은 아래 줄부터 읽는다
            file.write(reinterpret_cast<const char*>(pixels.data() + static_cast<size_t>(y) * width * 3),
                       static_cast<std::streamsize>(width) * 3);
        std::cout << "[EndingScene] 캡처 저장: " << capturePath << std::endl;
    }
    if (sceneManager) sceneManager->RequestQuit();
}

void EndingScene::Layout(int width, int height) {
    scale = std::min(width / 1280.0f, height / 720.0f);
    const float top = HasTitle() ? kGameOverPanelTop : kPanelTop;
    panel = glm::vec4((width - kPanelWidth * scale) * 0.5f, (height - 720.0f * scale) * 0.5f + top * scale,
                      kPanelWidth * scale, kPanelHeight * scale);
    const float centerX = panel.x + panel.z * 0.5f;
    const float y = panel.y + kButtonY * scale;
    const float bw = kButtonWidth * scale, bh = kButtonHeight * scale, gap = kButtonGap * scale;
    if (IsGameOver()) { // 왼쪽 다시 시작, 오른쪽 타이틀
        restartButton.SetRect(glm::vec4(centerX - gap * 0.5f - bw, y, bw, bh));
        resultButton.SetRect(glm::vec4(centerX + gap * 0.5f, y, bw, bh));
    } else {
        resultButton.SetRect(glm::vec4(centerX - bw * 0.5f, y, bw, bh));
    }
}
