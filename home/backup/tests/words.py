"""Every text in all twelve languages. One without a translation shows up in English in the middle of
another language, and a lost %1 loses what it stood for."""
import json, os, re, sys

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
LANGUAGES = ("ar", "de", "es", "fr", "hi", "it", "ja", "ko", "pt", "ru", "zh")


def read(path):
    with open(os.path.join(HERE, path), encoding="utf-8") as f:
        return f.read()


def texts():
    found = set()
    shared = [f"../ui/{n}.qml" for n in ("Keyboard", "Lines", "Sheet")]
    for path, call in [(p, "qsTr") for p in [f"ui/{n}" for n in sorted(os.listdir(f"{HERE}/ui"))] + shared] + [("engine", r"\bwords")]:
        found |= {json.loads(f'"{t}"') for t in re.findall(call + r'\("((?:[^"\\]|\\.)*)"', read(path))}
    return found


def wrong():
    wanted, tile = texts(), read("session/io.github.oncrumpet.backup.desktop")
    if len(wanted) < 60:
        yield "The texts were not found."
    for path in ("engine", *(f"ui/{n}" for n in sorted(os.listdir(f"{HERE}/ui")))):
        for call in re.findall(r'(?<!def )\b(?:words|qsTr)\((?!"(?:[^"\\]|\\.)*"\)).{0,60}', read(path)):
            yield f"{path}: this test does not see all of its texts: {call}"
    for language in LANGUAGES:
        try:
            words = json.loads(read(f"words/{language}.json"))
        except (OSError, ValueError) as error:
            yield f"{language}: {error}"
            continue
        for text in sorted(wanted):
            if not words.get(text):
                yield f"{language} lacks: {text}"
            elif sorted(re.findall(r"%\d", text)) != sorted(re.findall(r"%\d", words[text])):
                yield f"{language}, another number of places: {words[text]}"
        for text in sorted(set(words) - wanted):
            yield f"{language} has one that is not used: {text}"
        for line in ("Name", "Comment"):
            if f"\n{line}[{language}]=" not in tile:
                yield f"{language}: the tile has no {line}"


if __name__ == "__main__":
    if "--list" in sys.argv:
        print(json.dumps(sorted(texts()), ensure_ascii=False, indent=1))
        sys.exit()
    faults = list(wrong())
    print("\n".join(faults) or "All texts are there.")
    sys.exit(bool(faults))
