#include "Object/Door.h"
#include "Character/Player.h"
#include "Core/SoundManager.h"

Door::Door(const Collider& bounds, const glm::vec3& first, const glm::vec3& second,
           const Mesh* mesh)
    : pickingBounds(bounds), firstSide(first), secondSide(second), outlineMesh(mesh) {}

void Door::OnInteract(Player& player) {
    const glm::vec3& position = player.transform.position;
    const float firstDistance = glm::length(position - firstSide);
    const float secondDistance = glm::length(position - secondSide);
    SoundManager::PlaySFX("door", 0.7f, 0.05f);
    player.Teleport(firstDistance <= secondDistance ? secondSide : firstSide);
}
