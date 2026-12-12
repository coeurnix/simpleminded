"""Count examples and catch repeated phrases without loading an embedding model."""
import json
import sys
from pathlib import Path

path = Path(__file__).with_name(sys.argv[1] if len(sys.argv) > 1 else "fud_script.json")
book = json.loads(path.read_text(encoding="utf-8"))
seen = {}
errors = []
for stage in book["stages"].values():
    for intent in stage:
        name = intent["id"]
        count = len(intent["examples"])
        print(f"{name:25} {count}")
        if not 14 <= count <= 20:
            errors.append(f"{name} outside 14-20 examples")
        for phrase in intent["examples"]:
            key = " ".join(phrase.casefold().split()).strip(".,!?")
            if key in seen:
                errors.append(f"Duplicate {phrase!r} in {seen[key]} and {name}")
            seen[key] = name
if errors:
    sys.exit("\n".join(errors))
print(f"{len(seen)} unique examples")
