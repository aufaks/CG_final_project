# 작업 지침

## 모델링·애니메이션은 반드시 Blender MCP로

- 모델링과 애니메이션 작업(메시 수정, 리깅, 스키닝 가중치, 포즈, 키프레임, 애니메이션 클립 제작·수정)은 **반드시 Blender MCP(`blender` MCP 서버)를 통해 Blender 안에서** 진행한다.
- glTF·OBJ 파일을 Python 스크립트로 직접 고치거나, 게임 코드에서 뼈 회전을 덧씌워 동작을 바꾸는 방식으로 대신하지 않는다. 그런 방법이 꼭 필요해 보이면 먼저 사용자에게 묻는다.
- 작업 결과는 Blender에서 기존 경로(예: `CGFP/CGFP/obj/mixamo/anim/<캐릭터>.gltf`)로 내보내고, 게임 캡처 모드(`CGFP_CAPTURE` 환경 변수)로 실제 화면을 확인한다.

### Blender MCP 연결

- Blender: `C:\Program Files\Blender Foundation\Blender 5.3\blender.exe`
- MCP 서버: Claude Code 사용자 설정에 `blender`로 등록됨 (`uvx blender-mcp`, uvx 경로 `C:\Users\user\AppData\Roaming\Python\Python313\Scripts\uvx.exe`)
- Blender 애드온: `%APPDATA%\Blender Foundation\Blender\5.3\scripts\addons\blender_mcp.py` (켜져 있음). Blender를 켜면 `localhost:9876`에서 서버가 자동으로 시작된다.
- 작업 전에 Blender가 켜져 있고 MCP가 연결되는지 확인한다. 연결되지 않으면 사용자에게 Blender를 켜거나 3D 뷰 사이드바(N) → BlenderMCP 탭에서 서버를 시작해 달라고 요청한다.
