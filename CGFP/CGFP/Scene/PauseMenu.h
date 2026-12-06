#pragma once
#include "Render/Button.h"
#include "Render/UI.h"
#include <algorithm>

// 일시정지 중 표시할 버튼과 화면 크기별 배치를 관리한다.
class PauseMenu {
public:
    enum class Action { None, Resume, Settings, Title, Quit };
    PauseMenu() {
        resume.SetImage("ui/pause_resume.png");
        settings.SetImage("ui/pause_settings.png");
        title.SetImage("ui/pause_title_button.png");
        quit.SetImage("ui/pause_quit.png");
    }
    void Reset() {
        for (Button* button : {&resume, &settings, &title, &quit}) {
            button->SetEnabled(false);
            button->SetEnabled(true);
        }
    }
    Action Update(int width, int height) {
        if (width <= 0 || height <= 0) return Action::None;
        Layout(width, height);
        resume.Update(); settings.Update(); title.Update(); quit.Update();
        if (resume.IsClicked()) return Action::Resume;
        if (settings.IsClicked()) return Action::Settings;
        if (title.IsClicked()) return Action::Title;
        if (quit.IsClicked()) return Action::Quit;
        return Action::None;
    }
    void Draw(UI& ui, int width, int height) {
        if (width <= 0 || height <= 0) return;
        Layout(width, height);
        const float scale = std::min(width / 1280.0f, height / 720.0f);
        const float centerX = width * 0.5f, centerY = height * 0.5f;
        ui.Begin(width, height);
        // 패널의 반투명 내부만 채워 게임 화면과 글자가 겹치지 않게 한다.
        ui.DrawRect(glm::vec4(centerX - 150 * scale, centerY - 185 * scale, 300 * scale, 380 * scale),
                    glm::vec4(0.34f, 0.16f, 0.045f, 0.96f));
        ui.DrawImage("ui/pause_panel.png", glm::vec4(centerX - 200 * scale, centerY - 235 * scale,
                                                     400 * scale, 470 * scale));
        ui.DrawImage("ui/pause_heading.png", glm::vec4(centerX - 140 * scale, centerY - 205 * scale,
                                                       280 * scale, 56 * scale));
        resume.Draw(ui); settings.Draw(ui); title.Draw(ui); quit.Draw(ui);
        ui.End();
    }
private:
    void Layout(int width, int height) {
        const float scale = std::min(width / 1280.0f, height / 720.0f);
        const float x = width * 0.5f - 110.0f * scale;
        const float y = height * 0.5f - 123.0f * scale;
        resume.SetRect(glm::vec4(x, y, 220 * scale, 66 * scale));
        settings.SetRect(glm::vec4(x, y + 78 * scale, 220 * scale, 66 * scale));
        title.SetRect(glm::vec4(x, y + 156 * scale, 220 * scale, 66 * scale));
        quit.SetRect(glm::vec4(x, y + 234 * scale, 220 * scale, 66 * scale));
    }
    Button resume, settings, title, quit;
};
