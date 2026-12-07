import bisect
import math
import re
import statistics
import sys
from collections import defaultdict
from pathlib import Path


KV_FLOAT = re.compile(r"([A-Za-z0-9_]+)=(-?\d+(?:\.\d+)?)")
KV_STR = re.compile(r"([A-Za-z0-9_]+)=([^\s]+)")


def parse_kv(line: str) -> dict[str, str]:
    out: dict[str, str] = {}
    for m in KV_STR.finditer(line):
        out[m.group(1)] = m.group(2)
    return out


def quantile(ordered: list[float], part: float) -> float:
    if not ordered:
        return 0.0
    idx = min(len(ordered) - 1, max(0, int((len(ordered) - 1) * part)))
    return ordered[idx]


def fmt_stats(values: list[float]) -> str:
    if not values:
        return "n=0"
    ordered = sorted(values)
    return (
        f"n={len(ordered)} med={statistics.median(ordered):.2f} "
        f"p95={quantile(ordered, 0.95):.2f} max={ordered[-1]:.2f}"
    )


def analyze_trace(path: Path) -> dict:
    scene_rows: list[dict[str, float]] = []
    draw_rows: list[dict[str, float]] = []
    demo_stage1: dict[str, str] | None = None
    launcher_analysis: dict[str, str] | None = None
    launcher_selection: dict[str, str] | None = None
    prep_stages: dict[str, str] | None = None
    first_frame: dict[str, str] | None = None
    first_valid_world: dict[str, str] | None = None
    first_armed: dict[str, str] | None = None
    armed_events: list[dict[str, str]] = []

    draws: list[float] = []
    toggles: list[float] = []
    picks: list[tuple[float, int]] = []
    views: list[tuple[float, int]] = []
    equipped: list[tuple[float, int]] = []
    owner: int | None = None
    valid_arms = False
    weapon_ok = False

    with path.open("r", encoding="utf-8", errors="replace") as f:
        for raw in f:
            at_s, _, rest = raw.strip().partition(" ")
            try:
                stamp = float(at_s)
            except ValueError:
                continue
            if rest.startswith("perf: scene "):
                kv = parse_kv(rest[len("perf: scene ") :])
                row: dict[str, float] = {}
                for key in (
                    "snapshotMs",
                    "interpMs",
                    "attachLookupMs",
                    "attachBuildMs",
                    "attachTexDecodeMs",
                    "attachUploadMs",
                    "vmDecodeMs",
                    "vmBumpMs",
                    "entityUploadMs",
                    "vmUploadMs",
                ):
                    if key in kv:
                        row[key] = float(kv[key])
                row["attachCalls"] = float(kv.get("attachCalls", "0"))
                row["attachBuilt"] = float(kv.get("attachBuilt", "0"))
                scene_rows.append(row)
            elif rest.startswith("perf: draw "):
                kv = parse_kv(rest[len("perf: draw ") :])
                row = {}
                for key in ("d3dMs", "d2dMs", "presentMs", "captureMs", "totalDrawMs"):
                    if key in kv:
                        row[key] = float(kv[key])
                draw_rows.append(row)
            elif rest.startswith("perf: demoStage1 "):
                demo_stage1 = parse_kv(rest[len("perf: demoStage1 ") :])
            elif rest.startswith("perf: launcherAnalysis "):
                launcher_analysis = parse_kv(rest[len("perf: launcherAnalysis ") :])
            elif rest.startswith("perf: launcherSelection "):
                launcher_selection = parse_kv(rest[len("perf: launcherSelection ") :])
            elif rest.startswith("perf: prepStages "):
                prep_stages = parse_kv(rest[len("perf: prepStages ") :])
            elif rest.startswith("perf: firstFrame "):
                first_frame = parse_kv(rest[len("perf: firstFrame ") :])
            elif rest.startswith("perf: firstValidWorldFrame "):
                first_valid_world = parse_kv(rest[len("perf: firstValidWorldFrame ") :])
            elif rest.startswith("perf: firstArmedFrame "):
                first_armed = parse_kv(rest[len("perf: firstArmedFrame ") :])
            elif rest.startswith("perf: viewmodelArmed "):
                armed_events.append(parse_kv(rest[len("perf: viewmodelArmed ") :]))
            elif "kind=set-paused source=key-space " in rest:
                toggles.append(stamp)
            elif rest.startswith("workspace: d2d follow entity="):
                m = re.search(r"entity=(\d+)", rest)
                if m:
                    picks.append((stamp, int(m.group(1))))
            elif rest.startswith("scene: weaponBody "):
                weapon_ok = " refusal=none fallback=- " in rest
            elif rest.startswith("scene: vmAnim "):
                m = re.search(r"viewEntity=(-?\d+)", rest)
                if m:
                    owner = int(m.group(1))
                    valid_arms = "entityModelMatchesDrawn=1 " in rest
            elif rest.startswith("draw: begin tick="):
                draws.append(stamp)
                if owner is not None:
                    views.append((stamp, owner))
                    if valid_arms and weapon_ok:
                        equipped.append((stamp, owner))

    gaps: list[float] = []
    if picks:
        warmup = picks[0][0] - 5000.0
        for left, right in zip(draws, draws[1:]):
            play = bisect.bisect_right(toggles, left)
            if play % 2 and play == bisect.bisect_right(toggles, right) and left >= warmup:
                gaps.append(right - left)
    elif len(draws) >= 2:
        gaps = [right - left for left, right in zip(draws, draws[1:])]

    camera_lat: list[float] = []
    armed_lat: list[float] = []
    for i, (stamp, target) in enumerate(picks):
        limit = picks[i + 1][0] if i + 1 < len(picks) else stamp + 1500.0
        for rows, dest in ((views, camera_lat), (equipped, armed_lat)):
            j = bisect.bisect_left(rows, (stamp, -1))
            match = next((t for t, actor in rows[j:] if t < limit and actor == target), None)
            if match is not None:
                dest.append(match - stamp)

    return {
        "name": path.stem,
        "scene_rows": scene_rows,
        "draw_rows": draw_rows,
        "demo_stage1": demo_stage1,
        "launcher_analysis": launcher_analysis,
        "launcher_selection": launcher_selection,
        "prep_stages": prep_stages,
        "first_frame": first_frame,
        "first_valid_world": first_valid_world,
        "first_armed": first_armed,
        "armed_events": armed_events,
        "gaps": gaps,
        "camera_lat": camera_lat,
        "armed_lat": armed_lat,
        "total_picks": len(picks),
    }


