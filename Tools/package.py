"""Build and validate a Windows Shipping stage. Run on Windows with the game closed."""
from pathlib import Path
import json
import os
import subprocess as sp
import sys

root = Path(__file__).resolve().parents[1]
os.chdir(root)
ue = Path(os.environ.get("UE_ROOT", Path.home() / "Epic Games/UE_5.8")) / "Engine"
project = root / "Simpleminded.uproject"
stage = root / "Saved/StagedBuilds/Windows"
receipt = root / "Binaries/Win64/Simpleminded-Win64-Shipping.target"
weights = {"Qwen3.5-9B-abliterated-Q4_K_M.gguf", "all-MiniLM-L6-v2-Q4_K_M.gguf"}


def validate():
    game = stage / "Simpleminded"
    if not (stage / "Simpleminded.exe").is_file():
        raise RuntimeError("Missing bootstrap executable")
    # Vulkan build (Config/DefaultGame.ini LlamaCppBackend): no CUDA payload, no debug symbols.
    extra = [p for p in stage.rglob("*") if p.name.lower().startswith(("ggml-cuda", "cublas", "cudart")) or p.suffix.lower() == ".pdb"]
    if extra:
        raise RuntimeError(f"Unexpected files in stage: {extra[:5]}")
    # Both maps must be cooked: Begin opens L_Factory by path, so nothing references it from the menu.
    registry = (root / "Saved/Cooked/Windows/Simpleminded/Metadata/ReferencedSet.txt").read_text(encoding="utf-8").split()
    for need in ("/game/maps/l_mainmenu", "/game/maps/l_factory", "/game/env/stage8_signsandlife/sm_fly/sm_fly"):
        if need not in registry:
            raise RuntimeError(f"{need} was not cooked")
    found = list(stage.rglob("*.gguf"))
    if {p.name for p in found} != weights or len(found) != len(weights):
        raise RuntimeError(f"Unexpected weights in stage: {found}")
    for page in (root / "Content/Cinematics").glob("*/index.html"):
        staged = game / "Content/Cinematics" / page.parent.name / "index.html"
        if not staged.is_file():
            raise RuntimeError(f"Cinematic not staged: {staged}")
    storage = game / "TryllStorage"
    for key in ("s1", "s2", "s3", "s3b", "s3c", "s4"):
        if (storage / f"Simpleminded/fud_script/{key}.index").stat().st_size == 0:
            raise RuntimeError(f"Missing intent index {key}")
    models = storage / "models"
    registered = json.loads((models / "downloads.json").read_text(encoding="utf8"))["downloads"]
    if len(registered) != 5:
        raise RuntimeError("Expected five production models")
    for entry in registered:
        for f in entry["files"]:
            path = models / entry["folder"] / f
            if path.stat().st_size == 0:
                raise RuntimeError(path)
        print("Verified", entry["name"])
    print("Windows stage:", stage)


def make_zip():
    # One folder, Simpleminded/, holding the whole game. Weights and paks are already compressed: store them.
    import zipfile
    out = root / "Saved/Simpleminded-Windows.zip"
    with zipfile.ZipFile(out, "w", allowZip64=True) as z:
        for p in sorted(stage.rglob("*")):
            if p.is_file() and not p.name.startswith("Manifest_"):
                stored = p.suffix.lower() in {".gguf", ".onnx", ".ucas", ".utoc", ".pak", ".bin"}
                z.write(p, Path("Simpleminded") / p.relative_to(stage),
                        zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED)
    print(f"Zip: {out} ({out.stat().st_size / 2**30:.2f} GiB)")


if "--validate" in sys.argv:
    validate()
    if "--zip" in sys.argv:
        make_zip()
    sys.exit()

if "--stage-only" not in sys.argv:
    sp.run([sys.executable, "Tools/prepare_package.py"], check=True)
    sp.run([ue / "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe",
            "Simpleminded", "Win64", "Shipping", f"-Project={project}",
            "-WaitMutex", "-MaxParallelActions=4", "-NoUBTMakefiles"], check=True)
if "--build-only" in sys.argv:
    sys.exit()

# Tryll 0.11 includes unregistered folders below LocalModels as loose files.
# Its Production payload already lives under models/. Exclude the entire local
# scratch folder from the generated receipt during staging. Leave sources alone.
original = receipt.read_bytes()
data = json.loads(original)
deps = [e for e in data["RuntimeDependencies"] if "/tryllstorage/localmodels/" not in e["Path"].lower().replace("\\", "/")]
data["RuntimeDependencies"] = deps
selected = [Path(e["Path"]).name for e in deps if e["Path"].lower().endswith(".gguf")]
if set(selected) != weights or len(selected) != len(weights):
    raise RuntimeError(f"Unexpected model payload: {selected}")
try:
    receipt.write_text(json.dumps(data, indent=2), encoding="utf8")
    sp.run([ue / "Build/BatchFiles/RunUAT.bat", "BuildCookRun", f"-project={project}", "-noP4",
            "-platform=Win64", "-clientconfig=Shipping", "-skipbuild", "-cook", "-stage",
            "-pak", "-iostore", "-compressed", "-nodebuginfo", "-unattended", "-utf8output", "-noeditor"], check=True)
finally:
    receipt.write_bytes(original)
validate()

if "--zip" in sys.argv:
    make_zip()
