# 내부 부품 상세 도면 (3D 모델 기준)

3D 프린터 케이스 설계의 바탕 (사용자 요청 2026-12-29). 도면집: [parts-drawings.pdf](parts-drawings.pdf) — 부품 목록 1장, 실측 목록 1장, 부품 13장 (A3).

- 치수 색: 검정 공식 자료 · 파랑 사용자 실측 · 주황 사진에서 읽음 · 빨강 가정 (다시 재야 함)
- 3D 모델은 `models.py`의 `PARTS` (build123d). 케이스 모델에서 그대로 불러 씀

## 다시 만들기 (이 폴더에서)

1. `python fetch_vendor.py` — 공식 STEP 내려받기 (`vendor/`, 커밋 안 함)
2. `../../cad/.venv/Scripts/python.exe gen_drawings.py [부품 ...]` — `pages/`, `step/` (커밋 안 함). 처음 약 1분, 그다음은 바뀐 부품만
3. `../../cad/.venv/Scripts/python.exe cover.py` → `python bind.py`

치수를 새로 재면 `models.py` (모양)와 `sheets.py` (치수 글자·출처)를 함께 고침.

## 옛 도면(`docs/parts/<부품>/`)과 다른 곳

| 부품 | 옛 도면 | 이번 (근거) |
|---|---|---|
| SEN68 | 1.2 들어간 단이 공기 구멍 쪽 | 커넥터 쪽 (공식 STEP) |
| SHT45 · SEN6x 보드 | 핀 줄이 변에서 3.38, QT 커넥터 4.25 × 7 | 2.54, 4.95 × 6.0 (공식 STEP) |
| TFT | 표시 영역이 유리 가운데 | 14핀 반대쪽으로 약 3 치우침 (같은 계열 도면, 실측 필요) |
| NodeMCU-32S | 폭 26 (실측) | 규격은 25.4 → 다시 재야 함 |

케이스 v3·부품 도면 3개는 60ead8e, PCB 배치 자료는 3d99c98에서 고침 (2026-12-29).
