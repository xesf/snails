#!/usr/bin/env python3
"""Replay bot: searches for tool placements that pass a stage at a medal, using `snails --script`, and writes the
winning run as an ordinary .SGD (plays back with `snails --replay`).

  replay_bot.py STAGE_ID...|all [--medal gold|silver|bronze] [--budget SECONDS per stage] [--out DIR] [--jobs N] [--seed S]

The search is a parallel hill climb over a list of placements (time, tool, tile). Each candidate is one headless
run of the game (about a second); a generation runs JOBS mutants of the best script at once. The fitness is
(reached the medal, completed, medal, snails safe, fewer dead, score). Nothing here is part of the game build.
"""
import argparse, json, os, random, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SNAILS = os.path.join(ROOT, "build/apps/snails")
MEDALS = {"None": 0, "Bronze": 1, "Silver": 2, "Gold": 3}
TOOL_NAMES = {"TOOL_BOX": "Box", "TOOL_SALT": "Salt", "TOOL_VITAMIN": "Vitamin", "TOOL_TRAMPOLINE": "Trampoline",
              "TOOL_COPPER": "Copper", "TOOL_DYNAMITE": "Dynamite", "TOOL_APPLE": "Apple",
              "TOOL_DYNAMITE_BOX": "DynamiteBox", "TOOL_DYNAMITE_BOX_TRIGGERED": "DynamiteBoxTriggered",
              "TOOL_DIRECTIONAL_BOX_CW": "DirectionalBoxCW", "TOOL_DIRECTIONAL_BOX_CCW": "DirectionalBoxCCW"}


def find_stage(stage_id):
    for theme in sorted(os.listdir(os.path.join(ROOT, "assets/src/stages"))):
        p = os.path.join(ROOT, "assets/src/stages", theme, stage_id + ".stage.json")
        if os.path.exists(p):
            return json.load(open(p))
    sys.exit("no stage " + stage_id)


class Stage:
    def __init__(self, stage_id):
        d = find_stage(stage_id)
        self.id = stage_id
        b = d["board"]
        self.cols, self.rows = b["columns"], b["rows"]
        self.tile = int(b["tiles"]["width"])
        grid = b["tiles"]["grid"]
        # cells next to a solid tile are likelier places for a tool; every cell stays possible
        solid = lambda c, r: 0 <= r < len(grid) and 0 <= c < len(grid[r]) and grid[r][c] != 0
        self.cells, self.near = [], []
        for r in range(self.rows):
            for c in range(self.cols):
                if solid(c, r):
                    continue
                self.cells.append((c, r))
                if any(solid(c + dc, r + dr) for dc in (-1, 0, 1) for dr in (-1, 0, 1)):
                    self.near.append((c, r))
        self.cell_set = set(self.cells)
        self.tools = [(TOOL_NAMES[t["id"]], t["quantity"]) for t in d["tools"] if t["id"] in TOOL_NAMES]
        self.medals = d["medals"]
        self.time_limit = d["medals"]["bronze"]["timeNeededMs"] or 150000  # no medal after the bronze time


def fitness(res, target):
    if res is None:
        return (0,) * 7
    medal = MEDALS.get(res["medal"], 0)
    done = res["completed"] and res["ended"]
    return (1 if done and medal >= target else 0, 1 if done else 0, medal if done else 0, res["safe"], -res["near"] // 30,
            -res["dead"], res["score"])


# -1: each proposal either ignores the traces or aims at them
TRACE_AIM = float(os.environ.get("BOT_TRACE_AIM", "-1"))
VERBOSE = bool(os.environ.get("BOT_VERBOSE"))
RESULT = re.compile(r"RESULT stage=(\S+) ended=(\d) completed=(\d) medal=(\S+(?: \S+)?) score=(-?\d+) time=([\d.]+) "
                    r"safe=(\d+) dead=(\d+) coins=(\d+)/(\d+)/(\d+) near=(\d+)")


