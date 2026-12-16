"""KiCad 10 회로도 파일을 쓰는 작은 도구 (gen_schematic.py가 씀).

- KiCad 기본 심볼은 설치 폴더에서 그대로 복사해 넣고, 없는 심볼은 프로젝트 라이브러리 (aqmon.kicad_sym)에 만듦
- 좌표는 mm, 1.27 격자. y는 화면 아래쪽이 +
- uuid는 이름에서 계산 → 다시 만들어도 같은 파일
"""
import os
import re
import uuid
from pathlib import Path

KICAD = Path(os.environ.get("KICAD10_DIR", r"C:\Program Files\KiCad\10.0"))
SYMDIR = KICAD / "share" / "kicad" / "symbols"
NS = uuid.UUID("5b0c1c5e-0a51-4b6e-9d5f-61716d6f6e31")
FONT = "Malgun Gothic"


def uid(*k):
    return str(uuid.uuid5(NS, "/".join(map(str, k))))


def q(s):
    return '"' + str(s).replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def n(v):
    return f"{round(v, 4):g}"


def block(s, start):
    """start 자리의 괄호 덩어리를 잘라 냄 (문자열 안의 괄호는 건너뜀)"""
    d, i, instr = 0, start, False
    while True:
        c = s[i]
        if instr:
            if c == "\\":
                i += 1
            elif c == '"':
                instr = False
        elif c == '"':
            instr = True
        elif c == "(":
            d += 1
        elif c == ")":
            d -= 1
            if d == 0:
                return s[start:i + 1]
        i += 1


PIN_RE = re.compile(r'\(pin (\w+) \w+\s*\(at (\S+) (\S+) (\S+)\).*?\(name "([^"]*)".*?\(number "([^"]*)"', re.S)


class Lib:
    """심볼 정의 모음. stock = KiCad 기본, own = 이 프로젝트"""

    def __init__(self, own_name):
        self.own_name, self.defs, self.own, self._cache = own_name, {}, [], {}

    def get(self, lib_id):
        if lib_id in self.defs:
            return self.defs[lib_id]
        lib, name = lib_id.split(":", 1)
        if lib not in self._cache:
            self._cache[lib] = (SYMDIR / f"{lib}.kicad_sym").read_text(encoding="utf-8")
        s = self._cache[lib]
        body = block(s, s.index(f'(symbol "{name}"'))
        if "(extends" in body:
            raise ValueError(f"{lib_id}: 파생 심볼은 쓰지 않음")
        return self._add(lib_id, body)

    def _add(self, lib_id, body):
        name = lib_id.split(":", 1)[1]
        pins = {m[5]: (float(m[1]), float(m[2]), m[4], m[0]) for m in PIN_RE.findall(body)}
        pos = [(float(m[1]), float(m[2])) for m in PIN_RE.findall(body)]
        self.defs[lib_id] = dict(body=body, emb=body.replace(f'(symbol "{name}"', f'(symbol "{lib_id}"', 1), pins=pins, pos=pos)
        return self.defs[lib_id]

    def add_own(self, name, body):
        self.own.append(body)
        return self._add(f"{self.own_name}:{name}", body)

    def power(self, name):
        """+5V 모양의 전원 심볼을 다른 이름으로"""
        b = self.get("power:+5V")["body"]
        b = b.replace('"+5V_', f'"{name}_').replace('"+5V"', q(name)).replace('\\"+5V\\"', f'\\"{name}\\"')
        return self.add_own(name, b)

    def box(self, name, ref, left=(), right=(), bottom=(), w=20.32, desc="", pitch=2.54, gap=None):
        """네모 심볼. 핀 = (번호, 이름, 종류). None이면 빈칸"""
        rows = max(len(left), len(right))
        h = (rows + 1) * pitch
        top = round(h / 2 / 2.54) * 2.54
        o = [f'(symbol {q(name)} (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)',
             prop("Reference", ref, -w / 2, top + 1.27, just="left"),
             prop("Value", name, -w / 2, top - h - 1.27, just="left"),
             prop("Footprint", "", 0, 0, hide=True), prop("Datasheet", "", 0, 0, hide=True),
             prop("Description", desc, 0, 0, hide=True),
             f'(symbol {q(name + "_0_1")} (rectangle (start {n(-w / 2)} {n(top)}) (end {n(w / 2)} {n(top - h)}) '
             '(stroke (width 0.254) (type default)) (fill (type background))))',
             f'(symbol {q(name + "_1_1")}']
        for side, col in (("L", left), ("R", right)):
            for i, p in enumerate(col):
                if p is None:
                    continue
                y = top - (i + 1) * pitch
                x, a = (-w / 2 - 2.54, 0) if side == "L" else (w / 2 + 2.54, 180)
                o.append(pin(p, x, y, a))
        for i, p in enumerate(bottom):
            o.append(pin(p, (i - (len(bottom) - 1) / 2) * 5.08, top - h - 2.54, 90))
        o.append(") (embedded_fonts no))")
        d = self.add_own(name, "\n".join(o))
        d["box"] = (w, top, h)
        return d

    def write_own(self, path):
        path.write_text('(kicad_symbol_lib (version 20251024) (generator "gen_schematic") (generator_version "10.0")\n'
                        + "\n".join(self.own) + "\n)\n", encoding="utf-8", newline="\n")


