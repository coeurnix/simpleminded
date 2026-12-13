"""Check the shipped Fud dialogue and, optionally, a -smtest -smrescue log."""
import json
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
book = json.loads((root / "Content/Script/fud_script.json").read_text(encoding="utf8"))
assert book == json.loads(Path(__file__).with_name("fud_script_runtime.json").read_text(encoding="utf8"))
stages = book["stages"]
assert set(stages) == {"common", "s1", "s2", "s3", "s3b", "s3c", "s4"}
# Each stage has an independent index. A local entry replaces a common suffix.
for stage, own in stages.items():
    if stage == "common":
        continue
    index = {item["id"].split(".")[1]: item for item in stages["common"] + own}
    phrases = {}
    for item in index.values():
        assert item["lines"] and item["examples"], item["id"]
        for phrase in item["examples"]:
            normalized = " ".join(phrase.casefold().split()).strip(".,!?")
            previous = phrases.setdefault(normalized, item["id"])
            assert previous == item["id"], (stage, previous, phrase)
    print(stage, len(phrases), "distinct phrases")
assert "ghost" not in json.dumps(book).casefold()
if len(sys.argv) > 1:
    log = Path(sys.argv[1]).read_text(encoding="utf8", errors="replace")
    def first_frame(text):
        line = next(line for line in log.splitlines() if text in line)
        return re.search(r"\[ *(\d+)\]LogSimpleminded", line)[1]
    assert first_frame("Calling EMPLOYEE BREAK ROOM") == first_frame("step Anim m_sit_stand_up_chair")
    assert "actions=0 text=You said, Do you work here?" in log
    assert "actions=0 text=No, I'm just here for the tour." in log
    assert "[PATROL] Grubb leaves (caught=0)" in log
    assert "[ACTION] go_through_shutter" in log
    assert "[END] won=1 power=1 alarm=1 valve=1" in log
    print("First ring, recall, patrol, shutter and rescue verified")
