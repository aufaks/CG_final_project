#include "Scene/SettingsMenu.h"
#include "Character/Player.h"
#include "Core/InputManager.h"
#include "Core/SoundManager.h"
#include "Render/TextTexture.h"
#include "Render/UI.h"
#include <cassert>
#include <cmath>

namespace {
glm::vec2 mouse;
bool down = false, pressed = false, escape = false;
float bgm = 1.0f, sfx = 1.0f;
}
glm::vec2 InputManager::GetMousePosition() { return mouse; }
bool InputManager::GetMouseButton(int) { return down; }
bool InputManager::GetMouseButtonDown(int) { return pressed; }
bool InputManager::GetKeyDown(int key) { return key == GLFW_KEY_ESCAPE && escape; }
float SoundManager::GetBGMVolume() { return bgm; }
float SoundManager::GetSFXVolume() { return sfx; }
void SoundManager::SetBGMVolume(float v) { bgm = v; }
void SoundManager::SetSFXVolume(float v) { sfx = v; }
void SoundManager::PlaySFX(const std::string&, float, float) {}
Texture::~Texture() = default;
bool TextTexture::Create(Texture&, const std::string&, int, bool, std::vector<float>*) { return true; }
void UI::Begin(int, int) {}
void UI::End() {}
void UI::DrawRect(const glm::vec4&, const glm::vec4&) {}
void UI::DrawImage(const std::string&, const glm::vec4&, const glm::vec4&) {}
void UI::DrawImageRegion(const std::string&, const glm::vec4&, const glm::vec4&, const glm::vec4&) {}
void UI::DrawTexture(const Texture&, const glm::vec4&, const glm::vec4&, float) {}

int main() {
    SettingsMenu menu;
    menu.Open();
    const auto drag = [&](float x, float y) {
        mouse = {x, y}; down = pressed = true;
        assert(!menu.Update(1280, 720));
        down = pressed = false;
        assert(!menu.Update(1280, 720));
    };
    drag(710, 255); // 배경음악 50%
    assert(std::abs(bgm - 0.5f) < 0.001f);
    drag(550, 345); // 효과음 0%
    assert(sfx == 0.0f);
    drag(870, 435); // 마우스 감도 4배
    assert(std::abs(Player::mouseSensitivity - Player::kDefaultMouseSensitivity * 4.0f) < 0.001f);
    escape = true;
    assert(menu.Update(1280, 720));
    escape = false;
    menu.Open();
    mouse = {640, 535}; down = pressed = true;
    assert(!menu.Update(1280, 720));
    down = pressed = false;
    assert(menu.Update(1280, 720)); // 닫기 버튼
}
