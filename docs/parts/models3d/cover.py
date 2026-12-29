"""부품 목록과 실측 목록 (첫 두 장) → pages/_cover*.pdf. 실행: ../../cad/.venv/Scripts/python.exe cover.py"""
import pathlib

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

from sheets import SHEETS

HERE = pathlib.Path(__file__).parent
plt.rcParams["font.family"] = "Malgun Gothic"
plt.rcParams["pdf.fonttype"] = 42
# 장, 부품, 크기 (가로 × 세로 × 두께), 손 케이스, PCB 안, 근거
ROWS = [
    (1, "SEN68", "55.2 × 25.6 × 21.3", "1", "1", "공식 3D"),
    (2, "SCD41 모듈 (4핀)", "22.2 × 13.2 × 7.85", "1", "1 *", "센서 공식 3D, 기판 실측"),
    (3, "SHT45 보드", "25.4 × 17.78 × 4.53", "1", "1", "공식 3D"),
    (4, "SEN6x 연결 보드", "25.4 × 17.78 × 5.82", "1", "예비 (겹쳐 쌓기)", "공식 3D"),
    (5, "ZE07-CO", "25.4 × 22.4 × 24.4 (핀 포함)", "1", "1", "매뉴얼 도면"),
    (6, '2.4" TFT 화면', "77 × 43 × 8.4 (핀 포함 13.4)", "1", "1", "실측 + 같은 계열 도면"),
    (7, "NodeMCU-32S", "50 × 26 × 5 (USB-C 포함, 핀헤더 제외)", "1", "1 (핀헤더 있음)", "실측 + 표준 3D"),
    (8, "HW-764 전원 모듈", "12.5 × 8.3 × 4 (핀 포함 19 × 8.3 × 7)", "1", "3", "실측"),
    (9, "콘덴서 470µF", "Ø8.2 × 12.3", "1", "3", "실측"),
    (10, "콘덴서 1000µF", "Ø10.3 × 17.5", "0", "1", "실측"),
    (11, "미니 브레드보드", "20 × 15 × 12", "1", "0", "판매처 표기"),
    (12, "터치펜", "Ø3.5 × 75.5", "1", "1", "실측"),
    (13, "케이블 플러그", "QT 6.4 × 1.7, GH 11 × 3.0 돌출", "3 + 1", "2 + 1", "사진"),
]
MEASURE = [  # 중요도 순
    ("USB-C 케이블 플러그", "몸통의 폭, 두께, 길이. 꺾인 방향", "케이스 옆 구멍의 크기와 자리"),
    ("TFT 화면", "화면을 켜고, 빛나는 부분 끝에서 유리 끝까지 네 방향", "앞면 창. 가운데가 아닐 수 있음"),
    ("NodeMCU", "기판 폭 (26인지 25.4인지)", "보드를 끼우는 홈"),
    ("NodeMCU", "핀 두 줄 사이, 구멍 가운데끼리 (22.86인지)", "PCB 주문 전에도 꼭 필요"),
    ("NodeMCU", "기판 아랫면에서 USB-C 입구 가운데까지 높이", "케이스 옆 구멍의 높이"),
    ("ZE07-CO", "아랫면 쇠 막대 2개와 칩의 자리", "받침이 닿으면 안 되는 곳"),
    ("SCD41 모듈", "기판 두께, 뒷면 납땜 돌기 높이", "끼우는 홈의 폭"),
    ("TFT 화면", "뒷면에서 가장 높은 부품의 높이", "화면 뒤 받침"),
    ("브레드보드", "세 변의 길이 (돌기를 자른 뒤)", "손 케이스 부품을 그대로 쓸 때만"),
]


def page(title):
    fig = plt.figure(figsize=(420 / 25.4, 297 / 25.4))
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(0, 420); ax.set_ylim(0, 297); ax.axis("off")
    ax.add_patch(plt.Rectangle((7, 7), 406, 283, fill=False, lw=1.0))
    ax.text(20, 275, title, fontsize=22, weight="bold", va="center")
    return fig, ax


def table(ax, top, cols, head, rows, h=14.0, size=12):
    for x, t in zip(cols, head):
        ax.text(x, top, t, fontsize=size, weight="bold", va="center")
    ax.plot([20, 400], [top - h / 2, top - h / 2], color="k", lw=1.0)
    for i, r in enumerate(rows):
        y = top - h * (i + 1)
        for x, t in zip(cols, r):
            ax.text(x, y, str(t), fontsize=size, va="center")
        ax.plot([20, 400], [y - h / 2, y - h / 2], color="#cccccc", lw=0.5)


def main():
    assert [r[0] for r in ROWS] == list(range(1, len(SHEETS) + 1))
    f1, ax = page("공기질 측정기 내부 부품 도면집")
    ax.text(20, 262, "3D 프린터 케이스 설계용. 2026-12-29. 단위 mm. 번호 = 도면 장 번호", fontsize=12, va="center", color="#444444")
    table(ax, 248, (22, 38, 112, 222, 262, 322), ("장", "부품", "크기", "손 케이스", "PCB 안", "치수 근거"), ROWS)
    ax.text(20, 44, "* PCB 안은 이 모듈 또는 Adafruit 5190 보드 (25.4 × 22.86, 아직 없음). 5190은 도면에 넣지 않음", fontsize=11, va="center")
    ax.text(20, 34, "치수 글자 색: 검정 = 공식 자료, 파랑 = 사용자 실측, 주황 = 사진에서 읽음, 빨강 = 가정 (다시 재야 함)", fontsize=11, va="center")
    ax.text(20, 24, "PCB 기판 (50.6 × 86, 부품을 꽂은 상태)은 우리가 설계한 것이라 여기 없음. PCB용 케이스를 만들 때 설계 파일에서 꺼냄", fontsize=11, va="center")
    f2, ax = page("실물에서 재볼 것 (중요한 순서)")
    table(ax, 252, (22, 38, 100, 262), ("", "부품", "재는 곳", "쓰이는 곳"), [(i + 1, *m) for i, m in enumerate(MEASURE)], h=17)
    ax.text(20, 66, "잰 값", fontsize=12, weight="bold", va="center")
    for i in range(3):
        ax.plot([20, 400], [50 - 13 * i] * 2, color="#999999", lw=0.5)
    for k, f in enumerate((f1, f2)):
        f.savefig(HERE / "pages" / f"_cover{k}.pdf")


if __name__ == "__main__":
    main()
