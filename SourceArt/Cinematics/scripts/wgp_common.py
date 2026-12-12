"""Shared helpers for running WanGP generations headlessly for Simpleminded."""
import os, shutil, sys, time, json
WGP_ROOT = os.environ.get("WGP_ROOT", os.path.expanduser("~/Projects/WanGP"))
sys.path.insert(0, WGP_ROOT)
OUT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
_session = None

def session():
    global _session
    if _session is None:
        from shared.api import init
        _session = init(console_output=False)
    return _session

def gen(settings, dest, force=False):
    """Run one WanGP task and copy its first output to dest (relative to Cinematics/)."""
    dest = os.path.join(OUT, dest)
    if os.path.exists(dest) and not force:
        print("skip", dest, flush=True); return dest
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    t = time.time()
    job = session().submit_task(settings)
    res = job.result()
    if not res.success:
        print("FAILED", dest, [e.message for e in res.errors], flush=True); return None
    src = res.generated_files[0]
    shutil.copyfile(src, dest)
    print(f"ok {dest} ({time.time()-t:.0f}s) <- {src}", flush=True)
    return dest
