#!/usr/bin/env python3
"""Puts the answers of Crumpet Help together, and refuses when one is no longer true.

    make.py                 only checks
    make.py FOLDER          also writes answers/LANGUAGE.json and words/LANGUAGE.json there

README.md says what is checked, and what to do when it refuses.
"""
import glob, json, os, re, sys

LANGUAGES = "ar de es fr hi it ja ko pt ru zh".split()
QUOTES = {"en": "“”", "de": "„“", "es": "«»", "fr": ("«\u00a0", "\u00a0»"), "it": "«»", "ru": "«»", "ar": "«»", "ja": "「」"}
SETTINGS = "home/ui/SettingsPage.qml"
CHILDREN = "home/ui/ChildrenSettings.qml"
# Where the words on the screens are kept, by their English text.
WORDS = ["home/words", "home/setup/words", "repair/words", "remote/words", "home/live/words", "home/films/words", "home/radio/words", "home/files/words"]
NAME = re.compile(r"\{([^{}]+)\}")
SPOKEN = ("ask", "say", "do", "then", "deeper")
KNOWN = {"id", "open", "app", "child", "now", "shows", "rests", *SPOKEN}
NOW = {"offline", "silent"}


class Answers:
    def __init__(self, root):
        self.root = root
        self.wrong = []
        self.files = {}
        self.topics = [json.loads(self.text(path)) for path in self.found("home/help/answers/*.json")]
        self.known = {language: {} for language in LANGUAGES}
        for language in LANGUAGES:
            for folder in reversed(WORDS):
                self.known[language].update(json.loads(self.text(f"{folder}/{language}.json") or "{}"))
        self.words = {language: json.loads(self.text(f"home/help/words/{language}.json") or "{}") for language in LANGUAGES}
        self.pages = self.settings()

    def found(self, pattern):
        return sorted(os.path.relpath(path, self.root) for path in glob.glob(os.path.join(self.root, pattern)))

    def text(self, path):
        if path not in self.files:
            try:
                with open(os.path.join(self.root, path), encoding="utf-8") as file:
                    self.files[path] = file.read()
            except OSError:
                self.files[path] = ""
        return self.files[path]

    # --- What the settings have

    def body(self, name, seen=()):
        """A function of the settings, with those of the same file that it calls."""
        start = re.search(rf"^    function {name}\(.*?^    }}$", self.text(SETTINGS), re.S | re.M)
        if not start or name in seen:
            return ""
        inner = start.group()
        called = set(re.findall(r"\b(\w+)\(", inner)) - {name}
        return inner + "".join(self.body(one, (*seen, name)) for one in sorted(called))

    def settings(self):
        """Each page of the settings, with the code that makes its lines."""
        text = self.text(SETTINGS)
        listed = re.search(r"property var sections: \[(.*?)\n    \]", text, re.S)
        names = re.findall(r'\{ name: "(\w+)", label: qsTr\("([^"]+)"\)', listed.group(1)) if listed else []
        chosen = re.search(r"property var lines: (.*?)\n\n", text, re.S)
        makes = dict(re.findall(r'section === "(\w+)" \? (?:childrenPages\.)?(\w+)\(\)', chosen.group(1))) if chosen else {}
        last = re.search(r": (\w+)\(\)\s*$", chosen.group(1)) if chosen else None
        pages = {}
        for name, label in names:
            made = self.text(CHILDREN) if name == "children" else self.body(makes.get(name) or (last.group(1) if last else ""))
            if not made:
                self.wrong.append(f"{SETTINGS}: the code of the page “{label}” was not found, so nothing about it can be checked. Mend settings() in home/help/make.py.")
            pages[name] = f'qsTr("{label}")' + made
        if not pages:
            self.wrong.append(f"{SETTINGS}: the list of pages was not found. Mend settings() in home/help/make.py.")
        return pages

    # --- What an answer says

    @staticmethod
    def texts(answer):
        for part in SPOKEN:
            said = answer.get(part, [])
            yield from [said] if isinstance(said, str) else said

    def all_texts(self):
        seen = {}
        for topic in self.topics:
            seen[topic["name"]] = None
            for answer in topic["answers"]:
                seen.update(dict.fromkeys(self.texts(answer)))
        return list(seen)

    def own_texts(self):
        """What the program itself says. Escaped quotes are not used in it."""
        files = self.found("home/help/ui/*.qml") + self.found("home/help/src/*.cpp")
        return list(dict.fromkeys(re.findall(r'\b(?:qsTr|tr)\("([^"]+)"\)', "".join(self.text(path) for path in files))))

    def shared_texts(self):
        """What the parts say that it has from the home screen."""
        used = "".join(self.text(f"home/ui/{name}.qml") for name in ("Lines", "Reader"))
        return list(dict.fromkeys(re.findall(r'qsTr\("([^"]+)"\)', used)))

    # --- Is it still true?

    def check(self):
        names = {name for topic in self.topics for name in [topic["name"]]}
        ids, led = set(), set()
        if len(names) != len(self.topics) or not self.topics:
            self.wrong.append("home/help/answers: there are no topics, or two have one name.")
        for topic in self.topics:
            if not self.text(f"home/ui/signs/{topic['sign']}.svg"):
                self.wrong.append(f"“{topic['name']}”: there is no drawing home/ui/signs/{topic['sign']}.svg.")
            for answer in topic["answers"]:
                where = f"“{answer['ask']}” ({topic['name']})"
                if answer["id"] in ids:
                    self.wrong.append(f"{where}: another answer is called {answer['id']} too.")
                ids.add(answer["id"])
                led.add(answer.get("open"))
                self.check_answer(answer, where)
        for page in self.pages:
            # The page “help” only leads here.
            if page not in led and page != "help":
                self.wrong.append(f"Settings has a page “{page}” that no answer leads to. Add one to home/help/answers with \"open\": \"{page}\".")
        self.check_words()
        return self.wrong

    def check_answer(self, answer, where):
        for part in set(answer) - KNOWN:
            self.wrong.append(f"{where}: nobody reads “{part}”.")
        for path, texts in answer.get("rests", {}).items():
            # A document can be wrong itself, and a change to nothing else builds no image, so nobody would look.
            if path.endswith(".md"):
                self.wrong.append(f"{where} rests on {path}. Name the code that does it instead.")
            for text in texts:
                if text in self.text(path) and not self.in_code(path, self.text(path), text):
                    self.wrong.append(f"{where} rests on a comment in {path}. Name the code that does it instead: {text}")
                if text not in self.text(path):
                    self.wrong.append(f"{where} rests on this in {path}, which is not there any more:\n      {text}\n"
                                      "    Read the answer again, make it true, and name what it rests on now.")
        if not answer.get("rests"):
            self.wrong.append(f"{where}: “rests” has to name the code that makes it true.")
        page = answer.get("open")
        if page and page not in self.pages:
            self.wrong.append(f"{where} leads to the page “{page}” of the settings, which is not there.")
        if answer.get("now", "offline") not in NOW:
            self.wrong.append(f"{where}: nobody says “{answer['now']}”.")
        if "app" in answer and not self.entry(answer["app"]) and not self.outside(answer["app"]):
            self.wrong.append(f"{where} opens {answer['app']}, which does not come with the system.")
        # The button opens what the steps begin with. Nothing here can say which app from outside they mean.
        begins = [name[4:] for step in answer.get("do", []) for name in NAME.findall(step) if name.startswith("app:")]
        if "app" in answer and begins and not self.outside(answer["app"]) and answer["app"] != f"io.github.oncrumpet.{begins[0]}":
            self.wrong.append(f"{where} begins with the app {begins[0]}, but its button opens {answer['app']}.")
        # With the settings open at this page, its own buttons and the names of the other pages can be found.
        titles = "".join(made.split(")")[0] for made in self.pages.values())
        seen = self.pages.get(page, "") + titles + "".join(self.text(path) for path in answer.get("rests", {}) if path != SETTINGS or not page)
        for text in self.texts(answer):
            for name in NAME.findall(text):
                if name.startswith("app:"):
                    if not self.entry(f"io.github.oncrumpet.{name[4:]}"):
                        self.wrong.append(f"{where}: there is no app {name[4:]}.")
                elif not any(mark in seen for mark in (f'"{name}"', f">{name}<")):
                    self.wrong.append(f"{where} names “{name}”, which is not on the page it leads to, nor in what it rests on.")
            for command, does, how in re.findall(r"\b(crumpet-os-[a-z]+)(?: ([a-z]+))?(?: ([a-z]+))?", text):
                program = self.text(f"mkosi.extra/usr/bin/{command}")
                known = self.does(program)
                if not program:
                    self.wrong.append(f"{where} names {command}, which is not in the system.")
                elif does and not known.get(does, set()) & {"", how}:
                    self.wrong.append(f"{where}: {command} has no “{does}”, or not with “{how}”.")

    @staticmethod
    def in_code(path, whole, text):
        """Whether this stands anywhere before the comment of its line. A comment can be wrong, as nothing runs it."""
        mark = re.compile(r"^\s*(//|\*|#|<!--)|\s//\s") if path.endswith((".cpp", ".h", ".qml", ".mjs", ".js", ".html")) else re.compile(r"(^|\s)#\s")
        if whole.startswith("#!") and "python" in whole.splitlines()[0]:
            whole = re.sub(r'""".*?"""', "", whole, flags=re.S)
        first = text.splitlines()[0]
        for line in whole.splitlines():
            begins = mark.search(line)
            if first in line and (not begins or line.find(first) < begins.start()):
                return True
        return False

    @staticmethod
    def does(program):
        """What a command can be told, from the branches of its "case", and what has to come after it."""
        known = {}
        for branch in re.findall(r"^  ([a-z]+\\ [^)]*)\)", program, re.M):
            for one in branch.split("|"):
                word, _, after = one.lstrip().partition("\\ ")
                known.setdefault(word, set()).add(after.strip() if after.strip().isalpha() else "")
        return known

    # --- Other languages

    def check_words(self):
        wanted = [*self.all_texts(), *self.own_texts()]
        for language in LANGUAGES:
            words, path = self.words[language], f"home/help/words/{language}.json"
            for text in wanted:
                said = words.get(text, "")
                if not said.strip():
                    self.wrong.append(f"{path} lacks: {text}")
                elif sorted(NAME.findall(said)) != sorted(NAME.findall(text)):
                    self.wrong.append(f"{path} has other names in {{}} than the English text: {said}")
                elif sorted(re.findall(r"%\d", said)) != sorted(re.findall(r"%\d", text)):
                    self.wrong.append(f"{path} has other places for %1 than the English text: {said}")
                for command in re.findall(r"\bcrumpet-os-[a-z]+(?: [a-z]+)?", text):
                    if said.strip() and command not in said:
                        self.wrong.append(f"{path} has to keep the command {command} as it is: {said}")
            for text in set(words) - set(wanted):
                self.wrong.append(f"{path} still has a text that nobody uses: {text}")
            for name in {name for text in wanted for name in NAME.findall(text) if not name.startswith("app:")}:
                if not self.known[language].get(name):
                    self.wrong.append(f"“{name}” is on a screen, but has no translation into “{language}” that an answer could name.")
            for text in self.shared_texts():
                if not self.known[language].get(text):
                    self.wrong.append(f"“{text}” has no translation into “{language}”.")

    # --- What the program reads

    def entry(self, app):
        """The app's entry, where it is made here."""
        for path in self.found("*/session/*.desktop") + self.found("home/*/session/*.desktop"):
            if os.path.basename(path) == f"{app}.desktop":
                return self.text(path)
        return ""

    def outside(self, app):
        """Crumpet Market and Crumpet Browser come from their own repositories."""
        return app.rpartition(".")[2] in ("market", "browser") and app.rpartition(".")[2].upper() + "=" in self.text("fetch-apps.sh")

    def named(self, name, language):
        """What this is called on the screen in that language."""
        if name.startswith("app:"):
            entry = self.entry(f"io.github.oncrumpet.{name[4:]}")
            own = re.search(rf"^Name\[{language}\]=(.*)$", entry, re.M) or re.search(r"^Name=(.*)$", entry, re.M)
            said = own.group(1)
        else:
            said = name if language == "en" else self.known[language][name]
        first, last = QUOTES.get(language, "“”")
        return first + said + last

    def say(self, text, language):
        said = text if language == "en" else self.words[language][text]
        return NAME.sub(lambda name: self.named(name.group(1), language), said)

    def in_language(self, language):
        def said(answer):
            whole = {part: answer[part] for part in ("id", "open", "app", "child", "now", "shows") if part in answer}
            for part in SPOKEN:
                if part in answer:
                    texts = answer[part]
                    whole[part] = self.say(texts, language) if isinstance(texts, str) else [self.say(text, language) for text in texts]
            return whole
        return [{"name": self.say(topic["name"], language), "sign": topic["sign"], "answers": [said(answer) for answer in topic["answers"]]} for topic in self.topics]

    def write(self, folder):
        for part in ("answers", "words"):
            os.makedirs(os.path.join(folder, part), exist_ok=True)
        def put(path, what):
            with open(os.path.join(folder, path), "w", encoding="utf-8") as file:
                json.dump(what, file, ensure_ascii=False, indent=1)
        for language in ["en", *LANGUAGES]:
            put(f"answers/{language}.json", self.in_language(language))
        for language in LANGUAGES:
            put(f"words/{language}.json", {**{text: self.known[language][text] for text in self.shared_texts()}, **{text: self.words[language][text] for text in self.own_texts()}})


def main():
    answers = Answers(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../.."))
    wrong = answers.check()
    if wrong:
        print(f"Crumpet Help would say {len(wrong)} things that are not so, or not in every language:", *(f"  - {one}" for one in wrong), "home/help/README.md says what to do.", sep="\n", file=sys.stderr)
        return 1
    if len(sys.argv) > 1:
        answers.write(sys.argv[1])
    print(f"{sum(len(topic['answers']) for topic in answers.topics)} answers rest on what is there.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
