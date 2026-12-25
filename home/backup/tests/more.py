"""The other kinds of places: another computer (SFTP), and storage by the gigabyte (S3). rclone plays both.
Nothing here can play Backblaze B2, which has a way of its own."""
import json, os, socket, subprocess, time, unittest, unittest.mock, zlib

import engine as base, far

# What must hold at every kind of place, with the tests of the Nextcloud: those in which the place itself has a say.
SAME = ("test_everything_comes_back_on_a_new_device", "test_the_password_is_kept_nowhere_in_the_clear",
        "test_a_place_that_is_away_is_waited_for_and_a_new_password_is_told", "test_what_did_not_arrive_whole_is_noticed",
        "test_one_that_was_cut_off_does_not_stand_in_the_way")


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
        # Not even if the person's own rclone was told not to look.
        for setting in ({}, {"RCLONE_SFTP_KNOWN_HOSTS_FILE": "none"}):
            with unittest.mock.patch.dict(os.environ, setting):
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

    def test_what_rclone_is_told(self):
        tv = self.device("other")
        place = {"kind": "computer", "host": "fd00::1", "port": 22, "user": "ann", "key": "k", "share": ""}
        with unittest.mock.patch.object(tv, "number_of", lambda host, _: host):
            said = tv.spoken(place, "x")
        # An account may be for files alone, and then no command runs there.
        self.assertEqual({k: said[f"RCLONE_CONFIG_PLACE_{k}"] for k in ("HOST", "HOST_KEYS", "SHELL_TYPE", "DISABLE_HASHCHECK")},
                         {"HOST": "[fd00::1]", "HOST_KEYS": "k", "SHELL_TYPE": "none", "DISABLE_HASHCHECK": "true"})
        self.assertEqual(tv.why_not("ssh: handshake failed: ssh: no common algorithm for host key; client offered: [ssh-ed25519]").answer["error"], "other_key")

    def speaking(self, lines, then="exec sleep 60"):
        """A restic that says this and then goes on."""
        self.file(self.tv, "bin/restic", f"#!/bin/sh\nfor i in $(seq {lines}); do echo 'rclone: ERROR : x: Post request put error: sftp: \"Failure\" (SSH_FX_FAILURE)' >&2; done\n{then}\n")
        os.chmod(f"{self.tv.HOME}/bin/restic", 0o755)
        return unittest.mock.patch.dict(os.environ, {"PATH": f"{self.tv.HOME}/bin:{os.environ['PATH']}"})

    def test_a_full_one_says_only_that_it_failed(self):
        """OpenSSH does. restic would go on trying for a quarter of an hour, and nobody would make room.
        What it calls free is no answer: some of that is kept for the administrator."""
        place, _ = self.ready()
        path = self.tv.Far(place)
        store, began, real, sent = self.tv.store_on(path, place), time.monotonic(), self.tv.Far.do, []
        failure = 'sftp: "Failure" (SSH_FX_FAILURE)'
        for says, deletes, wanted in ((f"Update ReadFrom failed: {failure}", True, "full"), (f"Update Create failed: {failure}", True, "full"), (f"Update Create failed: {failure}", False, "failed"),
                                      ("connection reset", True, "failed"), (None, True, "failed")):
            def do(far, *what, says=says, deletes=deletes, **more):
                if what[0] == "deletefile" and not deletes:
                    raise self.tv.No("failed", why=failure)  # It can only be read.
                if what[0] == "rcat" and "/test-" in what[1]:
                    sent.append((len(more["send"]), len(zlib.compress(more["send"][:1_000_000])) > 990_000))
                    if says:
                        raise self.tv.No("failed", why=says)
                return real(far, *what, **more)
            with self.speaking(12), unittest.mock.patch.object(self.tv.Far, "do", do), unittest.mock.patch.object(self.tv.Far, "room", lambda _: (5_000_000_000, None)):
                self.no(wanted, store.run, "backup")
                self.assertEqual(self.tv.room_is_here(store), wanted != "full", "or the device would be called full")
        self.assertEqual(sent, [(128 << 20, True)] * 5)
        self.assertLess(time.monotonic() - began, 50)
        self.assertEqual([f for f in self.files() if "/test-" in f], [])

    def test_no_trial_is_left_behind(self):
        """It is large, and lies where there is little room."""
        place, _ = self.ready()
        path, real = self.tv.Far(place), self.tv.Far.do

        def do(far, *what, **more):
            done = real(far, *what, **more)
            if what[0] == "rcat" and more.get("plain"):
                raise self.tv.Stopped
            return done
        with unittest.mock.patch.object(self.tv, "PIECES", 1000), unittest.mock.patch.object(self.tv.Far, "do", do), self.assertRaises(self.tv.Stopped):
            path.why("SSH_FX_FAILURE")
        self.assertEqual([f for f in self.files() if "/test-" in f], [])
        # A power cut leaves it there. The next backup clears it up.
        with open(f"{self.there}/{far.FOLDER}/test-{self.tv.this_device()}", "w") as f:
            f.write("x")
        self.tv.back_up()
        self.assertEqual([f for f in self.files() if "/test-" in f], [])

    def test_bad_spots_there_end_nothing(self):
        """The same word, while reading: all that can still be read has to come."""
        place, _ = self.ready()
        store = self.tv.store_on(self.tv.Far(place), place)
        with self.speaking(30, "sleep 1; echo came"):
            for what in ("restore", "check", "--no-lock"):
                self.assertEqual(store.run(what)[1], "came\n")
        with self.speaking(4, "sleep 1; echo came"):
            self.assertEqual(store.run("backup")[1], "came\n", "a piece that got lost is sent again")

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
        return engine.connect_storage(self.asked(password=password, **more))["id"]

    def asked(self, **more):
        return json.dumps({"service": "s3", "address": "s3.example.com", "bucket": "bucket", "user": "ann", "password": "right", **more})

    def test_what_was_cut_off_is_no_backup(self):
        self.fill(self.tv)
        place = self.connect(self.tv)
        with unittest.mock.patch.object(self.tv.Store, "add_key", side_effect=self.tv.No("no_way")):
            self.no("no_way", self.tv.set_up, place)
        self.assertFalse(self.tv.peek(place)["has"])
        self.assertEqual(self.tv.devices(place)["devices"], [])
        self.tv.set_up(place)
        self.assertEqual(len(self.tv.devices(place)["devices"]), 1)
        self.assertEqual(self.tv.state()["far"][place]["round"], 1)

    def test_a_new_one_without_a_backup_is_found_again(self):
        """With its code, which is the one that the person was shown last."""
        place, _ = self.ready()
        self.tv.back_up()
        newer = self.tv.set_up(place)["code"]
        self.tv.main(["forget", place])
        self.connect(self.tv)
        self.assertTrue(self.tv.unlock(place, newer)["ok"])

    def test_what_is_wrong_is_said(self):
        for more, wanted in (({"password": "wrong"}, "login"), ({"user": "bob"}, "login"), ({"password": ""}, "login"), ({"bucket": "none"}, "no_folder"), ({"bucket": "a/b"}, "no_folder"),
                             ({"address": "http://s3.example.com"}, "not_safe"), ({"address": "s3 example"}, "address"), ({"address": ""}, "address"), ({"address": "s3.example.com/x"}, "address")):
            self.no(wanted, lambda: self.connect(self.tv, **more))
        self.assertEqual(self.tv.state()["far"], {})

    def test_how_rclone_is_told_about_each(self):
        tv, seen = self.device("other"), []
        with unittest.mock.patch.object(tv, "connect", lambda place, *_: seen.append(place) or {"id": 1}):
            for address, wanted in (("s3.eu-central-1.amazonaws.com", ("AWS", "eu-central-1")), ("https://bucket.s3.eu-west-3.amazonaws.com/", ("AWS", "eu-west-3")),
                                    ("s3.ca-central-1.wasabisys.com", ("Wasabi", "ca-central-1")), (f"{'ab' * 16}.r2.cloudflarestorage.com", ("Cloudflare", "auto")), (f"https://{'ab' * 16}.r2.cloudflarestorage.com/bucket", ("Cloudflare", "auto")), (f"bucket.{'ab' * 16}.eu.r2.cloudflarestorage.com", ("Cloudflare", "auto")),
                                    ("fsn1.your-objectstorage.com", ("Hetzner", "fsn1")), ("s3.gra.io.cloud.ovh.net", ("OVHcloud", "gra")), ("storage.example.com:9000", ("Other", ""))):
                self.connect(tv, address=address)
                self.assertEqual((seen[-1]["provider"], seen[-1]["region"]), wanted, address)
            self.assertEqual(seen[1]["url"], "https://s3.eu-west-3.amazonaws.com")
            self.assertEqual([one["url"] for one in seen[4:6]], [f"https://{'ab' * 16}.r2.cloudflarestorage.com", f"https://{'ab' * 16}.eu.r2.cloudflarestorage.com"])
            # Another computer's address could be left if a part were taken off this one.
            self.connect(tv, address="bucket.example.com")
            self.assertEqual(seen[-1]["url"], "https://bucket.example.com")
            fresh = base.EngineTest.device(self, "fresh")
            self.assertEqual(fresh.spoken(seen[-1], "secret")["RCLONE_CONFIG_PLACE_NO_CHECK_BUCKET"], "true", "a key for one bucket may not ask for others")
            for more in ({"service": "b2", "address": ""}, {"address": "s3.us-west-004.backblazeb2.com"}):
                self.connect(tv, **more)
                self.assertEqual(seen[-1]["name"], "bucket (Backblaze B2)")
        said = fresh.spoken(seen[-1], "secret")
        self.assertEqual({k: said[f"RCLONE_CONFIG_PLACE_{k}"] for k in ("TYPE", "ACCOUNT", "KEY", "HARD_DELETE")}, {"TYPE": "b2", "ACCOUNT": "ann", "KEY": "secret", "HARD_DELETE": "true"})

    def test_a_new_backup_leaves_the_old_one_where_it_is(self):
        """Nothing can be renamed there. Moved file by file and cut off, it would lie in two halves."""
        place, code = self.ready()
        self.tv.back_up()
        before, seen = self.files(), []
        self.assertTrue(before)
        real = self.tv.Far.do

        def do(far, *what, **more):
            seen.append(what[0])
            return real(far, *what, **more)
        with unittest.mock.patch.object(self.tv.Store, "add_key", side_effect=self.tv.No("no_way")):
            self.no("no_way", self.tv.set_up, place)
        self.assertTrue(self.tv.back_up()["ok"], "the old one goes on until the new one is there")
        with unittest.mock.patch.object(self.tv.Far, "do", do):
            newer = self.tv.set_up(place)["code"]
        self.assertNotIn("moveto", seen)
        kept = {f for f in before if "/locks/" not in f and not f.endswith(("about.json", "reserve"))}
        self.assertLess(kept, self.files())
        # A new key of the provider means connecting it again, also before the first backup is complete.
        for to_read in (False, True):
            self.tv.connect_storage(self.asked(), to_read)
            self.assertEqual(self.tv.peek(place)["known"], True)
        self.file(self.tv, "Pictures/newer", "newer")
        self.tv.choose(place, '{"without": ["run"], "every": "day"}')
        self.tv.back_up()
        found = self.tv.devices(place)["devices"]
        self.assertEqual([d["mine"] for d in found], [True, False], "what was cut off is not among them")
        self.assertEqual(len(self.tv.backups(place)["backups"]), 1)
        self.tv.unlock(found[1]["id"], code)
        self.assertEqual(len(self.tv.backups(found[1]["id"])["backups"]), 2)
        # Forgotten and connected again, it is the newest that goes on.
        self.tv.main(["forget", place])
        self.connect(self.tv)
        self.no("wrong_code", self.tv.unlock, place, code)
        self.tv.unlock(place, newer)
        self.assertEqual(len(self.tv.backups(place)["backups"]), 1)

    def test_a_full_device_is_no_full_storage(self):
        """Storage never says how much room there is. Older backups must not go for that."""
        self.ready()
        with unittest.mock.patch.object(self.tv.Store, "run", side_effect=self.tv.No("full")), unittest.mock.patch.object(self.tv.FarStore, "unlock"), \
                unittest.mock.patch.object(self.tv, "thin_out") as thin_out, unittest.mock.patch.object(self.tv.shutil, "disk_usage") as usage:
            usage.return_value.free = 50_000_000
            self.no("no_room", self.tv.back_up)
            thin_out.assert_not_called()
            usage.return_value.free = 50_000_000_000
            self.no("full", self.tv.back_up)
            thin_out.assert_called()

    def test_what_is_used_up_today_is_not_full(self):
        for said, wanted in (("download_cap_exceeded", "limit"), ("Transaction cap exceeded", "limit"), ("storage_cap_exceeded", "full"), ("Storage cap exceeded", "full"),
                             ("XMinioStorageFull: Storage backend has reached its minimum free drive threshold", "full"), ("StatusCode: 403, api error RequestTimeTooSkewed", "clock")):
            self.assertEqual(self.tv.why_not(said).answer["error"], wanted, said)
        self.ready()
        with unittest.mock.patch.object(self.tv.Far, "reach", side_effect=self.tv.No("clock")):
            self.assertEqual(self.tv.back_up(True), {"skipped": True}, "the time comes a moment after the network")
        real = self.tv.Far.do

        def do(far, *what, **more):
            if what[0] == "hashsum":
                raise self.tv.No("limit")
            return real(far, *what, **more)
        with unittest.mock.patch.object(self.tv.Far, "do", do):
            for _ in range(2):
                self.no("limit", self.tv.back_up)


if __name__ == "__main__":
    base.side_by_side((ComputerTest, StorageTest), __file__)
