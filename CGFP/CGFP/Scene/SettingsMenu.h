#pragma once
#include "Render/Button.h"
#include "Render/Texture.h"

class UI;

// 타이틀과 일시정지 화면에서 함께 쓰는 음량·마우스 감도 설정 창.
class SettingsMenu {
public:
    void Open();
    bool Update(int width, int height); // 닫으면 true
    void Draw(UI& ui, int width, int height);
private:
    struct Slider {
        glm::vec4 groove{0.0f};
        bool dragging = false;
        int shown = -1;
        Texture text;
    };
    void Layout(int width, int height);
    Slider music, sound, sensitivity;
    Button close;
};
