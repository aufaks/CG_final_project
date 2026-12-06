#pragma once
#include "Cooking/BurgerData.h"
#include "Cooking/TrayStack.h"
#include <algorithm>
#include <array>
#include <functional>
#include <random>

class PlatePickup : public PickupObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    explicit PlatePickup(std::unique_ptr<Model> model)
        : PickupObject(std::move(model), glm::mat4(1.0f)) {}

    // 접시 없이 아랫번을 받침으로 삼는다: 아랫번 모델이 바닥이 되고, 그 윗면부터 재료를 쌓는다.
    static std::unique_ptr<PlatePickup> MakeBottomBun(std::unique_ptr<Model> bun) {
        auto result = std::make_unique<PlatePickup>(std::move(bun));
        result->bunBase = true;
        result->stackTop = result->GetModel().GetBoundsMax().y;
        result->burger.AddIngredient(Ingredient(IngredientType::Bottom_Bun));
        return result;
    }
    bool IsBunBase() const { return bunBase; }
    // 아무것도 안 올린 아랫번 하나뿐인 상태
    bool IsBareBun() const { return bunBase && layers.empty() && !prettyColor; }

    const InteractableObject* GetSupport() const override { return tray; }
    glm::mat4 GetMatrix() const override {
        if (!tray) return PickupObject::GetMatrix();
        const glm::vec3 min = GetModel().GetBoundsMin();
        const glm::vec3 center = (min + GetModel().GetBoundsMax()) * 0.5f;
        const glm::vec3 offset(TrayPickup::kBurgerOffsetX - center.x, 0.019f - min.y, -center.z);
        return glm::translate(tray->GetMatrix(), offset);
    }

    Collider GetWorldCollider() const override {
        const glm::mat4 matrix = GetMatrix();
        Collider bounds = Collider::FromLocalBounds(GetModel().GetBoundsMin() - glm::vec3(0.01f),
            GetModel().GetBoundsMax() + glm::vec3(0.01f), matrix);
        for (const auto& layer : layers) {
            const Collider layerBounds = Collider::FromLocalBounds(layer.model->GetBoundsMin(),
                layer.model->GetBoundsMax(), matrix * layer.localMatrix);
            bounds.min = glm::min(bounds.min, layerBounds.min);
            bounds.max = glm::max(bounds.max, layerBounds.max);
        }
        return bounds;
    }

    // 아랫번 위에 쌓은 버거를 통째로 받을 수 있는 빈 접시
    bool CanTakeBurger(const PlatePickup& held) const {
        return &held != this && !bunBase && layers.empty() && burger.IsEmpty() && held.IsBunBase() && !held.IsBareBun();
    }
    bool CanUseOn(const Player&, const InteractableObject& target) const override {
        // 빈 아랫번은 예전처럼 접시 위에 재료로 올릴 수도 있다. 다 쌓은 버거는 빈 접시에 통째로 옮겨 담는다.
        if (const auto* plate = dynamic_cast<const PlatePickup*>(&target))
            return (IsBareBun() && !plate->IsBunBase() && plate->CanStack()) || plate->CanTakeBurger(*this);
        const auto* selected = dynamic_cast<const TrayPickup*>(&target);
        return selected && !selected->GetPlate();
    }
    void UseOn(Player& player, InteractableObject* target) override {
        if (auto* plate = dynamic_cast<PlatePickup*>(target)) {
            if (!CanUseOn(player, *plate)) return;
            if (IsBareBun()) plate->AddIngredient(GetSharedModel(), Ingredient(IngredientType::Bottom_Bun));
            else plate->TakeBurger(*this);
            if (tray) { tray->RemovePlate(this); tray = nullptr; }
            player.heldObject = nullptr;
            Destroy();
            return;
        }
        auto* selected = dynamic_cast<TrayPickup*>(target);
        if (!selected || !selected->SetPlate(this)) return;
        tray = selected;
        player.heldObject = nullptr;
    }

    void OnInteract(Player& player) override {
        if (player.heldObject) return;
        if (tray) {
            tray->RemovePlate(this);
            tray = nullptr;
        }
        PickupObject::OnInteract(player);
    }

    void OnObjectRemoving(const InteractableObject* object) override {
        for (auto& layer : layers) {
            if (layer.source != object) continue;
            layer.source = nullptr;
            layer.takeBack = {};
        }
        if (tray == object) {
            SetWorldMatrix(GetMatrix());
            tray = nullptr;
        }
    }

    void UpdateHeld(const Player& player) override { UpdateHeldFlatItem(player); }
    const BurgerData& GetBurgerData() const { return burger; }
    bool HasBurger() const {
        const auto& ingredients = burger.GetIngredients();
        const auto has = [&](IngredientType type) {
            return std::any_of(ingredients.begin(), ingredients.end(),
                [type](const BurgerIngredient& ingredient) { return ingredient.type == type; });
        };
        return has(IngredientType::Bottom_Bun) && has(IngredientType::Patty) && has(IngredientType::Top_Bun);
    }

    std::optional<glm::vec3> GetPrettyColor() const {
        if (!prettyColor) return std::nullopt;
        return kPrettyColors[*prettyColor];
    }

    bool RecolorBurger() {
        if (!HasBurger()) return false;

        static std::mt19937 random{std::random_device{}()};
        const std::size_t choices = kPrettyColors.size() - (prettyColor ? 1 : 0);
        std::size_t next = std::uniform_int_distribution<std::size_t>(0, choices - 1)(random);
        if (prettyColor && next >= *prettyColor) ++next;
        prettyColor = next;
        return true;
    }

    // 윗번을 올렸으면 그 위에는 아무것도 더 쌓지 않는다.
    bool CanStack() const {
        const auto& ingredients = burger.GetIngredients();
        return ingredients.empty() || ingredients.back().type != IngredientType::Top_Bun;
    }
    // 안 익은 패티는 버거에 올리지 않는다.
    bool CanAddIngredient(const Ingredient& ingredient) const {
        return CanStack() && ingredient.GetCookState().value_or(CookState::Cooked) != CookState::Raw;
    }
    // source가 사라지기 전까지 우클릭으로 다시 꺼낼 수 있게 takeBack을 함께 보관한다.
    void AddIngredient(std::shared_ptr<const Model> model, const Ingredient& ingredient,
                       const InteractableObject* source = nullptr, std::function<void(Player&)> takeBack = {}) {
        if (ingredient.GetType() == IngredientType::Patty) SoundManager::PlaySFX("patty_place", 0.8f, 0.08f);
        else SoundManager::PlaySFX("plop", 0.8f, 0.1f);
        AddLayer(std::move(model), ingredient);
        layers.back().source = source;
        layers.back().takeBack = std::move(takeBack);
    }

    // 빈손으로 우클릭하면 가장 최근에 올린 재료를 다시 집는다 (소스는 닦아 낸다).
    bool CanSecondaryInteract(const Player& player) const override { return !player.heldObject && !layers.empty(); }
    void OnSecondaryInteract(Player& player) override {
        if (!CanSecondaryInteract(player)) return;
        Layer layer = std::move(layers.back());
        layers.pop_back();
        stackTop -= layer.height;
        burger.RemoveLast();
        if (!HasBurger()) prettyColor.reset();
        if (layer.source && layer.takeBack) layer.takeBack(player);
        SoundManager::PlaySFX("pickup", 0.7f, 0.08f);
    }
    bool AddSauce(IngredientType type) {
        if (!CanStack()) return false;
        auto sauce = std::make_shared<Model>();
        const char* path = type == IngredientType::Ketchup
            ? "obj/imported/burger-ingredients/KetchupPoured.obj"
            : "obj/imported/burger-ingredients/MustardPoured.obj";
        if (!sauce->LoadObj(path)) return false;
        static std::mt19937 random{std::random_device{}()};
        const float angle = std::uniform_real_distribution<float>(0.0f, glm::radians(360.0f))(random);
        SoundManager::PlaySFX("squirt", 0.8f, 0.08f);
        AddLayer(std::move(sauce), Ingredient(type), angle);
        return true;
    }
    // 아랫번 받침은 버거의 일부라 이쁜이 색도 함께 입힌다.
    void DrawModel(ShaderManager& shaders, const glm::mat4& transform,
                   const glm::vec3& camera, float opacity = 1.0f) const override {
        const auto tint = bunBase ? GetPrettyColor() : std::nullopt;
        if (tint) {
            shaders.SetVec3("uPrettyBurgerTint", *tint);
            shaders.SetBool("uUsePrettyBurgerTint", true);
        }
        PickupObject::DrawModel(shaders, transform, camera, opacity);
        if (tint) shaders.SetBool("uUsePrettyBurgerTint", false);
    }
    void DrawContents(ShaderManager& shaders, const glm::mat4& matrix, const glm::vec3& camera, float opacity = 1.0f) const {
        const auto tint = GetPrettyColor();
        if (tint) {
            shaders.SetVec3("uPrettyBurgerTint", *tint);
            shaders.SetBool("uUsePrettyBurgerTint", true);
        }
        for (const auto& layer : layers)
            layer.model->Draw(shaders, matrix * layer.localMatrix, camera, opacity);
        if (tint) shaders.SetBool("uUsePrettyBurgerTint", false);
    }
    void DrawContentsGeometry(ShaderManager& shaders, const glm::mat4& matrix) const {
        for (const auto& layer : layers) {
            shaders.SetMat4("uModel", matrix * layer.localMatrix);
            layer.model->DrawGeometry();
        }
    }

