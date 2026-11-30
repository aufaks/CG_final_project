"""스키닝 glTF에서 한쪽 팔(소매·팔·손)을 반대쪽으로 거울 복사해 양팔 모양을 똑같이 만든다.

스폰지밥 원본 OBJ는 양팔이 대칭이 아니다 (오른손은 주먹, 왼손은 손가락을 편 채로 키의 약 5% 더 길고,
소매가 붙는 위치도 다르다). 뼈대는 거울 대칭이라 팔 각도를 맞춰도 왼팔이 처지고 소매가 어긋나 보인다.
→ 원본 쪽 팔 정점(가장 큰 가중치가 그 팔·손 뼈인 정점)으로만 이루어진 삼각형을 X축 거울로 복사해
  반대쪽 뼈에 붙이고, 반대쪽 원래 팔 삼각형은 지운다. 팔과 몸통을 잇는 경계 삼각형은 그대로 둔다.
→ 끝으로 반대쪽 정점 중 거울 위치에 짝이 있는 정점은 가중치를 짝에서 그대로 가져와 좌우 가중치를 똑같이 만들고,
  팔 관절보다 바깥(소매) 정점의 어깨 가중치는 팔 뼈로 옮긴다 (게임은 어깨를 고정하고 팔만 돌리므로 소매가 꺾이지 않게).

거울은 바인드 자세 공간(모든 관절이 G_rest * IBM = 같은 행렬 B)에서 한다: p' = B⁻¹ · S · B · p, S = diag(-1, 1, 1)

실행 (CGFP 폴더에서):
    python tools/mirror_arm_gltf.py CGFP/obj/mixamo/anim/SpongeBob.gltf --from Right
mixamo_to_gltf.py로 glTF를 다시 만들면 이 단계도 다시 실행해야 한다. 같은 파일에 여러 번 실행해도 결과는 같다.
"""
import argparse
import json
import os

import numpy as np

COMPONENT = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8}
WIDTH = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}
ARM_BONES = ('Arm', 'ForeArm', 'Hand')  # 'Hand'로 시작하는 손가락 뼈도 포함
WEIGHT_MATCH_RATIO = 0.004  # 거울 짝 정점으로 볼 거리 (키 대비, 키 1.6이면 약 0.006)


def read_accessor(gltf, blob, index):
    acc = gltf['accessors'][index]
    view = gltf['bufferViews'][acc['bufferView']]
    dtype = COMPONENT[acc['componentType']]
    width = WIDTH[acc['type']]
    offset = view.get('byteOffset', 0) + acc.get('byteOffset', 0)
    stride = view.get('byteStride', 0)
    if stride and stride != width * np.dtype(dtype).itemsize:
        raise SystemExit('interleaved buffer views are not supported')
    return np.frombuffer(blob, dtype, count=acc['count'] * width, offset=offset).reshape(acc['count'], width).copy()


