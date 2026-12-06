#pragma once
#include <cstdint>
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
//   [resume]            # 영업 도중에 나갔을 때만
//   in_progress = true
//   clock = "PM 03:20"
//   money = 1350
//
//   [clear]             # 게임을 깼을 때만
//   cleared = true
//   sales = 230
//   quota = 200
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
    // 영업 도중에 나갔다: 그 순간의 시각·물건·손님 상태가 save/slot<번호>.state에 있다 (PlaySnapshot).
    // resumeClock·resumeMoney는 타이틀 슬롯 카드에 보여 줄 때만 쓴다
    bool inProgress = false;
    std::string resumeClock;       // 나간 시각 "PM 03:20"
    std::int64_t resumeMoney = 0;  // 나간 때 가진 돈
    // 7일차까지 할당량을 채워 게임을 깼다: 슬롯을 고르면 7일차 결과(엔딩) 화면을 띄운다
    bool cleared = false;
    std::int64_t clearSales = 0;   // 마지막 날 매출
    std::int64_t clearQuota = 0;   // 마지막 날 할당량
    std::string savedAt;    // 마지막으로 저장한 시각 "YYYY-MM-DD HH:MM" (Save가 채운다)
};

// 세이브 슬롯 3개. 슬롯 번호는 1~3. 파일이 없으면 빈 슬롯이다.
namespace SaveManager {
constexpr int kSlotCount = 3;

std::string SlotPath(int slot);
bool Exists(int slot);
bool Load(int slot, SaveData& out); // 파일이 없거나 읽지 못하면 false (out은 기본값)
bool Save(int slot, SaveData& data); // savedAt을 지금 시각으로 채운 뒤 쓴다
bool Delete(int slot); // 세이브와 영업 도중 상태 파일을 함께 지운다
std::string StatePath(int slot); // 영업 도중 상태 파일 save/slot<번호>.state
bool DeleteState(int slot);
} // namespace SaveManager
