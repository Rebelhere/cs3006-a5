"""Build Part D summaries from measurements and the approved communication model.
usage: python3 results/partD/final.py <repository dir> <out dir> <roll> <cutoff>"""
import json, re, statistics as st, sys, pathlib
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

# Older Matplotlib versions still access this alias, removed in NumPy 2.
if not hasattr(np, "Inf"):
    np.Inf = np.inf

src, out, roll, cutoff = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3], int(sys.argv[4])
out.mkdir(parents=True, exist_ok=True)
N, BYTES = 134217728, 4
ORDER = ["M1", "M3", "M4", "M2"]                 # rank order in hosts1..hosts4
THREADS = {"M1": 4, "M2": 4, "M3": 4, "M4": 6}
C = {m: sum(THREADS[h] for h in ORDER[:m]) for m in range(1, 5)}
# Measured with 8 MB MPI transfers between the machines (Mb/s), 4 Dec 2026, 00:15-00:50 PKT.
BW = {("M1", "M3"): 19.6, ("M3", "M1"): 6.0, ("M3", "M4"): 5.5, ("M4", "M2"): 2.4, ("M2", "M4"): 2.4}
ASSUMED = {("M4", "M3"): 4.4}                     # not measured (M3 dropped off); M4's measured M4 -> M1 rate
BW_ALL = {**BW, **ASSUMED}

def lines(name):
    p = src / name
    return [l.strip() for l in p.read_text().splitlines()] if p.exists() else []

# Ts: last three baseline lines (t_seq column)
base = [l.split(",") for l in lines("logs/baseline_Ts.txt") if l and not l.startswith("#")][-3:]
ts_runs = [float(b[3]) for b in base]
Ts = st.median(ts_runs)
# m = 1: last three OK RESULT,1 lines in raw.csv
res1 = [l.split(",") for l in lines("results/raw.csv") if l.startswith("RESULT,1,") and l.endswith(",OK")][-3:]
t1_runs = [float(r[3]) for r in res1]
T1 = st.median(t1_runs); T1_local = st.median(float(r[4]) for r in res1)
# local block sorts: machine,m,n,threads,cutoff,t_seq,t_omp,OK
loc = {}
for l in lines("logs/local_blocks.txt"):
    f = l.split(",")
    if l.startswith("#") or len(f) < 8 or f[-1] != "OK":
        continue
    loc.setdefault((f[0].upper(), int(f[1])), []).append(float(f[6]))
loc = {k: v[-3:] for k, v in loc.items()}          # latest three runs per machine and m
local_med = {k: st.median(v) for k, v in loc.items()}
# merge on M1 only: RESULT,p,n,T,Tl,Tc,Tm,OK
merge = {}
for l in lines("logs/merge_local.txt"):
    if l.startswith("RESULT,") and l.endswith(",OK"):
        f = l.split(","); merge[int(f[1])] = float(f[6])

def pairs(p, phase):
    start = 0 if phase % 2 == 0 else 1
    return [(i, i + 1) for i in range(start, p - 1, 2)]

