#pragma once
#include <string>

// 세이브 데이터 한 슬롯분. 파일은 TOML (save/slot<번호>.toml):
//
//   [progress]
//   day = 3
//   money = 1200
//   intro_seen = true
//
//   [unlocks]
//   cola = true
//   fries = true
//   coral_fries = false
//   pretty_burger = false
//
//   [meta]
//   saved_at = "2026-12-04 15:30"
//
// 하루·할당량 기능이 생기면 [progress]에 값을 더한다. 모르는 키는 읽을 때 무시한다.
struct SaveData {
    int day = 1;             // 며칠째인가 (1부터)
    int money = 0;           // 지금까지 모은 돈
    bool introSeen = false;  // 오프닝 컷신을 봤나 (새 게임에서만 튼다)
    // 메뉴 해금 (P 키 창에서 돈을 내고 연다). 해금한 메뉴의 조리 기구만 맵에 놓인다
    bool colaUnlocked = false;
    bool friesUnlocked = false;
    bool coralFriesUnlocked = false;
    bool prettyBurgerUnlocked = false;
    std::string savedAt;     // 마지막으로 저장한 시각 "YYYY-MM-DD HH:MM" (Save가 채운다)
};

// 세이브 슬롯 3개. 슬롯 번호는 1~3. 파일이 없으면 빈 슬롯이다.
namespace SaveManager {
constexpr int kSlotCount = 3;

std::string SlotPath(int slot);
bool Exists(int slot);
bool Load(int slot, SaveData& out); // 파일이 없거나 읽지 못하면 false (out은 기본값)
bool Save(int slot, SaveData& data); // savedAt을 지금 시각으로 채운 뒤 쓴다
bool Delete(int slot);
} // namespace SaveManager
