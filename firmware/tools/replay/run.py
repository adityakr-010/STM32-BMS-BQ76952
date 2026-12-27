"""SOC error on measured 50E discharges. Usage: run.py CACHE_DIR [BMS_C_DIR]"""
import subprocess, sys, glob
import numpy as np
src = sys.argv[2] if len(sys.argv) > 2 else 'src'
# Replay only: widen the trip limits so full-range lab cycles reach the estimator. Firmware is unchanged.
code = open(src + '/bms.c').read()
for old, new in (('hi >= 4250', 'hi >= 4260'), ('lo <= 3000', 'lo <= 2400'), ('hot >= 450', 'hot >= 700'),
                 ('hot >= 400', 'hot >= 700'), ('cold <= 50', 'cold <= -100')):
    assert old in code, old
    code = code.replace(old, new)
open('/tmp/bms_replay.c', 'w').write(code)
subprocess.run(['cc', '-std=c11', '-O2', '-I' + src, '/tmp/bms_replay.c', 'tools/replay/replay.c', '-lm', '-o', '/tmp/replay'], check=True)
res = {k: [] for k in ('after rest', 'after rest, +50 mA sensor bias', 'start mid-discharge, no rest')}
shown = {k: 0 for k in res}
traces = 0
for f in sorted(glob.glob(sys.argv[1] + '/S004_*.npz') + glob.glob(sys.argv[1] + '/021_*.npz')):
    d = np.load(f)
    idx = np.flatnonzero(d['s'] == 22)
    if len(idx) < 100:
        continue
    for seg in np.split(idx, np.flatnonzero(np.diff(idx) > 1) + 1):
        t, v, i, T = (d[k][seg] for k in ('t', 'v', 'i', 'T'))
        if len(seg) < 100 or np.diff(t).max() > 15 or np.diff(t).min() < 0 or not np.isfinite(T).all():
            continue
        q = np.concatenate([[0], np.cumsum(-(i[1:] + i[:-1]) / 2 * np.diff(t))]) / 3600
        if not 3 < q[-1] < 5.4:
            continue
        traces += 1
        g = np.arange(t[0], t[-1], .1)
        V, I, C, Z = (np.interp(g, t, x) for x in (v, i, T, 1 - q / q[-1]))
        for name in res:
            start = len(g) // 3 if 'mid' in name else 0
            bias = 50 if 'bias' in name else 0
            lead = [] if 'mid' in name else [f'{V[0]*1000:.0f} 0 {C[0]*10:.0f}'] * 6600
            lines = lead + [f'{a*1000:.0f} {b*1000+bias:.0f} {c*10:.0f}' for a, b, c in zip(V[start:], I[start:], C[start:])]
            out = subprocess.run(['/tmp/replay'], input='\n'.join(lines), capture_output=True, text=True, check=True).stdout.split()
            z = np.array(out[len(lead):], float)
            have = z >= 0
            if have.any():
                shown[name] += 1
                res[name].append(np.abs(z[have] / 10 - 100 * Z[start:start + len(z)][have]).mean())
print(traces, 'measured discharges')
for k, e in res.items():
    print(f'  {k:34}', f'mean error {np.mean(e):.2f} %, worst trace {np.max(e):.2f} %, SOC shown in {shown[k]}' if e else 'no SOC shown')