def pin(p, x, y, a, length=2.54):
    num, name, typ = p
    f = "(effects (font (size 1.27 1.27)))"
    return (f"(pin {typ} line (at {n(x)} {n(y)} {a}) (length {length}) (name {q(name)} {f}) (number {q(num)} {f}))")


def effects(size=1.27, just=None, hide=False, face=None, bold=False, color=None):
    f = (f"(face {q(face)}) " if face else "") + f"(size {n(size)} {n(size)})"
    f += " (bold yes)" if bold else ""
    f += f" (color {color})" if color else ""
    return f"(effects (font {f})" + (f" (justify {just})" if just else "") + (" (hide yes)" if hide else "") + ")"


def prop(name, val, x, y, a=0, just=None, hide=False, size=1.27):
    face = FONT if re.search("[가-힣]", str(val)) else None
    return (f"(property {q(name)} {q(val)} (at {n(x)} {n(y)} {a})" + (" (hide yes)" if hide else "")
            + f" {effects(size, just, face=face)})")


ROT = {0: lambda x, y: (x, -y), 90: lambda x, y: (-y, -x), 180: lambda x, y: (-x, y), 270: lambda x, y: (y, x)}


class Part:
    def __init__(self, sheet, d, lib_id, ref, x, y, rot, mirror):
        self.d, self.ref, self.x, self.y, self.rot, self.mirror, self.lib_id = d, ref, x, y, rot, mirror, lib_id

    def p(self, num):
        px, py, *_ = self.d["pins"][str(num)]
        return self.at(px, py)

    def at(self, px, py):
        dx, dy = ROT[self.rot](px, py)
        if self.mirror == "y":
            dx = -dx
        if self.mirror == "x":
            dy = -dy
        return (round(self.x + dx, 4), round(self.y + dy, 4))


