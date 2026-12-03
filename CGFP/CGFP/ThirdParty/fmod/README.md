# FMOD Core API

게임 소리(Core/SoundManager.cpp)는 FMOD Core API로 재생한다.
FMOD Engine(Windows) 설치본에서 아래 파일을 이 폴더로 복사한다.

| 여기 | 설치 폴더 (`C:\Program Files (x86)\FMOD SoundSystem\FMOD Studio API Windows\api\core\`) |
|---|---|
| `inc\*.h`, `inc\*.hpp` | `inc\` |
| `lib\x64\fmod_vc.lib`, `lib\x64\fmod.dll` | `lib\x64\` |

빌드하면 `fmod.dll`이 실행 파일 옆(`x64\<구성>\`)으로 복사된다.
