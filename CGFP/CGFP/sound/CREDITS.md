# 소리 출처

효과음은 CC0 또는 퍼블릭 도메인이라 출처 표기 의무는 없지만 정리해 둔다. 효과음 파일은 `tools/make_sounds.py`가 만든다.

- **배경음악** `bgm_title`, `bgm_intro`, `bgm_kitchen`: 프로젝트용으로 작곡하고 `tools/make_bgm.py`에서 직접 합성한 오리지널 곡이다.

- **OpenGameArt.org (CC0)**
  - Bubble Sound Effects → pause_on (bubbles-single2)
  - bubbles 'pop', Pop sounds → click (pop1)
  - Boings → flip (bing_01), thud (bung_01)
  - BOING! → unlock
  - Silly Sound Effects → wrong (blah), angry (uah)
  - 40 CC0 water / splash / slime SFX → pause_off (bubble_02), pour (bubble_03), plop (slime_04), squirt (slime_07)
  - 100 CC0 SFX → bell (bell_01), cooked (bell_02), tray (dishes_01), cup (plop_01), ticket (paper_01)
- **Kenney RPG Audio** (kenney.nl, CC0) → coins (handleCoins), door_open (doorOpen_1), door_close (doorClose_4)
  - door_open·door_close는 make_sounds.py를 거치지 않고 따로 손봤다: 여는 소리는 0.46초 뒤(울림 끝·삐걱)를 잘라 내고,
    닫는 소리는 크기·음색을 여는 소리에 맞춘 뒤, 둘 다 같은 짧은 방 울림을 입혀 한 공간에서 나는 소리처럼 맞췄다
- **Wikimedia Commons** 퍼블릭 도메인 녹음
  - `Frying_fries_going_in_and_out_of_oil.ogg` (ezwa) → sizzle_loop, fry_in
  - `Zzrrrp_sizzle.ogg` (stephan) → sizzle
  - `Cash_register.ogg` → register
- **직접 합성** (`tools/make_grab_sounds.py`) → pickup (물방울 '쏙'), drop (조리대에 내려놓는 나무 '탁'), spatula_lift (뒤집개 긁는 쇳소리 + sizzle 뒷부분), patty_place (고기 '퍽'), burnt (타닥 + 치익 + 처지는 '부우웅'), basket_hang (쇠 뜰채 '철컥'), trash (비닐 바스락)
