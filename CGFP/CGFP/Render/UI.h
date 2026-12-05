#pragma once
#include "Core/GL.h"

#include <string>
#include <string_view>

class Texture;

// 화면 UI(주문서, 돈, 시간)와 월드 UI(손님 머리 위 말풍선 빌보드)
// 단위 사각형 하나를 "ui" 셰이더로 위치·크기만 바꿔 가며 그린다.
class UI {
public:
    UI() = default;
    ~UI();
    UI(const UI&) = delete;
    UI& operator=(const UI&) = delete;

    void Init();    // GL 컨텍스트가 있을 때 호출
    void Release(); // GL 컨텍스트가 살아 있을 때 호출

    // Begin과 End 사이에서 Draw* 호출. 깊이 테스트를 끄고 알파 블렌딩을 켠다.
    void Begin(int screenWidth, int screenHeight);
    void End();

    // rect = x, y, w, h (픽셀, 왼쪽 위 기준)
    void DrawImage(const std::string& path, const glm::vec4& rect, const glm::vec4& color = glm::vec4(1.0f));
    // uvRect = u, v, width, height (0~1, 왼쪽 아래 기준)
    void DrawImageRegion(const std::string& path, const glm::vec4& rect, const glm::vec4& uvRect,
                         const glm::vec4& color = glm::vec4(1.0f));
    // 그림의 아래쪽 bottomRatio(0~1)만큼만 rect의 아래쪽에 그린다 (물이 빠지듯 줄어드는 게이지)
    void DrawImageBottom(const std::string& path, const glm::vec4& rect, float bottomRatio, const glm::vec4& color);
    void DrawHudText(std::string_view text, float x, float y, float scale, const glm::vec4& color);
    void DrawRect(const glm::vec4& rect, const glm::vec4& color);
    // 코드에서 만든 텍스처(글자 등)를 그린다. leftRatio(0~1)만큼 왼쪽부터만 보인다 (글자가 한 자씩 나오는 효과)
    // rect는 텍스처 전체가 놓일 자리. 그중 가로 u0~u1 부분만 그 자리에 그린다 (대사 한 글자씩)
    void DrawTextureRegion(const Texture& texture, const glm::vec4& rect, const glm::vec4& color, float u0, float u1);
    void DrawTexture(const Texture& texture, const glm::vec4& rect, const glm::vec4& color = glm::vec4(1.0f),
                     float leftRatio = 1.0f);
    // 비율을 유지한 채 화면을 꽉 채운다. 넘치는 부분은 잘린다.
    void DrawImageCover(const std::string& path);

    void DrawScreenUI() {}
    void DrawWorldUI() {}

private:
    void DrawQuad(const glm::vec4& rect, const glm::vec4& uvRect, const glm::vec4& color, bool useTexture);

    GLuint vao = 0;
    GLuint vbo = 0;
    int width = 0;
    int height = 0;
};
