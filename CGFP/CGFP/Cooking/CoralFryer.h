#pragma once
#include "Cooking/Ingredient.h"
#include "Cooking/TrayStack.h"
#include <optional>

class FryerBasket;

// 튀김기에 넣는 생 재료 낱개 (산호 또는 감자)
class CoralPickup : public PickupObject {
public:
    CoralPickup(std::unique_ptr<Model> model, IngredientType type = IngredientType::Coral)
        : PickupObject(std::move(model), glm::mat4(1.0f)), type(type) {}
    IngredientType GetType() const { return type; }
    void UpdateHeld(const Player& player) override { UpdateHeldFlatItem(player); }

private:
    IngredientType type;
};

struct CoralBatch {
    std::shared_ptr<const Model> model;
    Ingredient ingredient{IngredientType::Coral};

    CookState GetState() const { return ingredient.GetCookState().value_or(CookState::Raw); }
    void Draw(ShaderManager& shaders, const glm::mat4& matrix, const glm::vec3& camera, float opacity) const {
        const auto state = GetState();
        if (state != CookState::Raw) {
            shaders.SetBool("uUsePrettyBurgerTint", true);
            const bool potato = ingredient.GetType() == IngredientType::Potato; // 익은 감자는 #D2AB50으로 보이게 (셰이더 밝기 0.964 보정)
            const glm::vec3 cooked = potato ? glm::vec3(0.855f, 0.696f, 0.326f) : glm::vec3(0.96f, 0.59f, 0.16f);
            const glm::vec3 burnt = potato ? glm::vec3(0.30f, 0.17f, 0.07f) : glm::vec3(0.19f, 0.10f, 0.07f);
            shaders.SetVec3("uPrettyBurgerTint", state == CookState::Cooked ? cooked : burnt);
        }
        model->Draw(shaders, matrix, camera, opacity);
        if (state != CookState::Raw) shaders.SetBool("uUsePrettyBurgerTint", false);
    }
};

class FryBag : public PickupObject {
public:
    explicit FryBag(std::unique_ptr<Model> model) : PickupObject(std::move(model), glm::mat4(1.0f)) {}

    bool CanFill() const { return !coral; } // 트레이에 올리지 않아도 담을 수 있다
    void Fill(CoralBatch contents) { coral = std::move(contents); }
    std::optional<CookState> GetFryState() const {
        return coral ? std::optional<CookState>(coral->GetState()) : std::nullopt;
    }
    const InteractableObject* GetSupport() const override { return tray; }
    bool CanFocus(const Player& player) const override;
    glm::mat4 GetMatrix() const override {
        return tray ? glm::translate(tray->GetMatrix(), glm::vec3(0.145f, 0.019f, 0.095f))
            : PickupObject::GetMatrix();
    }
    Collider GetWorldCollider() const override {
        if (!tray) return PickupObject::GetWorldCollider();
        const glm::vec3 padding(0.01f, 0.015f, 0.01f);
        return Collider::FromLocalBounds(GetModel().GetBoundsMin() - padding, GetModel().GetBoundsMax() + padding, GetMatrix());
    }
    void DrawModel(ShaderManager& shaders, const glm::mat4& matrix, const glm::vec3& camera, float opacity = 1.0f) const override {
        PickupObject::DrawModel(shaders, matrix, camera, opacity);
        if (coral) {
            const glm::mat4 fill = glm::translate(matrix, glm::vec3(0, 0.045f, 0)) *
                glm::scale(glm::mat4(1.0f), glm::vec3(0.76f));
            coral->Draw(shaders, fill, camera, opacity);
        }
    }
    bool CanUseOn(const Player&, const InteractableObject& target) const override {
        const auto* selected = dynamic_cast<const TrayPickup*>(&target);
        return selected && !selected->GetFryBag();
    }
    void UseOn(Player& player, InteractableObject* target) override {
        auto* selected = dynamic_cast<TrayPickup*>(target);
        if (!selected || !selected->SetFryBag(this)) return;
        tray = selected;
        player.heldObject = nullptr;
    }
    void OnInteract(Player& player) override {
        if (player.heldObject) return;
        if (tray) { tray->RemoveFryBag(this); tray = nullptr; }
        PickupObject::OnInteract(player);
    }
    void OnObjectRemoving(const InteractableObject* object) override {
        if (tray == object) {
            SetWorldMatrix(GetMatrix());
            tray = nullptr;
        }
    }
    void UpdateHeld(const Player& player) override { UpdateHeldFlatItem(player); }

private:
    TrayPickup* tray = nullptr;
    std::optional<CoralBatch> coral;
};

