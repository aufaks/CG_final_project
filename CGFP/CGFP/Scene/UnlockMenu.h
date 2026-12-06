#pragma once
#include "Core/GL.h"
#include "Core/InputManager.h"
#include "Core/Wallet.h"
#include "Render/Button.h"
#include "Render/UI.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>

// 해금하는 메뉴. 해금한 메뉴의 조리 기구·재료만 맵에 놓인다 (PlayScene::ApplyUnlocks)
enum class MenuUnlock { Cola, Fries, CoralFries, PrettyBurger };
inline constexpr int kMenuUnlockCount = 4;

struct MenuUnlockInfo {
    const char* cardImage; // 아이콘과 이름이 그려진 카드 (tools/make_unlock_ui.py)
    int price;             // 해금 값 (달러)
};
inline constexpr MenuUnlockInfo kMenuUnlocks[kMenuUnlockCount] = {
    { "ui/unlock_card_cola.png", 30 },
    { "ui/unlock_card_fries.png", 40 },
    { "ui/unlock_card_coral.png", 80 },
    { "ui/unlock_card_pretty.png", 150 },
};

using UnlockFlags = std::array<bool, kMenuUnlockCount>;

// P 키로 여는 메뉴 해금 창. 카드가 가로로 한 줄 늘어서 있고 한 번에 3장 정도 보인다.
// 카드 줄을 옆으로 끌거나(스와이프) 마우스 휠을 굴리면 옆 카드가 밀려 들어온다. 카드마다 아래에 '해금' 버튼이 있다.
// 돈을 빼고 저장하는 일은 PlayScene이 한다 (Update가 산 메뉴 번호를 돌려준다)
class UnlockMenu {
public:
    struct Result {
        bool close = false;
        int bought = -1; // 이번 프레임에 '해금'을 누른 메뉴 번호 (MenuUnlock 순서)
    };

    // 카드 배지 위에 메뉴 모델을 그린다 (PlayScene이 MenuIconView로 채운다).
    // rect: 모델을 채울 화면 칸, clip: 카드 줄이 보이는 칸 (밖은 그리지 않는다)
    std::function<void(int index, const glm::vec4& rect, const glm::vec4& clip)> drawIcon;

    UnlockMenu() {
        for (Button& button : buyButtons) button.SetImage("ui/unlock_buy.png");
        closeButton.SetImage("ui/unlock_close.png");
    }

    // 창을 열 때 부른다 (열자마자 이전 눌림이 클릭으로 처리되지 않게). 스크롤 위치는 그대로 둔다
    void Reset() {
        for (Button& button : buyButtons) {
            button.SetEnabled(false);
            button.SetEnabled(true);
        }
        closeButton.SetEnabled(false);
        closeButton.SetEnabled(true);
        dragging = false;
        draggedFar = false;
        scroll = target = std::clamp(target, 0.0f, MaxScroll());
    }

    Result Update(float deltaTime, int width, int height, std::int64_t balance, const UnlockFlags& unlocked) {
        Result result;
        if (width <= 0 || height <= 0) return result;
        Layout(width, height, balance, unlocked);

        // 휠: 아래로 굴리거나 오른쪽으로 밀면 오른쪽 카드가 들어온다
        if (const float wheel = InputManager::GetScrollDelta(); wheel != 0.0f && !dragging)
            target = std::clamp(target - wheel * kWheelPixels, 0.0f, MaxScroll());
        UpdateDrag(deltaTime);

        for (int i = 0; i < kMenuUnlockCount; ++i) {
            if (unlocked[i]) continue;
            buyButtons[i].Update();
            // 카드 줄을 끌다가 버튼 위에서 뗀 건 클릭이 아니다
            if (buyButtons[i].IsClicked() && !draggedFar && IsMostlyVisible(i)) result.bought = i;
        }
        closeButton.Update();
        result.close = closeButton.IsClicked();

        // 끄는 동안엔 손가락을 그대로 따라가고, 놓으면 목표 위치로 부드럽게 미끄러진다
        if (dragging) scroll = target;
        else scroll += (target - scroll) * std::min(1.0f, deltaTime * kSlideSpeed);
        if (std::abs(target - scroll) < 0.05f) scroll = target;
        return result;
    }