private:
    // 아랫번 받침 버거의 층(아랫번 포함)을 같은 순서·조리 상태·색으로 이 접시에 옮긴다
    void TakeBurger(PlatePickup& held) {
        SoundManager::PlaySFX("plop", 0.8f, 0.1f);
        const auto& ingredients = held.burger.GetIngredients();
        AddLayer(held.GetSharedModel(), ingredients[0].type, ingredients[0].cookState);
        for (std::size_t i = 0; i < held.layers.size() && i + 1 < ingredients.size(); ++i) {
            Layer& source = held.layers[i];
            AddLayer(source.model, ingredients[i + 1].type, ingredients[i + 1].cookState, source.angle);
            layers.back().source = source.source;
            layers.back().takeBack = std::move(source.takeBack);
        }
        prettyColor = held.prettyColor;
    }
    struct Layer {
        std::shared_ptr<const Model> model; // 재료 오브젝트가 사라져도 모델은 접시가 보관한다.
        float angle = 0.0f; // 세로축 회전 (소스 모양)
        glm::mat4 localMatrix{1.0f};
        float height = 0.0f; // 이 층이 stackTop을 올린 양
        const InteractableObject* source = nullptr; // 다시 집을 재료 오브젝트 (씬이 소유)
        std::function<void(Player&)> takeBack;
    };
    void AddLayer(std::shared_ptr<const Model> model, const Ingredient& ingredient, float angle = 0.0f) {
        AddLayer(std::move(model), ingredient.GetType(), ingredient.GetCookState(), angle);
    }
    void AddLayer(std::shared_ptr<const Model> model, IngredientType type, std::optional<CookState> cookState,
                  float angle = 0.0f) {
        const glm::vec3 min = model->GetBoundsMin();
        const glm::vec3 max = model->GetBoundsMax();
        float heightScale = 1.0f;
        float heightContribution = 1.0f;
        switch (type) {
        case IngredientType::Top_Bun:
            heightScale = 0.65f;
            break;
        case IngredientType::Lettuce:
            heightScale = 0.75f;
            heightContribution = 0.8f;
            break;
        case IngredientType::Cheese:
        case IngredientType::Pickle:
        case IngredientType::Tomato:
        case IngredientType::Onion:
            heightContribution = 0.8f;
            break;
        default:
            break;
        }
        const bool sauce = type == IngredientType::Ketchup || type == IngredientType::Mustard;
        const float gap = sauce ? 0.0008f : 0.0005f;
        const float y = stackTop + gap - min.y * heightScale;
        const glm::vec3 center((min.x + max.x) * 0.5f, 0.0f, (min.z + max.z) * 0.5f);
        Layer layer;
        layer.model = std::move(model);
        layer.angle = angle;
        layer.localMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, y, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 1.0f, 0.0f)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, heightScale, 1.0f)) *
            glm::translate(glm::mat4(1.0f), -center);
        // 채소는 다음 재료에 살짝 눌리고, 평면 소스는 높이를 거의 차지하지 않는다.
        layer.height = gap + (sauce ? 0.0f : (max.y - min.y) * heightScale * heightContribution);
        stackTop += layer.height;
        layers.push_back(std::move(layer));
        burger.AddIngredient(type, cookState);
    }
    std::vector<Layer> layers;
    inline static const std::array<glm::vec3, 6> kPrettyColors{{
        {1.0f, 0.31f, 0.56f}, {1.0f, 0.53f, 0.18f}, {0.99f, 0.87f, 0.23f},
        {0.35f, 0.91f, 0.40f}, {0.22f, 0.77f, 0.98f}, {0.65f, 0.40f, 0.98f}
    }};
    std::optional<std::size_t> prettyColor;
    BurgerData burger;
    TrayPickup* tray = nullptr;
    float stackTop = 0.010f; // 접시 중앙 높이 (아랫번 받침이면 아랫번 윗면)
    bool bunBase = false;
};