def print_report(paths: list[Path]) -> None:
    runs = [analyze_trace(p) for p in paths]
    print("=== P1-1 STARTUP / SCAN / PREP / FIRST-FRAME ===")
    for r in runs:
        d1 = r["demo_stage1"] or {}
        la = r["launcher_analysis"] or {}
        ls = r["launcher_selection"] or {}
        ps = r["prep_stages"] or {}
        ff = r["first_frame"] or {}
        fvw = r["first_valid_world"] or {}
        faf = r["first_armed"] or {}
        print(
            f"[{r['name']}] stage1(open={d1.get('openDemoMs','-')} scan={d1.get('scanMs','-')} "
            f"post={d1.get('postScanMs','-')} sessTotal={d1.get('totalMs','-')} "
            f"launchTotal={la.get('totalMs','-')} wait={ls.get('userWaitMs','-')}) "
            f"stage2(ent={ps.get('entityMs','-')} bspVpk={ps.get('bspVpkMs','-')} "
            f"audioUi={ps.get('audioUiMs','-')} gpu={ps.get('gpuReloadMs','-')} "
            f"prepTotal={ps.get('totalPrepMs','-')}) "
            f"stage3(firstDraw={ff.get('sincePrepMs','-')} "
            f"firstWorld={fvw.get('sincePrepMs','-')} firstArmed={faf.get('sincePrepMs','-')})"
        )

    print("\n=== P0-1 5-STAGE PER-FRAME TIMING (ms) ===")
    metrics_scene = [
        ("1.snapshotMs", lambda rows: [x["snapshotMs"] for x in rows if "snapshotMs" in x]),
        ("1.interpMs", lambda rows: [x["interpMs"] for x in rows if "interpMs" in x]),
        ("2.attachLookupMs", lambda rows: [x["attachLookupMs"] for x in rows if "attachLookupMs" in x]),
        ("2.attachBuildMs", lambda rows: [x["attachBuildMs"] for x in rows if "attachBuildMs" in x]),
        ("2.attachTexDecMs", lambda rows: [x["attachTexDecodeMs"] for x in rows if "attachTexDecodeMs" in x]),
        ("3.vmBaseDecMs", lambda rows: [x["vmDecodeMs"] for x in rows if "vmDecodeMs" in x]),
        ("3.vmBumpDecMs", lambda rows: [x["vmBumpMs"] for x in rows if "vmBumpMs" in x]),
        ("4.attachUpMs", lambda rows: [x["attachUploadMs"] for x in rows if "attachUploadMs" in x]),
        ("4.entityGpuUpMs", lambda rows: [x["entityUploadMs"] for x in rows if "entityUploadMs" in x]),
        ("4.vmGpuUpMs", lambda rows: [x["vmUploadMs"] for x in rows if "vmUploadMs" in x]),
    ]
    metrics_draw = [
        ("5.d3dMs", lambda rows: [x["d3dMs"] for x in rows if "d3dMs" in x]),
        ("5.d2dMs", lambda rows: [x["d2dMs"] for x in rows if "d2dMs" in x]),
        ("5.presentMs", lambda rows: [x["presentMs"] for x in rows if "presentMs" in x]),
        ("5.totalDrawMs", lambda rows: [x["totalDrawMs"] for x in rows if "totalDrawMs" in x]),
    ]
    for r in runs:
        print(f"-- {r['name']} (sceneSamples={len(r['scene_rows'])}, drawSamples={len(r['draw_rows'])}) --")
        for label, fn in metrics_scene:
            vals = fn(r["scene_rows"])
            nonzero = [v for v in vals if v > 0.005]
            nz_part = f" | nonzero: {fmt_stats(nonzero)}" if nonzero else ""
            print(f"  {label:<18} {fmt_stats(vals)}{nz_part}")
        for label, fn in metrics_draw:
            vals = fn(r["draw_rows"])
            print(f"  {label:<18} {fmt_stats(vals)}")
        over75 = sum(g > 75.0 for g in r["gaps"])
        over100 = sum(g > 100.0 for g in r["gaps"])
        print(f"  {'frameGapMs':<18} {fmt_stats(r['gaps'])} over75={over75} over100={over100}")

    print("\n=== P0-3 FIRST-PERSON COMPLETE APPEARANCE ===")
    for r in runs:
        by_src: dict[str, list[float]] = defaultdict(list)
        for ev in r["armed_events"]:
            if "readyMs" in ev:
                by_src[ev.get("source", "-")].append(float(ev["readyMs"]))
        src_str = ", ".join(f"{k}: {fmt_stats(v)}" for k, v in sorted(by_src.items()))
        print(
            f"[{r['name']}] totalPicks={r['total_picks']} camera=({fmt_stats(r['camera_lat'])}) "
            f"armedLegacy=({fmt_stats(r['armed_lat'])}) armedMilestone=[{src_str or 'none'}]"
        )


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("usage: frame_timing_report.py <trace1> [<trace2> ...]")
    print_report([Path(arg) for arg in sys.argv[1:]])