    void Draw(UI& ui, int width, int height, std::int64_t balance, const UnlockFlags& unlocked) {
        if (width <= 0 || height <= 0) return;
        Layout(width, height, balance, unlocked);
        ui.Begin(width, height);
        ui.DrawRect(glm::vec4(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)),
                    glm::vec4(0.0f, 0.0f, 0.0f, 0.45f));
        ui.DrawImage("ui/unlock_panel.png", Rect(0.0f, 0.0f, kPanelW, kPanelH));
        DrawAmount(ui, balance, kBalanceRight, kBalanceCenterY, 0.95f, false, Ink());

        // 카드 줄은 창 안 보이는 칸(뷰포트)에서만 그린다. 반쯤 나간 카드는 잘린다
        const glm::vec4 clip = Rect(kViewLeft, kClipTop, kViewRight - kViewLeft, kClipBottom - kClipTop);
        const auto beginClip = [&] {
            glEnable(GL_SCISSOR_TEST);
            glScissor(static_cast<GLint>(std::floor(clip.x)), static_cast<GLint>(std::floor(height - clip.y - clip.w)),
                      static_cast<GLsizei>(std::ceil(clip.z)), static_cast<GLsizei>(std::ceil(clip.w)));
        };
        beginClip();
        for (int i = 0; i < kMenuUnlockCount; ++i) ui.DrawImage(kMenuUnlocks[i].cardImage, Rect(CardX(i), kCardTop, kCardW, kCardH));
        glDisable(GL_SCISSOR_TEST);
        ui.End();

        // 배지 위 실제 모델 (3D라 UI를 잠깐 끊고 그린다)
        if (drawIcon) {
            for (int i = 0; i < kMenuUnlockCount; ++i) {
                const float x = CardX(i);
                if (x + kCardW < kViewLeft || x > kViewRight) continue;
                drawIcon(i, Rect(x + kIconCenterX - kIconSize * 0.5f, kCardTop + kIconCenterY - kIconSize * 0.5f,
                                 kIconSize, kIconSize), clip);
            }
        }

        ui.Begin(width, height);
        beginClip();
        for (int i = 0; i < kMenuUnlockCount; ++i) {
            const float x = CardX(i);
            const bool affordable = balance >= kMenuUnlocks[i].price;
            const glm::vec4 priceColor = unlocked[i] ? DoneInk() : affordable ? Ink() : ShortInk();
            DrawAmount(ui, kMenuUnlocks[i].price, x + kCardW * 0.5f, kCardTop + kCardH * kPriceCenterY, 0.9f, true, priceColor);
            if (!unlocked[i]) {
                buyButtons[i].Draw(ui);
            } else {
                ui.DrawImage("ui/unlock_done.png", Rect(x + kButtonInset, kButtonY, kButtonW, kButtonH));
            }
        }
        glDisable(GL_SCISSOR_TEST);

        // 아래 스크롤 막대: 지금 보이는 부분이 전체 중 어디인지
        const float trackW = kViewRight - kViewLeft - 2.0f * kTrackInset;
        const float viewRatio = (kViewRight - kViewLeft) / ContentWidth();
        const float thumbW = trackW * viewRatio;
        const float thumbX = kViewLeft + kTrackInset + (trackW - thumbW) * (MaxScroll() > 0.0f ? scroll / MaxScroll() : 0.0f);
        ui.DrawRect(Rect(kViewLeft + kTrackInset, kTrackY, trackW, kTrackH), glm::vec4(0.20f, 0.09f, 0.02f, 0.75f));
        ui.DrawRect(Rect(std::clamp(thumbX, kViewLeft + kTrackInset, kViewRight - kTrackInset - thumbW), kTrackY, thumbW, kTrackH),
                    glm::vec4(1.0f, 0.78f, 0.25f, 1.0f));

