#include "Render/UI.h"

#include "Render/ResourceManager.h"

UI::~UI() {
    Release();
}

void UI::Init() {
    if (vao) return;
    const float quad[] = {
        0.0f, 0.0f,  1.0f, 0.0f,  1.0f, 1.0f,
        0.0f, 0.0f,  1.0f, 1.0f,  0.0f, 1.0f,
    };
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(0);
}

void UI::Release() {
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    vbo = 0;
    vao = 0;
}

void UI::Begin(int screenWidth, int screenHeight) {
    width = screenWidth;
    height = screenHeight;

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    ShaderManager& shaders = ResourceManager::Get().Shaders();
    shaders.Use("ui");
    shaders.SetMat4("uProjection", glm::ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f));
    shaders.SetInt("uTexture", 0);
    glBindVertexArray(vao);
}

void UI::End() {
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void UI::DrawImage(const std::string& path, const glm::vec4& rect, const glm::vec4& color) {
    DrawImageRegion(path, rect, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f), color);
}

void UI::DrawImageRegion(const std::string& path, const glm::vec4& rect, const glm::vec4& uvRect,
                         const glm::vec4& color) {
    Texture* texture = ResourceManager::Get().GetTexture(path);
    if (texture) texture->Bind(0);
    DrawQuad(rect, uvRect, color, texture != nullptr);
}

void UI::DrawImageBottom(const std::string& path, const glm::vec4& rect, float bottomRatio, const glm::vec4& color) {
    bottomRatio = glm::clamp(bottomRatio, 0.0f, 1.0f);
    if (bottomRatio <= 0.0f) return;
    Texture* texture = ResourceManager::Get().GetTexture(path);
    if (texture) texture->Bind(0);
    // 텍스처는 세로로 뒤집어 올려서 v = 0이 그림 아래쪽이다
    const glm::vec4 part(rect.x, rect.y + rect.w * (1.0f - bottomRatio), rect.z, rect.w * bottomRatio);
    DrawQuad(part, glm::vec4(0.0f, 0.0f, 1.0f, bottomRatio), color, texture != nullptr);
}

void UI::DrawHudText(std::string_view text, float x, float y, float scale, const glm::vec4& color) {
    constexpr std::string_view glyphs = "0123456789,$AMP:Day";
    constexpr float atlasCell = 1.0f / static_cast<float>(glyphs.size());
    const float width = 21.0f * scale;
    const float height = 28.0f * scale;
    for (char glyph : text) {
        const auto cell = glyphs.find(glyph);
        if (cell != std::string_view::npos) {
            DrawImageRegion("ui/money_digits.png", glm::vec4(x, y, width, height),
                glm::vec4(static_cast<float>(cell) * atlasCell, 0.0f, atlasCell, 1.0f), color);
        }
        x += width * (glyph == ' ' ? 0.45f : 1.0f);
    }
}

void UI::DrawRect(const glm::vec4& rect, const glm::vec4& color) {
    DrawQuad(rect, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f), color, false);
}

void UI::DrawTexture(const Texture& texture, const glm::vec4& rect, const glm::vec4& color, float leftRatio) {
    leftRatio = glm::clamp(leftRatio, 0.0f, 1.0f);
    if (!texture.IsLoaded() || leftRatio <= 0.0f) return;
    texture.Bind(0);
    DrawQuad(glm::vec4(rect.x, rect.y, rect.z * leftRatio, rect.w), glm::vec4(0.0f, 0.0f, leftRatio, 1.0f), color, true);
}

void UI::DrawTextureRegion(const Texture& texture, const glm::vec4& rect, const glm::vec4& color, float u0, float u1) {
    u0 = glm::clamp(u0, 0.0f, 1.0f);
    u1 = glm::clamp(u1, 0.0f, 1.0f);
    if (!texture.IsLoaded() || u1 <= u0) return;
    texture.Bind(0);
    DrawQuad(glm::vec4(rect.x + rect.z * u0, rect.y, rect.z * (u1 - u0), rect.w), glm::vec4(u0, 0.0f, u1 - u0, 1.0f),
             color, true);
}

void UI::DrawImageCover(const std::string& path) {
    const glm::vec4 screen(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    Texture* texture = ResourceManager::Get().GetTexture(path);
    if (!texture || width <= 0 || height <= 0) {
        DrawQuad(screen, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f), glm::vec4(0.0f, 0.0f, 0.0f, 1.0f), false);
        return;
    }

    // 화면보다 넓은 쪽을 잘라 내도록 UV 범위를 줄인다
    const float imageAspect = static_cast<float>(texture->GetWidth()) / static_cast<float>(texture->GetHeight());
    const float screenAspect = static_cast<float>(width) / static_cast<float>(height);
    glm::vec4 uv(0.0f, 0.0f, 1.0f, 1.0f);
    if (imageAspect > screenAspect) {
        uv.z = screenAspect / imageAspect;
        uv.x = (1.0f - uv.z) * 0.5f;
    } else {
        uv.w = imageAspect / screenAspect;
        uv.y = (1.0f - uv.w) * 0.5f;
    }

    texture->Bind(0);
    DrawQuad(screen, uv, glm::vec4(1.0f), true);
}

void UI::DrawQuad(const glm::vec4& rect, const glm::vec4& uvRect, const glm::vec4& color, bool useTexture) {
    ShaderManager& shaders = ResourceManager::Get().Shaders();
    shaders.SetVec4("uRect", rect);
    shaders.SetVec4("uUVRect", uvRect);
    shaders.SetVec4("uColor", color);
    shaders.SetBool("uUseTexture", useTexture);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}