def node_matrices(gltf):
    nodes = gltf['nodes']
    parent = [-1] * len(nodes)
    for i, n in enumerate(nodes):
        for c in n.get('children', []):
            parent[c] = i
    local = []
    for n in nodes:
        m = np.eye(4)
        if 'matrix' in n:
            m = np.array(n['matrix'], float).reshape(4, 4).T
        else:
            x, y, z, w = n.get('rotation', [0, 0, 0, 1])
            r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                          [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
            m[:3, :3] = r * np.array(n.get('scale', [1, 1, 1]), float)
            m[:3, 3] = n.get('translation', [0, 0, 0])
        local.append(m)
    world = [None] * len(nodes)

    def get(i):
        if world[i] is None:
            world[i] = local[i] if parent[i] < 0 else get(parent[i]) @ local[i]
        return world[i]

    return [get(i) for i in range(len(nodes))]


def short(name):
    return name.split(':')[-1]


def is_arm(name, side):
    s = short(name)
    return any(s == side + b for b in ARM_BONES) or s.startswith(side + 'Hand')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('gltf')
    ap.add_argument('--from', dest='source', choices=('Left', 'Right'), default='Right',
                    help='모양을 가져올 쪽 팔 (기본: Right)')
    args = ap.parse_args()
    source = args.source
    target = 'Left' if source == 'Right' else 'Right'

    folder = os.path.dirname(os.path.abspath(args.gltf))
    gltf = json.load(open(args.gltf, encoding='utf-8'))
    bin_path = os.path.join(folder, gltf['buffers'][0]['uri'])
    blob = open(bin_path, 'rb').read()

    prim = gltf['meshes'][0]['primitives'][0]
    attr = prim['attributes']
    pos = read_accessor(gltf, blob, attr['POSITION']).astype(float)
    nrm = read_accessor(gltf, blob, attr['NORMAL']).astype(float)
    uv = read_accessor(gltf, blob, attr['TEXCOORD_0'])
    joints = read_accessor(gltf, blob, attr['JOINTS_0']).astype(int)
    weights = read_accessor(gltf, blob, attr['WEIGHTS_0'])
    tris = read_accessor(gltf, blob, prim['indices']).astype(int).reshape(-1, 3)

    skin = gltf['skins'][0]
    skin_nodes = skin['joints']
    names = [gltf['nodes'][j].get('name', '') for j in skin_nodes]
    ibm = read_accessor(gltf, blob, skin['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)
    world = node_matrices(gltf)

    # 바인드 자세 공간: 어느 관절이든 G_rest * IBM이 같아야 한다
    bind = [world[n] @ ibm[k] for k, n in enumerate(skin_nodes)]
    B = bind[0]
    spread = max(np.abs(b - B).max() for b in bind)
    if spread > 1e-3:
        raise SystemExit(f'joints disagree on the bind space (max diff {spread:.4f}); cannot mirror safely')
    mirror = np.linalg.inv(B) @ np.diag([-1.0, 1.0, 1.0, 1.0]) @ B

    # 관절 거울 짝: LeftX <-> RightX, 나머지는 자기 자신
    by_name = {short(n): k for k, n in enumerate(names)}
    remap = np.arange(len(names))
    for k, n in enumerate(names):
        s = short(n)
        for a, b in (('Left', 'Right'), ('Right', 'Left')):
            if s.startswith(a) and b + s[len(a):] in by_name:
                remap[k] = by_name[b + s[len(a):]]


    def sleeve_to_arm(pos, joints, weights):
        """소매를 팔 뼈에만: 팔 관절보다 바깥(소매·팔) 정점에 섞인 어깨 가중치를 같은 쪽 팔 뼈로 옮긴다.
        게임은 어깨를 바인드 자세로 고정하고 팔만 내리므로, 어깨 가중치가 남은 소매 정점은 옆으로 끌려 소매가 꺾여 보인다.
        팔 정점 분류보다 먼저 해야 여러 번 실행해도 같은 결과가 나온다."""
        bind_x = (np.c_[pos, np.ones(len(pos))] @ B.T)[:, 0]
        moved = 0
        for side, sign in (('Left', 1.0), ('Right', -1.0)):
            shoulder, upper = by_name.get(side + 'Shoulder'), by_name.get(side + 'Arm')
            if shoulder is None or upper is None:
                continue
            joint_x = abs(world[skin_nodes[upper]][0, 3])  # 팔 관절의 X (바인드 공간 = 노드 전역 공간)
            lower = by_name.get(side + 'ForeArm')
            for v in np.where(bind_x * sign >= joint_x)[0]:
                slots = np.where((joints[v] == shoulder) & (weights[v] > 0))[0]
                if len(slots) == 0:
                    continue
                # 이미 팔 뼈가 절반 이상인 정점만 소매로 본다 (셔츠·바지 옆면은 어깨·엉덩이 쪽이라 건드리지 않는다)
                arm_weight = weights[v, (joints[v] == upper) | (joints[v] == lower)].sum()
                if arm_weight < 0.5:
                    continue
                amount = weights[v, slots].sum()
                weights[v, slots] = 0.0
                arm_slot = np.where(joints[v] == upper)[0]
                if len(arm_slot):
                    weights[v, arm_slot[0]] += amount
                else:
                    joints[v, slots[0]] = upper
                    weights[v, slots[0]] = amount
                moved += 1
        print(f'sleeve weights: shoulder influence moved to the arm bone on {moved} vertices')

    sleeve_to_arm(pos, joints, weights)

    dominant = joints[np.arange(len(joints)), weights.argmax(1)]
    src_vert = np.array([is_arm(names[d], source) for d in dominant])
    dst_vert = np.array([is_arm(names[d], target) for d in dominant])
    src_tri = src_vert[tris].all(1)
    dst_tri = dst_vert[tris].all(1)
    print(f'{source} arm triangles: {src_tri.sum()}, {target} arm triangles removed: {dst_tri.sum()}')

    # 원본 쪽 팔 정점을 거울 복사
    used = np.unique(tris[src_tri])
    new_index = {v: len(pos) + i for i, v in enumerate(used)}
    hp = np.c_[pos[used], np.ones(len(used))]
    m_pos = (hp @ mirror.T)[:, :3]
    lin = mirror[:3, :3]
    m_nrm = nrm[used] @ np.linalg.inv(lin)  # 법선은 역전치로 옮긴다 (n · M⁻¹ = (M⁻ᵀ n)ᵀ)
    m_nrm /= np.linalg.norm(m_nrm, axis=1, keepdims=True) + 1e-12
    m_joints = remap[joints[used]]
    new_tris = np.vectorize(new_index.get)(tris[src_tri])[:, ::-1]  # 거울이라 감는 방향을 뒤집는다

    keep = tris[~dst_tri]
    pos = np.vstack([pos, m_pos])
    nrm = np.vstack([nrm, m_nrm])
    uv = np.vstack([uv, uv[used]])
    joints = np.vstack([joints, m_joints])
    weights = np.vstack([weights, weights[used]])
    tris = np.vstack([keep, new_tris])

    # 쓰지 않게 된 정점(지운 팔)은 버리고 번호를 다시 매긴다 (여러 번 실행해도 커지지 않게)
    alive = np.unique(tris)
    renum = -np.ones(len(pos), int)
    renum[alive] = np.arange(len(alive))
    pos, nrm, uv, joints, weights = pos[alive], nrm[alive], uv[alive], joints[alive], weights[alive]
    tris = renum[tris]

    # 가중치 좌우 대칭: 반대쪽(target) 정점마다 바인드 공간에서 거울 위치에 원본 쪽 정점이 있으면
    # 그 정점의 가중치를 짝 관절로 바꿔 그대로 쓴다. 어깨·소매 뿌리처럼 팔 복사에서 빠진 경계 정점까지 맞춘다
    bind_pos = (np.c_[pos, np.ones(len(pos))] @ B.T)[:, :3]
    height = bind_pos[:, 1].max() - bind_pos[:, 1].min()
    tolerance = height * WEIGHT_MATCH_RATIO
    target_sign = 1.0 if target == 'Left' else -1.0  # Mixamo: 왼쪽 관절이 +X
    side_x = bind_pos[:, 0] * target_sign
    targets = np.where(side_x > tolerance)[0]
    sources = np.where(side_x < -tolerance)[0]
    mirrored = bind_pos[sources] * np.array([-1.0, 1.0, 1.0])
    matched = 0
    for v in targets:
        d = np.linalg.norm(mirrored - bind_pos[v], axis=1)
        k = d.argmin()
        if d[k] <= tolerance:
            s = sources[k]
            joints[v] = remap[joints[s]]
            weights[v] = weights[s]
            matched += 1
    print(f'symmetric weights: {matched} of {len(targets)} {target}-side vertices copied from their mirror')

    sleeve_to_arm(pos, joints, weights)

    if len(pos) > 65535:
        raise SystemExit('too many vertices for 16-bit indices')

    arrays = {
        attr['POSITION']: pos.astype(np.float32),
        attr['NORMAL']: nrm.astype(np.float32),
        attr['TEXCOORD_0']: uv.astype(np.float32),
        attr['JOINTS_0']: joints.astype(COMPONENT[gltf['accessors'][attr['JOINTS_0']]['componentType']]),
        attr['WEIGHTS_0']: weights.astype(np.float32),
        prim['indices']: tris.reshape(-1).astype(COMPONENT[gltf['accessors'][prim['indices']]['componentType']]),
    }
    replaced_views = {gltf['accessors'][a]['bufferView']: a for a in arrays}

    # 버퍼를 다시 쓴다: 바뀐 뷰는 새 데이터로, 나머지는 원래 바이트 그대로 (4바이트 정렬)
    out = bytearray()
    for vi, view in enumerate(gltf['bufferViews']):
        if vi in replaced_views:
            data = arrays[replaced_views[vi]].tobytes()
        else:
            start = view.get('byteOffset', 0)
            data = blob[start:start + view['byteLength']]
        while len(out) % 4:
            out.append(0)
        view['byteOffset'] = len(out)
        view['byteLength'] = len(data)
        out += data
    gltf['buffers'][0]['byteLength'] = len(out)
    for a, arr in arrays.items():
        acc = gltf['accessors'][a]
        acc['count'] = len(arr) if acc['type'] != 'SCALAR' else arr.size
        acc.pop('byteOffset', None)
        if a == attr['POSITION']:
            acc['min'] = pos.min(0).tolist()
            acc['max'] = pos.max(0).tolist()

    open(bin_path, 'wb').write(bytes(out))
    # Blender glTF 내보내기와 같은 서식 (탭 들여쓰기) — 다시 실행해도 diff가 작게
    json.dump(gltf, open(args.gltf, 'w', encoding='utf-8'), indent='\t', separators=(',', ':'), ensure_ascii=False)
    print(f'wrote {args.gltf}: {len(pos)} vertices, {len(tris)} triangles')


if __name__ == '__main__':
    main()