class Fryer : public InteractableObject {
public:
    Fryer(const Collider& bounds, std::unique_ptr<Model> surface, const glm::mat4& wellMatrix)
        : bounds(bounds), surface(std::move(surface)), wellMatrix(wellMatrix) {
        UpdateSurfaceColor();
    }

    Collider GetWorldCollider() const override { return bounds; }
    bool HasOil() const { return true; } // 전원 없이 기름은 늘 달궈져 있다
    const FryerBasket* GetBasket() const { return basket; }
    void Dock(FryerBasket& item) { basket = &item; }
    void Undock(const FryerBasket& item) { if (basket == &item) basket = nullptr; }
    bool CanFocus(const Player& player) const override {
        const auto* held = dynamic_cast<const PickupObject*>(player.heldObject);
        return held && CanReceiveItem(*held);
    }
    bool CanReceiveItem(const PickupObject& item) const override;
    bool ReceiveItem(Player& player, PickupObject& item) override;
    void OnObjectRemoving(const InteractableObject* object) override;
    void Update(float deltaTime) override;
    void DrawWell(ShaderManager& shaders, const glm::vec3& camera) const {
        if (surface) surface->Draw(shaders, wellMatrix, camera);
    }

private:
    void UpdateSurfaceColor() {
        if (surface) surface->SetColor(glm::vec3(0.97f, 0.63f, 0.19f));
    }

    Collider bounds;
    std::unique_ptr<Model> surface;
    glm::mat4 wellMatrix;
    FryerBasket* basket = nullptr;
};

class FryerBasket : public PickupObject {
public:
    FryerBasket(std::unique_ptr<Model> model, const glm::mat4& matrix, Fryer& fryer)
        : PickupObject(std::move(model), matrix), dockMatrix(matrix), home(&fryer) {
        fryer.Dock(*this);
    }

    bool HasCoral() const { return coral.has_value(); }
    std::optional<CookState> GetFryState() const {
        return coral ? std::optional<CookState>(coral->GetState()) : std::nullopt;
    }
    void LoadCoral(std::shared_ptr<const Model> model, IngredientType type) {
        coral = CoralBatch{std::move(model), Ingredient(type)};
    }
    void Cook(float deltaTime) { if (coral) coral->ingredient.AdvanceCooking(deltaTime); }
    // 튀김기에 걸려 기름에 잠겨 있는 동안만 튀김 재료를 돌려준다 (굽기 타이머 표시용)
    const Ingredient* GetFryingIngredient() const;
    // 뜰채에 담긴 튀김 맨 위의 월드 높이 (타이머 바를 그 위에 띄운다)
    float GetContentsTopY() const {
        const float top = coral ? 0.010f + coral->model->GetBoundsMax().y : GetModel().GetBoundsMax().y;
        return (GetMatrix() * glm::vec4(0.0f, top, 0.0f, 1.0f)).y;
    }
    bool CanFocus(const Player& player) const override { return !player.heldObject; }
    bool IntersectsPickingRay(const glm::vec3& origin, const glm::vec3& direction,
                              float distance, float& hit) const override {
        if (!GetSupport()) return PickupObject::IntersectsPickingRay(origin, direction, distance, hit);

        // 거치 중인 원본 뜰채는 아래 밸브를 가리지 않도록 손잡이와 바구니를 따로 판정한다.
        const glm::mat4 matrix = GetMatrix();
        const Collider body = Collider::FromLocalBounds(glm::vec3(-0.114f, -0.012f, -0.172f),
            glm::vec3(0.114f, 0.144f, 0.171f), matrix);
        const Collider handle = Collider::FromLocalBounds(glm::vec3(-0.059f, 0.113f, 0.150f),
            glm::vec3(0.058f, 0.141f, 0.334f), matrix);
        const bool hitBody = body.IntersectsRay(origin, direction, distance, hit);
        return handle.IntersectsRay(origin, direction, hitBody ? hit : distance, hit) || hitBody;
    }
    const InteractableObject* GetSupport() const override {
        return home && home->GetBasket() == this ? home : nullptr;
    }
    void OnInteract(Player& player) override {
        if (player.heldObject) return;
        if (home) home->Undock(*this);
        PickupObject::OnInteract(player);
    }
    void ReturnToFryer() {
        SetWorldMatrix(dockMatrix);
        home->Dock(*this);
    }
    bool BelongsTo(const Fryer& fryer) const { return home == &fryer; }
    bool CanUseOn(const Player&, const InteractableObject& target) const override {
        const auto* bag = dynamic_cast<const FryBag*>(&target);
        return HasCoral() && bag && bag->CanFill();
    }
    void UseOn(Player& player, InteractableObject* target) override {
        if (!target || !CanUseOn(player, *target)) return;
        static_cast<FryBag*>(target)->Fill(std::move(*coral));
        coral.reset();
    }
    // 튀김이 담겨 있으면 쓰레기통에 튀김만 버리고 뜰채는 계속 든다
    bool DiscardContents() override {
        if (!coral) return false;
        coral.reset();
        return true;
    }
    void Discard() override {
        coral.reset();
        if (home) ReturnToFryer();
        else PickupObject::Discard();
    }
    void OnObjectRemoving(const InteractableObject* object) override {
        if (home == object) home = nullptr;
    }
    void DrawModel(ShaderManager& shaders, const glm::mat4& matrix, const glm::vec3& camera, float opacity = 1.0f) const override {
        PickupObject::DrawModel(shaders, matrix, camera, opacity);
        if (coral) coral->Draw(shaders, glm::translate(matrix, glm::vec3(0, 0.010f, 0)), camera, opacity);
    }
    void UpdateHeld(const Player& player) override { UpdateHeldFlatItem(player); }

private:
    glm::mat4 dockMatrix;
    Fryer* home;
    std::optional<CoralBatch> coral;
};

