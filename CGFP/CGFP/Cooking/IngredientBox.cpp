#include "Cooking/IngredientBox.h"
#include "Cooking/IngredientBundle.h"
#include "Character/Player.h"
#include "Core/SoundManager.h"

bool IngredientBox::CanReceiveItem(const PickupObject& item) const {
    const auto* bundle = dynamic_cast<const IngredientBundle*>(&item);
    // 하나도 꺼내지 않은 10개짜리 묶음만 도로 넣는다
    return bundle && bundle->GetType() == type && bundle->GetCount() == IngredientBundle::kCapacity;
}

bool IngredientBox::ReceiveItem(Player& player, PickupObject& item) {
    if (!CanReceiveItem(item)) return false;
    if (player.heldObject == &item) player.heldObject = nullptr;
    item.Destroy();
    SoundManager::PlaySFX("drop", 0.6f, 0.06f);
    return true;
}
