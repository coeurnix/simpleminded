"""Contact sheet of a capture: main feed and coverage angles at given capture times.
    python SourceArt/Jam/Reel/peek.py RUN out.jpg t1 t2 ...   (each row: main | coverage camera recording then)"""
import os, sys, bisect, cv2, numpy as np
from pathlib import Path
run, out, ts = Path(sys.argv[1]), sys.argv[2], [float(x) for x in sys.argv[3:]]
def feeds():
    d = {"main": run}
    for p in run.iterdir():
        if p.is_dir() and any(p.iterdir()): d[p.name] = p
    return {k: sorted(int(f.stem) for f in v.glob("*.jpg")) for k, v in d.items()}, d
F, D = feeds()
def frame(name, t):
    fs = F[name]; i = bisect.bisect_left(fs, t * 1000)
    if i >= len(fs) or abs(fs[i] - t * 1000) > 200: return None
    return cv2.resize(cv2.imread(str(D[name] / f"{fs[i]:08d}.jpg")), (640, 360))
rows = []
for t in ts:
    m = frame("main", t)
    cov = next(((k, f) for k in F if k != "main" for f in [frame(k, t)] if f is not None), (None, None))
    m = m if m is not None else np.zeros((360, 640, 3), np.uint8)
    c = cov[1] if cov[1] is not None else np.zeros((360, 640, 3), np.uint8)
    cv2.putText(m, f"{t:.1f}", (8, 350), cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 0, 255), 2)
    cv2.putText(c, str(cov[0]), (8, 350), cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 255), 2)
    rows.append(np.hstack([m, c]))
pairs = [np.hstack(rows[i:i + 2]) if i + 1 < len(rows) else np.hstack([rows[i], np.zeros_like(rows[i])]) for i in range(0, len(rows), 2)]
cv2.imwrite(out, np.vstack(pairs))
