"""Whether make.py notices what is no longer true. Each test puts one fault into the files that
the answers rest on, as make.py reads them, and wants to be told of it, and of nothing else."""
import importlib.util, json, os, sys, unittest

HELP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HELP))
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("make", os.path.join(HELP, "make.py"))
make = importlib.util.module_from_spec(spec)
spec.loader.exec_module(make)
SOUND, SETTINGS, GERMAN = "home/help/answers/3-sound.json", "home/ui/SettingsPage.qml", "home/help/words/de.json"


class Faults(unittest.TestCase):
    def check(self, path=None, old="", new=""):
        """What is said when `old` became `new` in this file, or with `old` None when the file is gone."""
        answers = Changed(path, old, new)
        return answers.check(), answers

    def told(self, wrong, *parts):
        self.assertEqual(len(wrong), 1, wrong)
        for part in parts:
            self.assertIn(part, wrong[0])

    def test_all_is_true_now(self):
        self.assertEqual(self.check()[0], [])

    def test_code_that_an_answer_rests_on_is_changed(self):
        self.told(self.check("home/src/device.cpp", "m_keepPicture = 15;", "m_keepPicture = 30;")[0], "The picture is blurry", "m_keepPicture = 15;")

    def test_a_file_is_gone(self):
        wrong = self.check("mkosi.profiles/tv/mkosi.conf.d/terminal.conf", None)[0]
        self.told(wrong, "Can I change more", "konsole")

    def test_a_button_has_another_name(self):
        wrong = self.check(SETTINGS, 'qsTr("Where it plays")', 'qsTr("Plays on")')[0]
        self.told(wrong, "The sound comes from the wrong place", "“Where it plays”")

    def test_a_button_moves_to_another_page(self):
        line = '{ kind: "switch", label: qsTr("12-hour clock"), value: device.halfDays, run: () => device.halfDays = !device.halfDays }'
        answers = Changed(SETTINGS, line, "{}")
        answers.files[SETTINGS] = answers.files[SETTINGS].replace("function homeLines() {\n        return [", "function homeLines() {\n        return [" + line + ",")
        answers.pages = answers.settings()
        wrong = answers.check()
        self.told(wrong, "The time is wrong", "“12-hour clock”, which is not on the page")

    def test_the_button_opens_another_app_than_the_first_step(self):
        """It did: “Phone as remote” came up where the answer said “Cast to this TV”."""
        cast = '"ask": "Can I send a video from my phone to the TV?", "app": "io.github.oncrumpet.'
        wrong = self.check("home/help/answers/5-apps.json", cast + "cast", cast + "remote")[0]
        self.told(wrong, "Can I send a video", "begins with the app cast", "opens io.github.oncrumpet.remote")

    def test_a_page_goes(self):
        wrong = self.check(SETTINGS, '{ name: "sound", label', '{ name: "noise", label')[0]
        self.assertTrue(any("leads to the page “sound”" in one for one in wrong), wrong)
        self.assertTrue(any("“noise” that no answer leads to" in one for one in wrong), wrong)

    def test_the_settings_cannot_be_read(self):
        wrong = self.check(SETTINGS, "property var sections", "property var parts")[0]
        self.assertTrue(any("list of pages was not found" in one for one in wrong), wrong)

    def test_a_command_goes(self):
        """Only its branch: what the file says about it at the top is still there."""
        for branch, word in ("status\\ *)", "status"), ("rollback\\ *)", "rollback"), ("again\\ *)", "again"), ("automatic\\ look)", "automatic"), ("newest\\ *", "newest"):
            wrong = self.check("mkosi.extra/usr/bin/crumpet-os-update", "  " + branch if branch[-1] == ")" and word != "automatic" else branch, "  gone)" if branch[-1] == ")" else "gone\\ *")[0]
            self.assertTrue(any(f"crumpet-os-update has no “{word}”" in one for one in wrong), (word, wrong))

    def test_a_translation_is_missing_or_not_needed(self):
        self.told(self.check(GERMAN, '"I hear nothing":', '"I heard nothing":')[0][:1], GERMAN, "lacks: I hear nothing")
        self.assertIn("nobody uses: I heard nothing", self.check(GERMAN, '"I hear nothing":', '"I heard nothing":')[0][1])

    def test_a_translation_names_something_else(self):
        self.told(self.check(GERMAN, "Unter {Where it plays}", "Unter {Volume}")[0], GERMAN, "other names in {}")

    def test_a_translation_changes_a_command(self):
        self.told(self.check(GERMAN, "und crumpet-os-update again", "und wieder crumpet-os-update")[0], GERMAN, "has to keep the command crumpet-os-update again")

    def test_an_answer_without_a_reason(self):
        wrong = self.check(SOUND, '"rests": {', '"rests": {}, "gone": {')[0]
        self.assertTrue(any("has to name the code" in one for one in wrong), wrong)

    def test_an_answer_rests_on_a_comment(self):
        wrong = self.check("home/src/device.cpp", "m_keepPicture = 15;", "// m_keepPicture = 15;")[0]
        self.told(wrong, "The picture is blurry", "rests on a comment")

    def test_an_answer_rests_on_a_document(self):
        self.told(self.check(SOUND, '"rests": {', '"rests": {"home/README.md": ["Crumpet"],')[0][:1], "rests on home/README.md")

    def test_buttons_are_called_as_on_the_screen(self):
        answers = self.check()[1]
        with open(os.path.join(ROOT, "home/words/de.json"), encoding="utf-8") as file:
            shown = json.load(file)["Where it plays"]
        said = json.dumps(answers.in_language("de"), ensure_ascii=False)
        self.assertIn(f"„{shown}“", said)
        for language in ["en", *make.LANGUAGES]:
            self.assertNotIn("{app:", json.dumps(answers.in_language(language)))


class Changed(make.Answers):
    """The repository, with one file changed, but only in here."""
    def __init__(self, path, old, new):
        self.path, self.other = path, None
        if path:
            with open(os.path.join(ROOT, path), encoding="utf-8") as file:
                text = file.read()
            if old is None:
                text = ""
            else:
                assert old in text, f"{path} has no {old} to put a fault in"
                text = text.replace(old, new)
            self.other = text
        super().__init__(ROOT)

    def text(self, path):
        if path == self.path and path not in self.files:
            self.files[path] = self.other
        return super().text(path)


if __name__ == "__main__":
    unittest.main()
