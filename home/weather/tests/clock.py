"""crumpet-clock over D-Bus, as the app and the home screen use it. Run inside dbus-run-session."""
import datetime, http.server, json, os, pathlib, subprocess, sys, tempfile, threading, time, unittest

PROGRAM, STAND_IN = sys.argv.pop(1), sys.argv.pop(1)
NAME, PATH = "io.github.oncrumpet.clock", "/io/github/oncrumpet/clock"


def until(what, seconds=20):
    """Waits for something to be so, and says what it was."""
    end = time.monotonic() + seconds
    while not (found := what()):
        if time.monotonic() > end:
            raise AssertionError(f"still not so after {seconds} s")
        time.sleep(0.05)
    return found


def ago(minutes):
    return (datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(minutes=minutes)).strftime("%Y-%m-%dT%H:%M:%SZ")


class Forecasts(http.server.BaseHTTPRequestHandler):
    """Stands in for the weather service."""
    asked = []
    status, head, body, done = 200, {}, None, 0

    def do_GET(self):
        self.asked.append((self.path, dict(self.headers)))
        data = {"instant": {"details": {"air_temperature": -3.6}}, "next_1_hours": {"summary": {"symbol_code": "lightsnow"}, "details": {}}}
        body = json.dumps({"properties": {"timeseries": [{"time": ago(5), "data": data}, {"time": ago(-300), "data": data}]}}).encode()
        self.gate.wait(20)
        answer = b"" if self.status == 304 else body if self.body is None else self.body
        self.send_response(self.status)
        # Without it Qt now and then asks a second time.
        self.send_header("Content-Length", str(len(answer)))
        for name, value in self.head.items():
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(answer)
        Forecasts.done += 1

    gate = threading.Event()

    def log_message(self, *_):
        pass


