#pragma once
#include <string>

class PlayScene;

// 맵을 읽을 때 놓는 물건 중 상태가 바뀌는 것의 고정 번호 (InteractableObject::saveKey).
// 세이브를 되살릴 때 저장해 둔 상태를 같은 물건에 다시 입힌다
namespace SaveKey {
constexpr int kSpatula = 1;
constexpr int kSauce = 2;       // 2 케첩, 3 머스타드
constexpr int kDoor = 10;       // 10~13 홀·창고·사장실·사장실 앞문
constexpr int kGrill = 20;
constexpr int kWorktop = 21;    // 트레이를 올려 두는 조리대
constexpr int kFryer = 30;      // 30, 31 튀김기 기름칸
constexpr int kFryerBasket = 40; // 40, 41 뜰채
} // namespace SaveKey

// 영업 도중 상태 저장·복원. 타이틀로 나가거나 게임을 끌 때의 모습을 그대로 되살린다:
// 하루 시계·영업 여부, 지갑(오늘 매출 계산에 쓰는 값까지), 플레이어 위치·시선·든 물건,
// 꺼내 둔 물건 전부(위치·떨어지는 중인 상태·굽기/튀기기 시간·접시에 쌓은 재료·트레이 위 구성·묶음 개수),
// 문·그릴·튀김기, 주문(남은 시간 포함), 손님(자리·경로·상태·애니메이션 시각), 징징이(주문 받는 동작 중간까지).
// 파일은 한 줄에 한 기록인 글자 파일이다 (float은 9자리로 적어 그대로 되돌아온다)
class PlaySnapshot {
public:
    static bool Save(const PlayScene& scene, const std::string& path);
    // 맵을 다 읽은 직후에 부른다. 파일이 없거나 형식이 다르면 아무것도 바꾸지 않고 false
    static bool Load(PlayScene& scene, const std::string& path);
    // 점검용 왕복 시험(CGFP_SNAPSHOT_TEST)의 저장 단계: 물건·손님을 만들어 두고 돌리다가 <폴더>/a.state에 저장하면 true
    static bool UpdateTest(PlayScene& scene, float deltaTime);

private:
    class Impl; // PlaySnapshot.cpp. 물건·캐릭터 클래스들이 friend class PlaySnapshot으로 private 상태를 연다
    class Test;
};
