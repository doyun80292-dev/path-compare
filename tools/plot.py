"""plot.py - 측정 결과(csv)와 그림(svg, png)을 report/ 에 만든다.

    make charts          # 또는
    python3 tools/plot.py

main.out --csv, --visit, --weights, --seeds, --heapbench, --padding, --open 출력을 읽어서 씀. 표준 모듈만 사용 (PNG도 zlib로 직접 씀).
과제 1 저장소의 tools/plot.py 틀을 가져와 경로 탐색용으로 고쳐 씀.
"""

import csv
import io
import struct
import subprocess
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import svgchart  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
BINARY = ROOT / "src" / "main.out"
OUT = ROOT / "report"
ALGOS = ["bfs", "dijkstra", "astar"]
MAPS = ["open", "random", "maze", "terrain", "city"]
MAP_LABEL = {"open": "빈 지도", "random": "무작위 벽", "maze": "미로",
             "terrain": "지형 비용", "city": "도로망"}


def run(args):
    if not BINARY.exists():
        subprocess.run(["make", "src/main.out"], cwd=ROOT, check=True)
    return subprocess.run([str(BINARY), *args], cwd=ROOT, check=True,
                          capture_output=True, text=True).stdout


def numeric(rows):
    for r in rows:
        for k, v in r.items():
            try:
                r[k] = int(v)
            except ValueError:
                try:
                    r[k] = float(v)
                except ValueError:
                    pass
    return rows


# --- PNG (표준 모듈만) -------------------------------------------------------

def write_png(path, pixels, scale=1):
    """pixels: 행 목록, 각 행은 (r, g, b) 목록. scale배로 키워서 저장."""
    h, w = len(pixels), len(pixels[0])
    raw = bytearray()
    for row in pixels:
        line = bytearray()
        for (r, g, b) in row:
            line += bytes((r, g, b)) * scale
        for _ in range(scale):
            raw += b"\x00" + line
    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))
    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", w * scale, h * scale, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
           + chunk(b"IEND", b""))
    Path(path).write_bytes(png)


def hex_rgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


WALL = hex_rgb("#3b4048")
BLANK = hex_rgb("#fbfbf9")
PATH_INK = hex_rgb("#d1242f")
SEEN = {"bfs": hex_rgb("#a9cce3"), "dijkstra": hex_rgb("#f5d38a"), "astar": hex_rgb("#9fd8c2")}
COST_SHADE = {c: hex_rgb(svgchart.BG) if c == 1 else
              tuple(int(251 - (251 - 150) * (c - 1) / 8) for _ in range(3)) for c in range(1, 10)}


