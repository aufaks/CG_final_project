#include "Core/SoundManager.h"

#include <fmod.hpp>
#include <fmod_errors.h>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <random>
#include <unordered_map>
#include <vector>

namespace {
constexpr float kBgmFadeSeconds = 0.8f;
constexpr float kLoopFadeSeconds = 0.15f;
constexpr float kDuckedBgm = 0.35f; // 일시정지 중 BGM 크기 비율
constexpr int kMaxChannels = 64;
const char* kExtensions[] = { ".ogg", ".mp3", ".wav" }; // 같은 이름이면 앞쪽 형식을 쓴다

// 크기를 부드럽게 바꾸는 반복 재생 채널 (BGM, 지글지글)
struct FadingChannel {
    FMOD::Channel* channel = nullptr;
    std::string name;
    float gain = 0.0f;
    float target = 0.0f;
    float fadeSeconds = 0.5f;
};

FMOD::System* fmodSystem = nullptr;
FMOD::ChannelGroup* bgmGroup = nullptr;
FMOD::ChannelGroup* sfxGroup = nullptr;
std::unordered_map<std::string, FMOD::Sound*> sounds; // nullptr = 파일이 없다 (다시 찾지 않는다)
FadingChannel bgm;
std::vector<FadingChannel> fadingOut; // 바뀌기 전 BGM, 꺼지는 중인 반복음
std::unordered_map<std::string, FadingChannel> loops;
bool bgmDucked = false;
float bgmMaster = 1.0f; // 설정 창에서 고른 음량
float sfxMaster = 1.0f;
float bgmVolume = 0.45f;
std::mt19937 random{ 1234u };

bool Check(FMOD_RESULT result, const char* what) {
    if (result == FMOD_OK) return true;
    std::cerr << "[Sound] " << what << " 실패: " << FMOD_ErrorString(result) << "\n";
    return false;
}

// sound/<이름>.ogg|.mp3|.wav 중 있는 파일을 연다. stream: 긴 곡은 통째로 읽지 않고 흘려 재생한다
FMOD::Sound* GetSound(const std::string& name, bool stream) {
    if (auto it = sounds.find(name); it != sounds.end()) return it->second;
    FMOD::Sound* sound = nullptr;
    for (const char* extension : kExtensions) {
        const std::string path = "sound/" + name + extension;
        if (!std::filesystem::exists(path)) continue;
        const FMOD_MODE mode = FMOD_DEFAULT | (stream ? FMOD_CREATESTREAM : FMOD_CREATESAMPLE);
        if (Check(fmodSystem->createSound(path.c_str(), mode, nullptr, &sound), path.c_str())) break;
        sound = nullptr;
    }
    if (!sound) std::cerr << "[Sound] sound/" << name << " (.ogg/.mp3/.wav) 파일이 없어 건너뜁니다.\n";
    sounds[name] = sound;
    return sound;
}

// 멈춘 상태로 만들고 크기·반복을 정한 뒤 재생한다 (처음 한 프레임이 큰 소리로 새지 않게)
FMOD::Channel* Start(FMOD::Sound* sound, FMOD::ChannelGroup* group, bool loop, float volume, float pitch = 1.0f) {
    FMOD::Channel* channel = nullptr;
    if (!Check(fmodSystem->playSound(sound, group, true, &channel), "playSound")) return nullptr;
    channel->setMode(loop ? FMOD_LOOP_NORMAL : FMOD_LOOP_OFF);
    if (loop) channel->setLoopCount(-1);
    channel->setVolume(volume);
    if (pitch != 1.0f) channel->setPitch(pitch);
    channel->setPaused(false);
    return channel;
}

void Stop(FadingChannel& fading) {
    if (fading.channel) fading.channel->stop(); // 이미 끝난 채널이면 오류만 돌려준다 (무시)
    fading.channel = nullptr;
}

// gain을 target 쪽으로 옮긴다. 0까지 줄었으면 true
bool Step(FadingChannel& fading, float deltaTime, float scale = 1.0f) {
    const float step = deltaTime / std::max(fading.fadeSeconds, 0.001f);
    if (fading.gain < fading.target) fading.gain = std::min(fading.target, fading.gain + step);
    else fading.gain = std::max(fading.target, fading.gain - step);
    if (fading.channel) fading.channel->setVolume(fading.gain * scale);
    return fading.gain <= 0.0f && fading.target <= 0.0f;
}
} // namespace

