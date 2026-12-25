"""Looks if every text on the page is there in every language."""
import json, pathlib, re, sys

here = pathlib.Path(__file__).parent
shown = set(re.findall(r'kcm\.l\("([^"]+)"\)', (here / "ui/main.qml").read_text()))
files = sorted((here / "words").glob("*.json"))
wrong = [f"{f.stem}: {text}" for f in files for text in shown ^ {k for k, v in json.loads(f.read_text()).items() if v}]
print(*wrong, f"{len(shown)} texts, {len(files)} languages", sep="\n")
sys.exit(bool(wrong) or not shown or len(files) != 11)