def visit_pictures(kind, n, scale):
    """세 방식이 확장한 칸을 그린다. 반환: {algo: (cost, expanded)}"""
    text = run(["--visit", kind, str(n)])
    info, blocks, cur = {}, {}, None
    for line in text.splitlines():
        if line.startswith("# "):
            _, name, cost, expanded = line.split()
            info[name] = (int(cost), int(expanded))
            cur = blocks.setdefault(name, [])
        else:
            cur.append(line)
    costs = run(["--map", kind, str(n)]).splitlines()
    for name, rows in blocks.items():
        pix = []
        for row, crow in zip(rows, costs):
            line = []
            for c, cc in zip(row, crow):
                if c == "#":
                    line.append(WALL)
                elif c == "*":
                    line.append(PATH_INK)
                else:
                    base = COST_SHADE[int(cc)]
                    # 확장한 칸은 방식 색을 비용 음영에 곱해서 칠한다 (비싼 칸일수록 진하게)
                    line.append(tuple(b * s // 255 for b, s in zip(base, SEEN[name]))
                                if c == "o" else base)
            pix.append(line)
        write_png(OUT / f"visit-{kind}-{name}.png", pix, scale)
    return info


def map_thumbnails(n, scale):
    """지도 5종 미리보기. 벽은 진한 회색, 비용은 진하기로 (1 = 밝음, 9 = 진함)."""
    for kind in MAPS:
        rows = run(["--map", kind, str(n)]).splitlines()
        pix = [[WALL if c == "#" else COST_SHADE[int(c)] for c in row] for row in rows]
        write_png(OUT / f"map-{kind}.png", pix, scale)


def write_csv(path, text):
    """프로그램이 찍은 csv를 그대로 저장하고 숫자로 바꿔 돌려준다."""
    Path(path).write_text(text, encoding="utf-8")
    return numeric(list(csv.DictReader(io.StringIO(text))))


OPEN_INK = hex_rgb("#c2185b")  # 힙(open)에 든 칸


def open_pictures(kind, n, scale):
    """확장이 절반일 때 Dijkstra · A*의 확정 칸(o)과 힙에 든 칸(+). 반환: 행 목록"""
    text = run(["--open", kind, str(n)])
    costs = run(["--map", kind, str(n)]).splitlines()
    info, blocks, cur = [], {}, None
    for line in text.splitlines():
        if line.startswith("# "):
            _, name, total, half, cnt, c1, c3, c7 = line.split()
            info.append({"map": kind, "n": n, "algo": name, "expanded": int(total),
                         "snapshotAt": int(half), "openCells": int(cnt), "open1": int(c1),
                         "open3": int(c3), "open7": int(c7)})
            cur = blocks.setdefault(name, [])
        else:
            cur.append(line)
    for name, rows in blocks.items():
        pix = []
        for row, crow in zip(rows, costs):
            line = []
            for c, cc in zip(row, crow):
                base = WALL if cc == "#" else COST_SHADE[int(cc)]
                if c == "+":
                    line.append(OPEN_INK)
                elif c == "o":
                    line.append(tuple(b * s // 255 for b, s in zip(base, SEEN[name])))
                else:
                    line.append(base)
            pix.append(line)
        write_png(OUT / f"open-{kind}-{n}-{name}.png", pix, scale)
    return info


def final_report_charts(growth, made):
    """최종 보고서에 새로 넣은 실험 (중간 발표 10장 '확인할 질문' 네 가지)."""
    import statistics

    # 질문 2. 가중 A*: w를 키우면 덜 뒤지는 대신 비용이 늘어난다
    wr = write_csv(OUT / "weights.csv", run(["--weights"]))
    ws = sorted({r["w"] for r in wr})
    def wpick(m, w):
        return next(r for r in wr if r["map"] == m and r["w"] == w)
    made.append(svgchart.line_chart(
        OUT / "weights-expanded.svg", "가중 A*: w를 키울 때 확장한 칸",
        "n = 513 · f = g + w·h · 로그-로그 · w = 1이 보통 A*",
        ws, {MAP_LABEL[m]: [wpick(m, w)["expanded"] / (513 * 513) * 100 for w in ws] for m in MAPS},
        "가중치 w", "확장 칸 (%)", annotate_slope=False,
        x_label=lambda v: f"{v:g}", y_label=lambda v: f"{v:g}"))
    made.append(svgchart.line_chart(
        OUT / "weights-cost.svg", "가중 A*: 찾은 경로 비용 ÷ 최소 비용",
        "n = 513 · 점선 = 이론 상한 w (consistent한 h에 w를 곱하면 비용 ≤ w × 최소)",
        ws, {**{MAP_LABEL[m]: [wpick(m, w)["cost"] / wpick(m, w)["optimalCost"] for w in ws]
                for m in MAPS}},
        "가중치 w", "비용 비", log_axes=False, log_x=True,
        x_label=lambda v: f"{v:g}", y_label=lambda v: f"{v:.2f}",
        ref_lines=[(1.25, "w = 1.25", svgchart.MUTED), (1.5, "w = 1.5", svgchart.MUTED),
                   (2.0, "w = 2", svgchart.MUTED)]))

    # 질문 3. 씨앗 10개
    sr = write_csv(OUT / "seeds.csv", run(["--seeds"]))
    sizes = sorted({r["n"] for r in sr})
    summary = []
    for m in ("random", "maze", "terrain"):
        for n in sizes:
            for a in ALGOS:
                rs = [r for r in sr if r["map"] == m and r["n"] == n and r["algo"] == a]
                ex = [r["expanded"] / (n * n) * 100 for r in rs]
                cr = [r["cost"] / r["optimalCost"] for r in rs]
                tm = [r["millis"] for r in rs]
                summary.append({"map": m, "n": n, "algo": a, "seeds": len(rs),
                                "expandedPctMean": round(statistics.mean(ex), 3),
                                "expandedPctStdev": round(statistics.stdev(ex), 3),
                                "expandedPctMin": round(min(ex), 3),
                                "expandedPctMax": round(max(ex), 3),
                                "costRatioMean": round(statistics.mean(cr), 4),
                                "costRatioStdev": round(statistics.stdev(cr), 4),
                                "millisMean": round(statistics.mean(tm), 4),
                                "allValid": int(all(r["valid"] == 1 for r in rs))})
    with open(OUT / "seeds-summary.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(summary[0]))
        w.writeheader()
        w.writerows(summary)
    def sm(m, n, a, key):
        return next(r for r in summary if r["map"] == m and r["n"] == n and r["algo"] == a)[key]
    made.append(svgchart.line_chart(
        OUT / "seeds-random-astar.svg", "무작위 벽: 씨앗 10개에서 A*가 확장한 칸",
        "평균과 최소 · 최대 · Dijkstra는 어느 씨앗이든 약 69%",
        sizes, {"최대": [sm("random", n, "astar", "expandedPctMax") for n in sizes],
                "평균": [sm("random", n, "astar", "expandedPctMean") for n in sizes],
                "최소": [sm("random", n, "astar", "expandedPctMin") for n in sizes]},
        "n (한 변 칸 수)", "확장 칸 (%)", log_axes=False, log_x=True,
        x_label=lambda v: f"{v}", y_label=lambda v: f"{v:.0f}"))

    # 질문 1. 힙 크기
    hb = write_csv(OUT / "heapbench.csv", run(["--heapbench"]))
    made.append(svgchart.line_chart(
        OUT / "heapbench.svg", "힙 크기만 바꿨을 때 pop + push 한 쌍의 시간",
        "탐색 없이 힙만 · 꺼낸 값보다 1~9 큰 값을 다시 넣어 크기 유지 · 점선 = L2 2 MiB",
        [r["bytes"] for r in hb], {"pop + push (ns)": [r["nsPerPair"] for r in hb]},
        "힙 바이트 (원소 24 B)", "ns", log_axes=False, log_x=True, x_label=svgchart.si,
        y_label=lambda v: f"{v:.0f}", vline=2 * 1024 * 1024, vline_label="L2"))
    pr = write_csv(OUT / "padding.csv", run(["--padding"]))
    pads = sorted({r["padding"] for r in pr if r["algo"] == "dijkstra"})
    def ppick(m, n, a, pad=0):
        return next(r for r in pr if r["map"] == m and r["n"] == n and r["algo"] == a
                    and r["padding"] == pad)
    groups = ["0"] + [svgchart.si(p) for p in pads[1:]] + ["A*"]
    made.append(svgchart.grouped_bar_chart(
        OUT / "padding.svg", "Dijkstra 힙만 키웠을 때 vs A* (n = 2,049)",
        "x = 덧넣은 원소 수 · 확장 순서는 그대로 · 맨 오른쪽 = 덧넣지 않은 A*",
        groups, {f"{MAP_LABEL[m]}": [ppick(m, 2049, "dijkstra", p)["millis"] for p in pads]
                 + [ppick(m, 2049, "astar")["millis"]] for m in ("city", "terrain")},
        "시간 (ms)", value_label=svgchart.ms))

    # 질문 4. 칸 하나 확장하는 데 걸린 시간 (ns)
    gsz = sorted({r["n"] for r in growth})
    for m in ("city", "terrain"):
        made.append(svgchart.line_chart(
            OUT / f"growth-percell-{m}.svg", f"칸 하나 확장하는 데 걸린 시간 — {MAP_LABEL[m]}",
            "시간 ÷ 확장 칸 · O(V log V)면 log V 만큼만 천천히 늘어야 함 · 점선 = Dijkstra 배열이 L2를 넘는 곳",
            [n * n for n in gsz],
            {a: [next(r for r in growth if r["map"] == m and r["n"] == n and r["algo"] == a)
                 ["millis"] * 1e6 / next(r for r in growth if r["map"] == m and r["n"] == n
                                          and r["algo"] == a)["expanded"] for n in gsz]
             for a in ALGOS},
            "칸 수 n²", "ns / 확장 칸", log_axes=False, log_x=True, x_label=svgchart.si,
            y_label=lambda v: f"{v:.0f}", vline=2 * 1024 * 1024 / 13, vline_label="L2"))

    # 확장 순서의 "멀리 뛰기" (캐시 해석용, n = 1025)
    loc = ["algo,map,n,padding,expanded,peakOpen,heapSteps,farJumpRatio,meanRowJump"]
    for m in ("city", "terrain", "random", "open"):
        for a in ALGOS:
            loc.append(run(["--one", a, m, "1025"]).strip())
    (OUT / "locality.csv").write_text("\n".join(loc) + "\n", encoding="utf-8")

    # 도로망에서 A*의 open이 왜 큰가: 절반 시점 그림
    info = open_pictures("city", 129, 3) + open_pictures("city", 513, 1)
    with open(OUT / "open.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(info[0]))
        w.writeheader()
        w.writerows(info)


def main():
    OUT.mkdir(exist_ok=True)
    made = []

    rows = numeric(list(csv.DictReader(io.StringIO(run(["--csv"])))))
    with open(OUT / "results.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)
    kinds = [r for r in rows if r["scope"] == "kinds"]
    growth = [r for r in rows if r["scope"] == "growth"]

    def pick(rs, algo, **kw):
        return next(r for r in rs if r["algo"] == algo and all(r[k] == v for k, v in kw.items()))

    # 1. 지도별 확장 칸 비율 (n = 513)
    ratio = {a: [pick(kinds, a, map=m)["expanded"] / (513 * 513) * 100 for m in MAPS] for a in ALGOS}
    made.append(svgchart.grouped_bar_chart(
        OUT / "kinds-expanded.svg", "지도별 확장한 칸 (전체 칸 대비 %)",
        "n = 513 (26만 칸) · 로그 축 · 낮을수록 덜 뒤짐",
        [MAP_LABEL[m] for m in MAPS], ratio, "확장 칸 (%)", log_scale=True,
        value_label=lambda v: f"{v:.1f}" if v >= 1 else f"{v:.2f}"))

    # 2. 지도별 시간
    made.append(svgchart.grouped_bar_chart(
        OUT / "kinds-time.svg", "지도별 걸린 시간",
        "n = 513 · 5회 평균 · 로그 축",
        [MAP_LABEL[m] for m in MAPS],
        {a: [pick(kinds, a, map=m)["millis"] for m in MAPS] for a in ALGOS},
        "시간 (ms)", log_scale=True, value_label=svgchart.ms))

    # 3. BFS 경로 비용 / 최소 비용
    sizes = sorted({r["n"] for r in growth})
    made.append(svgchart.line_chart(
        OUT / "bfs-cost-ratio.svg", "BFS가 찾은 경로 비용 ÷ 최소 비용",
        "비용이 칸마다 다른 지도에서만 1보다 크다 · Dijkstra · A*는 전부 1.00",
        sizes, {MAP_LABEL[m]: [pick(growth, "bfs", map=m, n=n)["cost"] /
                               pick(growth, "bfs", map=m, n=n)["optimalCost"] for n in sizes]
                for m in ("terrain", "city")},
        "n (한 변 칸 수)", "비용 비", log_axes=False, log_x=True,
        x_label=lambda v: f"{v}", y_label=lambda v: f"{v:.0f}"))

    # 4. n이 커질 때 시간 (무작위 벽, 도로망)
    for m in ("random", "city"):
        made.append(svgchart.line_chart(
            OUT / f"growth-time-{m}.svg", f"n이 커질 때 걸린 시간 — {MAP_LABEL[m]}",
            "로그-로그 · x = 칸 수(n²) · 기울기 1이면 칸 수에 비례",
            [n * n for n in sizes], {a: [pick(growth, a, map=m, n=n)["millis"] for n in sizes]
                                     for a in ALGOS},
            "칸 수 n²", "시간 (ms)", x_label=svgchart.si))

    # 5. 탐색 영역 그림
    info = {k: visit_pictures(k, 129, 3) for k in ("random", "city", "maze")}
    with open(OUT / "visit.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["map", "n", "algo", "cost", "expanded"])
        for k, per in info.items():
            for a, (c, e) in per.items():
                w.writerow([k, 129, a, c, e])

    # 6. 지도 미리보기 (65 x 65)
    map_thumbnails(65, 3)

    # 7. 최종 보고서 실험
    final_report_charts(growth, made)

    for p in made:
        print(f"wrote {Path(p).relative_to(ROOT)}")
    print("wrote report/*.csv (results, visit, weights, seeds, seeds-summary, heapbench, padding,"
          " open, locality), report/visit-*.png, report/open-*.png, report/map-*.png")


if __name__ == "__main__":
    main()
