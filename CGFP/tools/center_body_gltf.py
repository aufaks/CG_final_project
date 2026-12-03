"""스키닝 glTF에서 팔을 뺀 몸통·다리 메시를 뼈대의 좌우 중심선(바인드 공간 x = 0)에 맞춘다.

스폰지밥은 Mixamo 자동 리깅에서 뼈대(엉덩이·척추·어깨·다리)는 x = 0을 중심으로 정확히 대칭인데,
몸통·다리 메시는 x = +0.041 쪽으로 치우쳐 있다. 팔은 mirror_arm_gltf.py가 뼈대 기준(x = 0)으로 거울 복사했으므로
몸통을 기준으로 보면 한쪽 팔은 몸통 안으로 파고들고 반대쪽 팔은 바깥으로 떨어져 비대칭으로 보인다.
→ 팔이 아닌 정점을 몸통 중심이 x = 0이 되도록 옮긴다. 팔·손 뼈 가중치가 섞인 경계 정점(소매 뿌리)은
  팔 가중치만큼 덜 옮겨서 팔과 몸통 사이가 찢어지지 않게 한다.

실행 (CGFP 폴더에서, mirror_arm_gltf.py 다음에):
    python tools/center_body_gltf.py CGFP/obj/mixamo/anim/SpongeBob.gltf
같은 파일에 여러 번 실행해도 결과는 같다 (이미 가운데면 거의 0만큼 옮긴다).
"""
import argparse
import json
import os

import numpy as np

from mirror_arm_gltf import COMPONENT, node_matrices, read_accessor, short

ARM_PARTS = ('Arm', 'Hand')  # LeftArm, LeftForeArm, LeftHand, LeftHandIndex1 ...
ARMPIT_DEPTH = 0.2  # 어깨 관절 아래로 이만큼까지를 겨드랑이(소매 뿌리)로 본다 (바인드 공간 단위, 키 약 1.3)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('gltf')
    args = ap.parse_args()

    folder = os.path.dirname(os.path.abspath(args.gltf))
    gltf = json.load(open(args.gltf, encoding='utf-8'))
    bin_path = os.path.join(folder, gltf['buffers'][0]['uri'])
    blob = bytearray(open(bin_path, 'rb').read())

    attr = gltf['meshes'][0]['primitives'][0]['attributes']
    pos_acc = gltf['accessors'][attr['POSITION']]
    if pos_acc['componentType'] != 5126:
        raise SystemExit('POSITION must be float32')
    pos = read_accessor(gltf, blob, attr['POSITION']).astype(float)
    joints = read_accessor(gltf, blob, attr['JOINTS_0']).astype(int)
    weights = read_accessor(gltf, blob, attr['WEIGHTS_0']).astype(float)

    skin = gltf['skins'][0]
    names = [short(gltf['nodes'][j].get('name', '')) for j in skin['joints']]
    ibm = read_accessor(gltf, blob, skin['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)
    world = node_matrices(gltf)
    B = world[skin['joints'][0]] @ ibm[0]  # 바인드 자세 공간 (mirror_arm_gltf.py와 같은 기준)
    B_inv = np.linalg.inv(B)

    is_arm_joint = np.array([any(p in n for p in ARM_PARTS) and n.startswith(('Left', 'Right')) for n in names])
    arm_weight = (weights * is_arm_joint[joints]).sum(1)
    body = arm_weight < 1e-6

    bind_pos = (np.c_[pos, np.ones(len(pos))] @ B.T)[:, :3]
    # 높이 구간마다 좌우 끝의 가운데를 구하고 그 중앙값을 중심으로 삼는다
    # (소매 뿌리처럼 한쪽에만 튀어나온 조각 하나에 끌려가지 않게)
    p = bind_pos[body]
    edges = np.linspace(p[:, 1].min(), p[:, 1].max(), 21)
    centers = []
    for lo, hi in zip(edges[:-1], edges[1:]):
        x = p[(p[:, 1] >= lo) & (p[:, 1] < hi), 0]
        if len(x) >= 8:
            centers.append(0.5 * (x.min() + x.max()))
    center = float(np.median(centers))
    print(f'body center x = {center:+.4f} (body vertices: {body.sum()}, boundary: {((arm_weight > 1e-6) & (arm_weight < 1 - 1e-6)).sum()})')

    # 바인드 공간에서 -center만큼 옮기고, 팔 가중치가 있는 정점은 그만큼 덜 옮긴다
    shift = np.zeros((len(pos), 4))
    shift[:, 0] = -center * (1.0 - np.clip(arm_weight, 0.0, 1.0))
    pos = pos + (shift @ B_inv.T)[:, :3]

    # 어깨 관절(LeftArm/RightArm)보다 바깥이면서 어깨 높이 바로 아래(겨드랑이)에 남은 몸통 정점은
    # 거울 복사 전 원래 팔의 소매 뿌리 조각이다 (스폰지밥은 오른쪽에만 4개, 하나는 x = -0.58까지 뾰족하다).
    # 어깨·척추 뼈에 붙어 있어서 팔을 내려도 T포즈 그대로 옆으로 튀어나오므로 그쪽 소매 뼈(Arm)에 붙인다.
    # 어깨보다 위의 셔츠 옆면은 원래 관절보다 바깥까지 넓으므로 건드리지 않는다
    bind_pos = (np.c_[pos, np.ones(len(pos))] @ B.T)[:, :3]
    by_name = {n: k for k, n in enumerate(names)}
    moved = 0
    for side, sign in (('Left', 1.0), ('Right', -1.0)):
        k = by_name.get(side + 'Arm')
        if k is None:
            continue
        joint = (B_inv @ world[skin['joints'][k]])[:3, 3]
        joint_x = abs(joint[0])
        stray = body & (bind_pos[:, 0] * sign > joint_x) & \
            (bind_pos[:, 1] < joint[1]) & (bind_pos[:, 1] > joint[1] - ARMPIT_DEPTH)
        joints[stray] = 0
        weights[stray] = 0.0
        joints[stray, 0] = k
        weights[stray, 0] = 1.0
        moved += stray.sum()
        print(f'{side}: {stray.sum()} body vertices outside the shoulder joint (|x| > {joint_x:.4f}) bound to {side}Arm')

    def write(accessor_index, array):
        acc = gltf['accessors'][accessor_index]
        dtype = COMPONENT[acc['componentType']]
        data = array.astype(dtype).tobytes()
        view = gltf['bufferViews'][acc['bufferView']]
        start = view.get('byteOffset', 0) + acc.get('byteOffset', 0)
        if view.get('byteStride', 0) not in (0, array.shape[1] * np.dtype(dtype).itemsize) or \
                len(data) != acc['count'] * array.shape[1] * np.dtype(dtype).itemsize:
            raise SystemExit(f'unexpected layout for accessor {accessor_index}')
        blob[start:start + len(data)] = data

    write(attr['POSITION'], pos)
    if moved:
        write(attr['JOINTS_0'], joints)
        write(attr['WEIGHTS_0'], weights)
    pos_acc['min'] = pos.min(0).tolist()
    pos_acc['max'] = pos.max(0).tolist()

    open(bin_path, 'wb').write(bytes(blob))
    json.dump(gltf, open(args.gltf, 'w', encoding='utf-8'), indent='\t', separators=(',', ':'), ensure_ascii=False)
    print(f'wrote {args.gltf}: moved body by {-center:+.4f} on x')


if __name__ == '__main__':
    main()
