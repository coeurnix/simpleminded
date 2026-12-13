"""Prepare a local Tryll 0.11 install for UBT's Production bake. No downloads.

Run with the editor and its server closed. Only use the existing local payload.
The manifest can lose its downloads list after a server update even though
the four speech/embedding packages are present and usable in the editor.
"""
import json
import hashlib
from pathlib import Path
import shutil
import re

project = Path(__file__).resolve().parents[1]
storage = project / "TryllStorage"
models = storage / "models"
manifest = models / "downloads.json"
catalog = project / "Plugins/TryllClient/Binaries/ThirdParty/TryllServer/Default/data/models.json"
book = json.loads((project / "Content/Script/fud_script.json").read_text(encoding="utf8"))["stages"]


def write(path, data):
    text = json.dumps(data, indent=2, ensure_ascii=False)+"\n"
    if path.exists() and path.read_text(encoding="utf8") == text:
        return
    tmp = path.with_suffix(".tmp")
    tmp.write_text(text, encoding="utf8")
    tmp.replace(path)


data = json.loads(manifest.read_text(encoding="utf8"))
known = {e["name"] for e in data["downloads"]}
required = {"Pocket TTS (int8)", "Silero VAD", "Parakeet TDT 0.6B v3 (int8)", "All-MiniLM-L6-v2 (Q4_K_M)"}
for model in json.loads(catalog.read_text(encoding="utf8"))["models"]:
    name = model["name"]
    if name not in required - known:
        continue
    v = model["variants"][0]
    folder = v["huggingface_repo"].replace("/", "--")
    files = v.get("files") or list(v["tts_files"].values())
    total = 0
    hashes = {}
    for file in files:
        path = models / folder / file
        with path.open("rb") as stream:
            hashes[file] = hashlib.file_digest(stream, "sha256").hexdigest()
        total += path.stat().st_size
    data["downloads"].append(dict(name=name, engine=v["engine"], folder=folder, files=files,
                                  total_bytes=total, file_sha256=hashes))
    known.add(name)
    print("Re-indexed", name)
if required - known:
    raise RuntimeError(required - known)
if len(data["downloads"]) > len(json.loads(manifest.read_text(encoding="utf8"))["downloads"]):
    backup = project / "Saved/downloads.before-bake.json"
    backup.parent.mkdir(exist_ok=True)
    if not backup.exists():
        shutil.copy2(manifest, backup)
    write(manifest, data)

# Mirror SMFudScript::ForStage even on a fresh checkout with no playthrough.
kb = storage / "Simpleminded/fud_script"
kb.mkdir(parents=True, exist_ok=True)
schema = "fud_intents.schema.json"
write(kb / schema, dict(version=1, embedding_model="All-MiniLM-L6-v2 (Q4_K_M)",
                        fields=[dict(name="intent", type="string", default="")]))
# SMGameData::ScriptKey: rooms 1-4, plus Grubb's rounds (s3b) and the blackout (s3c) in the Kettle Room.
for key in ("s1", "s2", "s3", "s3b", "s3c", "s4"):
    records = []
    # A stage intent named like a common one ("s3c.surroundings") replaces it in that stage.
    own = {i["id"].split(".", 1)[1] for i in book[key]}
    common = [i for i in book["common"] if i["id"].split(".", 1)[1] not in own]
    for intent in common + book[key]:
        for i, text in enumerate(intent["examples"]):
            records.append(dict(id=intent["id"]+"#"+str(i), text=text, metadata={"intent": intent["id"]}))
    dest = kb / f"{key}.kb.json"
    if not dest.exists() or json.loads(dest.read_text(encoding="utf8")) != records:
        write(dest, records)
    write(kb / f"{key}.json", dict(version=1, schema=schema, records_file=dest.name, index_file=f"{key}.index"))
    print(key, len(records), "examples")
data_source = (project / "Source/Simpleminded/SMGameData.cpp").read_text(encoding="utf8")
body = data_source.split("FString SMGameData::Hotwords()", 1)[1].split("}", 1)[0]
hotwords = "".join(re.findall(r'"([^"]+)"', body)).replace("\\n", "\n")
assert "Fud" in hotwords
(storage / "Simpleminded/hotwords.txt").write_text(hotwords, encoding="utf8")
voices = storage / "Simpleminded/voices/fud"
voices.mkdir(parents=True, exist_ok=True)
for file in (project / "Content/Voices/fud").glob("*.wav"):
    shutil.copy2(file, voices / file.name)
