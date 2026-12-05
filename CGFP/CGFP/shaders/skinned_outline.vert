#version 330 core
// 뼈대 애니메이션 캐릭터(손님)의 조준 외곽선. 프래그먼트는 outline.frag(흰색)를 같이 쓴다.
// uExpand = 0이면 몸 그대로(스텐실에 표시), 양수면 정점을 법선 방향으로 그만큼(월드) 부풀린다.
invariant gl_Position;
layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aNormal;
layout (location = 3) in uvec4 aJoints;
layout (location = 4) in vec4 aWeights;

const int MAX_BONES = 64; // SkinnedModel::kMaxBones와 같아야 한다
uniform mat4 uBones[MAX_BONES];
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform float uExpand;

void main()
{
    mat4 skin = aWeights.x * uBones[aJoints.x] + aWeights.y * uBones[aJoints.y] +
                aWeights.z * uBones[aJoints.z] + aWeights.w * uBones[aJoints.w];
    mat4 model = uModel * skin;
    vec4 worldPosition = model * vec4(aPosition, 1.0);
    vec3 normal = mat3(transpose(inverse(model))) * aNormal;
    if (uExpand > 0.0 && dot(normal, normal) > 0.0) worldPosition.xyz += normalize(normal) * uExpand;
    gl_Position = uProjection * uView * worldPosition;
}
