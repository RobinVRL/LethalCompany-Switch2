"""Apply only port-owned changes to a fresh, local ILSpy export."""
from pathlib import Path
import hashlib
import json

def digest(lines):
    return hashlib.sha256("".join(lines).encode("utf-8")).hexdigest()

def apply(root):
    recipes = json.loads(Path(__file__).with_name("port-edits.json").read_text())
    pending = {}
    for name, recipe in recipes.items():
        path = root / name
        lines = path.read_text(encoding="utf-8-sig").splitlines(keepends=True)
        if digest(lines) == recipe["output"]:
            continue
        if digest(lines) != recipe["input"]:
            raise ValueError(f"Unsupported version or local changes in {name}")
        for index, op, *args in sorted(recipe["edits"], key=lambda edit: -edit[0]):
            if op == "insert":
                lines.insert(index, args[0])
            elif op == "replace":
                lines[index] = lines[index].replace(*args)
            else:
                raise ValueError(op)
        if digest(lines) != recipe["output"]:
            raise ValueError(f"Port edit mismatch in {name}")
        pending[path] = "".join(lines)
    for path, text in pending.items():
        path.write_text(text, encoding="utf-8", newline="\n")
    print(f"Verified {len(recipes)} files, updated {len(pending)}")

if __name__ == "__main__":
    apply(Path(__file__).resolve().parents[1] / "src")
