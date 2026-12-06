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
            const bool potato = ingredient.GetType() == IngredientType::Potato;
            const glm::vec3 cooked = potato ? kCookedPotatoTint : kCookedCoralTint;
            const glm::vec3 burnt = potato ? glm::vec3(0.30f, 0.17f, 0.07f) : glm::vec3(0.19f, 0.10f, 0.07f);
            shaders.SetVec3("uPrettyBurgerTint", state == CookState::Cooked ? cooked : burnt);
        }
        model->Draw(shaders, matrix, camera, opacity);
        if (state != CookState::Raw) shaders.SetBool("uUsePrettyBurgerTint", false);
    }
};

class FryBag : public PickupObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    explicit FryBag(std::unique_ptr<Model> model, bool coralBox = false)
        : PickupObject(std::move(model), glm::mat4(1.0f)), coralBox(coralBox) {}
    bool IsCoralBox() const { return coralBox; } // 산호 튀김 상자 (아니면 감자튀김 봉투)

    bool CanFill() const { return !coral; } // 트레이에 올리지 않아도 담을 수 있다
    void Fill(CoralBatch contents) {
        coral = std::move(contents);
        SoundManager::PlaySFX("plop", 0.7f, 0.1f);
    }
    std::optional<IngredientType> GetFryType() const { // 담긴 튀김 종류 (산호·감자). 비었으면 없음
        return coral ? std::optional<IngredientType>(coral->ingredient.GetType()) : std::nullopt;
    }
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
        if (coral) coral->Draw(shaders, matrix * FillMatrix(), camera, opacity);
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
    // 담긴 튀김을 그릴 위치. 감자튀김은 봉투 위로 길게 솟게 두고,
    // 산호는 상자 바닥에 앉히고, 상자 높이(6.2cm) 아래 부분이 벽(±5.2×±3.6cm) 안에 들게 줄인다
    glm::mat4 FillMatrix() const {
        if (coral->ingredient.GetType() != IngredientType::Coral)
            return glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.045f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.76f));
        constexpr float scale = 0.64f;
        const glm::vec3 baseCenter(-0.005f, -0.0018f, -0.01f); // coral.obj 밑동의 가운데·바닥
        return glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.004f, 0)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -baseCenter);
    }
    TrayPickup* tray = nullptr;
    std::optional<CoralBatch> coral;
    bool coralBox = false;
};

class Fryer : public InteractableObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    Fryer(const Collider& bounds, std::unique_ptr<Model> surface, const glm::mat4& wellMatrix, const glm::mat4& basketMatrix)
        : bounds(bounds), surface(std::move(surface)), wellMatrix(wellMatrix), basketMatrix(basketMatrix) {
        UpdateSurfaceColor();
    }

    Collider GetWorldCollider() const override { return bounds; }
    bool HasOil() const { return true; }
    bool IsFrying() const; // 걸린 뜰채에 튀김이 있어 기름에서 끓는 중 // 전원 없이 기름은 늘 달궈져 있다
    const FryerBasket* GetBasket() const { return basket; }
    void Dock(FryerBasket& item) { basket = &item; }
    void Undock(const FryerBasket& item) { if (basket == &item) basket = nullptr; }
    const glm::mat4& GetBasketMatrix() const { return basketMatrix; } // 뜰채를 걸어 두는 자리
    // 옆 칸 튀김기. 뜰채는 비어 있는 어느 칸에든 걸 수 있다
    Fryer* GetPartner() const { return partner; }
    void SetPartner(Fryer* other) { partner = other; }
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
    glm::mat4 basketMatrix;
    FryerBasket* basket = nullptr;
    Fryer* partner = nullptr;
};

class FryerBasket : public PickupObject {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    FryerBasket(std::unique_ptr<Model> model, Fryer& fryer)
        : PickupObject(std::move(model), fryer.GetBasketMatrix()), home(&fryer) {
        fryer.Dock(*this);
    }

    bool HasCoral() const { return coral.has_value(); }
    std::optional<CookState> GetFryState() const {
        return coral ? std::optional<CookState>(coral->GetState()) : std::nullopt;
    }
    void LoadCoral(std::shared_ptr<const Model> model, IngredientType type) {
        coral = CoralBatch{std::move(model), Ingredient(type)};
    }
    void Cook(float deltaTime) {
        if (!coral || !coral->ingredient.AdvanceCooking(deltaTime)) return;
        if (coral->GetState() == CookState::Cooked) SoundManager::PlaySFX("cooked", 0.7f);
        else if (coral->GetState() == CookState::Burnt) SoundManager::PlaySFX("burnt", 0.7f);
    }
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
    // 비어 있는 튀김기 칸에 건다 (왼쪽 뜰채도 오른쪽 칸에 걸 수 있다)
    void DockAt(Fryer& fryer) {
        home = &fryer;
        SetWorldMatrix(fryer.GetBasketMatrix());
        fryer.Dock(*this);
    }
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
        // 마지막에 걸었던 칸이 차 있으면 옆 칸에 건다
        Fryer* target = home && !home->GetBasket() ? home
            : home && home->GetPartner() && !home->GetPartner()->GetBasket() ? home->GetPartner() : nullptr;
        if (target) DockAt(*target);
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
    Fryer* home; // 마지막에 걸었던 튀김기 칸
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
    return !basket && returning;
}
inline bool Fryer::ReceiveItem(Player& player, PickupObject& item) {
    if (!CanReceiveItem(item)) return false;
    if (auto* returning = dynamic_cast<FryerBasket*>(&item)) {
        returning->DockAt(*this);
        // 걸이에 걸리는 철컥, 튀김이 담겨 있으면 기름에 잠기는 소리를 조금 작게 함께 낸다
        SoundManager::PlaySFX("basket_hang", 0.8f, 0.05f);
        if (returning->HasCoral()) SoundManager::PlaySFX("fry_in", 0.6f, 0.06f);
    } else {
        SoundManager::PlaySFX("fry_in", 0.8f, 0.06f);
        basket->LoadCoral(item.GetSharedModel(), static_cast<const CoralPickup&>(item).GetType());
        item.Destroy();
    }
    player.heldObject = nullptr;
    return true;
}
inline const Ingredient* FryerBasket::GetFryingIngredient() const {
    return coral && home && home->GetBasket() == this && home->HasOil() ? &coral->ingredient : nullptr;
}
inline bool Fryer::IsFrying() const { return basket && basket->HasCoral(); }
inline void Fryer::Update(float deltaTime) {
    if (basket) basket->Cook(deltaTime);
}
inline void Fryer::OnObjectRemoving(const InteractableObject* object) {
    if (basket == object) basket = nullptr;
    if (partner == object) partner = nullptr;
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