def run(stage, actions, workdir, tag, record=None):
    path = os.path.join(workdir, tag + ".txt")
    with open(path, "w") as f:
        for ms, tool, c, r in sorted(actions):
            f.write("%d %s %d %d\n" % (ms, tool, c * stage.tile + stage.tile // 2, r * stage.tile + stage.tile // 2))
    cmd = [SNAILS, "--script", stage.id, path, "--max-seconds", str(int(stage.time_limit / 1000 * 1.15) + 25), "--out", os.path.join(workdir, tag + ".out")]
    if record:
        cmd += ["--record", record]
    out = subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT).stdout
    m = RESULT.search(out)
    if not m:
        return None
    g = m.groups()
    trace = []
    tm = re.search(r"^TRACE (.*)$", out, re.M)
    if tm:
        for item in tm.group(1).split(";"):
            if item.count(":") == 3:
                t, x, y, d = (int(v) for v in item.split(":"))
                trace.append((t, x, y, d))
    return dict(ended=g[1] == "1", completed=g[2] == "1", medal=g[3], score=int(g[4]), time=float(g[5]), safe=int(g[6]),
                dead=int(g[7]), coins=(int(g[8]), int(g[9]), int(g[10])), near=int(g[11]), trace=trace)


def mutate(stage, actions, rng, horizon, trace=()):
    acts = list(actions)
    left = {name: q for name, q in stage.tools}
    for _, tool, _, _ in acts:
        left[tool] -= 1
    for _ in range(rng.choice([1, 1, 1, 2, 3])):
        what = rng.choice(["add"] * 3 + (["move", "retime", "remove", "retool"] if acts else []))
        usable = [t for t, q in left.items() if q > 0]
        if what == "add" and usable:
            tool = rng.choice(usable)
            cell = rng.choice(stage.near if stage.near and rng.random() < 0.8 else stage.cells)
            ms = rng.choice([rng.randint(500, 4000), rng.randint(500, horizon)])
            if trace and rng.random() < (TRACE_AIM if TRACE_AIM >= 0 else rng.choice([0, 0.6])):
                # aim at where a snail was: later points (where it got stuck or died) and deaths are likelier
                pts = [p for p in trace if p[3]] + trace[-max(8, len(trace) // 3):]
                t, x, y, _ = rng.choice(pts)
                cell = (min(stage.cols - 1, max(0, x // stage.tile + rng.randint(-2, 2))),
                        min(stage.rows - 1, max(0, y // stage.tile + rng.randint(-2, 2))))
                ms = max(300, t - rng.randint(0, 3000))
            acts.append((ms, tool, cell[0], cell[1]))
            left[tool] -= 1
        elif what == "move":
            i = rng.randrange(len(acts))
            ms, tool, c, r = acts[i]
            if rng.random() < 0.5:
                c = min(stage.cols - 1, max(0, c + rng.choice([-2, -1, 1, 2])))
                r = min(stage.rows - 1, max(0, r + rng.choice([-2, -1, 1, 2])))
            else:
                c, r = rng.choice(stage.near or stage.cells)
            acts[i] = (ms, tool, c, r)
        elif what == "retime":
            i = rng.randrange(len(acts))
            ms, tool, c, r = acts[i]
            acts[i] = (max(500, ms + rng.choice([-2000, -500, -100, 100, 500, 2000])), tool, c, r)
        elif what == "remove":
            acts.pop(rng.randrange(len(acts)))
        elif what == "retool":
            i = rng.randrange(len(acts))
            ms, tool, c, r = acts[i]
            others = [t for t, q in left.items() if q > 0 and t != tool]
            if others:
                acts[i] = (ms, rng.choice(others), c, r)
    return acts


def sweep(stage, actions, trace, rng, n):
    """Systematic additions: every usable tool at cells around trace anchors (deaths, the last positions, evenly
    spaced samples), a few lead times each. Shuffled, so a generation takes the next n of them."""
    left = {name: q for name, q in stage.tools}
    for _, tool, _, _ in actions:
        left[tool] -= 1
    usable = [t for t, q in left.items() if q > 0]
    if not usable or not trace:
        return []
    anchors = [p for p in trace if p[3]] + trace[-12:] + trace[::max(1, len(trace) // 12)]
    out = set()
    for t, x, y, _ in anchors:
        for tool in usable:
            for dc in (-2, -1, 0, 1, 2):
                for dr in (-1, 0, 1, 2):
                    c, r = x // stage.tile + dc, y // stage.tile + dr
                    if 0 <= c < stage.cols and 0 <= r < stage.rows and (c, r) in stage.cell_set:
                        for lead in (500, 1500, 3000):
                            out.add((max(300, t - lead), tool, c, r))
    out = list(out)
    rng.shuffle(out)
    return [list(actions) + [a] for a in out[:n]]


def write_script(stage, acts, path):
    with open(path, "w") as f:
        for ms, tool, c, r in sorted(acts):
            f.write("%d %s %d %d\n" % (ms, tool, c * stage.tile + stage.tile // 2, r * stage.tile + stage.tile // 2))


def solve(stage, target, budget, out, jobs, rng, pool):
    """Climbs until a run completes with at least the target medal. Every medal level reached on the way is saved
    as OUT/STAGE_Medal.SGD (with its script). Returns the highest medal reached (0 when none)."""
    horizon = stage.time_limit
    best_acts = []
    best = run(stage, best_acts, out, "base")
    best_fit = fitness(best, target)
    saved = 0
    t0 = time.time()
    gen = 0

    def save(medal, acts):
        name = {1: "Bronze", 2: "Silver", 3: "Gold"}[medal]
        sgd = os.path.join(out, "%s_%s.SGD" % (stage.id, name))
        run(stage, acts, out, "final", record=sgd)
        write_script(stage, acts, os.path.join(out, "%s_%s.txt" % (stage.id, name)))

    while True:
        if best and best["completed"] and best["ended"] and MEDALS.get(best["medal"], 0) > saved:
            saved = MEDALS[best["medal"]]
            save(saved, best_acts)
            print("  %s: %s reached after %d generations, %.0fs" % (stage.id, best["medal"], gen, time.time() - t0), flush=True)
        if saved >= target or time.time() - t0 >= budget:
            break
        gen += 1
        cands = sweep(stage, best_acts, best["trace"], rng, jobs) if best and gen % 2 else []
        cands += [mutate(stage, best_acts, rng, horizon, best["trace"] if best else ()) for _ in range(jobs - len(cands))]
        futs = [pool.submit(run, stage, c, out, "g%d" % i) for i, c in enumerate(cands)]
        for c, f in zip(cands, futs):
            res = f.result()
            fit = fitness(res, target)
            if fit >= best_fit and (fit > best_fit or len(c) <= len(best_acts)):
                if fit > best_fit and VERBOSE:
                    print("    gen %d %s %s" % (gen, fit, sorted(c)), flush=True)
                best_acts, best, best_fit = c, res, fit
    return saved


def all_stage_ids():
    ids = []
    for theme in sorted(os.listdir(os.path.join(ROOT, "assets/src/stages"))):
        d = os.path.join(ROOT, "assets/src/stages", theme)
        if os.path.isdir(d) and theme.startswith("Theme"):  # the 84 shipped stages; Custom is the players' set
            ids += sorted(f[:-len(".stage.json")] for f in os.listdir(d) if f.endswith(".stage.json"))
    return ids


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("stages", nargs="+", help="stage ids, or 'all'")
    ap.add_argument("--medal", default="gold", choices=["bronze", "silver", "gold"], help="stop when this medal is reached")
    ap.add_argument("--budget", type=int, default=300, help="seconds per stage")
    ap.add_argument("--out", default=os.path.join(ROOT, "build/bot"))
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    ids = all_stage_ids() if a.stages == ["all"] else a.stages
    target = MEDALS[a.medal.capitalize()]
    rng = random.Random(a.seed)
    results = {}
    with ThreadPoolExecutor(a.jobs) as pool:
        for sid in ids:
            if all(os.path.exists(os.path.join(a.out, "%s_%s.SGD" % (sid, m))) for m in ["Bronze", "Silver", "Gold"][:target]):
                continue  # done in an earlier run
            results[sid] = solve(Stage(sid), target, a.budget, a.out, a.jobs, rng, pool)
            print("%s %s: best medal %s" % ("SOLVED" if results[sid] >= target else "UNSOLVED", sid,
                                            ["none", "Bronze", "Silver", "Gold"][results[sid]]), flush=True)
    print("%d/%d stages reached %s" % (sum(1 for v in results.values() if v >= target), len(results), a.medal))
    return 0


if __name__ == "__main__":
    sys.exit(main())
