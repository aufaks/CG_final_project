#pragma once
#include "Render/Texture.h"

#include <string>
#include <vector>

// 글자(한글 포함)를 텍스처로 만든다. Windows GDI로 그려서 흰 글자 + 알파로 올린다.
// 색은 UI에서 곱해서 정한다 (예: 그림자는 검정, 이름은 노랑).
// 글자를 바꿀 때만 다시 만들고, 매 프레임 만들지 않는다.
namespace TextTexture {
// fontPixels: 글자 높이(픽셀). 줄바꿈 없이 한 줄로 그린다
// charEdges가 있으면 글자마다 오른쪽 끝의 가로 위치(텍스처 u, 0~1)를 채운다. 대사를 한 글자씩 보여 줄 때 쓴다
// (글자 수 = UTF-8 코드 포인트 수, 한글은 한 글자가 하나)
bool Create(Texture& out, const std::string& utf8, int fontPixels, bool bold = false,
            std::vector<float>* charEdges = nullptr);
}
