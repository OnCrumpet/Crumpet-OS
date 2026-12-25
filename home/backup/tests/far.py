"""Places on the network, with the real restic and rclone. rclone also plays the server."""
import base64, contextlib, http.client, http.server, json, os, random, socket, subprocess, threading, time, unittest, unittest.mock, urllib.parse

import engine as base

FOLDER = "Crumpet Backup"


class FarTest(base.EngineTest):
    # Only its helpers: its tests run by themselves.
    for name in [n for n in dir(base.EngineTest) if n.startswith("test_")]:
        locals()[name] = None
    del name

    def setUp(self):
        super().setUp()
        # mkosi hands on the proxy of the machine that builds. Python would ask it for the servers here, too.
        os.environ["no_proxy"] = "127.0.0.1"
        self.there = f"{self.place}/server"
        os.mkdir(self.there)
        # Below those that the system gives out by itself, or a test beside this one could get it meanwhile.
        while True:
            self.port = random.randrange(10_000, 30_000)
            with contextlib.suppress(OSError), socket.socket() as free:
                free.bind(("127.0.0.1", self.port))
                break
        # Also one that nobody could reach: it would go on, and whoever reads what the tests say would wait for it.
        self.addCleanup(self.close)
        self.serve()

    def serve(self, password="right"):
        self.server = subprocess.Popen(["rclone", "serve", "webdav", self.there, "--addr", f"127.0.0.1:{self.port}", "--user", "ann", "--pass", password, "--dir-cache-time", "50ms", "--baseurl", "/remote.php/dav/files/ann"],
                                       env={**os.environ, "RCLONE_CONFIG": "/dev/null"}, stderr=subprocess.DEVNULL)
        self.until_it_answers()

    def until_it_answers(self):
        end = time.monotonic() + 20
        while True:
            try:
                return socket.create_connection(("127.0.0.1", self.port), 1).close()
            except OSError:
                self.assertLess(time.monotonic(), end)
                time.sleep(0.02)

    def close(self):
        self.server.kill()
        self.server.wait()

    def device(self, name):
        engine = super().device(name)
        engine.sealed = lambda what, text: (base64.b64encode if what == "encrypt" else base64.b64decode)(text.encode()).decode()
        engine.pressed = False
        # rclone's own server does not know what a Nextcloud can be asked.
        spoken = engine.spoken
        engine.spoken = lambda *what: {**spoken(*what), "RCLONE_CONFIG_PLACE_VENDOR": "other"}
        return engine

    def connect(self, engine, password="right"):
        return engine.connect({"kind": "nextcloud", "name": "Cloud", "base": "https://x", "url": f"http://127.0.0.1:{self.port}/remote.php/dav/files/ann", "user": "ann"}, password, ["x"])["id"]

    def ready(self):
        self.fill(self.tv)
        place = self.connect(self.tv)
        code = self.tv.set_up(place)["code"]
        self.tv.choose(place, '{"without": ["run"], "every": "day"}')
        return place, code

    # ------------------------------------------------------------------------------------------

    def test_everything_comes_back_on_a_new_device(self):
        place, code = self.ready()
        done = self.tv.back_up()
        self.assertEqual(done["unread"], [])
        self.assertEqual(sorted(os.listdir(self.there)), [FOLDER], "nothing is left of the trial")
        new = self.device("new")
        self.assertEqual(self.connect(new), place)
        one, = new.devices(place)["devices"]
        self.assertEqual((one["name"], one["mine"]), ("tv", False))
        self.no("needs_code", new.backups, one["id"])
        self.no("mistyped", new.unlock, one["id"], "1" * 19 + "2")
        before = self.files()
        new.unlock(one["id"], code)
        backup, = new.backups(one["id"])["backups"]
        came = new.fetch(one["id"], backup["id"])
        self.assertEqual(self.text(new, f"{came['folder']}/Pictures/2024/beach.jpg"), "sea")
        self.assertEqual(self.text(new, f"{came['folder']}/Contacts/ann.vcf"), "ann")
        self.assertEqual(self.files(), before, "another device's backups are only read")
        # Nor can they become the ones that it writes to.
        self.no("usage", new.set_up, one["id"])
        self.no("usage", new.choose, one["id"], '{"without": [], "every": "day"}')

    def files(self):
        return {os.path.join(f, n) for f, _, names in os.walk(self.there) for n in names}

    def test_each_device_has_its_own(self):
        place, _ = self.ready()
        self.tv.back_up()
        new = self.device("new")
        self.connect(new)
        self.assertFalse(new.peek(place)["has"])
        before = self.files()
        new.set_up(place)
        new.choose(place, '{"without": ["run"], "every": "day"}')
        self.file(new, "a", "a")
        new.back_up()
        self.assertLess(before, self.files())
        self.assertEqual([(d["name"], d["mine"]) for d in new.devices(place)["devices"]], [("new", True), ("tv", False)])

    def test_nothing_goes_there_unlocked_or_unasked(self):
        place = self.connect(self.tv)
        self.no("usage", self.tv.set_up, place, True)
        self.tv.set_up(place)
        self.assertNotEqual(self.tv.state()["drive"], place)
        self.assertEqual([f for f in self.files() if "/snapshots/" in f], [])
        self.no("needs_code", self.tv.choose, "0" * 16, '{"without": [], "every": "day"}')

    def test_the_password_is_kept_nowhere_in_the_clear(self):
        self.close()
        self.serve("Secret-word-1")
        place = self.connect(self.tv, "Secret-word-1")
        seen, real = [], subprocess.Popen

        def popen(command, *a, **more):
            seen.append(command)
            return real(command, *a, **more)
        with unittest.mock.patch.object(subprocess, "Popen", popen):
            self.tv.set_up(place)
        self.assertTrue([c for c in seen if c[0] == "rclone"] and [c for c in seen if c[0] == "restic"])
        self.assertNotIn("Secret-word-1", str(seen))
        for folder, _, names in os.walk(self.tv.HOME):
            for name in names:
                with open(f"{folder}/{name}", "rb") as f:
                    self.assertNotIn(b"Secret-word-1", f.read(), name)
        self.assertNotIn("sealed", json.dumps(self.tv.status()) + json.dumps(self.tv.main(["places"])))
        self.tv.sealed = unittest.mock.Mock(side_effect=self.tv.No("cannot_keep"))
        self.tv.change(far={})
        self.no("cannot_keep", self.connect, self.tv, "Secret-word-1")
        self.assertEqual(self.tv.state()["far"], {})

    def test_a_place_that_is_away_is_waited_for_and_a_new_password_is_told(self):
        place, _ = self.ready()
        self.close()
        self.assertEqual(self.tv.back_up(True), {"skipped": True})
        self.assertIsNone(self.tv.state()["drives"][place]["trouble"])
        self.no("no_way", self.tv.back_up)
        self.serve("another")
        self.no("login", self.tv.back_up, True)
        self.assertEqual(self.tv.state()["drives"][place]["trouble"]["error"], "login")
        self.close()
        self.serve()
        self.assertTrue(self.tv.back_up(True)["ok"])
        self.assertIsNone(self.tv.state()["drives"][place]["trouble"])

    def test_not_by_itself_where_each_byte_is_paid_for(self):
        place, _ = self.ready()
        for metered, goes in ((1, False), (3, False), (2, True), (4, True), (0, True), (None, True)):
            said = None if metered is None else json.dumps({"type": "u", "data": metered})
            with unittest.mock.patch.object(self.tv, "quiet_run", lambda *_: said):
                self.assertEqual(self.tv.at_hand(place), goes, metered)

    def test_what_did_not_arrive_whole_is_noticed(self):
        """By fetching it again: restic's own check reads only some of it. It does miss what is not there at all."""
        place, _ = self.ready()
        real = self.tv.Store.run

        def run(store, *what, **more):
            if what[0] == "check":
                # Without reading, for what is not there: that it would try again for two minutes.
                return real(store, "check") if spoil is os.unlink else (0, "")
            done = real(store, *what, **more)
            if what[0] == "backup":
                spoil(max((f for f in self.files() if "/data/data/" in f), key=os.path.getsize))
            return done

        def cut(path):
            os.truncate(path, os.path.getsize(path) - 1)

        def change(path):
            with open(path, "r+b") as f:
                first = f.read(1)
                f.seek(0)
                f.write(bytes([first[0] ^ 1]))
        for number, spoil in enumerate((change, cut, os.unlink)):
            self.file(self.tv, "Pictures/new", str(number) * 5000)
            with unittest.mock.patch.object(self.tv.Store, "run", run):
                answer = self.tv.answer_to(["now"])
            self.assertEqual(answer.get("error"), "damaged", spoil)
            self.assertIsNone(self.tv.state()["drives"][place]["last"])

    def test_a_connection_that_is_cut_says_nothing_about_the_files(self):
        self.ready()
        real = self.tv.Store.run

        def run(store, *what, **more):
            done = real(store, *what, **more)
            if what[0] == "backup":
                self.close()
            return done
        with unittest.mock.patch.object(self.tv.Store, "run", run):
            self.no("no_way", self.tv.back_up)
        self.serve()
        self.assertTrue(self.tv.back_up()["ok"])

    def test_one_that_was_cut_off_does_not_stand_in_the_way(self):
        place, _ = self.ready()
        # Not every kind of place has folders with nothing in them.
        data = next(f for f, _, names in os.walk(self.there) if "config" in names)

        def locks():
            return os.path.isdir(f"{data}/locks") and os.listdir(f"{data}/locks")
        with self.tv.opened(place) as path, unittest.mock.patch.object(self.tv.Store, "unlock"):
            store = self.tv.store_on(path, place)
            slow = subprocess.Popen(["restic", "-r", store.repo(store.at), "backup", "--stdin", "--stdin-filename", "x"], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, start_new_session=True,
                                    env={**os.environ, **store.surroundings, "RESTIC_PASSWORD": store.key})
            end = time.monotonic() + 30
            while not locks():
                self.assertLess(time.monotonic(), end)
                time.sleep(0.05)
            slow.kill()
            slow.wait()
            slow.stdin.close()
        self.assertTrue(locks())
        self.assertTrue(self.tv.back_up()["ok"])
        self.assertFalse(locks())

    def test_a_full_place_makes_room_and_keeps_some(self):
        place, _ = self.ready()
        for _ in range(4):
            self.tv.back_up()
        real, fails = self.tv.Store.run, [1]

        def run(store, *what, **more):
            if what[0] == "backup" and fails:
                if fails.pop() == 2:
                    real(store, *what, **{**more, "lines": lambda _: None})
                raise self.tv.No("full")
            return real(store, *what, **more)
        with unittest.mock.patch.object(self.tv.Store, "run", run), unittest.mock.patch.object(self.tv.FarStore, "room", lambda _: (0, 1)):
            self.assertTrue(self.tv.back_up()["ok"])
            # The second attempt fails too, after it sent something: that goes, and what was there stays.
            self.file(self.tv, "Pictures/more", "more")
            fails[:], after, thin_out = [2, 1], [], self.tv.thin_out
            with unittest.mock.patch.object(self.tv, "thin_out", lambda *a: (thin_out(*a), after.append(self.data()))):
                self.no("full", self.tv.back_up)
        self.assertEqual((fails, len(after)), ([], 1))
        self.assertEqual(self.data() ^ after[0], set())
        self.assertGreaterEqual(len(self.tv.backups(place)["backups"]), 3)
        self.assertTrue(self.tv.back_up()["ok"])

    def data(self):
        return {f for f in self.files() if "/data/" in f and "/keys/" not in f and "/locks/" not in f}

    def between(self, answers):
        """Something between the device and the place that gives the answer of ANSWERS(method, path), and
        otherwise hands on. Answers with its port."""
        port = self.port

        class Between(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def handle_one_request(self):
                self.raw_requestline = self.rfile.readline(65537)
                if not self.raw_requestline or not self.parse_request():
                    self.close_connection = True
                    return
                if self.headers.get("Transfer-Encoding") == "chunked":
                    body = b""
                    while size := int(self.rfile.readline(), 16):
                        body += self.rfile.read(size)
                        self.rfile.readline()
                    self.rfile.readline()
                else:
                    body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
                code, said, more = answers(self.command, urllib.parse.unquote(self.path)), b"", {}
                if not code:
                    there = http.client.HTTPConnection("127.0.0.1", port)
                    there.request(self.command, self.path, body, {k: v for k, v in self.headers.items() if k not in ("Transfer-Encoding", "Content-Length", "Connection")})
                    answer = there.getresponse()
                    code, said, more = answer.status, answer.read(), {k: v for k, v in answer.getheaders() if k not in ("Transfer-Encoding", "Content-Length", "Connection")}
                    there.close()
                elif isinstance(code, bytes):
                    code, said = 200, code
                self.send_response(code)
                for name, value in more.items():
                    self.send_header(name, value)
                if code != 204:
                    self.send_header("Content-Length", str(len(said)))
                self.end_headers()
                if self.command != "HEAD":
                    self.wfile.write(said)

            def log_message(self, *_):
                pass
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Between)
        server.daemon_threads = True
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.port = server.server_port

    def test_a_place_that_says_it_is_full(self):
        """restic would go on trying for a quarter of an hour."""
        full = []
        self.between(lambda method, path: 507 if full and method == "PUT" and "/data/data/" in path else None)
        place, _ = self.ready()
        self.tv.back_up()
        before = self.data()
        self.file(self.tv, "Pictures/more", "more")
        full.append(True)
        began = time.monotonic()
        with unittest.mock.patch.object(self.tv.FarStore, "room", lambda _: (0, 1)):
            self.no("full", self.tv.back_up)
        self.assertLess(time.monotonic() - began, 90)
        self.assertLessEqual({f for f in before if "/data/data/" in f}, self.data())
        full.clear()
        self.assertTrue(self.tv.back_up()["ok"])

    def test_a_folder_that_a_place_leaves_out_is_not_damage(self):
        gone = []
        self.between(lambda method, path: 404 if gone and method == "PROPFIND" and path.rstrip("/").endswith("/data/snapshots") else None)
        place, _ = self.ready()
        self.tv.back_up()
        with self.tv.opened(place) as path:
            store = self.tv.store_on(path, place)
            gone.append(True)
            self.no("no_way", store.names)

    def test_a_place_that_gives_back_something_else_is_not_connected(self):
        self.between(lambda method, path: b"0" * 32 if method == "GET" and "/test-" in path else None)
        self.no("damaged", self.connect, self.tv)
        self.assertEqual(self.tv.state()["far"], {})

    def test_waiting_for_a_place_ends(self):
        self.between(lambda method, path: time.sleep(8))
        far = self.tv.Far("1" * 16, {"kind": "nextcloud", "name": "Cloud", "base": "https://x", "url": f"http://127.0.0.1:{self.port}/remote.php/dav/files/ann", "user": "ann"}, "right")
        began = time.monotonic()
        self.no("no_way", lambda: far.do("lsf", far.top, within=1))
        self.assertLess(time.monotonic() - began, 5)

    def test_nothing_is_deleted_by_a_list_without_our_backups_or_keys(self):
        place, _ = self.ready()
        for number in range(2):
            self.file(self.tv, "Pictures/new", str(number) * 5000)
            self.tv.back_up()
        listed, run, dropped = self.tv.FarStore.names, self.tv.Store.run, []
        for lacks in (("snapshots/", "data/"), ("keys/", "data/")):
            lists = [lambda store: {n for n in listed(store) if not n.startswith(lacks)}, listed]  # before and after
            with unittest.mock.patch.object(self.tv.FarStore, "names", lambda store, whole=False: (lists.pop(0) if whole and lists else listed)(store)), \
                    unittest.mock.patch.object(self.tv.Store, "run", lambda store, *what, **more: self.fail_full() if what[0] == "backup" else run(store, *what, **more)), \
                    unittest.mock.patch.object(self.tv.FarStore, "drop", lambda _, names: dropped.append(names)), unittest.mock.patch.object(self.tv.FarStore, "room", lambda _: (0, 1)):
                self.no("full", self.tv.back_up)
            self.assertEqual(dropped, [], lacks)

    def test_a_place_that_goes_away_is_not_a_damaged_backup(self):
        """Nor is a folder shown as whole without the contacts."""
        place, _ = self.ready()
        backup, top = self.tv.back_up()["backup"], self.tv.top

        def gone(store, which, at):
            if at.endswith("/share"):
                self.close()
            return top(store, which, at)
        with unittest.mock.patch.object(self.tv, "top", gone):
            self.no("no_way", self.tv.fetch, place, backup)
        self.assertEqual([n for n in os.listdir(self.tv.HOME) if n.startswith("From")], [])

    def test_what_was_there_is_put_aside(self):
        place, code = self.ready()
        self.tv.back_up()
        self.tv.set_up(place)
        self.tv.set_up(place)
        found = self.tv.devices(place)["devices"]
        self.assertEqual(len(found), 3)
        old = next(d["id"] for d in found if d["id"].endswith("(old 1)"))
        self.tv.unlock(old, code)
        self.assertEqual(len(self.tv.backups(old)["backups"]), 1)

    def test_stopping_to_use_it(self):
        place, _ = self.ready()
        with unittest.mock.patch.object(self.tv, "web") as web:
            self.tv.main(["forget", place])
        self.assertEqual((web.call_args.args[0], web.call_args.kwargs), ("https://x/ocs/v2.php/core/apppassword", {"login": ("ann", "right"), "method": "DELETE"}))
        self.assertEqual((self.tv.state()["far"], self.tv.state()["drive"]), ({}, None))
        self.assertTrue(self.files())

    def test_a_list_that_is_not_complete_deletes_nothing_and_proves_nothing(self):
        place, _ = self.ready()
        self.tv.back_up()
        real, before = self.tv.Far.names, self.data()

        def names(far, folder, *how, **more):
            return None if "-R" in how else real(far, folder, *how, **more)
        self.file(self.tv, "Pictures/more", "more")
        with unittest.mock.patch.object(self.tv.Far, "names", names):
            self.no("no_way", self.tv.back_up)
            run = self.tv.Store.run
            with unittest.mock.patch.object(self.tv.Store, "run", lambda store, *what, **more: self.fail_full() if what[0] == "backup" else run(store, *what, **more)):
                self.no("no_way", self.tv.back_up)
        self.assertLessEqual(before, self.data())
        self.tv.change_drive(place, last=None)
        # One that is not in the list was not made, whatever restic says.
        listed = self.tv.FarStore.names
        with unittest.mock.patch.object(self.tv.FarStore, "names", lambda store, *_: {n for n in listed(store) if not n.startswith("snapshots/")}):
            self.no("damaged", self.tv.back_up)
        self.assertIsNone(self.tv.state()["drives"][place]["last"])

    def fail_full(self):
        raise self.tv.No("full")

    def test_only_a_wrong_answer_is_called_damaged(self):
        """And not a connection that was gone for a moment."""
        place, _ = self.ready()
        with self.tv.opened(place) as path:
            store, real, fails = self.tv.store_on(path, place), self.tv.Far.do, [1]
            names = sorted(store.names())
            self.assertTrue(names)

            def do(far, *what, **more):
                if what[0] in ("hashsum", "cat") and fails:
                    fails.pop()
                    raise self.tv.No("no_way")
                return real(far, *what, **more)
            with unittest.mock.patch.object(self.tv.Far, "do", do), unittest.mock.patch.object(self.tv.time, "sleep"):
                self.assertTrue(all(good for _, good in store.whole(names)))
                fails[:] = [1] * 9
                self.no("no_way", lambda: list(store.whole(names)))
            for spoil, number in ((lambda p: os.truncate(p, os.path.getsize(p) - 1), 0), (os.unlink, 1)):
                spoil(next(f for f in self.files() if f.endswith(names[number])))
            time.sleep(0.2)
            self.assertEqual([n for n, good in store.whole(names) if not good], names[:2])

    def test_whose_backups_is_never_answered_with_none_when_nobody_knows(self):
        place, _ = self.ready()
        real = self.tv.Far.names

        def names(far, folder, *how, **more):
            found = real(far, folder, *how, **more)
            self.close()
            return found
        os.makedirs(f"{self.there}/{FOLDER}/My own things")
        self.assertEqual(len(self.tv.devices(place)["devices"]), 1)
        with unittest.mock.patch.object(self.tv.Far, "names", names):
            self.no("no_way", self.tv.devices, place)

    def test_one_folder_of_somebody_else_hides_no_others(self):
        place, _ = self.ready()
        os.makedirs(f"{self.there}/{FOLDER}/device-{'0' * 16}/data")
        real = self.tv.Far.names

        def names(far, folder, *how, **more):
            if "0" * 16 in folder:
                raise self.tv.No("not_allowed")
            return real(far, folder, *how, **more)
        with unittest.mock.patch.object(self.tv.Far, "names", names):
            answer = self.tv.devices(place)
        self.assertEqual(([d["mine"] for d in answer["devices"]], answer["closed"]), ([True], 1))

    def test_what_never_comes_is_damaged_only_the_second_time(self):
        place, _ = self.ready()
        with self.tv.opened(place) as path, unittest.mock.patch.object(self.tv.Store, "run", lambda *_, **__: (0, "")):
            store = self.tv.store_on(path, place)
            lost = min(store.names())
            real = store.whole
            store.whole = lambda names: ((n, None if n == lost else good) for n, good in real(names))
            self.no("no_way", self.tv.read_back, store, place)
            self.no("damaged", self.tv.read_back, store, place)
            store.whole = real
            self.tv.read_back(store, place)
            self.assertEqual(self.tv.read(self.tv.WHOLE)[place]["late"], [])

    def test_pieces_that_never_come_block_nothing(self):
        """No backup uses them, so they go, and the next backup works."""
        self.ready()
        self.tv.back_up()
        data = next(f for f, _, _ in os.walk(self.there) if f.endswith("/data/data"))
        os.makedirs(f"{data}/ab", exist_ok=True)
        strays = [f"{data}/ab/{'ab' * 30}{number:04}" for number in range(130)]  # more than are fetched at once
        for stray in strays:
            with open(stray, "w") as f:
                f.write("x")
        time.sleep(0.2)
        real = self.tv.Far.do

        def do(far, *what, **more):
            """Whoever asks for it gets an error, and all the others."""
            if what[0] == "hashsum" and b"abab" in more["send"]:
                real(far, *what, **{**more, "send": b"".join(n for n in more["send"].splitlines(True) if b"abab" not in n)})
                raise self.tv.No("failed")
            return real(far, *what, **more)
        self.file(self.tv, "Pictures/more", "more")
        with unittest.mock.patch.object(self.tv.Far, "do", do), unittest.mock.patch.object(self.tv.time, "sleep"):
            self.assertTrue(self.tv.back_up()["ok"])
        self.assertEqual([stray for stray in strays if os.path.exists(stray)], [])

    def test_putting_back_asks_for_no_room(self):
        def put(*_, **__):
            raise self.tv.No("full")
        with unittest.mock.patch.object(self.tv.Far, "put", put):
            self.no("full", self.connect, self.tv)
            self.assertEqual(self.tv.state()["far"], {})
            answer = self.tv.connect({"kind": "nextcloud", "name": "Cloud", "url": f"http://127.0.0.1:{self.port}/remote.php/dav/files/ann", "user": "ann"}, "right", ["x"], True)
        self.assertIn(answer["id"], self.tv.state()["far"])

    # ---- connecting ----------------------------------------------------------------------------

    def test_what_a_nas_can_be_called(self):
        tv, asked = self.tv, []
        for typed, wanted in (("nas", ("nas", 445, "")), ("smb://NAS.local/Backups/x", ("NAS.local", 445, "Backups")), (r"\\nas\My files", ("nas", 445, "My files")),
                              (" 192.168.1.5:4455 ", ("192.168.1.5", 4455, "")), ("[fe80::1]", ("fe80::1", 445, ""))):
            with unittest.mock.patch.object(tv, "Far", lambda _, place, secret: (asked.append(place), unittest.mock.Mock(do=lambda *a, **k: (0, ["A/", "IPC$/"])))[1]), \
                    unittest.mock.patch.object(tv, "connect", lambda place, *_: asked.append(place)):
                answer = tv.connect_nas(json.dumps({"address": typed, "user": r"HOME\ann", "password": "x"}))
            self.assertEqual(answer, None if wanted[2] else {"shares": ["A"]})
            place = asked.pop()
            self.assertEqual((place["host"], place["port"], place["share"], place["user"], place["domain"]), (*wanted, "ann", "HOME"))
        for typed in ("", "a b", "me@nas", "nas:x", "http://nas"):
            self.no("address", tv.connect_nas, json.dumps({"address": typed}))
        for line in ("", "[]", '{"address": 5}', '{"address": "a\\nb"}'):
            self.no("usage", tv.connect_nas, line)

    def test_a_nextcloud_is_asked_safely(self):
        tv, asked = self.tv, []

        def web(url, data=None, **_):
            asked.append(url)
            if url == "https://cloud.example/nextcloud/status.php":
                return url, 200, {"installed": True}
            if url.endswith("/login/v2"):
                return url, 200, {"login": "https://cloud.example/page", "poll": {"token": "T", "endpoint": "https://elsewhere.example/poll"}}
            return url, 404, {}
        with unittest.mock.patch.object(tv, "web", web):
            for typed in ("cloud.example", "https://cloud.example/index.php/apps/files?dir=/", " HTTPS://cloud.example/ "):
                answer = tv.ask_nextcloud(typed)
                self.assertEqual(answer["login"], "https://cloud.example/page")
            self.assertEqual(tv.wait_for_nextcloud(answer["ticket"]), {"waiting": True})
            self.assertFalse([u for u in asked if not u.startswith("https://cloud.example/")])
            asked.clear()
            self.no("not_safe", tv.ask_nextcloud, "http://cloud.example")
            for typed in ("", "a b", "me@cloud.example", "cloud.example:x"):
                self.no("address", tv.ask_nextcloud, typed)
            self.assertEqual(asked, [])
            self.no("no_nextcloud", tv.ask_nextcloud, "other.example")

    def test_a_password_goes_to_no_other_address(self):
        asked = []

        class Answers(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                asked.append((self.path, self.headers.get("Authorization")))
                self.send_response(302 if self.path == "/a" else 200)
                self.send_header("Location", "/b")
                self.end_headers()

            def log_message(self, *_):
                pass
        with http.server.HTTPServer(("127.0.0.1", 0), Answers) as server:
            threading.Thread(target=server.serve_forever, daemon=True).start()
            _, code, _ = self.tv.web(f"http://127.0.0.1:{server.server_port}/a", login=("ann", "right"))
            server.shutdown()
        self.assertEqual((code, asked), (302, [("/a", "Basic YW5uOnJpZ2h0")]))

    def test_a_server_that_never_ends_is_left(self):
        began = time.monotonic()
        self.no("no_way", self.tv.in_time, lambda: time.sleep(5), 0.2)
        self.assertLess(time.monotonic() - began, 3)

    def test_when_it_was_allowed(self):
        tv, asked = self.tv, []

        def web(url, data=None, login=None, method=None):
            asked.append((url, login, method))
            if url.endswith("/poll"):
                return url, 200, {"server": "https://elsewhere.example", "loginName": "ann@home", "appPassword": "right"}
            return url, 200, {"ocs": {"data": {"id": "ann b"}}}
        ticket, made = json.dumps({"base": "https://cloud.example", "token": "T"}), []
        with unittest.mock.patch.object(tv, "web", web), unittest.mock.patch.object(tv, "connect", lambda *what: made.append(what) or {"ok": True}):
            self.assertEqual(tv.wait_for_nextcloud(ticket), {"ok": True})
        (place, secret, _, to_read), = made
        self.assertEqual((place["url"], place["user"], secret, to_read), ("https://cloud.example/remote.php/dav/files/ann%20b", "ann@home", "right", False))
        self.assertTrue(all(url.startswith("https://cloud.example/") for url, _, _ in asked))
        asked.clear()
        with unittest.mock.patch.object(tv, "web", web), unittest.mock.patch.object(tv, "connect", side_effect=tv.No("full")):
            self.no("full", tv.wait_for_nextcloud, ticket)
        self.assertEqual(asked[-1], ("https://cloud.example/ocs/v2.php/core/apppassword", ("ann@home", "right"), "DELETE"))

    def test_how_rclone_is_told(self):
        spoken = self.tv.spoken  # with the one change for its own server, see device()
        said = spoken({"kind": "nextcloud", "url": "https://x", "user": "ann"}, "right")
        self.assertEqual(said["RCLONE_CONFIG_PLACE_HEADERS"], "X-NC-Skip-Trashbin,true", "what goes makes room at once")
        self.assertNotIn("right", said.values())

    def test_a_wait_is_no_answer_of_a_server(self):
        for number in (401, 403, 502, 503):
            line = f'{{"message":"Load(\\u003cdata/d25b2087a5\\u003e, {number}, 1471) returned error, retrying after {number}.48213ms: does not exist"}}'
            self.assertEqual(self.tv.why_not(line).answer["error"], "failed", line)
        for said, wanted in (("retrying after 1.2s: 503 Service Unavailable", "no_way"), ("Load(x, 0, 0) returned error, retrying after 5ms: 403 Forbidden", "not_allowed")):
            self.assertEqual(self.tv.why_not(said).answer["error"], wanted)

    def test_a_network_drive_without_a_password(self):
        tool = f"{self.tv.HOME}/bin/systemd-creds"
        self.file(self.tv, "bin/systemd-creds", "#!/bin/sh\n[ $3 = decrypt ] && exec sed 's/^sealed://'\nprintf sealed:; cat\n")
        os.chmod(tool, 0o755)
        engine = base.EngineTest.device(self, "third")  # with its own way, not the stand-in
        with unittest.mock.patch.dict(os.environ, {"PATH": f"{self.tv.HOME}/bin:{os.environ['PATH']}"}):
            for secret in ("", "  ", "word"):
                self.assertEqual(engine.sealed("decrypt", engine.sealed("encrypt", secret)), secret)

    def test_it_never_goes_on_unencrypted(self):
        for handler in (self.tv.SameSafe(),):
            self.no("not_safe", handler.redirect_request, unittest.mock.Mock(), None, 302, "", {}, "http://cloud.example/")
        self.assertIsNone(self.tv.NoOther().redirect_request(None, None, 302, "", {}, "https://elsewhere.example/"))


if __name__ == "__main__":
    base.side_by_side((FarTest,), __file__)
