#include "Scene/PauseMenu.h"
#include "Core/InputManager.h"
#include <cassert>

namespace {
glm::vec2 mouse;
bool down = false;
bool pressed = false;
}

glm::vec2 InputManager::GetMousePosition() { return mouse; }
bool InputManager::GetMouseButton(int) { return down; }
bool InputManager::GetMouseButtonDown(int) { return pressed; }
void UI::DrawImage(const std::string&, const glm::vec4&, const glm::vec4&) {}

int main() {
    PauseMenu menu;
    auto click = [&](float x, float y) {
        mouse = glm::vec2(x, y);
        down = pressed = true;
        assert(menu.Update(1280, 720) == PauseMenu::Action::None);
        down = pressed = false;
        return menu.Update(1280, 720);
    };
    assert(click(640, 275) == PauseMenu::Action::Resume);
    assert(click(640, 345) == PauseMenu::Action::Settings);
    assert(click(640, 415) == PauseMenu::Action::Title);
    assert(click(640, 480) == PauseMenu::Action::Quit);
    assert(click(20, 20) == PauseMenu::Action::None);
    // 버튼을 누른 채 메뉴를 닫았다 다시 열어도 이전 클릭이 실행되지 않는다.
    mouse = glm::vec2(640, 275);
    down = pressed = true;
    menu.Update(1280, 720);
    menu.Reset();
    down = pressed = false;
    assert(menu.Update(1280, 720) == PauseMenu::Action::None);
}
