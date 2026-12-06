#include "Scene/EndingScene.h"

#include "Core/InputManager.h"
#include "Scene/PlayScene.h"
#include "Scene/SceneManager.h"
#include "Scene/TitleScene.h"

#include <algorithm>
#include <memory>

EndingScene::EndingScene(int day, std::int64_t sales, std::int64_t quota, Wallet wallet, int saveSlot)
    : day(day), sales(sales), quota(quota), wallet(wallet), saveSlot(saveSlot), passed(sales >= quota) {}

bool EndingScene::CanAdvance() const {
    return passed && day < DayManager::kLastDay;
}

void EndingScene::Enter() {
    ui.Init();
    InputManager::SetCursorCaptured(false);
    resultButton.SetImage(CanAdvance() ? "ui/settlement_next_day.png" : "ui/pause_title_button.png");
}

void EndingScene::Exit() {
    ui.Release();
}

void EndingScene::Update(float) {
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(glfwGetCurrentContext(), &width, &height);
    if (width <= 0 || height <= 0) return;

    Layout(width, height);
    resultButton.Update();
    if (!resultButton.IsClicked() || !sceneManager) return;
    if (CanAdvance()) sceneManager->ChangeScene(std::make_unique<PlayScene>(saveSlot, day + 1, wallet));
    else sceneManager->ChangeScene(std::make_unique<TitleScene>());
}

void EndingScene::Render() {
    glClearColor(0.025f, 0.075f, 0.095f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(glfwGetCurrentContext(), &width, &height);
    if (width <= 0 || height <= 0) return;

    Layout(width, height);
    ui.Begin(width, height);
    ui.DrawImage("ui/settlement_panel.png", panel + glm::vec4(5, 6, 0, 0) * scale,
        glm::vec4(0.0f, 0.0f, 0.0f, 0.35f));
    ui.DrawImage("ui/settlement_panel.png", panel);

    const glm::vec4 ink(0.22f, 0.13f, 0.08f, 1.0f);
    const std::string dayText = "Day " + std::to_string(day);
    const float dayWidth = 21.0f * (static_cast<float>(dayText.size()) - 0.55f) * scale;
    ui.DrawHudText(dayText, panel.x + (panel.z - dayWidth) * 0.5f, panel.y + 77.0f * scale, scale, ink);
    const auto drawAmount = [&](std::int64_t amount, float y) {
        const std::string text = Wallet::FormatAmount(amount);
        const float nominalWidth = static_cast<float>(text.size()) * 21.0f;
        const float fontScale = std::min(1.0f, 206.0f / nominalWidth) * scale;
        ui.DrawHudText(text, panel.x + panel.z - 34.0f * scale - nominalWidth * fontScale,
            panel.y + y * scale - 14.0f * fontScale, fontScale, ink);
    };
    drawAmount(sales, 127.0f);
    drawAmount(quota, 166.0f);

    ui.DrawImageRegion("ui/settlement_status.png",
        glm::vec4(panel.x + 112.0f * scale, panel.y + 206.0f * scale, 256.0f * scale, 44.0f * scale),
        glm::vec4(0.0f, passed ? 0.5f : 0.0f, 1.0f, 0.5f));
    resultButton.Draw(ui);
    ui.End();
}

void EndingScene::Layout(int width, int height) {
    scale = std::min(width / 1280.0f, height / 720.0f);
    panel = glm::vec4((width - 480.0f * scale) * 0.5f,
        (height - 352.0f * scale) * 0.5f, 480.0f * scale, 352.0f * scale);
    resultButton.SetRect(glm::vec4(panel.x + 120.0f * scale, panel.y + 260.0f * scale,
        240.0f * scale, 77.0f * scale));
}
