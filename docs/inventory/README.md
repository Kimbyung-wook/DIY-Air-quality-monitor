# 부품 재고관리 페이지

- 목적: 보유 수량 파악, 전체 BOM과 버전별 BOM (v2 손납땜 · PCB SEN68 · PCB SEN63C 조합)을 한 재고로 관리
- 여는 곳: <https://claude.ai/artifact/EjqBK7ZYzU25Ay2DVv7Jb7> (비공개, 본인 로그인 필요)
- **지금 재고의 기준은 페이지의 저장소**. 이 폴더의 `items.json`은 처음 값 (2026-12-16 기록 기준)

## 구조

- 부품마다 기록 하나 (`items/<id>`). 버전별 BOM은 같은 기록에 1대분 수량 (`need`)만 따로 가짐 → 어느 탭에서 고쳐도 모두 바뀜
- `has` 보유 여부, `qty` 수량 (`null` = 안 셈), `counted` 실물로 확인함, `ordered` 주문 중
- `settings/make`: 만들 대수. 부족 수량 = 1대분 × 대수 − 보유 − 주문 중

## 고칠 때

- 화면: `index.html`을 고쳐 같은 주소로 다시 게시. 저장된 재고는 남음
- BOM (`docs/pcb/bom.csv`, `docs/cost.md`)이 바뀌면 페이지의 1대분 수량도 고침. **자동으로 안 이어짐**
- 처음 값 만들기: `python docs/inventory/gen_items.py` (페이지의 재고는 안 바뀜)