def comm_model(m, n):
    block = -(-n // m) * BYTES * 8 / 1e6         # Mbit per block
    total, detail = 0.0, []
    for ph in range(m):
        t = 0.0
        for a, b in pairs(m, ph):
            ha, hb = ORDER[a], ORDER[b]
            rate = min(BW_ALL[(ha, hb)], BW_ALL[(hb, ha)])
            t = max(t, block / rate)
        total += t; detail.append(t)
    return total, detail

# Goal 6 check (n = 1,000,003, m = 4), if this teammate has one
g6 = [l for l in lines("logs/cluster_goal6.txt") if l.startswith("RESULT,4,")]
g6_meas = float(g6[-1].split(",")[5]) if g6 else None
g6_model = comm_model(4, 1000003)[0]
ratio = (g6_meas / g6_model) if g6_meas else None

rows = [{"m": 1, "C": C[1], "T": T1, "T_local": T1_local, "T_comm": 0.0, "T_merge": 0.0,
         "T_hi": T1, "measured": True}]
for m in (2, 3, 4):
    tl = max(local_med[(h, m)] for h in ORDER[:m])
    tc, _ = comm_model(m, N)
    tm = merge.get(m, 0.0)
    rows.append({"m": m, "C": C[m], "T": tl + tc + tm, "T_local": tl, "T_comm": tc, "T_merge": tm,
                 "T_hi": tl + tc * ratio + tm if ratio else None, "measured": False})
for r in rows:
    r["S"] = Ts / r["T"]; r["S_rel"] = T1 / r["T"]; r["E_node"] = r["S_rel"] / r["m"]; r["E_core"] = r["S"] / r["C"]

# plots
ms = [r["m"] for r in rows]
lab = ["1 measured"] + [f"{m} model" for m in ms[1:]]
plt.rcParams.update({"font.size": 10})
fig, ax = plt.subplots(figsize=(6, 3.6))
ax.plot(ms, [r["S"] for r in rows], "o-", color="black", label="S = Ts / T(m)")
ax.plot(ms, [r["S_rel"] for r in rows], "s--", color="0.4", label="S_rel = T(1) / T(m)")
ax.plot(ms, ms, ":", color="0.6", label="ideal S_rel = m")
ax.set_xticks(ms, lab); ax.set_xlabel("machines m"); ax.set_ylabel("speedup (log scale)"); ax.set_yscale("log")
ax.set_title(f"{roll}: speedup; m = 2-4 are model-based"); ax.legend(); ax.grid(alpha=.3)
fig.subplots_adjust(left=.16, right=.98, bottom=.22, top=.84)
fig.savefig(out / "speedup.png", dpi=200); plt.close(fig)

fig, ax = plt.subplots(figsize=(6, 3.6))
ax.plot(ms, [r["E_node"] for r in rows], "o-", color="black", label="E_node = S_rel / m")
ax.plot(ms, [r["E_core"] for r in rows], "s--", color="0.4", label="E_core = S / C(m)")
ax.set_xticks(ms, lab); ax.set_xlabel("machines m"); ax.set_ylabel("efficiency (fraction)"); ax.set_ylim(0, 1)
ax.set_title(f"{roll}: efficiency; m = 2-4 are model-based"); ax.legend(); ax.grid(alpha=.3)
fig.subplots_adjust(left=.16, right=.98, bottom=.22, top=.84)
fig.savefig(out / "efficiency.png", dpi=200); plt.close(fig)

fig, ax = plt.subplots(figsize=(6, 3.6))
b1 = [r["T_local"] for r in rows]; b2 = [r["T_comm"] for r in rows]; b3 = [r["T_merge"] for r in rows]
colors = ["0.25", "0.55", "0.8"]
hatch = ["" if r["measured"] else "//" for r in rows]
for i in range(len(rows)):
    ax.bar(i, b1[i], color=colors[0], edgecolor="black", hatch=hatch[i], label="T_local" if i == 0 else None)
    ax.bar(i, b2[i], bottom=b1[i], color=colors[1], edgecolor="black", hatch=hatch[i], label="T_comm" if i == 0 else None)
    ax.bar(i, b3[i], bottom=b1[i] + b2[i], color=colors[2], edgecolor="black", hatch=hatch[i], label="T_merge" if i == 0 else None)
ax.set_xticks(range(len(rows)), lab); ax.set_ylabel("seconds"); ax.set_xlabel("machines m (hatched = model-based)")
ax.set_title(f"{roll}: time breakdown; m = 2-4 are model-based"); ax.legend(); ax.grid(alpha=.3, axis="y")
fig.subplots_adjust(left=.16, right=.98, bottom=.22, top=.84)
fig.savefig(out / "breakdown.png", dpi=200); plt.close(fig)

conditions = [l.lstrip("# ").strip() for l in lines("logs/run_conditions.txt") if l]
data = {"conditions": conditions, "roll": roll, "cutoff": cutoff, "N": N, "order": ORDER, "threads": THREADS, "C": C,
        "Ts": Ts, "ts_runs": ts_runs, "T1": T1, "t1_runs": t1_runs,
        "local": {f"{h},{m}": {"median": local_med[(h, m)], "runs": loc[(h, m)]} for (h, m) in sorted(loc)},
        "merge": merge, "bw": {f"{a}->{b}": v for (a, b), v in BW.items()},
        "bw_assumed": {f"{a}->{b}": v for (a, b), v in ASSUMED.items()},
        "comm_phases": {m: comm_model(m, N)[1] for m in (2, 3, 4)},
        "g6_meas": g6_meas, "g6_model": g6_model, "ratio": ratio, "rows": rows}
(out / "final.json").write_text(json.dumps(data, indent=1))
for r in rows:
    print(f"m={r['m']} C={r['C']:2d} T={r['T']:9.2f} (hi {r['T_hi'] if r['T_hi'] is None else round(r['T_hi'],1)}) "
          f"local={r['T_local']:.3f} comm={r['T_comm']:.1f} merge={r['T_merge']:.3f} "
          f"S={r['S']:.3f} Srel={r['S_rel']:.4f} En={r['E_node']:.4f} Ec={r['E_core']:.4f} "
          f"{'MEASURED' if r['measured'] else 'MODEL-BASED'}")
print("Ts", Ts, "T1", T1, "goal6 meas/model", g6_meas, round(g6_model, 2), ratio)
