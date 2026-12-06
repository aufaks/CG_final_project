#pragma once
#include <algorithm>
#include <string>

// 하루·할당량: Day 번호, 하루 시계(아침 6시부터 계속 흐른다), 오늘 매출, 할당량
class DayManager {
    friend class PlaySnapshot; // 세이브(영업 도중 상태) 저장·복원
public:
    static constexpr int kFirstDay = 1;
    static constexpr int kLastDay = 7;
    static constexpr int kStartMinute = 6 * 60;  // 하루는 아침 6시에 시작한다
    static constexpr int kCloseMinute = 21 * 60; // 밤 9시가 되면 영업이 끝난다
    static constexpr int kEndMinute = 24 * 60;   // 시계는 자정에서 멈추고, 그때까지 보고하지 않았으면 정산 컷신이 강제로 시작된다
    static constexpr double kSecondsPerHour = 30.0; // 게임 1시간 = 실제 30초

    bool IsOpen() const { return open; }
    // 마감 시각이 됐거나 표지판을 뒤집어 일찍 닫았다. 한 번 끝나면 그날은 다시 열 수 없다
    bool IsFinished() const { return closedEarly || GetGameMinute() >= kCloseMinute; }

    // 자정이 됐다: 집게사장에게 보고하지 않았어도 정산 컷신으로 넘어간다
    bool IsMidnight() const { return GetGameMinute() >= kEndMinute; }

    bool IsClosingSoon() const {
        constexpr int warningMinute = 19 * 60;
        return IsOpen() && GetGameMinute() >= warningMinute;
    }

    bool CanOpen() const { return !open && !IsFinished(); }
    void Open() {
        if (CanOpen()) open = true;
    }
    // 영업 중에 표지판을 다시 뒤집어 일찍 마감한다 (시계는 계속 흐른다)
    void Close() {
        if (!open) return;
        open = false;
        closedEarly = true;
    }

    // 테스트용(0 키): 시계를 자정으로 돌린다. 영업도 끝나서 다음 프레임들에 정산 컷신이 강제로 시작된다
    void SkipToMidnight() {
        elapsedSeconds = (kEndMinute - kStartMinute) / 60.0 * kSecondsPerHour;
        open = false;
    }

    // 영업을 하든 안 하든 시계는 계속 흐른다
    void Update(double deltaSeconds) {
        constexpr double maxSeconds = (kEndMinute - kStartMinute) / 60.0 * kSecondsPerHour;
        elapsedSeconds = std::clamp(elapsedSeconds + deltaSeconds, 0.0, maxSeconds);
        if (IsFinished()) open = false;
    }

    float GetOutdoorNightBlend() const {
        constexpr int duskMinute = 17 * 60;
        constexpr int nightMinute = 19 * 60;
        const double gameMinute = GetGameMinute();
        const float progress = static_cast<float>(std::clamp((gameMinute - duskMinute) / (nightMinute - duskMinute), 0.0, 1.0));
        return progress * progress * (3.0f - 2.0f * progress);
    }

    std::string GetClockText() const {
        const int minuteOfDay = static_cast<int>(GetGameMinute());
        const int hour = (minuteOfDay / 60) % 24; // 자정(24시)은 AM 12:00
        const int hour12 = (hour + 11) % 12 + 1;
        const int minute = minuteOfDay % 60;
        std::string text = hour < 12 ? "AM " : "PM ";
        if (hour12 < 10) text += '0';
        text += std::to_string(hour12);
        text += ':';
        if (minute < 10) text += '0';
        text += std::to_string(minute);
        return text;
    }

    // 날짜별 할당량(달러). 날이 갈수록 주문이 커지고(OrderManager::GetDayRule) 해금 메뉴가 붙어 한 그릇 값이 오르니
    // 할당량도 같이 올린다. 1일차는 버거 네댓 개, 7일차는 큰 버거 + 곁들이 예닐곱 개쯤
    static int QuotaForDay(int day) {
        static constexpr int kQuotas[] = { 50, 70, 90, 110, 140, 180, 200 };
        constexpr int count = static_cast<int>(sizeof(kQuotas) / sizeof(kQuotas[0]));
        return kQuotas[std::clamp(day, 1, count) - 1];
    }

    int day = kFirstDay;
    int sales = 0;
    int quota = QuotaForDay(kFirstDay);

private:
    double GetGameMinute() const {
        return kStartMinute + elapsedSeconds * 60.0 / kSecondsPerHour;
    }

    double elapsedSeconds = 0.0;
    bool open = false;
    bool closedEarly = false;
};
