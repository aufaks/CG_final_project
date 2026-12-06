#version 330 core

in vec3 vNormal;
in vec2 vUV;
in vec3 vWorldPosition;

uniform vec3 uColor;
uniform vec3 uLightDirection;
uniform bool uReferenceLighting;
uniform float uOpacity;
uniform sampler2D uTexture;
uniform bool uUseTexture;
uniform bool uUnlit; // 조명 없이 텍스처·색 그대로 (빌보드 아이콘). 쓴 뒤 false로 되돌린다
// 켜면 법선을 uLightFrame으로 돌린 공간에서 조명을 계산한다 (머리 위 주문 버거를 주문표 속 버거와 같은 조명으로). 쓴 뒤 끈다
uniform bool uUseLightFrame;
uniform mat4 uLightFrame;
uniform float uFillTop; // uUnlit일 때만: 텍스처 세로 좌표가 이보다 위인 픽셀은 버린다 (1 = 다 그림). 남은 시간 표시용

uniform bool uUsePrettyBurgerTint;
uniform vec3 uPrettyBurgerTint;
uniform float uOutdoorNightBlend;
uniform vec3 uMainInteriorMin;
uniform vec3 uMainInteriorMax;
uniform vec3 uStorageInteriorMin;
uniform vec3 uStorageInteriorMax;

out vec4 FragColor;

bool insideRoom(vec3 lower, vec3 upper)
{
    return all(greaterThanEqual(vWorldPosition, lower)) && all(lessThanEqual(vWorldPosition, upper));
}

void main()
{
    vec3 normal = normalize(vNormal);
    if (uReferenceLighting && !gl_FrontFacing) normal = -normal;
    if (uUseLightFrame) normal = normalize(mat3(uLightFrame) * normal);

    float diffuse = max(dot(normal, normalize(-uLightDirection)), 0.0);
    vec3 illumination = vec3(0.22 + diffuse * 0.78);
    if (uReferenceLighting) {
        // 부드러운 푸른 주변광과 따뜻한 주광으로 Sketchfab 실내 미리보기의 조명을 표현한다.
        float skyAmount = clamp(normal.y * 0.5 + 0.5, 0.0, 1.0);
        vec3 ambient = mix(vec3(0.25, 0.21, 0.17), vec3(0.38, 0.54, 0.68), skyAmount);
        vec3 keyLight = vec3(0.58, 0.52, 0.42) * diffuse;
        illumination = min(ambient + keyLight, vec3(1.0));
    }

    vec4 albedo = uUseTexture ? texture(uTexture, vUV) : vec4(1.0);
    if (uUnlit) {
        // 투명한 픽셀은 깊이도 쓰지 않게 버린다 (뒤의 손님·벽이 네모로 가려지지 않게)
        if (albedo.a * uOpacity < 0.05 || vUV.y > uFillTop) discard;
        illumination = vec3(1.0);
    }
    if (!uUnlit && uOutdoorNightBlend > 0.0 &&
        !insideRoom(uMainInteriorMin, uMainInteriorMax) &&
        !insideRoom(uStorageInteriorMin, uStorageInteriorMax)) {
        illumination *= mix(vec3(1.0), vec3(0.24, 0.34, 0.48), uOutdoorNightBlend);
    }
    vec3 surfaceColor = uColor * albedo.rgb;
    if (uUsePrettyBurgerTint) {
        float textureLight = dot(surfaceColor, vec3(0.2126, 0.7152, 0.0722));
        surfaceColor = uPrettyBurgerTint * mix(0.52, 1.0, textureLight);
    }
    FragColor = vec4(surfaceColor * illumination, albedo.a * uOpacity);
}
