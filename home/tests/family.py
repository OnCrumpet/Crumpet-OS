"""What crumpet-os-family's service decides, with a clock that can be moved and a PIN of 2580."""
import contextlib, datetime, errno, importlib.machinery, importlib.util, json, os, socket, stat, sys, tempfile, threading, time, unittest
from unittest import mock

place = tempfile.TemporaryDirectory()
os.environ.update(CRUMPET_FAMILY=f"{place.name}/family", CRUMPET_PROTECTION=f"{place.name}/protection", CRUMPET_PROTECT=f"{place.name}/protect")
loader = importlib.machinery.SourceFileLoader("family", os.path.join(os.path.dirname(os.path.abspath(__file__)), "../family/family"))
sys.dont_write_bytecode = True
family = importlib.util.module_from_spec(importlib.util.spec_from_loader("family", loader))
loader.exec_module(family)

os.mkdir(family.PROTECTION)
with open(family.PROTECT, "w") as f:
    f.write('#!/bin/sh\n[ "$*" = check ] || exit 2\nread pin; [ "$pin" = 2580 ] || { echo "That is not the PIN."; exit 1; }\n')
os.chmod(family.PROTECT, 0o755)

CARDS = f"{place.name}/cards"
with open(family.IP if os.sep in family.IP else f"{place.name}/ip", "w") as f:
    # As iproute2 says it: "-j neigh show to ADDRESS [dev NAME]".
    f.write(f'''#!/usr/bin/python3
import json, sys
assert sys.argv[1:5] == ["-j", "neigh", "show", "to"]
print(json.dumps([one for one in json.load(open("{CARDS}")) if one["dst"] == sys.argv[5] and sys.argv[7:] in ([], [one["dev"]])]))
''')
    family.IP = f.name
os.chmod(family.IP, 0o755)

FREE = {"minutes": None, "from": None, "until": None}
NOTE = f"{family.PROTECTION}/needed-by/family"
HOUR = {"minutes": 60, "from": "07:00", "until": "19:30"}


