#include <Windows.h> // GL 헤더보다 먼저

#include "Render/TextTexture.h"

#include <algorithm>
#include <iostream>
#include <vector>

namespace {
std::wstring ToWide(const std::string& utf8) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (length <= 0) return {};
    std::wstring wide(static_cast<size_t>(length) - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, wide.data(), length);
    return wide;
}
} // namespace

bool TextTexture::Create(Texture& out, const std::string& utf8, int fontPixels, bool bold,
                         std::vector<float>* charEdges) {
    if (charEdges) charEdges->clear();
    const std::wstring text = ToWide(utf8);
    if (text.empty() || fontPixels <= 0) return false;

    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return false;
    HFONT font = CreateFontW(-fontPixels, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH,
                             L"Malgun Gothic");
    HGDIOBJ oldFont = SelectObject(dc, font);

    RECT measure{ 0, 0, 0, 0 };
    DrawTextW(dc, text.c_str(), -1, &measure, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    const int pad = std::max(2, fontPixels / 8); // 글자 끝이 잘리지 않게 여백
    const int width = measure.right + pad * 2;
    const int height = measure.bottom + pad * 2;
    if (charEdges) {
        // 글자마다 누적 너비 (i번째 글자 오른쪽 끝까지)
        std::vector<INT> extents(text.size());
        SIZE total{};
        if (GetTextExtentExPointW(dc, text.c_str(), static_cast<int>(text.size()), 0, nullptr, extents.data(), &total)) {
            for (size_t i = 0; i < text.size(); ++i) {
                if (IS_LOW_SURROGATE(text[i])) continue; // 두 칸짜리 글자는 한 글자로 센다
                charEdges->push_back(static_cast<float>(pad + extents[i]) / static_cast<float>(width));
            }
        }
    }

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; // 위 줄부터
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool ok = false;
    if (bitmap && bits) {
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        std::fill_n(static_cast<unsigned char*>(bits), static_cast<size_t>(width) * height * 4, 0);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        RECT area{ pad, pad, pad + measure.right, pad + measure.bottom };
        DrawTextW(dc, text.c_str(), -1, &area, DT_SINGLELINE | DT_NOPREFIX);
        GdiFlush();

        // 검은 바탕의 흰 글자 → 흰색 + 밝기를 알파로. OpenGL은 아래 줄부터라 위아래를 뒤집는다
        const unsigned char* src = static_cast<const unsigned char*>(bits);
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
        for (int y = 0; y < height; ++y) {
            const unsigned char* row = src + static_cast<size_t>(y) * width * 4;
            unsigned char* dst = pixels.data() + static_cast<size_t>(height - 1 - y) * width * 4;
            for (int x = 0; x < width; ++x) {
                const unsigned char alpha = std::max({ row[x * 4 + 0], row[x * 4 + 1], row[x * 4 + 2] });
                dst[x * 4 + 0] = 255;
                dst[x * 4 + 1] = 255;
                dst[x * 4 + 2] = 255;
                dst[x * 4 + 3] = alpha;
            }
        }
        ok = out.CreateFromRGBA(pixels.data(), width, height);
        SelectObject(dc, oldBitmap);
    }
    if (!ok) std::cerr << "[TextTexture] 글자 텍스처를 만들지 못했습니다.\n";

    if (bitmap) DeleteObject(bitmap);
    SelectObject(dc, oldFont);
    DeleteObject(font);
    DeleteDC(dc);
    return ok;
}