inline bool FryBag::CanFocus(const Player& player) const {
    if (!tray || !player.heldObject) return true;
    const auto* basket = dynamic_cast<const FryerBasket*>(player.heldObject);
    return basket && basket->HasCoral() && CanFill();
}
inline bool Fryer::CanReceiveItem(const PickupObject& item) const {
    if (dynamic_cast<const CoralPickup*>(&item)) return basket && !basket->HasCoral();
    const auto* returning = dynamic_cast<const FryerBasket*>(&item);
    return !basket && returning && returning->BelongsTo(*this);
}
inline bool Fryer::ReceiveItem(Player& player, PickupObject& item) {
    if (!CanReceiveItem(item)) return false;
    if (auto* returning = dynamic_cast<FryerBasket*>(&item)) returning->ReturnToFryer();
    else {
        basket->LoadCoral(item.GetSharedModel(), static_cast<const CoralPickup&>(item).GetType());
        item.Destroy();
    }
    player.heldObject = nullptr;
    return true;
}
inline const Ingredient* FryerBasket::GetFryingIngredient() const {
    return coral && home && home->GetBasket() == this && home->HasOil() ? &coral->ingredient : nullptr;
}
inline void Fryer::Update(float deltaTime) {
    if (basket) basket->Cook(deltaTime);
}
inline void Fryer::OnObjectRemoving(const InteractableObject* object) {
    if (basket == object) basket = nullptr;
}

class FryerValve : public InteractableObject {
public:
    FryerValve(std::unique_ptr<Model> model, const glm::mat4& matrix, Fryer& fryer)
        : model(std::move(model)), matrix(matrix), fryer(&fryer),
          bounds(Collider::FromLocalBounds(this->model->GetBoundsMin() - glm::vec3(0.025f),
            this->model->GetBoundsMax() + glm::vec3(0.025f), matrix)) {}

    Collider GetWorldCollider() const override { return bounds; }
    const Model& GetModel() const { return *model; }
    glm::mat4 GetMatrix() const { return matrix; }
    // 튀김기 전원 기능을 없애서 밸브는 장식으로만 남는다
    bool CanFocus(const Player&) const override { return false; }
    void OnInteract(Player&) override {}
    void OnObjectRemoving(const InteractableObject* object) override { if (fryer == object) fryer = nullptr; }

private:
    std::unique_ptr<Model> model;
    glm::mat4 matrix;
    Fryer* fryer;
    Collider bounds;
};