class FamilyTest(unittest.TestCase):
    def setUp(self):
        for name in ("children.json", "today.json", "wishes.json", "aside.json", "aside.json.broken", "children.json.broken", "today.json.broken", "wishes.json.broken"):
            with contextlib.suppress(FileNotFoundError):
                os.unlink(f"{family.HERE}/{name}")
        with contextlib.suppress(FileNotFoundError):
            os.unlink(NOTE)
        self.mono, self.sleep, self.wall, self.boot = 1000.0, 0.0, datetime.datetime(2026, 12, 23, 15, 0), "a"  # a Wednesday
        self.mode("ask")
        self.start()

    def mode(self, mode):
        with open(f"{family.PROTECTION}/mode", "w") as f:
            f.write(mode + "\n")

    def start(self):
        self.f = family.Family(lambda: self.mono, lambda: self.mono + self.sleep, lambda: self.wall, self.boot)

    def ask(self, **request):
        return json.loads(json.dumps(self.f.answer(json.dumps(request))))

    def ok(self, **request):
        answer = self.ask(**request)
        self.assertNotIn("error", answer)
        return answer

    def no(self, **request):
        self.assertIn("error", self.ask(**request))

    def go(self, seconds, away=False):
        """In steps, as the home screen asks."""
        while seconds > 0:
            step = min(10, seconds)
            self.mono += step
            self.wall += datetime.timedelta(seconds=step)
            seconds -= step
            now = self.ok(do="status", away=away)
        return now

    def add(self, name="Lily", school=HOUR, free=FREE, **more):
        return self.ok(do="save", child={"name": name, "picture": "fox", "apps": ["org.gcompris.GCompris"], "limits": {"school": school, "free": free}, **more})["saved"]

    def left(self, who):
        return next(c for c in self.ok(do="status")["children"] if c["id"] == who)

    def plug(self):
        """Pulled and put back, a moment after what came before."""
        self.boot += "+"
        self.start()

    @contextlib.contextmanager
    def full(self):
        """No room for anything new."""
        real = os.open
        def refuse(path, flags, *more):
            if flags & os.O_CREAT:
                raise OSError(errno.ENOSPC, "No space left on device")
            return real(path, flags, *more)
        with mock.patch.object(os, "open", refuse):
            yield

    def grown(self):
        self.ok(do="unlock", pin="2580")
        return self.ok(do="be", who="grown")

    def test_nobody_is_held_without_children(self):
        self.assertEqual(self.ok(do="status")["who"], "grown")

    def test_children_need_a_pin(self):
        self.mode("open")
        self.no(do="save", child={"name": "Lily", "picture": "fox", "limits": {"school": FREE, "free": FREE}})
        self.assertFalse(self.ok(do="status")["can"])

    def test_the_first_one_leaves_the_grown_up_there_and_keeps_the_pin(self):
        lily = self.add()
        self.assertEqual(self.ok(do="status")["who"], "grown")
        self.assertTrue(os.path.exists(NOTE))
        self.ok(do="remove", who=lily)
        self.assertFalse(os.path.exists(NOTE))

    def test_a_child_cannot_leave_or_change_anything(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.no(do="be", who="grown")
        self.no(do="more", who=lily, minutes=30)
        self.no(do="remove", who=lily)
        self.no(do="set", ask_first=False)
        self.no(do="save", child={**self.left(lily), "apps": ["everything"]})
        self.no(do="unlock", pin="1111")
        self.no(do="be", who="grown")
        self.assertEqual(self.grown()["who"], "grown")

    def lend(self, who):
        self.ok(do="unlock", pin="2580")
        lent = self.ok(do="lend", who=who, on=True)["lent"]
        self.ok(do="lock")
        self.assertTrue(lent)
        return lent

    def test_a_phone_may_show_something_only_while_that_child_is_there(self):
        lily, noah = self.add(), self.add(name="Noah", picture="fox")
        self.no(do="lend", who=lily, on=True)  # a grown-up has it, and needs none
        self.ok(do="be", who=lily)
        self.no(do="lend", who=lily, on=True)
        self.assertIsNone(self.ok(do="status")["lent"])
        first = self.lend(lily)
        self.assertEqual(self.go(600)["lent"], first)
        self.no(do="lend", who=noah, on=False)
        self.no(do="lend", who=noah, on=True)
        self.assertEqual(self.ok(do="status")["lent"], first)
        self.assertIsNone(self.ok(do="lend", who=lily, on=False)["lent"])
        # Each time has a name of its own, so that whom the last one let in is not let in again.
        self.assertNotEqual(self.lend(lily), first)
        self.assertIsNone(self.ok(do="be", who=noah)["lent"])
        self.assertIsNone(self.ok(do="be", who=lily)["lent"])

    def test_only_one_phone_each_time(self):
        lily, one, other = self.add(), "192.0.2.7", "192.0.2.8"
        self.no(do="take", lent=None, phone=one)
        self.ok(do="be", who=lily)
        self.no(do="take", lent=None, phone=one)
        first = self.lend(lily)
        self.assertIsNone(self.ok(do="status")["phone"])
        self.no(do="take", lent="another time", phone=one)
        # Nobody was let in yet, so nobody is gone.
        self.assertIsNone(self.ok(do="take", lent=first, phone="")["phone"])
        self.no(do="take", lent=first, phone=None)
        self.no(do="take", lent=first, phone="1" * 65)
        self.assertEqual(self.ok(do="take", lent=first, phone=one)["phone"], one)
        self.ok(do="take", lent=first, phone=one)
        self.no(do="take", lent=first, phone=other)
        self.assertEqual(self.go(600)["phone"], one)
        # On another network the address may be somebody else's, and still no other is let in.
        self.assertEqual(self.ok(do="take", lent=first, phone="")["phone"], "")
        self.no(do="take", lent=first, phone=other)
        self.no(do="take", lent=first, phone=one)
        second = self.lend(lily)
        self.assertIsNone(self.ok(do="status")["phone"])
        self.no(do="take", lent=first, phone=other)
        self.assertEqual(self.ok(do="take", lent=second, phone=other)["phone"], other)
        self.assertIsNone(self.ok(do="lend", who=lily, on=False)["phone"])

    def cards(self, **all):
        """Whose addresses these are, "_" for ".": the card, its state and the network they are on."""
        with open(CARDS, "w") as f:
            json.dump([{"dst": address, "dev": "wlan0", "lladdr": card, "state": [state]} if card else {"dst": address, "dev": "wlan0", "state": [state]}
                       for address, (card, state) in all.items()], f)

    def test_a_child_goes_on_with_their_own_tablet(self):
        mine, brothers = ("02:00:00:00:00:0A", "REACHABLE"), ("02:00:00:00:00:0b", "STALE")
        self.cards(**{"192.0.2.7": mine, "192.0.2.8": brothers})
        lily, tom = self.add(), self.add(name="Tom", picture="cat")
        self.ok(do="be", who=lily)
        self.no(do="lend", who=lily, on=True, always=True)
        self.ok(do="unlock", pin="2580")
        now = self.ok(do="lend", who=lily, on=True, always=True)
        self.assertFalse(now["only"] or self.left(lily)["own"])
        self.assertTrue(now["keeps"])
        self.ok(do="lock")
        self.ok(do="take", lent=now["lent"], phone="192.0.2.7")
        self.assertEqual(self.left(lily)["own"], "2026-12-23")
        now = self.ok(do="status")
        self.assertEqual((now["keeps"], now["kept"]), (False, True))
        self.assertNotIn("02:00", json.dumps(now))
        # The next day it has another address, and its own is that of somebody else.
        self.start()
        self.cards(**{"192.0.2.7": brothers, "192.0.2.9": mine})
        now = self.ok(do="lend", who=lily, on=True)
        self.assertTrue(now["only"])
        self.no(do="take", lent=now["lent"], phone="192.0.2.7")
        self.no(do="take", lent=now["lent"], phone="192.0.2.10")
        self.assertEqual(self.ok(do="take", lent=now["lent"], phone="192.0.2.9")["phone"], "192.0.2.9")
        self.no(do="take", lent=now["lent"], phone="192.0.2.7")
        # It is not the other child's.
        self.ok(do="be", who=tom)
        self.no(do="lend", who=tom, on=True)
        self.no(do="lend", who=lily, on=True)
        # Asking for "always" without the PIN keeps no other.
        self.ok(do="be", who=lily)
        now = self.ok(do="lend", who=lily, on=True, always=True)
        self.no(do="take", lent=now["lent"], phone="192.0.2.7")
        # A child cannot take it back, nor go on once a grown-up did.
        self.no(do="disown", who=lily)
        self.ok(do="unlock", pin="2580")
        self.assertIsNone(self.ok(do="disown", who=lily)["lent"])
        self.ok(do="lock")
        self.assertFalse(self.left(lily)["own"])
        self.no(do="lend", who=lily, on=True)

    def own(self, lily, address="192.0.2.7"):
        self.ok(do="unlock", pin="2580")
        now = self.ok(do="lend", who=lily, on=True, always=True)
        self.ok(do="lock")
        self.ok(do="take", lent=now["lent"], phone=address)
        return self.left(lily)["own"]

    def test_with_the_pin_another_phone_can_be_let_in_beside_their_own(self):
        self.cards(**{"192.0.2.7": ("02:00:00:00:00:0a", "REACHABLE"), "192.0.2.8": ("02:00:00:00:00:0b", "REACHABLE")})
        lily = self.add()
        self.ok(do="be", who=lily)
        self.assertTrue(self.own(lily))
        now = self.lend(lily)
        self.assertFalse(self.ok(do="status")["only"])
        self.ok(do="take", lent=now, phone="192.0.2.8")
        # Only this time.
        now = self.ok(do="lend", who=lily, on=True)
        self.no(do="take", lent=now["lent"], phone="192.0.2.8")
        now = self.lend(lily)
        self.ok(do="take", lent=now, phone="192.0.2.8")
        self.assertIsNone(self.ok(do="status")["kept"])
        now = self.ok(do="lend", who=lily, on=True)
        self.ok(do="take", lent=now["lent"], phone="192.0.2.7")

    def test_a_yes_to_another_phone_after_the_pin_is_over_is_refused(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.f.rules["own"] = {lily: {"card": "aa:bb", "day": "2026-12-23"}}
        for more in ({}, {"always": True}):
            self.ok(do="unlock", pin="2580")
            self.ok(do="lend", who=lily, on=True, other=True, **more)
            self.ok(do="lend", who=lily, on=False)
            self.go(family.PASS + 1)
            # It would let in only their own, and not a word about it.
            self.no(do="lend", who=lily, on=True, other=True, **more)
            self.assertIsNone(self.ok(do="status")["lent"])
        self.assertTrue(self.ok(do="lend", who=lily, on=True)["only"])

    def test_their_own_may_change_its_address_meanwhile(self):
        mine = ("02:00:00:00:00:0a", "REACHABLE")
        self.cards(**{"192.0.2.7": mine, "192.0.2.9": mine, "192.0.2.8": ("02:00:00:00:00:0b", "REACHABLE")})
        lily = self.add()
        self.ok(do="be", who=lily)
        self.assertTrue(self.own(lily))
        now = self.ok(do="lend", who=lily, on=True)["lent"]
        for address in ("192.0.2.7", "192.0.2.9"):
            self.assertEqual(self.ok(do="take", lent=now, phone=address)["phone"], address)
        self.no(do="take", lent=now, phone="192.0.2.8")
        # What was theirs a moment ago is somebody else's.
        self.cards(**{"192.0.2.7": mine, "192.0.2.9": ("02:00:00:00:00:0b", "REACHABLE")})
        self.no(do="take", lent=now, phone="192.0.2.9")

    def test_nobody_is_kept_once_the_grown_up_is_gone(self):
        self.cards(**{"192.0.2.7": ("02:00:00:00:00:0a", "REACHABLE")})
        lily = self.add()
        self.ok(do="be", who=lily)
        self.ok(do="unlock", pin="2580")
        now = self.ok(do="lend", who=lily, on=True, always=True)["lent"]
        self.assertTrue(self.go(590)["keeps"])
        self.assertFalse(self.go(20)["keeps"])
        # As if "this time" had been chosen.
        said = self.ok(do="take", lent=now, phone="192.0.2.7")
        self.assertEqual((said["phone"], said["kept"]), ("192.0.2.7", "late"))
        # Also after today.json was written, which happens each minute.
        self.assertEqual(self.go(130)["kept"], "late")
        self.assertIsNone(self.left(lily)["own"])
        self.no(do="lend", who=lily, on=True)

    def test_a_spoilt_own_phone_keeps_nobody_out(self):
        self.cards(**{"192.0.2.7": ("02:00:00:00:00:0a", "REACHABLE")})
        lily = self.add()
        self.ok(do="be", who=lily)
        for spoilt in ("x", None, {lily: "02:00:00:00:00:0a"}, {lily: {"card": 5, "day": "2026-12-23"}}, {lily: {"card": "02:00:00:00:00:0a"}}):
            self.assertTrue(self.own(lily))
            with open(f"{family.HERE}/children.json") as f:
                rules = json.load(f)
            with open(f"{family.HERE}/children.json", "w") as f:
                json.dump({**rules, "own": spoilt}, f)
            self.start()
            self.assertIsNone(self.left(lily)["own"])
            self.no(do="lend", who=lily, on=True)

    def test_no_room_for_their_own_phone_is_said(self):
        self.cards(**{"192.0.2.7": ("02:00:00:00:00:0a", "REACHABLE")})
        lily = self.add()
        self.ok(do="be", who=lily)
        self.ok(do="unlock", pin="2580")
        now = self.ok(do="lend", who=lily, on=True, always=True)["lent"]
        with mock.patch.object(self.f, "save_rules", side_effect=OSError(28, "No space left on device")), contextlib.redirect_stderr(None):
            said = self.ok(do="take", lent=now, phone="192.0.2.7")
        self.assertEqual((said["phone"], said["kept"]), ("192.0.2.7", "no"))
        self.assertIsNone(self.left(lily)["own"])

    def test_a_phone_that_cannot_be_known_again_is_let_in_once(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        for state in ("FAILED", "INCOMPLETE"):
            self.cards(**{"192.0.2.7": (None if state == "INCOMPLETE" else "02:00:00:00:00:0a", state)})
            self.assertFalse(self.own(lily))
            self.assertEqual([self.go(130)[one] for one in ("phone", "kept")], ["192.0.2.7", "no"])
        for address in ("192.0.2.8", "--help", "fe80::1%wlan1"):
            self.assertFalse(self.own(lily, address))
        with mock.patch.object(family, "IP", "/nowhere"), contextlib.redirect_stderr(None):
            self.assertFalse(self.own(lily))
        self.no(do="lend", who=lily, on=True)
        # In the longer way of writing addresses, and in the old one that casting may hear it in.
        self.cards(**{"fe80::1": ("02:00:00:00:00:0a", "DELAY"), "192.0.2.7": ("02:00:00:00:00:0a", "DELAY")})
        self.assertFalse(self.own(lily, "fe80::1%eth0"))
        self.assertTrue(self.own(lily, "fe80::1%wlan0"))
        self.ok(do="take", lent=self.ok(do="lend", who=lily, on=True)["lent"], phone="::ffff:192.0.2.7")

    def test_their_own_tablet_goes_with_the_child_and_keeps_their_time(self):
        self.cards(**{"192.0.2.7": ("02:00:00:00:00:0a", "REACHABLE")})
        lily = self.add(school={**FREE, "minutes": 10})
        self.ok(do="be", who=lily)
        self.assertTrue(self.own(lily))
        # Renaming them forgets nothing.
        self.ok(do="unlock", pin="2580")
        self.add(name="Lil", school={**FREE, "minutes": 10}, id=lily)
        self.ok(do="lock")
        self.assertTrue(self.left(lily)["own"])
        self.assertIsNone(self.go(700)["lent"])
        self.assertIsNone(self.ok(do="lend", who=lily, on=True)["lent"])
        self.ok(do="unlock", pin="2580")
        self.ok(do="remove", who=lily)
        with open(f"{family.HERE}/children.json") as f:
            self.assertEqual(json.load(f)["own"], {})

    def test_a_phone_may_not_show_something_for_ever(self):
        lily = self.add(school=FREE)
        self.ok(do="be", who=lily)
        self.lend(lily)
        self.assertTrue(self.go(family.LENT - 10)["lent"])
        self.assertIsNone(self.go(10)["lent"])
        self.lend(lily)
        self.sleep += 3600
        self.assertIsNone(self.ok(do="status")["lent"])
        self.lend(lily)
        self.start()
        self.assertIsNone(self.ok(do="status")["lent"])

    def test_a_phone_shows_nothing_once_the_time_is_over(self):
        lily = self.add(school={**FREE, "minutes": 10})
        self.ok(do="be", who=lily)
        self.lend(lily)
        self.assertTrue(self.go(590)["lent"])
        self.assertIsNone(self.go(20)["lent"])
        # More time does not bring it back.
        self.ok(do="unlock", pin="2580")
        self.assertIsNone(self.ok(do="more", who=lily, minutes=30)["lent"])

    def test_a_wish_waits_for_a_grown_up(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.ok(do="wish", who=lily, app="kart", on=True)
        self.ok(do="wish", who=lily, app="chess", on=True)
        self.ok(do="wish", who=lily, app="kart", on=True)  # once is enough
        self.plug()
        self.assertEqual(self.left(lily)["wishes"], ["chess", "kart"])
        self.assertEqual(self.left(lily)["apps"], ["org.gcompris.GCompris"])
        self.ok(do="wish", who=lily, app="chess", on=False)
        self.assertEqual(self.left(lily)["wishes"], ["kart"])
        self.grown()
        self.ok(do="save", child={**self.left(lily), "name": "Lil"})  # something else changed
        self.assertEqual(self.left(lily)["wishes"], ["kart"])
        self.ok(do="save", child={**self.left(lily), "apps": ["kart"]})
        self.assertEqual((self.left(lily)["wishes"], self.left(lily)["apps"]), ([], ["kart"]))
        self.plug()
        self.assertEqual(self.left(lily)["wishes"], [])

    def test_what_a_child_may_not_wish(self):
        lily, noah = self.add(), self.add("Noah")
        self.ok(do="be", who=lily)
        self.no(do="wish", who=noah, app="kart", on=True)
        self.no(do="wish", who="c9", app="kart", on=True)
        self.no(do="wish", who=lily, app="org.gcompris.GCompris", on=True)  # is there already
        for app in ("", "a" * 256, 7, None, ["kart"]):
            self.no(do="wish", who=lily, app=app, on=True)
        for i in range(family.WISHES):
            self.ok(do="wish", who=lily, app=f"app{i}", on=True)
        # Not a refusal: the oldest may be of an app that is gone, which nobody can see.
        self.ok(do="wish", who=lily, app="one more", on=True)
        self.assertEqual(self.left(lily)["wishes"], [*(f"app{i}" for i in range(1, family.WISHES)), "one more"])
        self.grown()
        self.ok(do="set", may_wish=False)
        self.ok(do="be", who=lily)
        self.no(do="wish", who=lily, app="kart", on=True)
        self.no(do="set", may_wish=True)
        self.ok(do="wish", who=lily, app="app1", on=False)

    def test_nobody_wishes_before_they_said_who_they_are(self):
        lily = self.add()
        self.ok(do="be", who=None)
        self.no(do="wish", who=lily, app="kart", on=True)
        self.no(do="look", who=lily, picture="owl")

    def test_wishes_go_with_the_child(self):
        lily = self.add()
        self.ok(do="wish", who=lily, app="kart", on=True)
        self.ok(do="remove", who=lily)
        self.plug()
        self.assertEqual(self.f.wishes, {})
        # Nor does the next one get them who has the same number, as after a file that broke.
        self.f.wishes = {"c2": ["kart"]}
        self.assertEqual(self.left(self.add())["wishes"], [])

    def test_wishes_that_cannot_be_kept_or_read(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        with self.full():
            self.no(do="wish", who=lily, app="kart", on=True)
            self.assertEqual(self.left(lily)["wishes"], [])
        for broken in ("{", "[]", '{"c1": 7}'):
            with open(f"{family.HERE}/wishes.json", "w") as f:
                f.write(broken)
            self.plug()
            now = self.ok(do="status")
            self.assertEqual((now["who"], now["lost"], self.left(lily)["wishes"]), (lily, False, []))
        self.ok(do="wish", who=lily, app="kart", on=True)
        # What a grown-up decided counts, whatever becomes of the wishes.
        self.grown()
        with mock.patch.object(self.f, "keep_wishes", side_effect=OSError):
            self.ok(do="save", child={**self.left(lily), "apps": ["kart"]})
            self.assertEqual(self.left(lily)["apps"], ["kart"])
            self.assertEqual(self.ok(do="remove", who=lily)["children"], [])

    def test_a_child_puts_an_app_away_and_gets_it_back(self):
        app, lily, noah = "org.gcompris.GCompris", self.add(), self.add("Noah", picture="penguin")
        put = lambda who=lily: (self.left(who)["aside"], self.left(who)["apps"])
        self.ok(do="be", who=lily)
        self.ok(do="aside", who=lily, app=app, on=True)
        self.ok(do="aside", who=lily, app=app, on=True)  # once is enough
        self.assertEqual(put(), ([app], [app]))  # it is still theirs
        self.assertEqual(put(noah), ([], [app]))
        self.plug()
        self.assertEqual(put()[0], [app])
        # It is no way to an app that nobody gave them, nor to another child's page.
        self.no(do="aside", who=lily, app="kart", on=True)
        self.ok(do="aside", who=lily, app="kart", on=False)
        self.assertEqual(put(), ([app], [app]))
        self.no(do="aside", who=noah, app=app, on=True)
        self.no(do="aside", who="c9", app=app, on=True)
        self.ok(do="aside", who=lily, app=app, on=False)
        self.assertEqual(put(), ([], [app]))

    def test_what_is_taken_away_and_given_again_is_there(self):
        app, lily = "org.gcompris.GCompris", self.add()
        self.ok(do="aside", who=lily, app=app, on=True)
        self.ok(do="save", child={**self.left(lily), "apps": []})
        self.assertEqual(self.left(lily)["aside"], [])
        self.ok(do="save", child={**self.left(lily), "apps": [app]})
        self.assertEqual(self.left(lily)["aside"], [])
        self.ok(do="aside", who=lily, app=app, on=True)
        self.ok(do="remove", who=lily)
        self.assertEqual(self.f.aside, {})

    def test_a_new_child_has_nothing_put_away(self):
        app, lily = "org.gcompris.GCompris", self.add()
        self.ok(do="aside", who=lily, app=app, on=True)
        with open(f"{family.HERE}/children.json", "w") as f:
            f.write("{")
        self.plug()
        self.ok(do="unlock", pin="2580")
        self.assertEqual(self.add("Noah"), lily)  # the same number
        self.assertEqual(self.left(lily)["aside"], [])

    def test_what_was_put_away_cannot_be_kept_or_read(self):
        app, lily = "org.gcompris.GCompris", self.add()
        self.ok(do="be", who=lily)
        with self.full():
            self.no(do="aside", who=lily, app=app, on=True)
            self.assertEqual(self.left(lily)["aside"], [])
        for broken in ("{", "[]", '{"c1": 7}'):
            with open(f"{family.HERE}/aside.json", "w") as f:
                f.write(broken)
            self.plug()
            now = self.ok(do="status")
            self.assertEqual((now["who"], now["lost"], self.left(lily)["aside"]), (lily, False, []))

    def test_a_child_chooses_their_own_picture(self):
        lily, noah = self.add(), self.add("Noah", picture="penguin")
        self.ok(do="be", who=lily)
        self.ok(do="look", who=lily, picture="owl")
        self.no(do="look", who=lily, picture="penguin")
        self.no(do="look", who=lily, picture="../owl")
        self.no(do="look", who=noah, picture="cat")
        self.ok(do="unlock", pin="2580")
        self.ok(do="look", who=noah, picture="cat")
        self.ok(do="look", who=noah, picture="penguin")
        self.plug()
        self.assertEqual([self.left(who)["picture"] for who in (lily, noah)], ["owl", "penguin"])
        self.assertEqual((self.left(lily)["apps"], self.left(lily)["limits"]["school"]["minutes"]), (["org.gcompris.GCompris"], 60))

    def test_the_question_about_swapping_comes_once(self):
        self.add()
        self.assertFalse(self.ok(do="status")["swap_settled"])
        self.ok(do="set", ask_first=True)
        self.assertFalse(self.ok(do="status")["swap_settled"])
        self.ok(do="set", ask_to_swap=False)
        self.plug()
        now = self.ok(do="status")
        self.assertEqual((now["swap_settled"], now["ask_to_swap"]), (True, False))

    def test_leaving_that_question_changes_nothing(self):
        self.add()
        now = self.ok(do="set", swap_settled=True)
        self.assertEqual((now["swap_settled"], now["ask_to_swap"]), (True, False))

    def test_who_chose_before_there_was_a_question_is_not_asked(self):
        self.add()
        for chosen in (True, False):
            self.grown()
            self.ok(do="set", ask_to_swap=chosen)
            with open(f"{family.HERE}/children.json") as f:
                older = json.load(f)
            del older["swap_settled"], older["may_wish"]
            with open(f"{family.HERE}/children.json", "w") as f:
                json.dump(older, f)
            self.plug()
            now = self.ok(do="status")
            self.assertEqual((now["ask_to_swap"], now["swap_settled"]), (chosen, chosen))

    def test_a_pin_does_not_last(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.ok(do="unlock", pin="2580")
        self.ok(do="lock")
        self.no(do="more", who=lily, minutes=30)
        self.ok(do="unlock", pin="2580")
        self.go(family.PASS + 1)
        self.no(do="more", who=lily, minutes=30)
        # Nor from one child to the next.
        self.ok(do="unlock", pin="2580")
        self.ok(do="be", who=lily)
        self.no(do="more", who=lily, minutes=30)

    def test_time_runs_out(self):
        lily = self.add()
        self.go(600)
        self.assertEqual(self.left(lily)["left"], 3600)  # A grown-up's time is not counted.
        self.ok(do="be", who=lily)
        self.go(3000)
        self.assertEqual(self.left(lily)["left"], 600)
        self.go(900, away=True)
        self.assertEqual(self.left(lily)["left"], 600)
        self.go(700)
        now = self.left(lily)
        self.assertEqual((now["left"], now["why"], now["used"]), (0, "used", 3600))
        self.assertEqual(now["again"], {"days": 1, "from": "07:00"})

    def test_more_time(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.go(4000)
        self.ok(do="unlock", pin="2580")
        self.ok(do="more", who=lily, minutes=15)
        self.assertEqual(self.left(lily)["left"], 900)
        self.assertEqual(self.go(300)["children"][0]["left"], 600)
        self.ok(do="unlock", pin="2580")
        self.ok(do="more", who=lily, minutes=0)
        self.assertEqual(self.left(lily)["left"], 0)

    def test_more_time_is_kept_for_the_end(self):
        lily = self.add()
        self.ok(do="more", who=lily, minutes=15)
        self.ok(do="be", who=lily)
        self.go(600)
        now = self.left(lily)
        self.assertEqual((now["left"], now["more"]), (3000 + 900, 900))
        # Asked after a long silence, the end of the hour is met on the way.
        self.mono += 3300
        self.assertEqual(self.left(lily)["left"], 600)

    def test_bedtime(self):
        lily = self.add(school={"minutes": None, "from": "07:00", "until": "19:30"})
        self.wall = self.wall.replace(hour=19, minute=20)
        self.assertEqual(self.left(lily)["left"], 600)
        self.wall = self.wall.replace(hour=19, minute=30)
        now = self.left(lily)
        self.assertEqual((now["left"], now["why"], now["again"]), (0, "late", {"days": 1, "from": "07:00"}))
        self.ok(do="more", who=lily, minutes=30)
        self.assertEqual(self.left(lily)["left"], 1800)
        self.wall = self.wall.replace(day=24, hour=6)
        now = self.left(lily)
        self.assertEqual((now["left"], now["why"], now["again"]), (0, "early", {"days": 0, "from": "07:00"}))

    def test_days_off(self):
        lily = self.add()
        self.wall = datetime.datetime(2026, 12, 26, 22, 0)  # a Saturday
        self.assertIsNone(self.left(lily)["left"])
        self.ok(do="set", days_off=[5, 6])
        self.wall = datetime.datetime(2026, 12, 27, 22, 0)
        self.assertEqual(self.left(lily)["why"], "late")

    def test_a_day_without_any(self):
        none = {"minutes": 0, "from": None, "until": None}
        lily = self.add(school=none, free=HOUR)
        self.assertEqual(self.left(lily)["again"], {"days": 3, "from": "07:00"})
        lily = self.add(school=none, free=none)
        self.assertIsNone(self.left(lily)["again"])

    def test_a_new_day_gives_new_time_but_a_clock_set_back_does_not(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.go(4000)
        self.wall -= datetime.timedelta(days=1)
        self.assertEqual(self.left(lily)["left"], 0)
        self.wall += datetime.timedelta(days=2)
        self.assertEqual(self.left(lily)["left"], 3600)

    def test_a_clock_that_was_wrong_for_a_while_gives_nothing(self):
        for days in (-1, 1, -3, 40):
            with self.subTest(days=days):
                self.setUp()
                lily = self.add()
                self.ok(do="more", who=lily, minutes=10)
                self.ok(do="be", who=lily)
                self.go(3900)
                self.assertEqual(self.left(lily)["left"], 300)
                self.wall += datetime.timedelta(days=days)
                self.ok(do="status")
                self.wall -= datetime.timedelta(days=days)
                self.assertEqual(self.left(lily)["left"], 300)
                # And the next day is a new one, when it takes as long as a day.
                self.wall += datetime.timedelta(days=1)
                self.sleep += 86400
                self.assertEqual(self.left(lily)["left"], 3600)

    def test_time_used_while_the_clock_was_ahead_counts(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.wall += datetime.timedelta(days=1)
        self.ok(do="status")
        self.go(3000)
        self.wall -= datetime.timedelta(days=1)
        self.assertEqual(self.left(lily)["left"], 600)

    def test_time_used_while_the_clock_was_behind_counts(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.go(1000)
        self.wall -= datetime.timedelta(days=1)
        self.go(2000)
        self.assertEqual(self.left(lily)["left"], 600)
        self.wall += datetime.timedelta(days=1)
        self.assertEqual(self.left(lily)["left"], 600)

    def test_a_day_that_was_seen_too_early_is_a_new_one_when_it_comes(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.go(600)
        self.wall += datetime.timedelta(days=1)
        self.go(300)
        self.wall -= datetime.timedelta(days=1)
        self.go(4000)
        self.assertEqual(self.left(lily)["left"], 0)
        self.night(16)
        self.assertEqual(self.left(lily)["left"], 3600)

    def test_no_way_back_and_forth_gives_a_new_day(self):
        day = datetime.timedelta(days=1)
        for steps in ((-day, -day, 2 * day), (-5 * day, 3 * day, 2 * day), (-datetime.timedelta(hours=16), datetime.timedelta(hours=16))):
            with self.subTest(steps=steps):
                self.setUp()
                lily = self.add(school={"minutes": 60, "from": None, "until": None}, free={"minutes": 60, "from": None, "until": None})
                self.ok(do="more", who=lily, minutes=10)
                self.ok(do="be", who=lily)
                self.go(1000)
                for step in steps:
                    self.wall += step
                    self.go(1000)
                self.assertEqual(self.left(lily)["left"], 4200 - 1000 * (1 + len(steps)))

    def night(self, hours=24):
        """As a night passes, asleep."""
        self.sleep += hours * 3600
        self.wall += datetime.timedelta(hours=hours)
        self.ok(do="status")

    def test_a_short_step_leaves_the_day_as_it_was(self):
        day = datetime.timedelta(days=1)
        all_day = {"minutes": 60, "from": None, "until": None}
        for step in (-day, day):
            for used, given, today, given_today, left in ((3700, 0, 600, 0, 3000), (100, 30, 3700, 0, 0), (100, 0, 3700, 30, 1800)):
                with self.subTest(step=step, used=used):
                    self.setUp()
                    lily = self.add(school=all_day)
                    self.ok(do="more", who=lily, minutes=given)
                    self.ok(do="be", who=lily)
                    self.go(used)
                    self.night()
                    self.go(today)
                    self.ok(do="unlock", pin="2580")
                    self.ok(do="more", who=lily, minutes=given_today)
                    for by in (step, -step):
                        self.wall += by
                        self.ok(do="status")
                    self.assertEqual(self.left(lily)["left"], left)

    def test_what_happens_while_the_clock_is_wrong_counts(self):
        all_day = {"minutes": 60, "from": None, "until": None}
        day, hour, a_little = datetime.timedelta(days=1), datetime.timedelta(hours=1), datetime.timedelta(seconds=40)
        for step in (-day, -hour, day, day + a_little):
            with self.subTest(step=step):
                self.setUp()
                self.wall = self.wall.replace(hour=0, minute=10)
                lily = self.add(school=all_day)
                self.ok(do="be", who=lily)
                self.go(600)
                self.wall += step
                self.go(600)
                self.wall -= step - a_little * (step > day)
                self.assertEqual(self.left(lily)["left"], 2400)
                # Past the hour, on what was given.
                self.ok(do="unlock", pin="2580")
                self.ok(do="more", who=lily, minutes=30)
                self.go(2400)
                self.wall += step
                self.ok(do="unlock", pin="2580")
                self.ok(do="more", who=lily, minutes=30)
                self.go(600)
                self.wall -= step
                self.assertEqual(self.left(lily)["left"], 3000)

    def test_a_start_with_a_wrong_clock(self):
        all_day = {"minutes": 60, "from": None, "until": None}
        for hours in (24, 30, -10, -24):
            with self.subTest(hours=hours):
                self.setUp()
                wrong = datetime.timedelta(hours=hours)
                self.wall += wrong
                lily = self.add(school=all_day, free=all_day)
                self.ok(do="be", who=lily)
                self.go(600)
                self.night(6)
                self.wall -= wrong
                self.assertEqual(self.left(lily)["left"], 3000 if hours in (24, -10) else 3600)
                self.go(3700)
                self.assertEqual(self.left(lily)["left"], 0)
                # Once more, and right again.
                self.wall += wrong
                self.ok(do="status")
                self.wall -= wrong
                self.assertEqual(self.left(lily)["left"], 0)
                self.night()
                self.assertEqual(self.left(lily)["left"], 3600)

    def test_no_start_while_the_clock_is_behind_gives_a_new_day(self):
        all_day = {"minutes": 60, "from": None, "until": None}
        for hours in (16, 24, 48):
            for late in (False, True):
                with self.subTest(hours=hours, late=late):
                    self.setUp()
                    behind = datetime.timedelta(hours=hours)
                    lily = self.add(school=all_day, free=all_day)
                    self.ok(do="be", who=lily)
                    self.go(3700)
                    self.wall -= behind
                    self.ok(do="status")
                    if late:  # The clock is right again when the device starts.
                        self.wall += behind
                    self.plug()
                    self.ok(do="status")
                    if not late:
                        self.wall += behind
                    self.assertEqual(self.left(lily)["left"], 0)

    def test_two_wrong_clocks_leave_the_next_day_whole(self):
        all_day = {"minutes": 60, "from": None, "until": None}
        day = datetime.timedelta(days=1)
        lily = self.add(school=all_day, free=all_day)
        self.ok(do="be", who=lily)
        self.go(300)
        for step in (day, day):
            self.wall += step
            self.go(600)
        self.wall -= 2 * day
        self.assertEqual(self.left(lily)["left"], 2100)
        self.night()
        self.assertEqual(self.left(lily)["left"], 3600)

    def test_a_restart_remembers_that_a_day_was_seen_too_early(self):
        all_day = {"minutes": 60, "from": None, "until": None}
        self.wall += datetime.timedelta(days=1)
        lily = self.add(school=all_day, free=all_day)
        self.ok(do="be", who=lily)
        self.go(3700)
        self.wall -= datetime.timedelta(days=1)
        self.ok(do="status")
        self.plug()
        self.ok(do="status")
        self.night()
        self.assertEqual(self.left(lily)["left"], 3600)

    def test_a_clock_put_right_is_written_down_at_once(self):
        all_day = {"minutes": 60, "from": None, "until": None}
        day = datetime.timedelta(days=1)
        lily = self.add(school=all_day, free=all_day)
        self.ok(do="be", who=lily)
        self.go(600)
        self.ok(do="unlock", pin="2580")
        self.ok(do="be", who="grown")
        for step in (day, -day):
            self.wall += step
            self.ok(do="status")
        with open(f"{family.HERE}/today.json") as f:
            self.assertEqual(json.load(f)["day"], self.wall.date().isoformat())

    def test_a_start_with_yesterdays_clock_gives_nothing(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.go(1000)
        self.plug()
        self.wall -= datetime.timedelta(days=1)
        self.ok(do="status")
        self.plug()
        self.wall += datetime.timedelta(days=1)
        self.assertLessEqual(self.left(lily)["left"], 2600 + family.SAVE)

    def test_a_clock_that_was_far_ahead_takes_no_day_away(self):
        lily = self.add(school={"minutes": 60, "from": None, "until": None}, free={"minutes": 60, "from": None, "until": None})
        self.ok(do="be", who=lily)
        years = datetime.timedelta(days=3650)
        self.wall += years
        self.go(100)
        self.wall -= years
        for _ in range(2):
            self.go(3700)
            self.assertEqual(self.left(lily)["left"], 0)
            # Off for the night, on with last evening's time, and then the network sets it.
            self.plug()
            self.ok(do="status")
            self.wall += datetime.timedelta(hours=16)
            self.assertEqual(self.left(lily)["left"], 3600)
        # Summer time begins while it sleeps.
        self.go(3700)
        self.sleep += 22 * 3600
        self.wall += datetime.timedelta(hours=23)
        self.assertEqual(self.left(lily)["left"], 3600)

    def test_midnight_passes_also_while_the_clock_is_behind(self):
        lily = self.add(school={"minutes": 60, "from": None, "until": None}, free={"minutes": 60, "from": None, "until": None})
        self.ok(do="be", who=lily)
        self.wall -= datetime.timedelta(days=1)
        self.go(600)
        self.night()
        self.go(3700)
        self.wall += datetime.timedelta(days=1)
        self.assertLess(self.left(lily)["left"], 60)

    def test_midnight_is_a_new_day_also_after_sleep(self):
        lily = self.add(school={"minutes": 60, "from": None, "until": None})
        self.wall = self.wall.replace(hour=23)
        self.ok(do="be", who=lily)
        self.go(3000)
        self.sleep += 1800
        self.wall += datetime.timedelta(seconds=1800)
        self.assertEqual(self.left(lily)["left"], 3600)

    def test_few_days_are_kept(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        for _ in range(30):
            self.night()
            self.go(60)
        # The last ones.
        self.assertEqual(sorted(self.f.state["days"]), [str(self.wall.date() - datetime.timedelta(days=d)) for d in range(family.DAYS, 0, -1)])

    def test_what_changes_is_written_down_at_once(self):
        lily, noah = self.add(), self.add("Noah")
        self.ok(do="be", who=lily)
        self.plug()
        self.assertEqual(self.ok(do="status")["who"], lily)
        self.ok(do="be", who=noah)
        self.plug()
        self.assertEqual(self.ok(do="status")["who"], noah)
        self.ok(do="unlock", pin="2580")
        self.ok(do="more", who=noah, minutes=20)
        self.plug()
        self.assertEqual(self.left(noah)["more"], 1200)

    def test_a_pin_does_not_outlast_sleep(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.ok(do="unlock", pin="2580")
        self.sleep += 3600
        self.no(do="more", who=lily, minutes=30)

    def test_the_pin_stays_needed_after_a_start(self):
        self.add()
        os.unlink(NOTE)
        self.start()
        self.assertTrue(os.path.exists(NOTE))

    def test_a_full_disk_keeps_nobody_out(self):
        with self.full():
            self.plug()
            self.assertEqual(self.ok(do="status")["who"], "grown")
        lily = self.add()
        with self.full():
            self.plug()
            self.assertIsNone(self.ok(do="status")["who"])
            self.assertEqual(self.grown()["who"], "grown")
            # As pulling the plug would bring back the grown-up.
            self.no(do="be", who=lily)
            self.assertEqual(self.ok(do="status")["who"], "grown")
            self.no(do="remove", who=lily)
            self.assertEqual(self.left(lily)["name"], "Lily")

    def test_children_can_still_swap_on_a_full_disk(self):
        lily, noah = self.add(), self.add("Noah")
        self.start()  # with a grown-up there, as today.json says
        self.ok(do="be", who=lily)
        with self.full():
            self.assertEqual(self.ok(do="be", who=noah)["who"], noah)

    def test_a_full_disk_while_a_child_is_there(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.go(4000)
        with self.full():
            self.go(600)
            self.ok(do="unlock", pin="2580")
            self.assertEqual(self.ok(do="more", who=lily, minutes=30)["children"][0]["left"], 1800)
            self.go(600)
        self.go(120)  # There is room again, and it is written down.
        self.plug()
        self.assertEqual(self.ok(do="status")["who"], lily)
        self.assertEqual(self.left(lily)["left"], 1080)

    def test_a_grown_up_who_is_back_is_written_down_once_there_is_room(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        with self.full():
            self.ok(do="unlock", pin="2580")
            self.ok(do="be", who=None)
        self.go(120)
        self.boot = self.f.boot
        self.start()
        self.assertIsNone(self.ok(do="status")["who"])

    def test_a_disk_that_fills_up_while_writing(self):
        lily = self.add()
        with mock.patch.object(json, "dump", side_effect=OSError(errno.ENOSPC, "No space left on device")):
            self.assertFalse(self.f.save_state())
        self.assertFalse(os.path.exists(f"{family.HERE}/today.json.new"))
        self.ok(do="remove", who=lily)
        with mock.patch.object(self.f, "write", side_effect=OSError(errno.ENOSPC, "No space left on device")):
            self.no(do="save", child={"name": "Lily", "picture": "fox", "limits": {"school": FREE, "free": FREE}})
        self.assertFalse(os.path.exists(NOTE))  # No child was kept, so the PIN is free again.

    def test_no_child_without_the_pin_being_kept(self):
        with self.full(), mock.patch("builtins.open", side_effect=OSError(errno.ENOSPC, "No space left on device")):
            with mock.patch.object(self.f, "mode", lambda: "ask"):
                self.no(do="save", child={"name": "Lily", "picture": "fox", "limits": {"school": FREE, "free": FREE}})
        self.assertEqual(self.ok(do="status")["children"], [])

    def test_pulling_the_plug_leads_nowhere(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        self.go(1800)
        self.mono, self.boot = 5.0, "b"
        self.start()
        self.assertEqual(self.ok(do="status")["who"], lily)
        self.assertLessEqual(self.left(lily)["left"], 1800 + family.SAVE)

    def test_who_is_there_after_a_start_and_after_sleep(self):
        lily = self.add()
        self.boot = "b"
        self.start()
        self.assertIsNone(self.ok(do="status")["who"])
        self.no(do="be", who="grown")
        self.grown()
        self.sleep += 3600
        self.assertIsNone(self.ok(do="status")["who"])
        self.grown()
        self.ok(do="set", ask_first=False)
        self.sleep += 3600
        self.assertEqual(self.ok(do="status")["who"], "grown")
        # Sleeping is not time that was used.
        self.ok(do="be", who=lily)
        self.sleep += 3600
        self.assertEqual(self.left(lily)["left"], 3600)

    def test_a_service_that_stopped_changes_nothing(self):
        self.add()
        self.start()
        self.assertEqual(self.ok(do="status")["who"], "grown")

    def test_swapping(self):
        lily, noah = self.add(), self.add("Noah")
        self.ok(do="be", who=lily)
        self.ok(do="be", who=noah)
        self.grown()
        self.ok(do="set", ask_to_swap=True)
        self.ok(do="be", who=noah)
        self.no(do="be", who=lily)
        self.no(do="be", who=None)
        self.ok(do="unlock", pin="2580")
        self.ok(do="be", who=lily)

    def test_a_pin_check_that_hangs_gets_an_answer(self):
        self.add()
        with mock.patch.object(family.subprocess, "run", side_effect=family.subprocess.TimeoutExpired("protect", 20)):
            self.no(do="unlock", pin="2580")

    def test_nonsense(self):
        self.add()
        for line in ("", "7", "[]", "{}", '{"do": "fly"}', '{"do": "be"}', '{"do": "more", "who": "c1", "minutes": -5}', '{"do": "save", "child": 3}'):
            self.assertIn("error", self.f.answer(line))
        self.assertIn("error", self.f.answer("[" * 90000))
        self.no(do="save", child={"name": "  ", "picture": "fox", "limits": {"school": FREE, "free": FREE}})
        self.no(do="save", child={"name": "Lily", "picture": "../fox", "limits": {"school": FREE, "free": FREE}})
        self.no(do="save", child={"name": "Lily", "picture": "fox", "limits": {"school": {"minutes": 5, "from": "19:00", "until": "07:00"}, "free": FREE}})
        self.no(do="save", child={"id": "c9", "name": "Lily", "picture": "fox", "limits": {"school": FREE, "free": FREE}})

    def test_files(self):
        self.add()
        self.assertEqual(stat.S_IMODE(os.stat(f"{family.HERE}/children.json").st_mode), 0o600)

    def test_children_that_cannot_be_read_let_nobody_in(self):
        lily = self.add()
        self.ok(do="be", who=lily)
        with open(f"{family.HERE}/children.json", "w") as f:
            f.write("{")
        for _ in range(2):  # Also when it starts again after that.
            self.plug()
            now = self.ok(do="status")
            self.assertEqual((now["who"], now["children"], now["lost"]), (None, [], True))
            self.assertTrue(os.path.exists(NOTE))
            self.no(do="be", who="grown")
        self.no(do="set")
        # A grown-up gets in, is told, and it is over.
        self.assertTrue(self.grown()["lost"])
        self.assertFalse(self.ok(do="set")["lost"])
        self.assertFalse(os.path.exists(NOTE))
        self.plug()
        now = self.ok(do="status")
        self.assertEqual((now["who"], now["lost"]), ("grown", False))

    def test_without_a_pin_nobody_is_shut_out(self):
        self.mode("open")
        with open(f"{family.HERE}/children.json", "w") as f:
            f.write("{")
        self.plug()
        self.assertEqual(self.ok(do="status")["who"], "grown")

    def test_it_ends_by_itself_only_without_children(self):
        def serve(listener):
            with contextlib.suppress(OSError):  # when the listener is closed below
                family.serve(listener)
            ended.set()
        for children in (False, True):
            if children:
                self.add()
            ended = threading.Event()
            path = f"{place.name}/socket{children}"
            with socket.socket(socket.AF_UNIX) as listener, mock.patch.object(family, "SAVE", 0.05):
                listener.bind(path)
                listener.listen()
                threading.Thread(target=serve, args=(listener,), daemon=True).start()
                self.assertEqual(ended.wait(1 if children else 30), not children)
                if children:
                    with socket.socket(socket.AF_UNIX) as one:
                        one.connect(path)
                        one.sendall(b'{"do": "status"}\n')
                        self.assertIn(b"Lily", one.makefile("rb").readline())
                    # Who speaks slowly is heard, but not for long.
                    with socket.socket(socket.AF_UNIX) as one:
                        one.connect(path)
                        one.sendall(b'{"do": ')
                        time.sleep(0.2)
                        one.sendall(b'"status"}\n')
                        self.assertNotIn(b"error", one.makefile("rb").readline())
                    with socket.socket(socket.AF_UNIX) as one:
                        one.connect(path)
                        began = time.monotonic()
                        with self.assertRaises(OSError):
                            while time.monotonic() < began + 30:
                                one.sendall(b" ")
                                time.sleep(0.005)
                    listener.shutdown(socket.SHUT_RDWR)
                    self.assertTrue(ended.wait(30))


unittest.main()