class Clock(unittest.TestCase):
    def setUp(self):
        self.place = tempfile.TemporaryDirectory()
        self.home = pathlib.Path(self.place.name)
        self.file = self.home / "data/crumpet-weather/bells.json"
        self.choices = self.home / "config/crumpet-weather.conf"
        self.opened = self.home / "opened"
        for path in (self.file, self.choices, self.home / "bin/crumpet-weather"):
            path.parent.mkdir(parents=True)
        # Instead of the app: only says that it was opened.
        app = self.home / "bin/crumpet-weather"
        app.write_text(f'#!/bin/sh\necho "$@" > {self.opened}.new\nmv {self.opened}.new {self.opened}\n')
        app.chmod(0o755)
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Forecasts)
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        Forecasts.asked.clear()
        Forecasts.status, Forecasts.head, Forecasts.body, Forecasts.done = 200, {}, None, 0
        Forecasts.gate.set()
        self.sound = self.home / "sound"
        self.said = open(self.home / "said", "w+")
        self.running = None

    def tearDown(self):
        self.end()
        self.server.shutdown()
        self.server.server_close()
        self.said.close()
        self.place.cleanup()

    def start(self, **more):
        env = os.environ | {"PATH": f"{self.home}/bin:{os.environ['PATH']}", "XDG_DATA_HOME": f"{self.home}/data", "XDG_CONFIG_HOME": f"{self.home}/config",
                            "XDG_CACHE_HOME": f"{self.home}/cache", "XDG_RUNTIME_DIR": self.place.name, "LANG": "C.UTF-8", "CRUMPET_SETTINGS": f"{self.home}/settings", "no_proxy": "127.0.0.1",
                            "QT_FORCE_STDERR_LOGGING": "1", "LD_PRELOAD": STAND_IN, "CRUMPET_SOUND": str(self.sound), "CRUMPET_SHIFT": f"{self.home}/shift",
                            "CRUMPET_WEATHER_SOURCE": f"http://127.0.0.1:{self.server.server_port}/forecast"} | more
        self.running = subprocess.Popen([PROGRAM], env=env, stderr=self.said)
        until(lambda: self.call("State", check=False) is not None)

    def end(self):
        if self.running:
            self.running.kill()
            self.running.wait()
            # Its name on the bus goes a moment after it.
            until(lambda: self.call("State", check=False) is None)
        self.running = None

    def call(self, method, *what, check=True):
        done = subprocess.run(["busctl", f"--address={os.environ['DBUS_SESSION_BUS_ADDRESS']}", "--json=short", "--auto-start=no", "--", "call", NAME, PATH, NAME, method, *map(str, what)],
                              capture_output=True, text=True)
        if check:
            self.assertEqual(done.returncode, 0, done.stderr)
        elif done.returncode:
            return None
        return json.loads(done.stdout)["data"][0] if done.stdout.strip() else ""

    def state(self):
        return json.loads(self.call("State"))

    def test_a_timer_rings_until_somebody_ends_it(self):
        self.start()
        self.call("Time", "i", 1)
        self.assertEqual([one["seconds"] for one in self.state()["timers"]], [1])
        ringing = until(lambda: self.state()["ringing"])
        self.assertEqual([(one["kind"], one["seconds"]) for one in ringing], [("timer", 1)])
        self.assertEqual(self.state()["timers"], [])
        until(lambda: self.heard("on"))
        self.call("Stop")
        self.assertEqual(self.state()["ringing"], [])
        until(lambda: self.heard("off"))

    def heard(self, what):
        return self.sound.exists() and self.sound.read_text() == what

    def test_it_ends_by_itself_and_is_told(self):
        self.start(CRUMPET_CLOCK_ENOUGH="1500")
        self.call("Time", "i", 1)
        until(lambda: self.state()["ringing"])
        until(lambda: not self.state()["ringing"])
        until(lambda: self.heard("off"))
        self.assertEqual([(one["seconds"], one["rang"]) for one in self.state()["missed"]], [(1, True)])
        self.end()
        self.start()
        self.assertEqual([one["rang"] for one in self.state()["missed"]], [True])

    def test_it_rings_on_after_the_power_went(self):
        self.start()
        self.call("Time", "i", 1)
        until(lambda: self.state()["ringing"])
        self.end()
        self.start()
        self.assertEqual([one["seconds"] for one in self.state()["ringing"]], [1])
        # The home screen starts as well now, so it has longer to say that it shows this. The app
        # would have come by the time the last of these rings.
        for seconds in 1, 4:
            self.call("Time", "i", seconds)
        until(lambda: len(self.state()["ringing"]) == 3)
        self.assertFalse(self.opened.exists())
        self.call("Stop")
        self.end()
        self.start()
        self.assertEqual(self.state()["ringing"], [])
        self.end()
        self.file.write_text(json.dumps({"ringing": [{"id": 1, "kind": "timer", "seconds": 60, "minutes": 0, "at": ago(60)}]}))
        self.start()
        state = self.state()
        self.assertEqual((state["ringing"], [one["rang"] for one in state["missed"]]), ([], [True]))

    def test_an_alarm_is_changed_and_not_doubled(self):
        self.start()
        self.call("Wake", "s", json.dumps({"minutes": 420, "days": [1], "on": True}))
        alarm = self.state()["alarms"][0]
        self.call("Wake", "s", json.dumps(alarm | {"minutes": 430}))
        self.assertEqual([(one["id"], one["minutes"]) for one in self.state()["alarms"]], [(alarm["id"], 430)])

    def test_a_full_disk_is_said(self):
        self.file.parent.rmdir()
        self.file.parent.write_text("in the way")
        self.start()
        self.assertFalse(self.state()["unsaved"])
        self.call("Time", "i", 60)
        self.assertTrue(self.state()["unsaved"])

    def test_it_is_saved_as_soon_as_there_is_room(self):
        self.file.parent.rmdir()
        self.file.parent.write_text("in the way")
        self.start()
        self.call("Time", "i", 600)
        self.file.parent.unlink()
        until(lambda: not self.state()["unsaved"], 30)
        self.assertTrue(self.file.exists())

    def test_a_clock_that_is_put_right_makes_no_alarm_missed(self):
        self.start()
        later = datetime.datetime.now() + datetime.timedelta(hours=2)
        alarm = {"minutes": later.hour * 60 + later.minute, "days": [], "on": True}
        self.call("Wake", "s", json.dumps(alarm))
        before = self.state()["alarms"][0]["next"]
        (self.home / "shift").write_text(str(3 * 24 * 3600))
        self.call("Time", "i", 600)  # makes it look
        state = self.state()
        self.assertEqual((state["missed"], state["alarms"][0]["on"]), ([], True))
        self.assertGreater(state["alarms"][0]["next"], before)

    def test_the_app_opens_only_if_nobody_shows_what_rings(self):
        self.start()
        self.call("Time", "i", 1)
        until(lambda: self.state()["ringing"])
        self.assertEqual(until(lambda: self.opened.exists() and self.opened.read_text(), 8), "--ringing\n")
        self.call("Stop")
        self.opened.unlink()
        self.call("Time", "i", 1)
        until(lambda: self.state()["ringing"])
        self.call("Shown")
        # A second one afterwards: had the first opened the app, it would have by the time this rings.
        self.call("Time", "i", 3)
        until(lambda: len(self.state()["ringing"]) == 2)
        self.assertFalse(self.opened.exists())

    def test_five_more_minutes(self):
        self.start()
        self.call("Time", "i", 1)
        until(lambda: self.state()["ringing"])
        self.call("Later")
        state = self.state()
        self.assertEqual(state["ringing"], [])
        self.assertEqual([one["seconds"] for one in state["timers"]], [300])
        self.assertGreater(state["timers"][0]["left"], 280_000)

    def test_what_was_set_is_there_after_a_restart(self):
        self.start()
        self.call("Time", "i", 600)
        self.end()
        self.start()
        self.assertEqual([one["seconds"] for one in self.state()["timers"]], [600])
        self.call("Wake", "s", json.dumps({"minutes": 420, "days": [1, 2], "on": True}))
        before = self.state()
        self.end()
        self.start()
        after = self.state()
        self.assertEqual(after["alarms"], before["alarms"])
        self.assertLessEqual(after["timers"][0]["left"], before["timers"][0]["left"])
        self.call("Remove", "i", after["timers"][0]["id"])
        self.call("Remove", "i", after["alarms"][0]["id"])
        self.assertEqual((self.state()["timers"], self.state()["alarms"]), ([], []))
        self.assertFalse(self.file.exists())  # or it would start with the device for nothing

    def test_a_little_late_rings_and_much_later_is_told(self):
        alarm = {"minutes": 420, "days": [], "on": True}
        self.file.write_text(json.dumps({"alarms": [{"id": 1, **alarm, "next": ago(5)}, {"id": 2, **alarm, "minutes": 430, "next": ago(60)}],
                                         "timers": [{"id": 3, "seconds": 60, "ends": ago(90), "endsUp": 1, "start": "another"}]}))
        self.start()
        state = self.state()
        self.assertEqual([one["id"] for one in state["ringing"]], [1])
        self.assertEqual(sorted((one["kind"], one.get("minutes", 0)) for one in state["missed"]), [("alarm", 430), ("timer", 0)])
        self.assertEqual([one["on"] for one in state["alarms"]], [False, False])  # they were for once
        self.call("Told")
        self.assertEqual(self.state()["missed"], [])

    def test_a_broken_file_and_nonsense_stop_nothing(self):
        self.file.write_text('{"alarms": [{"id": 1, "minu')
        self.start()
        self.call("Wake", "s", "nonsense")
        self.call("Wake", "s", '{"minutes": 5000}')
        self.call("Time", "i", -5)
        self.call("Time", "i", 10**9)
        self.assertEqual(self.state(), {"alarms": [], "timers": [], "ringing": [], "missed": [], "unsaved": False})
        self.call("Time", "i", 60)
        self.assertEqual(len(self.state()["timers"]), 1)

    def test_no_weather_is_asked_for_unless_it_is_wanted_on_the_home_screen(self):
        spot = json.dumps([{"name": "Oslo", "region": "", "country": "NO", "zone": "Europe/Oslo", "lat": 59.91273, "lon": 10.74609}])
        value = json.dumps(spot)
        self.choices.write_text(f"[General]\nplaces={value}\n")
        self.start()
        self.assertEqual(self.call("Glance"), "")
        self.assertEqual(self.call("Glance"), "")
        self.assertEqual(Forecasts.asked, [])
        self.end()
        self.choices.write_text(f"[General]\nplaces={value}\nhome=true\n")
        self.start()
        glance = json.loads(until(lambda: self.call("Glance")))
        self.assertEqual(glance, {"sign": "weather-snow", "warm": -4, "says": "Light snow", "place": "Oslo"})
        self.call("Glance")
        # Once, and not where exactly.
        self.assertEqual([path for path, _ in Forecasts.asked], ["/forecast?lat=59.91&lon=10.75"])
        self.assertIn("Crumpet", Forecasts.asked[0][1]["User-Agent"])
        self.assertNotIn("Cookie", Forecasts.asked[0][1])

    def test_degrees_are_those_of_the_country_that_was_chosen(self):
        settings = self.home / "settings/setup"
        settings.mkdir(parents=True)
        (self.home / "settings/locale.conf").write_text("LANG=de_DE.UTF-8\n")
        (settings / "country").write_text("US de_DE.UTF-8\n")
        self.oslo()
        self.start()
        self.assertEqual(json.loads(until(lambda: self.call("Glance")))["warm"], 26)

    KEPT = "cache/crumpet-weather/59.91_10.75.json"

    def oslo(self, fetched=None, expires=None, step=5):
        """Oslo on the home screen, and maybe with a forecast from before."""
        spot = json.dumps([{"name": "Oslo", "region": "", "country": "NO", "zone": "Europe/Oslo", "lat": 59.91, "lon": 10.75}])
        self.choices.write_text(f"[General]\nplaces={json.dumps(spot)}\nhome=true\n")
        if fetched is None:
            return
        data = {"instant": {"details": {"air_temperature": 7}}, "next_1_hours": {"summary": {"symbol_code": "fog"}, "details": {}}}
        body = json.dumps({"properties": {"timeseries": [{"time": ago(step), "data": data}, {"time": ago(step - 60), "data": data}]}})
        kept = self.home / self.KEPT
        kept.parent.mkdir(parents=True, exist_ok=True)
        kept.write_text(json.dumps({"fetched": ago(fetched), "expires": ago(expires), "modified": "Thu, 24 Dec 2026 10:00:00 GMT"}) + "\n" + body)

    def asked_once_more(self):
        """What the home screen shows once the answer is here, and that it was asked for once."""
        until(lambda: Forecasts.done)
        end = time.monotonic() + 1.5  # long enough for a second request, if one were made
        while time.monotonic() < end:
            glance = self.call("Glance")
        self.assertEqual(len(Forecasts.asked), 1)
        return json.loads(glance)["warm"] if glance else None

    def test_refusals_and_nonsense_keep_the_old_forecast_and_are_not_repeated(self):
        for status, body, pause in ((429, b"", 60), (403, b"", 60), (500, b"no", 1), (200, b"<html>sign in here</html>", 1)):
            with self.subTest(status=status):
                self.end()
                self.oslo(fetched=50, expires=20)
                before = (self.home / self.KEPT).read_text()
                Forecasts.asked.clear()
                Forecasts.done = 0
                Forecasts.status, Forecasts.body = status, body
                self.start()
                self.call("Glance")
                self.assertEqual(self.asked_once_more(), 7)
                self.assertEqual((self.home / self.KEPT).read_text(), before)
                self.assertIn(f"next try in {pause} min: {status} ", (self.home / "said").read_text())
                self.end()

    def test_an_unchanged_forecast_is_kept_as_long_as_the_service_says(self):
        self.oslo(fetched=50, expires=20)
        Forecasts.status = 304
        until_when = datetime.datetime.now(datetime.timezone.utc) + datetime.timedelta(hours=3)
        Forecasts.head = {"Expires": until_when.strftime("%a, %d %b %Y %H:%M:%S GMT")}
        self.start()
        self.call("Glance")
        self.assertEqual(self.asked_once_more(), 7)
        self.assertEqual(Forecasts.asked[0][1]["If-Modified-Since"], "Thu, 24 Dec 2026 10:00:00 GMT")
        head = json.loads((self.home / self.KEPT).read_text().splitlines()[0])
        self.assertEqual(head["expires"], until_when.strftime("%Y-%m-%dT%H:%M:%SZ"))

    def test_an_old_forecast_is_not_shown_as_the_weather_now(self):
        self.oslo(fetched=600, expires=570, step=600)
        Forecasts.status = 500
        self.start()
        self.call("Glance")
        self.assertIsNone(self.asked_once_more())

    def test_a_full_disk_does_not_ask_again_and_again(self):
        self.oslo()
        (self.home / "cache").mkdir()
        (self.home / "cache/crumpet-weather").write_text("in the way")
        self.start()
        self.call("Glance")
        self.assertEqual(self.asked_once_more(), -4)

    def test_nothing_stays_of_a_place_that_was_removed_meanwhile(self):
        self.oslo()
        Forecasts.gate.clear()
        self.start()
        self.call("Glance")
        until(lambda: Forecasts.asked)
        self.choices.write_text("[General]\nhome=true\n")
        folder = self.home / "cache/crumpet-weather"
        self.assertFalse(folder.exists())
        Forecasts.gate.set()
        until(folder.exists)  # it was written, and then
        until(lambda: not list(folder.iterdir()))

    def test_nor_if_another_place_was_asked_for_since(self):
        self.oslo()
        Forecasts.gate.clear()
        self.start()
        self.call("Glance")
        until(lambda: Forecasts.asked)
        self.choices.write_text(self.choices.read_text().replace("59.91", "60.39").replace("10.75", "5.32"))
        self.call("Glance")
        until(lambda: len(Forecasts.asked) == 2)
        Forecasts.gate.set()
        folder = self.home / "cache/crumpet-weather"
        until((folder / "60.39_5.32.json").exists)
        until(lambda: Forecasts.done == 2)
        self.call("Glance")
        self.assertEqual([one.name for one in folder.iterdir()], ["60.39_5.32.json"])


unittest.main(verbosity=2)
