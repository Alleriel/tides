#!/usr/bin/env python3
"""Rewrites src/i18n/en.json from every qsTr()/tr() in src/: each text as
itself, and a counted one (a third argument) with its one/other forms."""
import json, pathlib, re

root = pathlib.Path(__file__).resolve().parent.parent
call = re.compile(r'\b(?:qsTr|tr)\(\s*"((?:[^"\\]|\\.)*)"(\s*,\s*"(?:[^"\\]|\\.)*"\s*,)?')
found = {}
for f in sorted((root / "src").iterdir()):
    if f.suffix not in {".qml", ".js", ".cpp", ".h"}:
        continue
    code = re.sub(r"/\*.*?\*/", "", f.read_text(), flags=re.S)
    code = re.sub(r"(?<![:\\])//.*$", "", code, flags=re.M)
    for m in call.finditer(code):
        text = json.loads('"' + m.group(1) + '"')
        found[text] = found.get(text, False) or bool(m.group(2))

def singular(text):
    return re.sub(r'(%Ln(?: \w+)*? \w+?)s\b', r'\1', text, count=1)

catalog = {k: ({"one": singular(k), "other": k} if counted else k) for k, counted in sorted(found.items())}
(root / "src/i18n/en.json").write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + "\n")
print(len(catalog), "strings")
