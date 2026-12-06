#include "Cooking/Grill.h"
#include <cassert>
#include <memory>
#include <optional>

// 그래픽 문맥 없이 패티 묶음과 뒤집개의 상호작용을 검증한다.
Player::Player() = default;
Player::~Player() = default;
void Player::Update(float) {}
void Player::Render(ShaderManager&) const {}
void Object::Render(ShaderManager&) const {}
Collider Object::GetWorldCollider() const { return {}; }
Mesh::~Mesh() = default;
SkinnedModel::~SkinnedModel() = default;
bool Model::LoadObj(const std::string&, bool) { return false; }
void Model::Draw(ShaderManager&, const glm::mat4&, const glm::vec3&, float) const {}
void Model::DrawGeometry(std::string_view) const {}
void ShaderManager::SetBool(const char*, bool) const {}
void ShaderManager::SetVec3(const char*, const glm::vec3&) const {}
void ShaderManager::SetMat4(const char*, const glm::mat4&) const {}
void SoundManager::PlaySFX(const std::string&, float, float) {}
ResourceManager& ResourceManager::Get() { static ResourceManager* instance = new ResourceManager(); return *instance; }
Texture* ResourceManager::GetTexture(const std::string&) { return nullptr; }
Texture::~Texture() = default;

int main() {
    Player player;
    SpatulaPickup spatula(std::make_unique<Model>(), glm::mat4(1.0f));
    player.heldObject = &spatula;
    std::optional<IngredientType> pending;
    IngredientBundle bundle(IngredientType::Patty, std::make_unique<Model>(),
                            [&](IngredientType type) { pending = type; });
    assert(spatula.CanUseOn(player, bundle));
    spatula.UseOn(player, &bundle);
    assert(bundle.GetCount() == 9 && pending == IngredientType::Patty);
    auto patty = spatula.CreateRawPatty(std::make_unique<Model>());
    assert(patty && spatula.GetPatty() == patty.get());
    assert(patty->IsOnSpatula() && patty->GetCookState() == CookState::Raw);
    assert(!spatula.CanUseOn(player, bundle));
    spatula.UseOn(player, &bundle);
    assert(bundle.GetCount() == 9 && !spatula.CreateRawPatty(std::make_unique<Model>()));
    Grill grill(Collider{}, {glm::vec3(0)});
    spatula.UseOn(player, &grill);
    assert(spatula.GetPatty() == nullptr && patty->IsOnGrill());
}
