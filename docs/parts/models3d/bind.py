"""pages/의 장을 parts-drawings.pdf 하나로 묶음. 실행: python bind.py (pymupdf가 있는 시스템 파이썬)."""
import pathlib

import pymupdf

from sheets import SHEETS

HERE = pathlib.Path(__file__).parent
out = pymupdf.open()
for n in ["_cover0", "_cover1", *SHEETS]:
    out.insert_pdf(pymupdf.open(HERE / "pages" / f"{n}.pdf"))
out.set_metadata({"title": "공기질 측정기 내부 부품 도면집"})
out.save(HERE / "parts-drawings.pdf", garbage=4, deflate=True)
print("parts-drawings.pdf", len(out), "장")
