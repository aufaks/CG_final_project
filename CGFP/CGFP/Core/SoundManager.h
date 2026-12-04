#pragma once
#include <string>

// 사운드: BGM, 효과음 재생 (FMOD Core API, ThirdParty/fmod)
// 소리 파일은 sound/<이름>.ogg / .mp3 / .wav. 어떤 이름을 쓰는지는 sound/README.md에 있다.
// 오디오 장치가 없거나 파일이 없으면 조용히 아무 소리도 내지 않는다.
class SoundManager {
public:
    static bool Init();
    static void Shutdown();
    static void Update(float deltaTime); // 페이드 진행, FMOD 갱신 (매 프레임)

    // 같은 곡이 이미 나오고 있으면 그대로 두고, 다른 곡이면 이전 곡을 줄이며 바꾼다
    static void PlayBGM(const std::string& name, float volume = 0.45f);
    static void StopBGM();
    static void SetBGMDucked(bool ducked); // 일시정지 중엔 BGM을 작게

    // 설정 창 음량 조절: 배경음악 / 효과음(반복음 포함) 전체 음량 (0~1)
    static void SetBGMVolume(float volume);
    static float GetBGMVolume();
    static void SetSFXVolume(float volume);
    static float GetSFXVolume();

    // pitchVariation: 같은 소리를 반복해도 덜 질리게 음높이를 ±비율만큼 흔든다
    static void PlaySFX(const std::string& name, float volume = 1.0f, float pitchVariation = 0.0f);
    // 불판 지글지글처럼 조건이 이어지는 동안 반복하는 소리. 매 프레임 불러도 된다
    static void SetLoop(const std::string& name, bool playing, float volume = 1.0f);
    static void StopAllLoops();
};
