#include "Core/SoundManager.h"

#include <Windows.h>
#include <xaudio2.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "xaudio2.lib")

namespace {
constexpr float kBgmFadeSeconds = 0.8f;
constexpr float kLoopFadeSeconds = 0.15f;
constexpr float kDuckedBgm = 0.35f; // 일시정지 중 BGM 크기 비율
constexpr size_t kMaxSfxVoices = 24;

struct Clip {
    WAVEFORMATEX format{};
    std::vector<BYTE> data;
};

// 크기를 부드럽게 바꾸는 반복 재생 목소리 (BGM, 지글지글)
struct FadingVoice {
    IXAudio2SourceVoice* voice = nullptr;
    std::string name;
    float gain = 0.0f;
    float target = 0.0f;
    float fadeSeconds = 0.5f;
};

IXAudio2* engine = nullptr;
IXAudio2MasteringVoice* master = nullptr;
std::unordered_map<std::string, std::unique_ptr<Clip>> clips;
std::vector<IXAudio2SourceVoice*> sfxVoices;
FadingVoice bgm;
std::vector<FadingVoice> fadingOut; // 바뀌기 전 BGM, 꺼지는 중인 반복음
std::unordered_map<std::string, FadingVoice> loops;
bool bgmDucked = false;
float bgmVolume = 0.45f;
std::mt19937 random{ 1234u };

bool ReadWav(const std::string& path, Clip& clip) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::vector<BYTE> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) || std::memcmp(bytes.data() + 8, "WAVE", 4)) return false;
    bool hasFormat = false;
    size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        uint32_t size = 0;
        std::memcpy(&size, bytes.data() + pos + 4, 4);
        const BYTE* body = bytes.data() + pos + 8;
        if (pos + 8 + size > bytes.size()) size = static_cast<uint32_t>(bytes.size() - pos - 8);
        if (!std::memcmp(bytes.data() + pos, "fmt ", 4) && size >= 16) {
            std::memcpy(&clip.format, body, 16);
            clip.format.cbSize = 0;
            hasFormat = true;
        } else if (!std::memcmp(bytes.data() + pos, "data", 4)) {
            clip.data.assign(body, body + size);
        }
        pos += 8 + size + (size & 1);
    }
    return hasFormat && clip.format.wFormatTag == WAVE_FORMAT_PCM && !clip.data.empty();
}

const Clip* GetClip(const std::string& name) {
    auto it = clips.find(name);
    if (it != clips.end()) return it->second.get();
    auto clip = std::make_unique<Clip>();
    if (!ReadWav("sound/" + name + ".wav", *clip)) {
        std::cerr << "[Sound] sound/" << name << ".wav를 읽지 못했습니다.\n";
        clip.reset(); // 다음에도 다시 읽지 않도록 빈 항목으로 남긴다
    }
    return (clips[name] = std::move(clip)).get();
}

IXAudio2SourceVoice* StartVoice(const Clip& clip, bool loop, float volume, float pitch = 1.0f) {
    IXAudio2SourceVoice* voice = nullptr;
    if (FAILED(engine->CreateSourceVoice(&voice, &clip.format))) return nullptr;
    XAUDIO2_BUFFER buffer{};
    buffer.AudioBytes = static_cast<UINT32>(clip.data.size());
    buffer.pAudioData = clip.data.data();
    buffer.Flags = XAUDIO2_END_OF_STREAM;
    if (loop) buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
    if (FAILED(voice->SubmitSourceBuffer(&buffer))) {
        voice->DestroyVoice();
        return nullptr;
    }
    voice->SetVolume(volume);
    if (pitch != 1.0f) voice->SetFrequencyRatio(pitch);
    voice->Start();
    return voice;
}

void Destroy(FadingVoice& fading) {
    if (fading.voice) fading.voice->DestroyVoice();
    fading.voice = nullptr;
}

// gain을 target 쪽으로 옮긴다. 0까지 줄었으면 true
bool Step(FadingVoice& fading, float deltaTime, float scale = 1.0f) {
    const float step = deltaTime / std::max(fading.fadeSeconds, 0.001f);
    if (fading.gain < fading.target) fading.gain = std::min(fading.target, fading.gain + step);
    else fading.gain = std::max(fading.target, fading.gain - step);
    if (fading.voice) fading.voice->SetVolume(fading.gain * scale);
    return fading.gain <= 0.0f && fading.target <= 0.0f;
}
} // namespace