class Sheet:
    def __init__(self, prj, key, title, paper="A3", comments=()):
        self.prj, self.key, self.title, self.paper, self.comments = prj, key, title, paper, comments
        self.o, self.used, self.segs, self.pts, self.n = [], {}, [], [], 0
        self.uuid = uid("sheetfile", key)
        self.sheet_uuid = uid("sheetsym", key)

    def _u(self, *k):
        self.n += 1
        return uid(self.key, self.n, *k)

    def path(self):
        root = self.prj.root.uuid
        return f"/{root}" if self is self.prj.root else f"/{root}/{self.sheet_uuid}"

    def sym(self, lib_id, ref, val, x, y, rot=0, mirror=None, fp="", fields=None, fit=None, bom=True, rv=None, vv=None, size=1.27):
        """부품 하나. fit = 실장하는 변형 이름들 (None = 모두). rv/vv = 참조·값 글자 자리 (dx, dy, 정렬)"""
        d = self.prj.lib.get(lib_id)
        self.used[lib_id] = d
        pt = Part(self, d, lib_id, ref, x, y, rot, mirror)
        self.pts += [pt.at(*xy) for xy in d["pos"]]
        fields = dict(fields or {})
        fp = fp or self.prj.fps.get(ref, "")
        if self.prj.silk and not ref.startswith("#"):
            fields["Silk"] = self.prj.silk(ref)      # 인쇄 표시 (없으면 KeyError)
        fit = list(self.prj.variants) if fit is None else [v for v in self.prj.variants if v in fit]
        default = self.prj.variants[0] in fit if self.prj.variants else True
        fang = 90 if rot in (90, 270) else 0
        o = [f"(symbol (lib_id {q(lib_id)}) (at {n(x)} {n(y)} {rot})" + (f" (mirror {mirror})" if mirror else ""),
             f"(unit 1) (exclude_from_sim no) (in_bom {'yes' if bom else 'no'}) (on_board yes) (dnp {'no' if default or not bom else 'yes'})",
             f"(uuid {q(uid('sym', self.key, ref))})"]
        rv, vv = rv or (2.54, -1.27, "left"), vv or (2.54, 1.27, "left")
        hid = ref.startswith("#")
        hv = vv == "hide"
        vv = (0, 0, None) if hv else vv
        o.append(prop("Reference", ref, x + rv[0], y + rv[1], fang, rv[2], hide=hid, size=size))
        o.append(prop("Value", val, x + vv[0], y + vv[1], fang, vv[2], hide=hv, size=size))
        o.append(prop("Footprint", fp, x, y, fang, hide=True))
        o.append(prop("Datasheet", fields.pop("Datasheet", ""), x, y, fang, hide=True))
        o.append(prop("Description", fields.pop("Description", ""), x, y, fang, hide=True))
        if bom and not hid:
            fields["Fit"] = "모두" if len(fit) == len(self.prj.variants) else (", ".join(fit) or "안 달음 (자리만)")
        for k, v in fields.items():
            o.append(prop(k, v, x, y, fang, hide=True))
        for num in d["pins"]:
            o.append(f"(pin {q(num)} (uuid {q(uid('pin', self.key, ref, num))}))")
        var = ""
        if bom and not hid:
            for v in self.prj.variants[1:]:
                if (v in fit) != default:
                    var += f" (variant (name {q(v)}) (dnp {'no' if v in fit else 'yes'}))"
        o.append(f"(instances (project {q(self.prj.name)} (path {q(self.path())} (reference {q(ref)}) (unit 1){var}))))")
        self.o.append("\n  ".join(o))
        if not hid:
            self.prj.parts.append(dict(ref=ref, val=val, fp=fp, fit=fit, bom=bom, sheet=self.key, lib=lib_id, **{k: v for k, v in fields.items() if k != "Fit"}))
        return pt

    def wire(self, *pts):
        pts = [(round(a, 4), round(b, 4)) for a, b in pts]
        for a, b in zip(pts, pts[1:]):
            if a == b:
                continue
            assert abs(a[0] - b[0]) < 1e-6 or abs(a[1] - b[1]) < 1e-6, (self.key, "대각선", a, b)
            self.segs.append((a, b))
            self.o.append(f"(wire (pts (xy {n(a[0])} {n(a[1])}) (xy {n(b[0])} {n(b[1])})) (stroke (width 0) (type default)) (uuid {q(self._u('w'))}))")

    def glabel(self, name, at, side="r", shape="bidirectional"):
        a, j = {"r": (0, "left"), "l": (180, "right"), "u": (90, "left"), "d": (270, "right")}[side]
        self.pts.append(at)
        self.o.append(f"(global_label {q(name)} (shape {shape}) (at {n(at[0])} {n(at[1])} {a}) {effects(1.27, j)} (uuid {q(self._u('g', name))}) "
                      f'(property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {n(at[0])} {n(at[1])} 0) (hide yes) {effects(1.27)}))')

    def label(self, name, at, side="r"):
        a, j = {"r": (0, "left bottom"), "l": (180, "right bottom"), "u": (90, "left bottom")}[side]
        self.pts.append(at)
        self.o.append(f"(label {q(name)} (at {n(at[0])} {n(at[1])} {a}) {effects(1.27, j)} (uuid {q(self._u('l', name))}))")

    def pwr(self, name, at, flag=False):
        self.prj.npwr += 1
        lib = "power:PWR_FLAG" if flag else "power:GND" if name == "GND" else "power:+5V" if name == "+5V" else f"{self.prj.lib.own_name}:{name}"
        down = name == "GND"
        self.sym(lib, f"#{'FLG' if flag else 'PWR'}{self.prj.npwr:03d}", name, *at, bom=True,
                 vv=(0, 5.08 if down else -5.08, None) if not flag else (0, -5.08, None), rv=(0, 0, None))

    def nc(self, at):
        self.pts.append(at)
        self.o.append(f"(no_connect (at {n(at[0])} {n(at[1])}) (uuid {q(self._u('nc'))}))")

    def text(self, x, y, s, size=1.8, bold=False, color=None):
        size = size if bold else round(size * 1.2, 2)
        self.o.append(f"(text {q(s)} (exclude_from_sim no) (at {n(x)} {n(y)} 0) {effects(size, 'left top', face=FONT, bold=bold, color=color)} (uuid {q(self._u('t'))}))")

    def frame(self, x, y, w, h, title=None):
        self.o.append(f"(rectangle (start {n(x)} {n(y)}) (end {n(x + w)} {n(y + h)}) (stroke (width 0.2) (type dash) (color 120 120 120 1)) (fill (type none)) (uuid {q(self._u('r'))}))")
        if title:
            self.text(x + 1.5, y + 1.5, title, 2.4, True, "20 60 140 1")

    def junctions(self):
        """세 갈래 이상 만나는 점에 접속점"""
        cand = {p for s in self.segs for p in s} | set(self.pts)
        out = []
        for p in sorted(cand):
            touch = any(p in s for s in self.segs)
            k = sum(1 for s in self.segs for e in s if e == p) + sum(1 for q_ in self.pts if q_ == p)
            for a, b in self.segs:
                if p in (a, b):
                    continue
                if a[0] == b[0] == p[0] and min(a[1], b[1]) < p[1] < max(a[1], b[1]) or a[1] == b[1] == p[1] and min(a[0], b[0]) < p[0] < max(a[0], b[0]):
                    k += 2
                    touch = True
            if k >= 3 and touch:
                out.append(f'(junction (at {n(p[0])} {n(p[1])}) (diameter 0) (color 0 0 0 0) (uuid {q(uid("j", self.key, p))}))')
        return out

    def subsheet(self, sh, x, y, w, h, page):
        self.o.append(f"(sheet (at {n(x)} {n(y)}) (size {n(w)} {n(h)}) (exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no) "
                      f"(stroke (width 0.1524) (type solid)) (fill (color 0 0 0 0)) (uuid {q(sh.sheet_uuid)}) "
                      f'(property "Sheetname" {q(sh.title)} (at {n(x)} {n(y - 0.8)} 0) {effects(2, "left bottom", face=FONT)}) '
                      f'(property "Sheetfile" {q(sh.key + ".kicad_sch")} (at {n(x)} {n(y + h + 0.6)} 0) {effects(1.27, "left top")}) '
                      f"(instances (project {q(self.prj.name)} (path {q('/' + self.uuid)} (page {q(page)})))))")

    def dump(self):
        com = "".join(f" (comment {i} {q(c)})" for i, c in enumerate(self.comments, 1))
        s = [f'(kicad_sch (version 20260306) (generator "eeschema") (generator_version "10.0") (uuid {q(self.uuid)}) (paper {q(self.paper)})',
             f"(title_block (title {q(self.title)}) (date {q(self.prj.date)}) (rev {q(self.prj.rev)}) (company {q(self.prj.company)}){com})",
             "(lib_symbols", *[d["emb"] for d in self.used.values()], ")", *self.junctions(), *self.o]
        if self is self.prj.root:
            s.append('(sheet_instances (path "/" (page "1")))')
        s.append("(embedded_fonts no))")
        return "\n".join(s) + "\n"


class Project:
    def __init__(self, name, date, rev, company, variants, lib="aqmon"):
        self.name, self.date, self.rev, self.company, self.variants = name, date, rev, company, variants
        self.lib, self.parts, self.npwr = Lib(lib), [], 0
        self.root, self.sheets, self.silk, self.fps = None, [], None, {}