        closeButton.Draw(ui);
        ui.End();
    }

    // 캡처 모드에서 스크롤 위치를 정할 때 (0 = 맨 왼쪽, 1 = 맨 오른쪽). instant면 미끄러지지 않고 바로 간다
    void ScrollTo(float ratio, bool instant) {
        target = std::clamp(ratio, 0.0f, 1.0f) * MaxScroll();
        if (instant) scroll = target;
    }

private:
    // 창 안 배치 (창 왼쪽 위 기준, 1280x720 화면 기준 픽셀). 그림은 tools/make_unlock_ui.py와 맞춘다
    static constexpr float kPanelW = 900.0f, kPanelH = 580.0f;
    static constexpr float kViewLeft = 40.0f, kViewRight = 860.0f;   // 카드 줄이 보이는 칸 (3장 + 다음 카드 끝자락)
    static constexpr float kClipTop = 96.0f, kClipBottom = 472.0f;
    static constexpr float kContentPad = 10.0f;                       // 줄 양 끝 여백
    static constexpr float kCardW = 240.0f, kCardH = 290.0f, kCardTop = 108.0f, kCardGap = 30.0f;
    static constexpr float kPriceCenterY = 505.0f / 580.0f;           // 카드 안 가격 칸 가운데 (카드 높이 비율)
    static constexpr float kIconCenterX = 120.0f, kIconCenterY = 107.0f; // 카드 안 동그란 배지 가운데
    static constexpr float kIconSize = 132.0f;                           // 배지(지름 168) 안에 모델을 채울 칸
    static constexpr float kButtonY = 406.0f, kButtonInset = 20.0f, kButtonW = 200.0f, kButtonH = 62.0f;
    static constexpr float kTrackY = 484.0f, kTrackH = 8.0f, kTrackInset = 20.0f;
    static constexpr float kCloseX = 370.0f, kCloseY = 504.0f, kCloseW = 160.0f, kCloseH = 44.0f;
    static constexpr float kBalanceRight = 856.0f, kBalanceCenterY = 47.0f;
    static constexpr float kSlideSpeed = 14.0f;   // 클수록 빨리 멈춘다
    static constexpr float kWheelPixels = 90.0f;  // 휠 한 칸에 움직이는 거리
    static constexpr float kClickSlop = 8.0f;     // 이보다 많이 끌면 버튼 클릭으로 치지 않는다
    static constexpr float kFlingTime = 0.12f;    // 놓을 때 속도 × 이 시간만큼 더 미끄러진다
    static constexpr float kEdgeResist = 0.35f;   // 끝을 넘어 끌 때 따라가는 비율

    static glm::vec4 Ink() { return { 0.29f, 0.13f, 0.04f, 1.0f }; }
    static glm::vec4 ShortInk() { return { 0.78f, 0.20f, 0.14f, 1.0f }; } // 돈이 모자란 메뉴의 가격
    static glm::vec4 DoneInk() { return { 0.22f, 0.50f, 0.20f, 1.0f }; }

    static float ContentWidth() { return 2.0f * kContentPad + kMenuUnlockCount * kCardW + (kMenuUnlockCount - 1) * kCardGap; }
    static float MaxScroll() { return std::max(0.0f, ContentWidth() - (kViewRight - kViewLeft)); }
    float CardX(int index) const { return kViewLeft + kContentPad + index * (kCardW + kCardGap) - scroll; }

    // 버튼이 거의 다 보일 때만 누를 수 있다 (가장자리에 잘린 버튼은 실수로 누르기 쉽다)
    bool IsMostlyVisible(int index) const {
        const float center = CardX(index) + kCardW * 0.5f;
        return center >= kViewLeft && center <= kViewRight;
    }

    void UpdateDrag(float deltaTime) {
        const glm::vec2 mouse = InputManager::GetMousePosition();
        const glm::vec4 view = Rect(kViewLeft, kClipTop, kViewRight - kViewLeft, kClipBottom - kClipTop);
        const bool inView = mouse.x >= view.x && mouse.x <= view.x + view.z && mouse.y >= view.y && mouse.y <= view.y + view.w;
        if (!dragging && inView && InputManager::GetMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
            dragging = true;
            draggedFar = false;
            dragStartX = lastDragX = mouse.x;
            dragStartScroll = scroll;
            velocity = 0.0f;
            return;
        }
        if (!dragging) {
            draggedFar = false;
            return;
        }
        // 화면 픽셀 → 창 기준 픽셀
        const float moved = (mouse.x - dragStartX) / scale;
        if (std::abs(moved) > kClickSlop) draggedFar = true;
        if (deltaTime > 0.0f) velocity = velocity * 0.6f + (-(mouse.x - lastDragX) / scale / deltaTime) * 0.4f;
        lastDragX = mouse.x;

        float wanted = dragStartScroll - moved;
        if (wanted < 0.0f) wanted *= kEdgeResist; // 끝에서는 덜 따라와서 더 없다는 느낌을 준다
        else if (wanted > MaxScroll()) wanted = MaxScroll() + (wanted - MaxScroll()) * kEdgeResist;
        target = wanted;

        if (!InputManager::GetMouseButton(GLFW_MOUSE_BUTTON_LEFT)) { // 놓았다: 던진 속도만큼 더 가서 멈춘다
            dragging = false;
            scroll = target;
            target = std::clamp(target + velocity * kFlingTime, 0.0f, MaxScroll());
        }
    }

    glm::vec4 Rect(float x, float y, float w, float h) const {
        return glm::vec4(origin.x + x * scale, origin.y + y * scale, w * scale, h * scale);
    }

    void Layout(int width, int height, std::int64_t balance, const UnlockFlags& unlocked) {
        scale = std::min(width / 1280.0f, height / 720.0f);
        origin = glm::vec2((width - kPanelW * scale) * 0.5f, (height - kPanelH * scale) * 0.5f);
        for (int i = 0; i < kMenuUnlockCount; ++i) {
            buyButtons[i].SetRect(Rect(CardX(i) + kButtonInset, kButtonY, kButtonW, kButtonH));
            const bool enable = !unlocked[i] && balance >= kMenuUnlocks[i].price;
            if (buyButtons[i].IsEnabled() != enable) buyButtons[i].SetEnabled(enable);
        }
        closeButton.SetRect(Rect(kCloseX, kCloseY, kCloseW, kCloseH));
    }

    // "$1,234"를 숫자 글꼴로 쓴다. centered면 x가 가운데, 아니면 x가 오른쪽 끝 (창 기준 좌표)
    void DrawAmount(UI& ui, std::int64_t amount, float x, float centerY, float textScale, bool centered,
                    const glm::vec4& color) const {
        const std::string text = Wallet::FormatAmount(amount);
        const float glyphScale = textScale * scale;
        const float textWidth = static_cast<float>(text.size()) * 21.0f * glyphScale;
        const float left = origin.x + x * scale - (centered ? textWidth * 0.5f : textWidth);
        ui.DrawHudText(text, left, origin.y + centerY * scale - 14.0f * glyphScale, glyphScale, color);
    }

    std::array<Button, kMenuUnlockCount> buyButtons;
    Button closeButton;
    float scroll = 0.0f;  // 지금 보이는 위치 (창 기준 픽셀, 0이면 맨 왼쪽)
    float target = 0.0f;  // 미끄러져 갈 위치
    bool dragging = false;
    bool draggedFar = false;
    float dragStartX = 0.0f, lastDragX = 0.0f, dragStartScroll = 0.0f;
    float velocity = 0.0f; // 끄는 속도 (창 기준 픽셀/초, + 이면 오른쪽 카드 쪽)
    float scale = 1.0f;
    glm::vec2 origin{ 0.0f };
};
