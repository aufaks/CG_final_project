#pragma once
#include "Cooking/Ingredient.h"
#include "Cooking/IngredientBox.h"
#include "Cooking/CoralFryer.h"
#include "Object/PickupObject.h"
#include <algorithm>
#include <functional>

// 창고 상자에서 꺼낸 재료 묶음. 같은 재료 모델을 격자로 쌓아 그린다.
// 좌클릭으로 통째로 들고, 바닥에 놓인 묶음은 우클릭으로 하나씩 꺼낸다.
class IngredientBundle : public PickupObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    static constexpr int kCapacity = 10;

    IngredientBundle(IngredientType type, std::unique_ptr<Model> model, std::function<void(IngredientType)> takeOne)
        : PickupObject(std::move(model), glm::mat4(1.0f)), type(type), takeOne(std::move(takeOne)) {
        if (type == IngredientType::Patty) ApplyPattyLook(GetModel(), CookState::Raw); // 핏빛 생고기
        ChooseLayout();
        RefreshBounds();
    }

    IngredientType GetType() const { return type; }
    int GetCount() const { return count; }

    bool CanSecondaryInteract(const Player& player) const override { return !player.heldObject && count > 0; }
    void OnSecondaryInteract(Player& player) override {
        if (CanSecondaryInteract(player)) TakeOne();
    }
    // 하나를 꺼내 씬에 넘긴다 (빈손이면 손에, 빈 뒤집개를 들고 있으면 뒤집개 위에 놓인다)
    bool TakeOne() {
        if (count <= 0 || !takeOne) return false;
        takeOne(type);
        if (--count <= 0) Destroy();
        else RefreshBounds();
        return true;
    }

    // 같은 종류의 낱개 재료를 들고 클릭하면 다시 넣는다 (최대 10개). 익히거나 탄 재료는 받지 않는다.
    bool CanReceiveItem(const PickupObject& item) const override {
        if (count >= kCapacity) return false;
        if (type == IngredientType::Coral || type == IngredientType::Potato) {
            const auto* fry = dynamic_cast<const CoralPickup*>(&item);
            return fry && fry->GetType() == type;
        }
        if (const auto* bun = dynamic_cast<const PlatePickup*>(&item))
            return type == IngredientType::Bottom_Bun && bun->IsBareBun() && !bun->GetSupport();
        const auto* ingredient = dynamic_cast<const IngredientPickup*>(&item);
        return ingredient && ingredient->GetType() == type && !ingredient->IsOnGrill() &&
               ingredient->GetCookState().value_or(CookState::Raw) == CookState::Raw;
    }
    bool ReceiveItem(Player& player, PickupObject& item) override {
        if (!CanReceiveItem(item)) return false;
        if (player.heldObject == &item) player.heldObject = nullptr;
        item.Destroy();
        ++count;
        RefreshBounds();
        SoundManager::PlaySFX("drop", 0.6f, 0.06f);
        return true;
    }

    void DrawModel(ShaderManager& shaders, const glm::mat4& transform,
                   const glm::vec3& camera, float opacity = 1.0f) const override {
        for (int i = 0; i < count; ++i) GetModel().Draw(shaders, transform * Slot(i), camera, opacity);
    }
    // 외곽선용: 쌓인 재료 전체의 형상만 그린다.
    void DrawGeometry(ShaderManager& shaders, const glm::mat4& transform) const {
        for (int i = 0; i < count; ++i) {
            shaders.SetMat4("uModel", transform * Slot(i));
            GetModel().DrawGeometry();
        }
    }

    // 낱개 재료(IngredientPickup::UpdateHeld)와 같은 방식으로 든다: 카메라를 따라 움직이고,
    // 화면 오른쪽 아래에서 윗면이 보이게 기울인다. 묶음은 커서 손에서는 작게 보이고, 놓으면 원래 크기로 돌아온다.
    void UpdateHeld(const Player& player) override {
        const glm::vec3 forward = player.camera.GetForward();
        const glm::vec3 right = player.camera.GetRight();
        const glm::vec3 up = glm::normalize(glm::cross(right, forward));
        glm::mat4 matrix(1.0f);
        matrix[0] = glm::vec4(right, 0.0f);
        matrix[1] = glm::vec4(up, 0.0f);
        matrix[2] = glm::vec4(-forward, 0.0f);
        matrix[3] = glm::vec4(player.camera.position + forward * 0.65f + right * 0.3f - up * 0.2f, 1.0f);
        matrix = glm::rotate(matrix, glm::radians(40.0f), glm::vec3(1, 0, 0));
        matrix = glm::rotate(matrix, glm::radians(-15.0f), glm::vec3(0, 1, 0));
        // 가장 긴 변이 약 0.22가 되게 줄인다 (낱개 재료를 든 크기와 비슷하게).
        const glm::vec3 min = LocalBoundsMin(), max = LocalBoundsMax();
        const glm::vec3 size = max - min;
        const float longest = std::max({size.x, size.y, size.z});
        matrix = glm::scale(matrix, glm::vec3(longest > 0.0f ? std::min(1.0f, 0.22f / longest) : 1.0f));
        SetHeldMatrix(glm::translate(matrix, -(min + max) * 0.5f));
    }

protected:
    glm::vec3 LocalBoundsMin() const override {
        const glm::vec3 min = GetModel().GetBoundsMin();
        return glm::vec3(min.x - offset.x, min.y, min.z - offset.y);
    }
    glm::vec3 LocalBoundsMax() const override {
        const glm::vec3 max = GetModel().GetBoundsMax();
        const int layers = (std::max(count, 1) + columns - 1) / columns;
        return glm::vec3(max.x + offset.x, max.y + layerHeight * (layers - 1), max.z + offset.y);
    }

private:
    // 높이가 너무 높아지지 않게 한 층에 놓을 개수(1, 2, 4, 10개)를 고른다.
    void ChooseLayout() {
        const glm::vec3 size = GetModel().GetBoundsMax() - GetModel().GetBoundsMin();
        // 층 사이와 옆 칸 사이를 띄워 한 장씩 구분되어 보이게 한다.
        constexpr float layerGap = 0.012f;
        constexpr float sideGap = 0.02f;
        layerHeight = size.y + layerGap;
        constexpr float maxHeight = 0.38f;
        for (int candidate : {1, 2, 4, 10}) {
            columns = candidate;
            const int layers = (kCapacity + columns - 1) / columns;
            if (layerHeight * (layers - 1) + size.y <= maxHeight) break;
        }
        const int perRow = columns == 10 ? 5 : (columns == 1 ? 1 : 2);
        const int rows = (columns + perRow - 1) / perRow;
        cell = glm::vec2(size.x, size.z) + glm::vec2(sideGap);
        offset = glm::vec2(cell.x * (perRow - 1), cell.y * (rows - 1)) * 0.5f;
        this->perRow = perRow;
    }
    // i번째 재료의 위치: 아래층부터 채우고, 위에 있는 것부터 꺼낸다.
    glm::mat4 Slot(int i) const {
        const int layer = i / columns;
        const int column = i % columns;
        const glm::vec3 position(cell.x * (column % perRow) - offset.x, layerHeight * layer,
                                 cell.y * (column / perRow) - offset.y);
        return glm::translate(glm::mat4(1.0f), position);
    }

    IngredientType type;
    std::function<void(IngredientType)> takeOne;
    int count = kCapacity;
    int columns = 1;
    int perRow = 1;
    float layerHeight = 0.0f;
    glm::vec2 cell{0.0f};
    glm::vec2 offset{0.0f};
};