bool SoundManager::Init() {
    if (engine) return true;
    if (FAILED(XAudio2Create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR))) {
        std::cerr << "[Sound] XAudio2를 시작하지 못했습니다. 소리 없이 진행합니다.\n";
        engine = nullptr;
        return false;
    }
    if (FAILED(engine->CreateMasteringVoice(&master))) {
        std::cerr << "[Sound] 오디오 장치를 열지 못했습니다. 소리 없이 진행합니다.\n";
        engine->Release();
        engine = nullptr;
        master = nullptr;
        return false;
    }
    return true;
}

void SoundManager::Shutdown() {
    if (!engine) return;
    for (auto* voice : sfxVoices) voice->DestroyVoice();
    sfxVoices.clear();
    Destroy(bgm);
    bgm = {};
    for (auto& fading : fadingOut) Destroy(fading);
    fadingOut.clear();
    for (auto& [name, fading] : loops) Destroy(fading);
    loops.clear();
    if (master) master->DestroyVoice();
    master = nullptr;
    engine->Release();
    engine = nullptr;
    clips.clear(); // 목소리를 다 없앤 뒤에 버퍼를 놓는다
}

void SoundManager::Update(float deltaTime) {
    if (!engine) return;
    // 다 재생한 효과음 정리
    sfxVoices.erase(std::remove_if(sfxVoices.begin(), sfxVoices.end(), [](IXAudio2SourceVoice* voice) {
        XAUDIO2_VOICE_STATE state{};
        voice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (state.BuffersQueued > 0) return false;
        voice->DestroyVoice();
        return true;
    }), sfxVoices.end());

    if (bgm.voice) Step(bgm, deltaTime, bgmVolume * (bgmDucked ? kDuckedBgm : 1.0f));
    for (auto& fading : fadingOut) {
        if (Step(fading, deltaTime, fading.name.rfind("bgm", 0) == 0 ? bgmVolume : 1.0f)) Destroy(fading);
    }
    fadingOut.erase(std::remove_if(fadingOut.begin(), fadingOut.end(),
        [](const FadingVoice& fading) { return !fading.voice; }), fadingOut.end());
    for (auto it = loops.begin(); it != loops.end();) {
        if (Step(it->second, deltaTime)) {
            Destroy(it->second);
            it = loops.erase(it);
        } else {
            ++it;
        }
    }
}

void SoundManager::PlayBGM(const std::string& name, float volume) {
    if (!engine) return;
    bgmVolume = volume;
    if (bgm.voice && bgm.name == name) {
        bgm.target = 1.0f;
        return;
    }
    StopBGM();
    const Clip* clip = GetClip(name);
    if (!clip) return;
    bgm = {};
    bgm.voice = StartVoice(*clip, true, 0.0f);
    bgm.name = name;
    bgm.target = 1.0f;
    bgm.fadeSeconds = kBgmFadeSeconds;
}

void SoundManager::StopBGM() {
    if (!bgm.voice) return;
    bgm.target = 0.0f;
    fadingOut.push_back(bgm);
    bgm = {};
}

void SoundManager::SetBGMDucked(bool ducked) {
    bgmDucked = ducked;
}

void SoundManager::PlaySFX(const std::string& name, float volume, float pitchVariation) {
    if (!engine) return;
    const Clip* clip = GetClip(name);
    if (!clip) return;
    if (sfxVoices.size() >= kMaxSfxVoices) { // 너무 많이 겹치면 가장 오래된 소리를 끊는다
        sfxVoices.front()->DestroyVoice();
        sfxVoices.erase(sfxVoices.begin());
    }
    float pitch = 1.0f;
    if (pitchVariation > 0.0f) pitch = std::uniform_real_distribution<float>(1.0f - pitchVariation, 1.0f + pitchVariation)(random);
    if (auto* voice = StartVoice(*clip, false, volume, pitch)) sfxVoices.push_back(voice);
}

void SoundManager::SetLoop(const std::string& name, bool playing, float volume) {
    if (!engine) return;
    auto it = loops.find(name);
    if (!playing) {
        if (it != loops.end()) it->second.target = 0.0f;
        return;
    }
    if (it == loops.end()) {
        const Clip* clip = GetClip(name);
        if (!clip) return;
        FadingVoice fading;
        fading.voice = StartVoice(*clip, true, 0.0f);
        if (!fading.voice) return;
        fading.name = name;
        fading.fadeSeconds = kLoopFadeSeconds;
        it = loops.emplace(name, fading).first;
    }
    it->second.target = volume;
}

void SoundManager::StopAllLoops() {
    for (auto& [name, fading] : loops) fading.target = 0.0f;
}
