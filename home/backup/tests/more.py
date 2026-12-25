"""The other kinds of places: another computer (SFTP), and storage by the gigabyte (S3). rclone plays both.
Nothing here can play Backblaze B2, which has a way of its own."""
import json, os, socket, subprocess, unittest, unittest.mock

import engine as base, far

# What must hold at every kind of place, with the tests of the Nextcloud: those in which the place itself has a say.
SAME = ("test_everything_comes_back_on_a_new_device", "test_the_password_is_kept_nowhere_in_the_clear",
        "test_a_place_that_is_away_is_waited_for_and_a_new_password_is_told", "test_what_did_not_arrive_whole_is_noticed",
        "test_one_that_was_cut_off_does_not_stand_in_the_way", "test_what_was_there_is_put_aside")


class MoreTest(far.FarTest):
    for name in [n for n in dir(far.FarTest) if n.startswith("test_") and n not in SAME]:
        locals()[name] = None
    del name

    def play(self, *what):
        self.server = subprocess.Popen(["rclone", "serve", *what, "--addr", f"127.0.0.1:{self.port}", "--dir-cache-time", "50ms"],
                                       env={**os.environ, "RCLONE_CONFIG": "/dev/null"}, stderr=subprocess.DEVNULL)
        self.until_it_answers()


    def test_forgetting_it(self):
        place, _ = self.ready()
        before = self.files()
        self.tv.main(["forget", place])
        state = self.tv.state()
        self.assertEqual((state["far"], state["drives"], state["drive"]), ({}, {}, None))
        self.assertEqual(self.files(), before)


class ComputerTest(MoreTest):
    def serve(self, password="right"):
        self.play("sftp", self.there, "--user", "ann", "--pass", password)

    def asked(self, **more):
        return json.dumps({"address": f"127.0.0.1:{self.port}", "user": "ann", **more})

    def connect(self, engine, password="right"):
        key = engine.connect_computer(self.asked())["key"]
        return engine.connect_computer(self.asked(password=password, key=key))["id"]

    def test_nothing_secret_goes_to_another_computer(self):
        """One that answers in its place has another key, and is given neither the password nor a backup."""
        place, _ = self.ready()
        answer = self.tv.connect_computer(self.asked())
        self.assertRegex(answer["print"], r"^SHA256:[A-Za-z0-9+/]{43}$")
        kind, number = answer["key"].split()
        other = f"{kind} {number[:-8]}{'A' * 8}" if number[-8:] != "A" * 8 else f"{kind} {number[:-8]}{'B' * 8}"
        self.no("other_key", self.tv.connect_computer, self.asked(password="right", key=other))
        with self.tv.changing() as known:
            known["far"][place]["key"] = other
        self.no("other_key", self.tv.back_up, True)
        self.assertEqual(self.tv.state()["drives"][place]["trouble"]["error"], "other_key")
        # Connecting it anew, and seeing its new key, is all that it takes.
        self.assertEqual(self.connect(self.tv), place)
        self.assertTrue(self.tv.back_up()["ok"])

    def test_the_key_is_asked_for_without_signing_in(self):
        with unittest.mock.patch.object(self.tv, "spoken", side_effect=AssertionError):
            self.assertIn("key", self.tv.connect_computer(self.asked(password="right")))
        self.close()
        self.no("no_way", self.tv.connect_computer, self.asked())

    def test_one_that_never_says_who_it_is_is_left(self):
        with socket.create_server(("127.0.0.1", 0)) as silent:
            real = self.tv.in_time
            with unittest.mock.patch.object(self.tv, "in_time", lambda what, _: real(what, 0.5)):
                self.no("no_way", self.tv.connect_computer, json.dumps({"address": f"127.0.0.1:{silent.getsockname()[1]}", "user": "ann"}))

    def test_what_it_can_be_called(self):
        tv, seen = self.tv, []
        key = "ssh-ed25519 " + "A" * 68
        with unittest.mock.patch.object(tv, "connect", lambda place, *_: seen.append(place) or {"ok": True}):
            for typed, wanted in (("desk", ("desk", 22, "ann", "")), ("sftp://bob@NAS.local:2222/volume1/My files/", ("NAS.local", 2222, "ann", "/volume1/My files")),
                                  ("[fd00::1]:22/x", ("fd00::1", 22, "ann", "/x")), ("u1.your-storagebox.de", ("u1.your-storagebox.de", 22, "ann", ""))):
                tv.connect_computer(json.dumps({"address": typed, "user": "ann", "password": "x", "key": key}))
                self.assertEqual(tuple(seen[-1][k] for k in ("host", "port", "user", "share")), wanted)
            tv.connect_computer(json.dumps({"address": "bob@desk", "password": "x", "key": key}))
            self.assertEqual(seen[-1]["user"], "bob")
        for typed in ("", "a b", "http://desk", "desk:x", "desk:99999", "desk:0"):
            self.no("address", tv.connect_computer, json.dumps({"address": typed, "user": "ann"}))
        for bad in ({"user": ""}, {"key": "ssh-rsa AAAA,ssh-rsa " + "A" * 40}, {"key": "x"}):
            self.no("usage", tv.connect_computer, json.dumps({"address": "desk", "user": "ann", **bad}))

    def test_a_folder_there(self):
        self.close()
        self.play("sftp", self.place, "--user", "ann", "--pass", "right")
        key = self.tv.connect_computer(self.asked())["key"]
        typed = {"address": f"127.0.0.1:{self.port}/server", "user": "ann", "password": "right", "key": key}
        self.assertEqual(self.tv.connect_computer(json.dumps(typed))["name"], "/server (127.0.0.1)")
        self.no("no_folder", self.tv.connect_computer, json.dumps({**typed, "address": typed["address"] + "/none"}))


