#include "Event/Cutscene.h"

#include <algorithm>

namespace {
// UTF-8 문자열의 글자 수 (한글 한 글자 = 1)
int CountCharacters(const std::string& utf8) {
    int count = 0;
    for (unsigned char c : utf8)
        if ((c & 0xC0) != 0x80) ++count;
    return count;
}
} // namespace

void Cutscene::Clear() {
    shots.clear();
    lines.clear();
    duration = 0.0f;
    time = 0.0f;
    fastForwardUntil = -1.0f;
    holding = -1;
    playing = false;
    started = false;
}

void Cutscene::Start() {
    std::sort(shots.begin(), shots.end(), [](const Shot& a, const Shot& b) { return a.StartTime() < b.StartTime(); });
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.start < b.start; });
    for (Line& line : lines) line.revealed = line.passed = false;
    time = 0.0f;
    fastForwardUntil = -1.0f;
    holding = -1;
    playing = true;
    started = true;
}

float Cutscene::Update(float deltaTime) {
    if (!playing) return 0.0f;
    if (holding >= 0) {
        holdClock += deltaTime;
        return 0.0f;
    }
    float step = deltaTime;
    if (fastForwardUntil > time) {
        step = std::min(deltaTime * fastForwardScale, fastForwardUntil - time);
        if (time + step >= fastForwardUntil) fastForwardUntil = -1.0f;
    }
    // 대사 끝(조금 전)을 지나가게 되면 거기서 멈추고 Enter를 기다린다
    if (waitForInput) {
        for (size_t i = 0; i < lines.size(); ++i) {
            const float holdAt = std::max(lines[i].start, lines[i].end - kHoldMargin);
            if (!lines[i].passed && time <= holdAt && time + step >= holdAt) {
                step = holdAt - time;
                holding = static_cast<int>(i);
                holdClock = 0.0f;
                fastForwardUntil = -1.0f;
                break;
            }
        }
    }
    time += step;
    if (time >= duration) {
        time = duration;
        playing = false;
    }
    return step;
}

void Cutscene::Advance() {
    if (!playing) return;
    // 1) 글자가 덜 나온 대사가 있으면 한 번에 다 보여 준다
    for (Line& line : lines) {
        if (time >= line.start && time < line.end && !line.revealed && RevealRatio(line) < 1.0f) {
            line.revealed = true;
            return;
        }
    }
    // 2) 지금 대사를 넘기고 다음 대사(없으면 끝)까지 빨리 감는다
    for (Line& line : lines)
        if (time >= line.start && time < line.end) line.passed = line.revealed = true; // 넘긴 대사는 끝까지 다 보인 채로 사라진다
    holding = -1;
    FastForwardToNextLine();
}

void Cutscene::FastForwardToNextLine() {
    float next = duration;
    for (const Line& line : lines)
        if (line.start > time + 0.01f) { next = line.start; break; }
    fastForwardUntil = next;
}

void Cutscene::Skip() {
    if (!playing) return;
    time = duration;
    playing = false;
}

void Cutscene::ApplyCamera(Camera& camera) const {
    const Shot* current = nullptr;
    for (const Shot& shot : shots)
        if (shot.StartTime() <= time || !current) current = &shot;
    if (!current) return;
    camera.position = Spline::EvaluateTimed(current->position, time);
    camera.lookAt = Spline::EvaluateTimed(current->target, time);
    camera.useLookAt = true;
    camera.fovDegrees = current->fovDegrees;
}

const Cutscene::Line* Cutscene::CurrentLine() const {
    for (const Line& line : lines)
        if (time >= line.start && time < line.end) return &line;
    return nullptr;
}

void Cutscene::ScaleTime(float factor) {
    for (Shot& shot : shots) {
        for (Spline::TimedKey& key : shot.position) key.time *= factor;
        for (Spline::TimedKey& key : shot.target) key.time *= factor;
    }
    for (Line& line : lines) {
        line.start *= factor;
        line.end *= factor;
    }
    duration *= factor;
}

float Cutscene::RevealTime(const Line& line) const {
    const bool held = holding >= 0 && &lines[static_cast<size_t>(holding)] == &line;
    return time - line.start + (held ? holdClock : 0.0f);
}

float Cutscene::RevealedCharacters(const Line& line) const {
    if (line.revealed) return 1.0e6f;
    return std::max(0.0f, RevealTime(line) * charactersPerSecond);
}

float Cutscene::RevealRatio(const Line& line) const {
    if (line.revealed) return 1.0f;
    const int count = std::max(1, CountCharacters(line.text));
    return std::clamp(RevealTime(line) * charactersPerSecond / static_cast<float>(count), 0.0f, 1.0f);
}
