#pragma once
#include "Core/GL.h"
#include "Cooking/IngredientTypes.h"
#include "Cooking/PattyLook.h"
#include "Render/Model.h"
#include "Render/ShaderManager.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>

// 주문한 버거를 실제 게임 재료 모델로 쌓아 그린다 (화면의 주문표, 손님 머리 위 표시).
// 층 높이 규칙은 접시에 쌓을 때(PlatePickup::AddLayer)와 같고, spread만큼 층 사이를 벌려 펼쳐 보일 수 있다.
// 재료 모델은 처음 그릴 때 한 번 읽어 두고, GL 컨텍스트가 살아 있을 때 Release로 지운다.
class OrderBurgerView {
public:
    struct Layer {
        const Model* model = nullptr;
        glm::mat4 local{ 1.0f }; // 버거 바닥 가운데 기준
    };
    struct Stack {
        std::vector<Layer> layers;
        float height = 0.0f; // 바닥 → 맨 위 (모델 단위)
        float radius = 0.0f; // 가장 넓은 재료의 반지름
    };

    Stack Build(const std::vector<IngredientType>& ingredients, float spread = 0.0f) {
        Stack stack;
        float stackTop = 0.0f;
        for (size_t i = 0; i < ingredients.size(); ++i) {
            const IngredientType type = ingredients[i];
            const Model* model = GetModel(type);
            if (!model) continue;
            const glm::vec3 min = model->GetBoundsMin();
            const glm::vec3 max = model->GetBoundsMax();
            float heightScale = 1.0f;
            float heightContribution = 1.0f;
            switch (type) {
            case IngredientType::Top_Bun: heightScale = 0.65f; break;
            case IngredientType::Lettuce: heightScale = 0.75f; heightContribution = 0.8f; break;
            case IngredientType::Cheese:
            case IngredientType::Pickle:
            case IngredientType::Tomato:
            case IngredientType::Onion: heightContribution = 0.8f; break;
            default: break;
            }
            constexpr float gap = 0.0005f;
            const float y = stackTop + gap - min.y * heightScale;
            const glm::vec3 center((min.x + max.x) * 0.5f, 0.0f, (min.z + max.z) * 0.5f);
            Layer layer;
            layer.model = model;
            layer.local = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, y, 0.0f)) *
                          glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, heightScale, 1.0f)) *
                          glm::translate(glm::mat4(1.0f), -center);
            stack.layers.push_back(layer);
            stack.height = std::max(stack.height, y + max.y * heightScale);
            stack.radius = std::max({ stack.radius, (max.x - min.x) * 0.5f, (max.z - min.z) * 0.5f });
            stackTop += gap + (max.y - min.y) * heightScale * heightContribution;
            if (i + 1 < ingredients.size()) stackTop += spread;
        }
        return stack;
    }

    // base = 버거 바닥 가운데가 놓일 행렬. "map" 셰이더가 Use된 상태에서 부른다
    void Draw(ShaderManager& shaders, const Stack& stack, const glm::mat4& base, const glm::vec3& cameraPosition) const {
        for (const Layer& layer : stack.layers) layer.model->Draw(shaders, base * layer.local, cameraPosition);
    }

    // 위에서 pitch(도)만큼 내려다볼 때 화면에 보이는 높이 (모델 단위)
    static float ProjectedHeight(const Stack& stack, float pitchDegrees) {
        const float pitch = glm::radians(pitchDegrees);
        return stack.height * std::cos(pitch) + 2.0f * stack.radius * std::sin(pitch);
    }

    // 주문표의 소스 줄에 그리는 소스통 (케첩·머스타드). 없거나 못 읽으면 nullptr
    const Model* GetBottle(IngredientType type) {
        if (type != IngredientType::Ketchup && type != IngredientType::Mustard) return nullptr;
        const size_t index = type == IngredientType::Ketchup ? 0 : 1;
        if (bottleFailed[index]) return nullptr;
        if (!bottles[index]) {
            auto model = std::make_unique<Model>();
            const char* path = index == 0 ? "obj/imported/burger-ingredients/KetchupBottle.obj"
                                          : "obj/imported/burger-ingredients/MustardBottle.obj";
            if (!model->LoadObj(path)) {
                bottleFailed[index] = true;
                return nullptr;
            }
            bottles[index] = std::move(model);
        }
        return bottles[index].get();
    }

    void Release() {
        for (auto& model : models) model.reset();
        failed.fill(false);
        for (auto& model : bottles) model.reset();
        bottleFailed.fill(false);
    }

private:
    static constexpr size_t kTypeCount = static_cast<size_t>(IngredientType::Potato) + 1;

    const Model* GetModel(IngredientType type) {
        const size_t index = static_cast<size_t>(type);
        if (index >= kTypeCount || failed[index]) return nullptr;
        if (!models[index]) {
            auto model = std::make_unique<Model>();
            if (!model->LoadObj(ModelPath(type))) {
                failed[index] = true;
                return nullptr;
            }
            // 주문 버거의 패티는 다 구운 모습으로 보여 준다
            if (type == IngredientType::Patty) ApplyPattyLook(*model, CookState::Cooked);
            models[index] = std::move(model);
        }
        return models[index].get();
    }

    static std::string ModelPath(IngredientType type) {
        static const char* kFiles[] = {
            "BottomBun.obj", "Patty.obj", "Lettuce.obj", "Cheese.obj", "Pickle.obj",
            "Tomato.obj", "Onion.obj", "KetchupPoured.obj", "MustardPoured.obj", "TopBun.obj"
        };
        if (type == IngredientType::Coral) return "obj/props/coral-fryer/coral.obj";
        if (type == IngredientType::Potato) return "obj/props/coral-fryer/fries.obj";
        return std::string("obj/imported/burger-ingredients/") + kFiles[static_cast<int>(type)];
    }

    std::array<std::unique_ptr<Model>, kTypeCount> models;
    std::array<bool, kTypeCount> failed{};
    std::array<std::unique_ptr<Model>, 2> bottles; // 케첩, 머스타드
    std::array<bool, 2> bottleFailed{};
};
