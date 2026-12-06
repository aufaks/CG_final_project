#pragma once
#include "Core/GL.h"
#include "Cooking/IngredientTypes.h"
#include "Render/Model.h"
#include "Render/ShaderManager.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

// 게임에 있는 모델로 만든 메뉴 아이콘 (주문표의 콜라·튀김, 해금 창 카드).
// 손에 들었을 때와 같은 조합으로 모델을 겹쳐서, 화면의 작은 칸에 직교 카메라로 비스듬히 내려다본 모습을 그린다.
// 모델은 처음 그릴 때 한 번 읽어 두고, GL 컨텍스트가 살아 있을 때 Release로 지운다.
enum class MenuIcon { Cola, Fries, CoralFries, PrettyMaker };

class MenuIconView {
public:
    // "map" 셰이더를 아이콘용 조명으로 맞춘다. 깊이·잘라내기를 켠다 (End로 끈다)
    static void Begin(ShaderManager& shaders) {
        shaders.Use("map");
        shaders.SetVec3("uLightDirection", glm::normalize(glm::vec3(-0.4f, -1.0f, -0.7f)));
        shaders.SetBool("uReferenceLighting", true);
        shaders.SetFloat("uOutdoorNightBlend", 0.0f);
        shaders.SetBool("uUnlit", false);
        shaders.SetFloat("uFillTop", 1.0f);
        shaders.SetBool("uUsePrettyBurgerTint", false);
        shaders.SetInt("uTexture", 0);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_SCISSOR_TEST);
    }
    static void End(int screenWidth, int screenHeight) {
        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, screenWidth, screenHeight);
    }

    // rect: 아이콘을 채울 화면 칸 (왼쪽 위 기준 픽셀). clip: 이 밖으로 나간 부분은 그리지 않는다
    void Draw(ShaderManager& shaders, MenuIcon icon, const glm::vec4& rect, const glm::vec4& clip, int screenHeight,
              float pitchDegrees = 20.0f, float yawDegrees = -30.0f) {
        const std::vector<Part> parts = Parts(icon);
        if (parts.empty() || rect.z <= 1.0f || rect.w <= 1.0f) return;

        // 잘라낼 칸 = 아이콘 칸 ∩ clip (GL은 아래가 0)
        const float left = std::max(rect.x, clip.x), right = std::min(rect.x + rect.z, clip.x + clip.z);
        const float top = std::max(rect.y, clip.y), bottom = std::min(rect.y + rect.w, clip.y + clip.w);
        if (right <= left || bottom <= top) return;
        glViewport(static_cast<GLint>(std::round(rect.x)), static_cast<GLint>(std::round(screenHeight - rect.y - rect.w)),
                   static_cast<GLsizei>(std::round(rect.z)), static_cast<GLsizei>(std::round(rect.w)));
        glScissor(static_cast<GLint>(std::floor(left)), static_cast<GLint>(std::floor(screenHeight - bottom)),
                  static_cast<GLsizei>(std::ceil(right - left)), static_cast<GLsizei>(std::ceil(bottom - top)));
        glClear(GL_DEPTH_BUFFER_BIT);

        // 모델 전체 바운드의 가운데를 원점으로, yaw만큼 돌려 놓는다
        glm::vec3 lo(std::numeric_limits<float>::max()), hi(-std::numeric_limits<float>::max());
        ForEachCorner(parts, glm::mat4(1.0f), [&](const glm::vec3& p) { lo = glm::min(lo, p); hi = glm::max(hi, p); });
        const glm::mat4 base = glm::rotate(glm::mat4(1.0f), glm::radians(yawDegrees), glm::vec3(0, 1, 0)) *
                               glm::translate(glm::mat4(1.0f), -(lo + hi) * 0.5f);
        const float radius = glm::length(hi - lo) * 0.5f + 0.001f;
        const float pitch = glm::radians(pitchDegrees);
        const glm::vec3 eye = glm::vec3(0.0f, std::sin(pitch), std::cos(pitch)) * (radius * 3.0f);
        const glm::mat4 view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0, 1, 0));

        // 카메라에서 본 모서리 범위로 직교 투영 크기를 정한다 (칸 비율에 맞춰 남는 쪽을 넓힌다)
        glm::vec2 viewLo(std::numeric_limits<float>::max()), viewHi(-std::numeric_limits<float>::max());
        ForEachCorner(parts, view * base, [&](const glm::vec3& p) {
            viewLo = glm::min(viewLo, glm::vec2(p));
            viewHi = glm::max(viewHi, glm::vec2(p));
        });
        const glm::vec2 center = (viewLo + viewHi) * 0.5f;
        float halfW = (viewHi.x - viewLo.x) * 0.5f * kMargin, halfH = (viewHi.y - viewLo.y) * 0.5f * kMargin;
        const float aspect = rect.z / rect.w;
        if (halfW / halfH > aspect) halfH = halfW / aspect;
        else halfW = halfH * aspect;
        shaders.SetMat4("uProjection", glm::ortho(center.x - halfW, center.x + halfW, center.y - halfH, center.y + halfH,
                                                  0.01f, radius * 6.0f));
        shaders.SetMat4("uView", view);
        for (const Part& part : parts) {
            if (part.tinted) {
                shaders.SetBool("uUsePrettyBurgerTint", true);
                shaders.SetVec3("uPrettyBurgerTint", part.tint);
            }
            part.model->Draw(shaders, base * part.local, eye);
            if (part.tinted) shaders.SetBool("uUsePrettyBurgerTint", false);
        }
    }

    void Release() { models.clear(); }