class StorageTest(MoreTest):
    def serve(self, password="right"):
        if not self.there.endswith("/bucket"):
            self.there += "/bucket"
            os.mkdir(self.there)
        self.play("s3", os.path.dirname(self.there), "--auth-key", f"ann,{password}")

    def device(self, name):
        engine = super().device(name)
        spoken = engine.spoken

        def here(place, secret):
            said = spoken(place, secret)
            assert said["RCLONE_CONFIG_PLACE_ENDPOINT"].startswith("https://")
            return {**said, "RCLONE_CONFIG_PLACE_ENDPOINT": f"http://127.0.0.1:{self.port}"}
        engine.spoken = here
        return engine

    def connect(self, engine, password="right", **more):
        return engine.connect_storage(json.dumps({"service": "s3", "address": "s3.example.com", "bucket": "bucket", "user": "ann", "password": password, **more}))["id"]

    def test_what_is_wrong_is_said(self):
        for more, wanted in (({"password": "wrong"}, "login"), ({"user": "bob"}, "login"), ({"password": ""}, "login"), ({"bucket": "none"}, "no_folder"), ({"bucket": "a/b"}, "no_folder"),
                             ({"address": "http://s3.example.com"}, "not_safe"), ({"address": "s3 example"}, "address"), ({"address": ""}, "address"), ({"address": "s3.example.com/x"}, "address")):
            self.no(wanted, lambda: self.connect(self.tv, **more))
        self.assertEqual(self.tv.state()["far"], {})

    def test_how_rclone_is_told_about_each(self):
        tv, seen = self.device("other"), []
        with unittest.mock.patch.object(tv, "connect", lambda place, *_: seen.append(place) or {"id": 1}):
            for address, wanted in (("s3.eu-central-1.amazonaws.com", ("AWS", "eu-central-1")), ("https://bucket.s3.eu-west-3.amazonaws.com/", ("AWS", "eu-west-3")),
                                    ("s3.ca-central-1.wasabisys.com", ("Wasabi", "ca-central-1")), ("abc.r2.cloudflarestorage.com", ("Cloudflare", "auto")),
                                    ("fsn1.your-objectstorage.com", ("Hetzner", "fsn1")), ("s3.gra.io.cloud.ovh.net", ("OVHcloud", "gra")), ("storage.example.com:9000", ("Other", ""))):
                self.connect(tv, address=address)
                self.assertEqual((seen[-1]["provider"], seen[-1]["region"]), wanted, address)
            self.assertEqual(seen[1]["url"], "https://s3.eu-west-3.amazonaws.com")
            for more in ({"service": "b2", "address": ""}, {"address": "s3.us-west-004.backblazeb2.com"}):
                self.connect(tv, **more)
                self.assertEqual(seen[-1]["name"], "bucket (Backblaze B2)")
        fresh = base.EngineTest.device(self, "fresh")
        said = fresh.spoken(seen[-1], "secret")
        self.assertEqual({k: said[f"RCLONE_CONFIG_PLACE_{k}"] for k in ("TYPE", "ACCOUNT", "KEY", "HARD_DELETE")}, {"TYPE": "b2", "ACCOUNT": "ann", "KEY": "secret", "HARD_DELETE": "true"})


if __name__ == "__main__":
    base.side_by_side((ComputerTest, StorageTest), __file__)
