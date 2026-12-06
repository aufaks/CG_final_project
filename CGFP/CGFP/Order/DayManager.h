#pragma once
#include <algorithm>
#include <string>

// 하루·할당량: Day 번호, 영업 시간 타이머, 오늘 매출, 할당량
class DayManager {
public:
    static constexpr int kFirstDay = 1;
    static constexpr int kLastDay = 7;
    static constexpr int kOpenMinute = 9 * 60;
    static constexpr int kCloseMinute = 21 * 60;
    static constexpr double kShiftSeconds = 6 * 60;

    bool IsOpen() const { return open; }
    // 마감 시각이 됐거나 표지판을 뒤집어 일찍 닫았다. 한 번 끝나면 그날은 다시 열 수 없다
    bool IsFinished() const { return closedEarly || elapsedSeconds >= kShiftSeconds; }

    bool IsClosingSoon() const {
        constexpr int warningMinute = 19 * 60;
        return IsOpen() && GetGameMinute() >= warningMinute;
    }

    bool CanOpen() const { return !open && !IsFinished(); }
    void Open() {
        if (CanOpen()) open = true;
    }
    // 영업 중에 표지판을 다시 뒤집어 일찍 마감한다 (시계는 그 시각에 멈춘다)
    void Close() {
        if (!open) return;
        open = false;
        closedEarly = true;
    }

    void Update(double deltaSeconds) {
        if (!open) return;
        elapsedSeconds = std::clamp(elapsedSeconds + deltaSeconds, 0.0, kShiftSeconds);
        timeLeft = static_cast<float>(kShiftSeconds - elapsedSeconds);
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
        const int hour = minuteOfDay / 60;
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

    int day = kFirstDay;
    float timeLeft = static_cast<float>(kShiftSeconds);
    int sales = 0;
    int quota = 50;

private:
    double GetGameMinute() const {
        return kOpenMinute + elapsedSeconds * (kCloseMinute - kOpenMinute) / kShiftSeconds;
    }

    double elapsedSeconds = 0.0;
    bool open = false;
    bool closedEarly = false;
};
