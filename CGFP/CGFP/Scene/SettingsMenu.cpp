#include "Scene/SettingsMenu.h"
#include "Character/Player.h"
#include "Core/InputManager.h"
#include "Core/SoundManager.h"
#include "Render/TextTexture.h"
#include "Render/UI.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace {
constexpr float kWidth = 760.0f, kHeight = 530.0f;
constexpr float kSliderX = 290.0f, kSliderWidth = 320.0f, kSliderHeight = 28.0f;
constexpr float kRange = 4.0f, kTextSupersample = 2.0f;
float Multiplier() { return Player::mouseSensitivity / Player::kDefaultMouseSensitivity; }
float SliderValue(float multiplier) {
    return std::clamp(0.5f + 0.5f * std::log(multiplier) / std::log(kRange), 0.0f, 1.0f);
}
void SetSensitivity(float value) {
    Player::mouseSensitivity = Player::kDefaultMouseSensitivity * std::pow(kRange, value * 2.0f - 1.0f);
}
}

void SettingsMenu::Open() {
    close.SetImage("ui/title_close.png");
    close.SetEnabled(false);
    close.SetEnabled(true);
    music.dragging = sound.dragging = sensitivity.dragging = false;
}

void SettingsMenu::Layout(int width, int height) {
    const float scale = std::min(width / 1280.0f, height / 720.0f);
    const float left = width * 0.5f - kWidth * 0.5f * scale;
    const float top = height * 0.5f - kHeight * 0.5f * scale;
    close.SetRect(glm::vec4(width * 0.5f - 110.0f * scale, top + 410.0f * scale, 220.0f * scale, 60.0f * scale));
    const auto groove = [&](float row) {
        return glm::vec4(left + kSliderX * scale, top + (row - kSliderHeight * 0.5f) * scale,
                         kSliderWidth * scale, kSliderHeight * scale);
    };
    music.groove = groove(160.0f);
    sound.groove = groove(250.0f);
    sensitivity.groove = groove(340.0f);
}

bool SettingsMenu::Update(int width, int height) {
    if (width <= 0 || height <= 0) return false;
    Layout(width, height);
    if (InputManager::GetKeyDown(GLFW_KEY_ESCAPE)) {
        music.dragging = sound.dragging = sensitivity.dragging = false;
        SoundManager::PlaySFX("click");
        return true;
    }
    const glm::vec2 mouse = InputManager::GetMousePosition();
    const auto drag = [&](Slider& slider, float current, auto setValue) {
        const glm::vec4& g = slider.groove;
        if (InputManager::GetMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
            const float pad = g.w * 0.9f;
            slider.dragging = mouse.x >= g.x - pad && mouse.x <= g.x + g.z + pad &&
                              mouse.y >= g.y - pad && mouse.y <= g.y + g.w + pad;
        }
        if (!slider.dragging) return false;
        if (!InputManager::GetMouseButton(GLFW_MOUSE_BUTTON_LEFT)) { slider.dragging = false; return true; }
        const float value = std::clamp((mouse.x - g.x) / std::max(1.0f, g.z), 0.0f, 1.0f);
        if (value != current) setValue(value);
        return false;
    };
    drag(music, SoundManager::GetBGMVolume(), SoundManager::SetBGMVolume);
    if (drag(sound, SoundManager::GetSFXVolume(), SoundManager::SetSFXVolume)) SoundManager::PlaySFX("click");
    drag(sensitivity, SliderValue(Multiplier()), SetSensitivity);
    if (music.dragging || sound.dragging || sensitivity.dragging) return false;
    close.Update();
    if (!close.IsClicked()) return false;
    SoundManager::PlaySFX("click");
    return true;
}

void SettingsMenu::Draw(UI& ui, int width, int height) {
    if (width <= 0 || height <= 0) return;
    Layout(width, height);
    const float scale = std::min(width / 1280.0f, height / 720.0f);
    const float textScale = scale / kTextSupersample;
    const glm::vec4 panel(width * 0.5f - kWidth * 0.5f * scale, height * 0.5f - kHeight * 0.5f * scale,
                          kWidth * scale, kHeight * scale);
    const glm::vec4 brown(0.29f, 0.13f, 0.04f, 1.0f);
    ui.Begin(width, height);
    ui.DrawRect(glm::vec4(0, 0, width, height), glm::vec4(0.0f, 0.04f, 0.1f, 0.6f));
    ui.DrawImage("ui/title_settings_panel.png", panel);
    const auto row = [&](Slider& slider, float value, const char* icon, const char* label, int shown, const std::string& text) {
        const glm::vec4& g = slider.groove;
        const float cy = g.y + g.w * 0.5f, iconSize = 56.0f * scale;
        ui.DrawImage(icon, glm::vec4(panel.x + 64 * scale, cy - iconSize * 0.5f, iconSize, iconSize));
        ui.DrawImage(label, glm::vec4(panel.x + 128 * scale, cy - 18 * scale, 120 * scale, 36 * scale));
        ui.DrawImage("ui/title_slider_groove.png", g);
        if (value > 0) ui.DrawImageRegion("ui/title_slider_fill.png", glm::vec4(g.x, g.y, g.z * value, g.w),
                                          glm::vec4(0, 0, value, 1));
        const float knob = 46 * scale * (slider.dragging ? 1.1f : 1.0f);
        ui.DrawImage("ui/title_slider_knob.png", glm::vec4(g.x + g.z * value - knob * 0.5f, cy - knob * 0.5f, knob, knob));
        if (shown != slider.shown) {
            TextTexture::Create(slider.text, text, static_cast<int>(22 * kTextSupersample), true);
            slider.shown = shown;
        }
        if (slider.text.IsLoaded()) {
            const glm::vec2 size = glm::vec2(slider.text.GetWidth(), slider.text.GetHeight()) * textScale;
            ui.DrawTexture(slider.text, glm::vec4(g.x + g.z + 26 * scale, cy - size.y * 0.5f, size.x, size.y), brown);
        }
    };
    const float bgm = SoundManager::GetBGMVolume(), sfx = SoundManager::GetSFXVolume();
    const int bgmPercent = static_cast<int>(std::lround(bgm * 100)), sfxPercent = static_cast<int>(std::lround(sfx * 100));
    row(music, bgm, bgm > 0 ? "ui/title_music.png" : "ui/title_music_off.png", "ui/title_label_music.png", bgmPercent, std::to_string(bgmPercent) + "%");
    row(sound, sfx, sfx > 0 ? "ui/title_sound.png" : "ui/title_sound_off.png", "ui/title_label_sound.png", sfxPercent, std::to_string(sfxPercent) + "%");
    const float multiplier = Multiplier();
    const int tenths = static_cast<int>(std::lround(multiplier * 10));
    row(sensitivity, SliderValue(multiplier), "ui/title_mouse.png", "ui/title_label_sensitivity.png", tenths,
        "x" + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10));
    close.Draw(ui);
    ui.End();
}