private:
    static constexpr float kMargin = 1.08f; // 칸 가장자리에 붙지 않게 남기는 여백

    struct Part {
        const Model* model = nullptr;
        glm::mat4 local{ 1.0f };
        bool tinted = false;
        glm::vec3 tint{ 1.0f };
    };

    // 손에 든 모습과 같은 조합 (CupPickup::DrawModel, FryBag::DrawModel, CoralBatch::Draw)
    std::vector<Part> Parts(MenuIcon icon) {
        std::vector<Part> parts;
        const auto add = [&](const char* path, const glm::mat4& local = glm::mat4(1.0f)) -> Part* {
            const Model* model = Get(path);
            if (!model) return nullptr;
            parts.push_back({ model, local });
            return &parts.back();
        };
        const glm::mat4 fill = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.045f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.76f));
        switch (icon) {
        case MenuIcon::Cola: {
            const Model* cup = Get("obj/props/coke/coke-cup.obj");
            if (!cup) break;
            const float rim = cup->GetBoundsMax().y;
            add("obj/props/coke/coke-cup.obj");
            add("obj/props/coke/cola-surface.obj");
            add("obj/props/coke/cup-lid.obj", glm::translate(glm::mat4(1.0f), glm::vec3(0, rim, 0)));
            add("obj/props/coke/cup-straw.obj", glm::translate(glm::mat4(1.0f), glm::vec3(0, rim - 0.075f, 0)));
            break;
        }
        case MenuIcon::Fries:
            add("obj/props/coral-fryer/fry-bag.obj");
            if (Part* fries = add("obj/props/coral-fryer/fries.obj", fill)) {
                fries->tinted = true;
                fries->tint = kCookedPotatoTint;
            }
            break;
        case MenuIcon::CoralFries:
            add("obj/props/coral-fryer/coral-bag.obj");
            if (Part* coral = add("obj/props/coral-fryer/coral.obj", fill)) {
                coral->tinted = true;
                coral->tint = kCookedCoralTint;
            }
            break;
        case MenuIcon::PrettyMaker:
            add("obj/props/pretty-burger-maker/pretty-burger-maker.obj");
            break;
        }
        return parts;
    }

    template <typename Visit>
    static void ForEachCorner(const std::vector<Part>& parts, const glm::mat4& transform, Visit&& visit) {
        for (const Part& part : parts) {
            const glm::vec3 a = part.model->GetBoundsMin(), b = part.model->GetBoundsMax();
            for (int i = 0; i < 8; ++i) {
                const glm::vec3 corner(i & 1 ? b.x : a.x, i & 2 ? b.y : a.y, i & 4 ? b.z : a.z);
                visit(glm::vec3(transform * part.local * glm::vec4(corner, 1.0f)));
            }
        }
    }

    const Model* Get(const std::string& path) {
        auto it = models.find(path);
        if (it == models.end()) {
            auto model = std::make_unique<Model>();
            if (!model->LoadObj(path)) model.reset(); // 못 읽으면 nullptr를 기억해 매번 다시 읽지 않는다
            it = models.emplace(path, std::move(model)).first;
        }
        return it->second.get();
    }

    std::map<std::string, std::unique_ptr<Model>> models;
};