bool SoundManager::Init() {
    if (fmodSystem) return true;
    if (!Check(FMOD::System_Create(&fmodSystem), "FMOD 시스템 만들기")) {
        fmodSystem = nullptr;
        return false;
    }
    if (!Check(fmodSystem->init(kMaxChannels, FMOD_INIT_NORMAL, nullptr), "FMOD 시작 (오디오 장치)")) {
        std::cerr << "[Sound] 소리 없이 진행합니다.\n";
        fmodSystem->release();
        fmodSystem = nullptr;
        return false;
    }
    fmodSystem->createChannelGroup("bgm", &bgmGroup);
    fmodSystem->createChannelGroup("sfx", &sfxGroup);
    if (bgmGroup) bgmGroup->setVolume(bgmMaster);
    if (sfxGroup) sfxGroup->setVolume(sfxMaster);
    return true;
}

void SoundManager::Shutdown() {
    if (!fmodSystem) return;
    bgm = {};
    fadingOut.clear();
    loops.clear();
    for (auto& [name, sound] : sounds)
        if (sound) sound->release();
    sounds.clear();
    if (bgmGroup) bgmGroup->release();
    if (sfxGroup) sfxGroup->release();
    bgmGroup = sfxGroup = nullptr;
    fmodSystem->release(); // 남은 채널도 함께 멈춘다
    fmodSystem = nullptr;
}

void SoundManager::Update(float deltaTime) {
    if (!fmodSystem) return;
    if (bgm.channel) Step(bgm, deltaTime, bgmVolume * (bgmDucked ? kDuckedBgm : 1.0f));
    for (auto& fading : fadingOut) {
        if (Step(fading, deltaTime, fading.name.rfind("bgm", 0) == 0 ? bgmVolume : 1.0f)) Stop(fading);
    }
    fadingOut.erase(std::remove_if(fadingOut.begin(), fadingOut.end(),
        [](const FadingChannel& fading) { return !fading.channel; }), fadingOut.end());
    for (auto it = loops.begin(); it != loops.end();) {
        if (Step(it->second, deltaTime)) {
            Stop(it->second);
            it = loops.erase(it);
        } else {
            ++it;
        }
    }
    fmodSystem->update(); // 끝난 효과음 채널은 FMOD가 알아서 돌려받는다
}

void SoundManager::PlayBGM(const std::string& name, float volume) {
    if (!fmodSystem) return;
    bgmVolume = volume;
    if (bgm.channel && bgm.name == name) {
        bgm.target = 1.0f;
        return;
    }
    StopBGM();
    FMOD::Sound* sound = GetSound(name, true);
    if (!sound) return;
    bgm = {};
    bgm.channel = Start(sound, bgmGroup, true, 0.0f);
    bgm.name = name;
    bgm.target = 1.0f;
    bgm.fadeSeconds = kBgmFadeSeconds;
}

void SoundManager::StopBGM() {
    if (!bgm.channel) return;
    bgm.target = 0.0f;
    fadingOut.push_back(bgm);
    bgm = {};
}

void SoundManager::SetBGMDucked(bool ducked) {
    bgmDucked = ducked;
}

void SoundManager::SetBGMVolume(float volume) {
    bgmMaster = std::clamp(volume, 0.0f, 1.0f);
    if (bgmGroup) bgmGroup->setVolume(bgmMaster);
}

float SoundManager::GetBGMVolume() { return bgmMaster; }

void SoundManager::SetSFXVolume(float volume) {
    sfxMaster = std::clamp(volume, 0.0f, 1.0f);
    if (sfxGroup) sfxGroup->setVolume(sfxMaster);
}

float SoundManager::GetSFXVolume() { return sfxMaster; }

void SoundManager::PlaySFX(const std::string& name, float volume, float pitchVariation) {
    if (!fmodSystem) return;
    FMOD::Sound* sound = GetSound(name, false);
    if (!sound) return;
    float pitch = 1.0f;
    if (pitchVariation > 0.0f) pitch = std::uniform_real_distribution<float>(1.0f - pitchVariation, 1.0f + pitchVariation)(random);
    Start(sound, sfxGroup, false, volume, pitch); // 채널이 모자라면 FMOD가 우선순위 낮은 소리를 끊는다
}

void SoundManager::SetLoop(const std::string& name, bool playing, float volume) {
    if (!fmodSystem) return;
    auto it = loops.find(name);
    if (!playing) {
        if (it != loops.end()) it->second.target = 0.0f;
        return;
    }
    if (it == loops.end()) {
        FMOD::Sound* sound = GetSound(name, false);
        if (!sound) return;
        FadingChannel fading;
        fading.channel = Start(sound, sfxGroup, true, 0.0f);
        if (!fading.channel) return;
        fading.name = name;
        fading.fadeSeconds = kLoopFadeSeconds;
        it = loops.emplace(name, fading).first;
    }
    it->second.target = volume;
}

void SoundManager::StopAllLoops() {
    for (auto& [name, fading] : loops) fading.target = 0.0f;
}
