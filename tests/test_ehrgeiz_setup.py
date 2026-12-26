"""Clean-room repository checks for OpenEhrgeiz metadata, screenshots, configs, and GUI tools (no game data required)."""
from __future__ import annotations

import csv
import io
import json
import socket
import socketserver
import struct
import sys
import tempfile
import threading
import unittest
import urllib.request
import zipfile
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import build_play  # noqa: E402
import check_online  # noqa: E402
import check_runs  # noqa: E402
import gui  # noqa: E402
import launch  # noqa: E402
import lobby_server  # noqa: E402
import setup_arcade  # noqa: E402

TARGETS = ("boot", "top00", "ez00", "rpg00", "batflg00", "batpnl00")
MODE_TARGETS = ("top00", "ez00", "rpg00", "batflg00", "batpnl00")


class SetupMetadataTest(unittest.TestCase):
    def test_disc_json(self) -> None:
        disc = json.loads((ROOT / "data" / "disc-us.json").read_text(encoding="utf-8"))
        self.assertEqual(disc["serial"], "SLUS-00809")
        self.assertEqual(disc["image"]["tracks"], 1)
        self.assertEqual(disc["boot"]["path"], "/SLUS_008.09")
        self.assertEqual(set(disc["executables"].keys()), set(TARGETS))
        for tag in TARGETS:
            self.assertEqual(len(disc["executables"][tag]["sha256"]), 64)

    def test_tables_configs_and_glue(self) -> None:
        with (ROOT / "data" / "disc-files-us.tsv").open(encoding="utf-8") as handle:
            files = list(csv.DictReader(handle, delimiter="\t"))
        self.assertEqual(len(files), 32)
        for tag in TARGETS:
            cfg = json.loads((ROOT / "config" / f"{tag}.json").read_text(encoding="utf-8"))
            self.assertIsInstance(cfg["roots"], list)
            self.assertIsInstance(cfg["overrides"], dict)
            self.assertGreaterEqual(len(cfg["overrides"]), 20)
            self.assertTrue((ROOT / "data" / f"libraries-{tag}-us.tsv").exists())
            self.assertTrue((ROOT / "data" / f"library-boundary-{tag}-us.tsv").exists())
            glue = ROOT / "src" / tag / "psyq_glue.c"
            self.assertTrue(glue.exists())
            glue_text = glue.read_text(encoding="utf-8")
            for sym in cfg["overrides"].values():
                self.assertIn(sym, glue_text, f"{tag}: override symbol {sym} missing from psyq_glue.c")
        for tag in MODE_TARGETS:
            cfg = json.loads((ROOT / "config" / f"{tag}.json").read_text(encoding="utf-8"))
            self.assertEqual(len(cfg.get("switches", {})), 9)

    def test_ez00_overlays_manifest(self) -> None:
        with (ROOT / "data" / "overlays-ez00-us.tsv").open(encoding="utf-8") as handle:
            rows = list(csv.DictReader(handle, delimiter="\t"))
        self.assertEqual(len(rows), 8)
        names = [r["name"] for r in rows]
        self.assertEqual(names, ["ovl529", "ovl530", "ovl531", "ovl532", "ovl533", "ovl534", "ovl535", "ovl560"])
        cfg = json.loads((ROOT / "config" / "ez00.json").read_text(encoding="utf-8"))
        self.assertEqual(set(cfg.get("overlay_roots", {}).keys()), set(names))
        for r in rows:
            self.assertEqual(r["load_address"], "0x801f9de8")
            self.assertEqual(len(r["sha256"]), 64)

    def test_runs_manifest(self) -> None:
        manifest = json.loads((ROOT / "data" / "runs-us.json").read_text(encoding="utf-8"))
        self.assertEqual(set(manifest["disable_devices"]), {"sio0", "cdrom", "gpu", "mdec", "spu", "dma", "irq", "timers"})
        cases = manifest["cases"]
        self.assertEqual(len(cases), 11)
        self.assertEqual({c["target"] for c in cases}, set(TARGETS))
        for case in cases:
            for script in (case.get("input"), case.get("input2")):
                if script:
                    self.assertTrue((ROOT / script).exists(), f"missing input script {script}")
            exp = case.get("expected")
            self.assertIsInstance(exp, dict, f"case {case['name']} missing recorded expected block")
            self.assertEqual(len(exp["frame_sha256"]), 64)
            for output in ("sound", "card"):
                self.assertEqual(len(exp.get(output + "_sha256", "")), 64 if case.get(output) else 0)

    def test_screenshots_documented(self) -> None:
        shot_dir = ROOT / "docs" / "screenshots"
        readme = (shot_dir / "README.md").read_text(encoding="utf-8")
        for name in (
            "top00-intro-fmv.png", "top00-mode-select.png", "ez00-title-screen.png",
            "ez00-character-select.png", "ez00-arcade-fight.png", "ez00-sephiroth-select.png",
            "ez00-sephiroth-fight.png", "ez00-cloud-fight.png", "ez00-tifa-fight.png",
            "ez00-online-sephiroth-vs-cloud.png", "rpg00-forsaken-dungeon.png",
            "batflg00-battle-beach.png", "batpnl00-battle-panel.png",
        ):
            self.assertTrue((shot_dir / name).exists(), f"missing screenshot {name}")
            self.assertIn(name, readme)

    def test_launch_parse_exec_target(self) -> None:
        self.assertEqual(launch.parse_exec_target("exec: cdrom:\\TOP00.EXE;1 (stack 801ffff0+0)\n"), "top00")
        self.assertEqual(launch.parse_exec_target("exec: cdrom:\\EZ00.EXE;1\n"), "ez00")
        self.assertEqual(launch.parse_exec_target("exec: cdrom:/rpg00.exe\n"), "rpg00")
        self.assertEqual(launch.parse_exec_target("exec: cdrom:\\BATFLG00.EXE;1\n"), "batflg00")
        self.assertEqual(launch.parse_exec_target("exec: cdrom:\\BATPNL00.EXE;1\n"), "batpnl00")
        self.assertIsNone(launch.parse_exec_target("stop: budget used up\n"))

    def test_check_runs_parse_report(self) -> None:
        sample = (
            "stop: budget used up at 800ac3cc (function 800ac3cc)\n"
            "virtual time: 905932881 cycles, 1600 frames\n"
            "CD-ROM: 3712 sectors read, 273 XA audio sectors played (direct disc)\n"
            "MDEC: 21300 macroblocks decoded, 430921 words in, 4089600 words out\n"
            "SPU: 1179584 samples mixed, 16 voices keyed on\n"
        )
        got = check_runs.parse_report(sample)
        self.assertEqual(got["stop"], "budget used up")
        self.assertEqual(got["cycles"], 905932881)
        self.assertEqual(got["sectors_read"], 3712)
        self.assertEqual(got["xa_played"], 273)
        self.assertEqual(got["macroblocks"], 21300)
        self.assertEqual(got["samples_mixed"], 1179584)
        self.assertEqual(got["voices_keyed"], 16)

    def test_gui_local_controllers_and_netplay(self) -> None:
        cfg = gui.default_config()
        def command():
            return gui.build_play_commands(cfg, Path("test.bin"), Path("exes"), run=True)[-1]

        self.assertNotIn("--p2", command())
        self.assertIn("Right Ctrl", gui.WEB_HTML)
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(gui, "CONFIG_FILE", Path(tmp) / "config.json"):
            gui.save_config({"online_mode": "offline"})
            self.assertEqual(gui.load_config()["online_mode"], "offline")
            for mode in ("local_2p", "local_pad2"):
                cfg["online_mode"] = mode
                gui.save_config(cfg)
                self.assertEqual(gui.load_config()["online_mode"], mode)
                self.assertIn(f'value="{mode}"', gui.WEB_HTML)
                cmd = command()
                self.assertIn("--p2", cmd)
                if mode == "local_pad2":
                    self.assertEqual(cmd[cmd.index("--gamepad-port") + 1], "2")
                else:
                    self.assertNotIn("--gamepad-port", cmd)
                self.assertFalse(gui.build_online_flags(cfg))
                self.assertIn("launch.py", cmd[2])
                for cfg["mode"] in ("ez00", "rpg00", "chain"):
                    self.assertIn("--p2", command())
        for mode, flag in (("host_direct", "--host"), ("join_direct", "--join"),
                           ("host_relay", "--relay"), ("join_relay", "--relay")):
            cfg["online_mode"] = mode
            cmd = command()
            self.assertIn(flag, cmd)
            self.assertNotIn("--p2", cmd)
            self.assertNotIn("--gamepad-port", cmd)

    def test_build_play_forwards_controller_settings(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "data").mkdir()
            (root / "data" / "disc-us.json").write_bytes((ROOT / "data" / "disc-us.json").read_bytes())
            (root / "runtime").mkdir()
            (root / "runtime" / "test.h").touch()
            exe = root / "test.exe"
            exe.touch()
            run = mock.Mock(return_value=0)
            with (mock.patch.object(build_play, "ROOT", root),
                  mock.patch.object(build_play.headless, "toolkit", return_value=root),
                  mock.patch.object(build_play.headless, "overlays", return_value=[]),
                  mock.patch.object(build_play.headless, "compile_one", return_value=None),
                  mock.patch.object(build_play.headless, "runner_tools", return_value=mock.Mock(run_guest=run)),
                  mock.patch.object(build_play, "find_sdl", return_value=([], [], None)),
                  mock.patch.object(build_play.subprocess, "run"),
                  mock.patch.object(build_play.sys, "stdout", new=io.StringIO())):
                def command(*flags):
                    args = ["--run", "--force", "--exe", str(exe), "--cc", "cc", "--jobs", "1", *flags]
                    self.assertEqual(build_play.main(args), 0)
                    return run.call_args.args[0]

                solo = command()
                self.assertIn("--stick-dpad", solo)
                self.assertEqual(solo[solo.index("--kb-layout") + 1], "classic")
                self.assertNotIn("--p2", solo)
                pair = command("--p2", "--gamepad-port", "2", "--kb-layout", "wasd")
                self.assertIn("--p2", pair)
                self.assertEqual(pair[pair.index("--gamepad-port") + 1], "2")
                self.assertEqual(pair[pair.index("--kb-layout") + 1], "wasd")
                online = command("--join", "localhost", "--p2")
                self.assertNotIn("--p2", online)
                self.assertIn("--stick-dpad", online)
                scripts = command("--input", "one.txt", "--input2", "two.txt", "--no-stick-dpad")
                self.assertNotIn("--stick-dpad", scripts)
                self.assertEqual(scripts[scripts.index("--input2") + 1], "two.txt")
                self.assertEqual(scripts[scripts.index("--input") + 1], "one.txt")

    def test_chain_forwards_controller_settings(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "data").mkdir()
            (root / "data" / "disc-us.json").write_bytes((ROOT / "data" / "disc-us.json").read_bytes())
            (root / "build").mkdir()
            for target, exe in (("boot", "SLUS_008.09"), ("top00", "TOP00.EXE")):
                (root / exe).touch()
                for mode in ("headless", "play"):
                    (root / "build" / f"ehrgeiz-{mode}-{target}").touch()

            def runner(cmd, **kwargs):
                if "--vram-in" in cmd:
                    return mock.Mock(returncode=6, stdout="", stderr="")
                Path(cmd[cmd.index("--vram-out") + 1]).write_bytes(bytes(1024 * 512 * 2))
                return mock.Mock(returncode=7, stdout="exec: cdrom:\\TOP00.EXE;1 (stack 801ffff0+0)\n", stderr="")

            with (mock.patch.object(launch, "ROOT", root),
                  mock.patch.object(launch.platform, "system", return_value="Linux"),
                  mock.patch.object(launch.subprocess, "run", side_effect=runner) as run,
                  mock.patch.object(launch.sys, "stdout", new=io.StringIO())):
                def commands(*flags):
                    run.reset_mock()
                    self.assertEqual(launch.main(["--exes", tmp, "--disc", "test.bin", *flags]), 0)
                    self.assertEqual(run.call_count, 2)
                    return [call.args[0] for call in run.call_args_list]

                for cmd in commands("--play", "--p2", "--gamepad-port", "2", "--kb-layout", "wasd"):
                    self.assertIn("--p2", cmd)
                    self.assertIn("--stick-dpad", cmd)
                    self.assertEqual(cmd[cmd.index("--gamepad-port") + 1], "2")
                    self.assertEqual(cmd[cmd.index("--kb-layout") + 1], "wasd")
                for cmd in commands("--play", "--join", "localhost", "--p2"):
                    self.assertNotIn("--p2", cmd)
                    self.assertIn("--stick-dpad", cmd)
                    self.assertEqual(cmd[cmd.index("--kb-layout") + 1], "classic")
                first, second = commands("--input2", "top00=two.txt")
                self.assertNotIn("--input2", first)
                self.assertEqual(second[second.index("--input2") + 1], "two.txt")
                for cmd in (first, second):
                    self.assertNotIn("--stick-dpad", cmd)
                    self.assertNotIn("--kb-layout", cmd)
                    self.assertNotIn("--gamepad-port", cmd)

    def test_gui_disc_resolution_isolated_backups(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dest = root / "disc"
            archive = root / "game.zip"
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr("first.cue", 'FILE "disc.bin" BINARY\n')
                zf.writestr("disc.bin", b"first")
            first = gui.safe_unpack_zip(archive, dest, lambda _: None)
            self.assertEqual(first.name, "first.cue")
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr("disc.bin", b"second")
            second = gui.safe_unpack_zip(archive, dest, lambda _: None)
            self.assertEqual(second.read_bytes(), b"second")
            self.assertEqual(first.with_name("disc.bin").read_bytes(), b"first")
            self.assertEqual(gui.safe_unpack_zip(archive, dest, lambda _: None), second)
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr("notes.txt", b"no disc")
            with self.assertRaisesRegex(ValueError, "No .cue"):
                gui.safe_unpack_zip(archive, dest, lambda _: None)
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr("disc.CUE", 'FILE "disc.bin" BINARY\n')
            cue = gui.safe_unpack_zip(archive, dest, lambda _: None)
            self.assertFalse(cue.with_name("disc.bin").exists())

    def test_gui_rejects_same_length_corrupt_overlays(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            overlays = work / "overlays-ez00"
            overlays.mkdir()
            with (ROOT / "data" / "overlays-ez00-us.tsv").open(encoding="utf-8") as handle:
                for row in csv.DictReader(handle, delimiter="\t"):
                    (overlays / f"{row['name']}.bin").write_bytes(bytes(int(row["bytes"])))
            with mock.patch.object(gui.headless, "find_cc", return_value=None), \
                    mock.patch.object(gui, "detect_sdl3", return_value=(False, "offline")):
                self.assertFalse(gui.inspect_status({"work_dir": tmp})["overlays_ok"])

    def test_gui_reports_toolkit_and_startup_failures(self) -> None:
        tasks = gui.TaskManager()
        with tempfile.TemporaryDirectory() as tmp:
            disc = Path(tmp) / "disc.bin"
            disc.touch()
            cfg = dict(gui.default_config(), work_dir=tmp, disc_path=str(disc))
            with mock.patch.object(gui.headless, "toolkit", side_effect=SystemExit("toolkit missing")):
                tasks._worker("extract", cfg)
            state = tasks.snapshot()
            self.assertEqual(state["last_rc"], 1)
            self.assertIn("toolkit missing", "\n".join(state["lines"]))
            with mock.patch.object(gui, "save_config", side_effect=PermissionError("read-only")):
                ok, message = tasks.start("extract", cfg)
            self.assertFalse(ok)
            self.assertIn("read-only", message)
            self.assertFalse(tasks.snapshot()["running"])

    def test_gui_cancel_during_extract_skips_launch(self) -> None:
        tasks = gui.TaskManager()
        with tempfile.TemporaryDirectory() as tmp:
            disc = Path(tmp) / "disc.bin"
            disc.touch()
            cfg = dict(gui.default_config(), work_dir=tmp, disc_path=str(disc))

            def cancel_extract(*args):
                tasks.cancel()
                return disc, disc, Path(tmp)

            with mock.patch.object(gui, "extract_assets", side_effect=cancel_extract), \
                    mock.patch.object(tasks, "_run_subprocess") as run, \
                    mock.patch.object(tasks, "_start_announcer") as announce:
                tasks._worker("play", cfg)
            run.assert_not_called()
            announce.assert_not_called()
            self.assertEqual(tasks.snapshot()["last_rc"], 130)

    def test_gui_log_cursor_survives_history_limit(self) -> None:
        tasks = gui.TaskManager()
        for i in range(2500):
            tasks.log(str(i))
        cursor = tasks.snapshot()["total"]
        tasks.log("final status")
        self.assertEqual(tasks.snapshot(cursor)["lines"], ["final status"])

    def test_launch_requires_fresh_vram_and_forwards_exec_stack(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "data").mkdir()
            (root / "build").mkdir()
            (root / "data" / "disc-us.json").write_bytes((ROOT / "data" / "disc-us.json").read_bytes())
            for target, exe in (("boot", "SLUS_008.09"), ("top00", "TOP00.EXE"), ("ez00", "EZ00.EXE")):
                (root / "build" / f"ehrgeiz-headless-{target}").touch()
                (root / exe).touch()

            def runner(cmd, **kwargs):
                output = Path(cmd[cmd.index("--vram-out") + 1])
                if "--vram-in" not in cmd:
                    self.assertEqual(cmd[cmd.index("--stack") + 1], "0x801fff00")
                    output.write_bytes(bytes(1024 * 512 * 2))
                    return mock.Mock(returncode=7, stdout="exec: cdrom:\\TOP00.EXE;1 (stack 801fffd0+20)\n", stderr="")
                self.assertEqual(cmd[cmd.index("--stack") + 1], "0x801ffff0")
                self.assertTrue(Path(cmd[cmd.index("--vram-in") + 1]).is_file())
                # This hop failed to write the new VRAM snapshot.
                return mock.Mock(returncode=7, stdout="exec: cdrom:\\EZ00.EXE;1 (stack 801fffd0+20)\n", stderr="")

            with mock.patch.object(launch, "ROOT", root), mock.patch.object(launch.platform, "system", return_value="Linux"), \
                    mock.patch.object(launch.subprocess, "run", side_effect=runner) as run, \
                    mock.patch.object(launch.sys, "stdout", new=io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "VRAM"):
                    launch.main(["--exes", tmp, "--disc", str(root / "disc.bin")])
                self.assertEqual(run.call_count, 2)

    def test_launch_starts_the_fighter_from_the_title_settings(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "data").mkdir()
            (root / "build").mkdir()
            (root / "data" / "disc-us.json").write_bytes((ROOT / "data" / "disc-us.json").read_bytes())
            for target, exe in (("top00", "TOP00.EXE"), ("ez00", "EZ00.EXE")):
                (root / exe).touch()
                for mode in ("headless", "play"):
                    (root / "build" / f"ehrgeiz-{mode}-{target}").touch()
            settings = bytes(range(256)) * 4096
            seen = []

            def runner(cmd, env=None, **kwargs):
                program = Path(cmd[1]).name
                seen.append(program)
                if program == "TOP00.EXE":
                    self.assertEqual(cmd[cmd.index("--frames") + 1], str(launch.TITLE_FRAMES))
                    self.assertEqual("play" in Path(cmd[0]).name, env is not None)
                    self.assertEqual(env["SDL_VIDEO_DRIVER"] if env else "dummy", "dummy")
                    self.assertNotIn("--join", cmd)
                    Path(cmd[cmd.index("--vram-out") + 1]).write_bytes(settings)
                    return mock.Mock(returncode=code, stdout="", stderr="title failed")
                self.assertEqual(Path(cmd[cmd.index("--vram-in") + 1]).read_bytes(), settings)
                self.assertEqual(cmd[cmd.index("--join") + 1], "localhost")
                Path(cmd[cmd.index("--vram-out") + 1]).write_bytes(settings)
                return mock.Mock(returncode=7, stdout="exec: cdrom:\\TOP00.EXE;1 (stack 801ffff0+0)\n", stderr=None)

            with (mock.patch.object(launch, "ROOT", root),
                  mock.patch.object(launch.platform, "system", return_value="Linux"),
                  mock.patch.object(launch.subprocess, "run", side_effect=runner),
                  mock.patch.object(launch.sys, "stdout", new=io.StringIO())):
                args = ["--exes", tmp, "--disc", "test.bin", "--start", "ez00", "--no-chain", "--join", "localhost"]
                code = 6
                for flags in ([], ["--play"]):
                    seen.clear()
                    self.assertEqual(launch.main(args + flags), 0)
                    self.assertEqual(seen, ["TOP00.EXE", "EZ00.EXE"])
                for settings, code in ((settings[:-1], 6), (settings, 70)):
                    with self.assertRaisesRegex(SystemExit, "settings"):
                        launch.main(args)
                (root / "build" / "ehrgeiz-headless-top00").unlink()
                with self.assertRaisesRegex(SystemExit, "top00"):
                    launch.main(args)

    def test_gui_work_dir_guard_commands_and_web_api(self) -> None:
        with self.assertRaises(ValueError):
            gui.validate_work_dir(ROOT / "extracted")
        with tempfile.TemporaryDirectory() as tmp:
            t = Path(tmp)
            self.assertEqual(gui.validate_work_dir(t), t.resolve())
            bad_zip = t / "bad.zip"
            with zipfile.ZipFile(bad_zip, "w") as zf:
                zf.writestr("../escape.bin", b"nope")
            with self.assertRaises(ValueError):
                gui.safe_unpack_zip(bad_zip, t / "out", lambda _: None)
        cfg = gui.default_config()
        cmds_chain = gui.build_play_commands(cfg, Path("/tmp/ehrgeiz.bin"), Path("/tmp/exes"), run=True)
        self.assertEqual(len(cmds_chain), 7)  # 6 targets + launch.py
        self.assertIn("launch.py", cmds_chain[-1][2])
        cfg["mode"] = "rpg00"
        cmds_single = gui.build_play_commands(cfg, Path("/tmp/ehrgeiz.bin"), Path("/tmp/exes"), run=True)
        self.assertEqual(len(cmds_single), 1)
        self.assertIn("--run", cmds_single[0])
        # The fighter needs the title program's settings, so the launcher starts it.
        cfg["mode"] = "ez00"
        top00, ez00, play = gui.build_play_commands(cfg, Path("/tmp/ehrgeiz.bin"), Path("/tmp/exes"), run=True)
        for cmd, target in ((top00, "top00"), (ez00, "ez00")):
            self.assertEqual(cmd[cmd.index("--target") + 1], target)
            self.assertNotIn("--run", cmd)
        self.assertIn("launch.py", play[2])
        self.assertEqual(play[play.index("--start") + 1], "ez00")
        self.assertIn("--no-chain", play)
        self.assertEqual(gui.build_play_commands(cfg, Path("/tmp/ehrgeiz.bin"), Path("/tmp/exes"), run=False), [top00, ez00])
        tasks = gui.TaskManager()
        httpd = socketserver.ThreadingTCPServer(("127.0.0.1", 0), gui.make_web_handler(tasks))
        port = httpd.server_address[1]
        th = threading.Thread(target=httpd.serve_forever, daemon=True)
        th.start()
        try:
            html = urllib.request.urlopen(f"http://127.0.0.1:{port}/").read().decode("utf-8")
            self.assertIn("OpenEhrgeiz", html)
            browse = json.loads(urllib.request.urlopen(f"http://127.0.0.1:{port}/api/browse?mode=dir").read())
            self.assertIn("cwd", browse)
            logs = json.loads(urllib.request.urlopen(f"http://127.0.0.1:{port}/api/logs?since=0").read())
            self.assertFalse(logs["running"])
        finally:
            httpd.shutdown()
            httpd.server_close()

    def test_online_flags_lobby_server_and_relay(self) -> None:
        self.assertTrue((ROOT / "runs" / "online-p1.txt").exists())
        self.assertTrue((ROOT / "runs" / "online-p2.txt").exists())
        cfg = gui.default_config()
        cfg["mode"] = "chain"
        cfg["online_mode"] = "host_relay"
        cfg["relay_server"] = "127.0.0.1:7847"
        cfg["room_code"] = 1999
        cfg["input_delay"] = 3
        # Online mode should auto-select ez00 (3D Fighter / 2P VS) when mode was Cold Boot Chain.
        *builds, play = gui.build_play_commands(cfg, Path("/tmp/ehrgeiz.bin"), Path("/tmp/exes"), run=True)
        self.assertEqual(len(builds), 2)
        self.assertFalse(any("--relay-host" in cmd for cmd in builds))
        self.assertEqual(play[play.index("--start") + 1], "ez00")
        self.assertIn("--relay-host", play)
        self.assertIn("--room", play)

        srv = lobby_server.LobbyRelayServer("127.0.0.1", 0)
        stop = threading.Event()
        th = threading.Thread(target=lambda: [srv.poll_once(0.02) for _ in iter(lambda: stop.is_set(), True)], daemon=True)
        th.start()
        try:
            addr = ("127.0.0.1", srv.port)
            h_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            g_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            h_sock.settimeout(1.0)
            g_sock.settimeout(1.0)
            try:
                h_sock.sendto(lobby_server.pack_announce(1999, "Sephiroth Ring", 7845, 1, 3, 1, 0, "SLUS-00809"), addr)
                h_sock.sendto(lobby_server.pack_announce(2000, "Other Game", 7845, 1, 3, 1, 0, "SLUS-00562"), addr)
                rooms = lobby_server.query_lobby_server(f"127.0.0.1:{srv.port}", game_id="SLUS-00809")
                self.assertEqual(len(rooms), 1)
                self.assertEqual(rooms[0]["room_name"], "Sephiroth Ring")
                self.assertTrue(rooms[0]["relay_mode"])
                h_sock.sendto(struct.pack("<4sIB3x", b"PXRL", 1999, 0), addr)
                g_sock.sendto(struct.pack("<4sIB3x", b"PXRL", 1999, 1), addr)
                h_sock.sendto(b"PXNPehrgeiz", addr)
                got, _ = g_sock.recvfrom(64)
                self.assertEqual(got, b"PXNPehrgeiz")
                h_sock.sendto(lobby_server.pack_remove(1999), addr)
                rooms_after = lobby_server.query_lobby_server(f"127.0.0.1:{srv.port}", game_id="SLUS-00809")
                self.assertEqual(rooms_after, [])
            finally:
                h_sock.close()
                g_sock.close()
        finally:
            stop.set()
            th.join(timeout=2)
            srv.close()

        parsed = check_online.parse_net_report(
            "netplay: slot P1 (host, relay room 1999), delay 4 frames, rtt 74 ms, frames 1560, stalls 0, checks 52, desync none\n"
        )
        self.assertEqual(parsed["frames"], 1560)
        self.assertEqual(parsed["checks"], 52)
        self.assertEqual(parsed["desync"], "none")

    def test_arcade_eg2_manifest_and_setup_orchestrator(self) -> None:
        eg2 = json.loads((ROOT / "data" / "arcade-eg2.json").read_text(encoding="utf-8"))
        self.assertEqual(len(eg2["sets"]["ehrgeiz"]["roms"]), 12)
        self.assertEqual(len(eg2["sets"]["ehrgeizua"]["roms"]), 2)
        self.assertEqual(len(eg2["shared_fighters"]), 12)
        self.assertEqual(len(eg2["psx_exclusive_fighters_preserved"]), 12)
        self.assertEqual(eg2["shared_stages"]["total_splicable_packs"], 11)
        self.assertEqual(eg2["psx_us_reference"]["allbin_lba"], 1212)
        self.assertEqual(eg2["psx_us_reference"]["ez00_toc_ram_addr"], "0x800e5b98")

        with self.assertRaises(SystemExit):
            setup_arcade.validate_external_out(ROOT / "arcade-out")
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "arcade"
            disc = Path(tmp) / "ehrgeiz.bin"
            arc = Path(tmp) / "ehrgeiz.zip"
            clone = Path(tmp) / "ehrgeizua.zip"
            stages = setup_arcade.build_stage_commands(
                disc_bin=disc,
                out_dir=out,
                arcade_zip=arc,
                clone_zip=clone,
                bgm_mode="arcade-only",
                fighter_variant="best",
            )
            self.assertEqual([name for name, _, _ in stages], ["texpack", "audio-pack", "allbin"])
            self.assertIn("--clone-zip", stages[0][1])
            self.assertIn("arcade-only", stages[1][1])
            self.assertIn("best", stages[2][1])

            # PSX-only texpack works without --arcade-zip when audio & allbin are skipped.
            psx_only = setup_arcade.build_stage_commands(
                disc_bin=disc, out_dir=out, arcade_zip=None, skip_audio=True, skip_allbin=True
            )
            self.assertEqual([name for name, _, _ in psx_only], ["texpack"])
            self.assertNotIn("--arcade-zip", psx_only[0][1])

            with self.assertRaises(ValueError):
                setup_arcade.build_stage_commands(disc_bin=disc, out_dir=out, arcade_zip=None)

    def test_arcade_flags_in_launch_build_play_and_gui(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "data").mkdir()
            (root / "build").mkdir()
            (root / "data" / "disc-us.json").write_bytes((ROOT / "data" / "disc-us.json").read_bytes())
            for target, exe in (("boot", "SLUS_008.09"), ("top00", "TOP00.EXE")):
                (root / exe).touch()
                for mode in ("headless", "play"):
                    (root / "build" / f"ehrgeiz-{mode}-{target}").touch()

            def runner_2mb(cmd, **kwargs):
                if "--vram-in" in cmd:
                    return mock.Mock(returncode=6, stdout="", stderr="")
                # 2 MB VRAM snapshot accepted when --vram-2mb is enabled.
                Path(cmd[cmd.index("--vram-out") + 1]).write_bytes(bytes(1024 * 1024 * 2))
                return mock.Mock(returncode=7, stdout="exec: cdrom:\\TOP00.EXE;1 (stack 801ffff0+0)\n", stderr="")

            with (mock.patch.object(launch, "ROOT", root),
                  mock.patch.object(launch.platform, "system", return_value="Linux"),
                  mock.patch.object(launch.subprocess, "run", side_effect=runner_2mb) as run,
                  mock.patch.object(launch.sys, "stdout", new=io.StringIO())):
                rc = launch.main([
                    "--play", "--exes", tmp, "--disc", "test.bin",
                    "--texture-pack", "/tmp/tp", "--dump-textures", "/tmp/dt",
                    "--audio-pack", "/tmp/ap", "--dump-audio", "/tmp/da",
                    "--vram-2mb", "--ram-4mb", "--res-scale", "4",
                    "--aspect", "16:9-wide", "--widescreen",
                    "--option", "arcade_assets=/tmp/ab",
                ])
                self.assertEqual(rc, 0)
                self.assertEqual(run.call_count, 2)
                for call in run.call_args_list:
                    cmd = call.args[0]
                    for flag in ("--texture-pack", "--dump-textures", "--audio-pack", "--dump-audio",
                                 "--vram-2mb", "--ram-4mb", "--res-scale", "--aspect", "--widescreen", "--option"):
                        self.assertIn(flag, cmd)

                # --option arcade_assets=DIR auto-enables 2 MB VRAM in EZ00, so launch.py must accept
                # a 2 MB vram_out snapshot even when --vram-2mb is omitted, while rejecting 2 MB when neither is set.
                run.reset_mock()
                rc_opt_only = launch.main([
                    "--exes", tmp, "--disc", "test.bin",
                    "--option", "arcade_assets=/tmp/ab",
                ])
                self.assertEqual(rc_opt_only, 0)
                self.assertEqual(run.call_count, 2)
                with self.assertRaisesRegex(SystemExit, "VRAM"):
                    launch.main(["--exes", tmp, "--disc", "test.bin"])

            # GUI Arcade Enhancements defaults (stock PSX) vs opt-in offline vs online.
            cfg = gui.default_config()
            self.assertEqual(gui.build_arcade_flags(cfg, root, online=False), [])
            self.assertIn("build_arcade_packs", gui.WEB_HTML)
            self.assertIn("arcade_hd_textures", gui.WEB_HTML)
            self.assertIn("arcade_c352_audio", gui.WEB_HTML)
            self.assertIn("arcade_geometry_2mb", gui.WEB_HTML)

            cfg["work_dir"] = tmp
            cfg["arcade_hd_textures"] = True
            cfg["arcade_c352_audio"] = True
            cfg["arcade_geometry_2mb"] = True
            offline_flags = gui.build_arcade_flags(cfg, root, online=False)
            self.assertIn("--texture-pack", offline_flags)
            self.assertIn("--audio-pack", offline_flags)
            self.assertIn("--vram-2mb", offline_flags)
            self.assertIn("--ram-4mb", offline_flags)
            self.assertIn("--option", offline_flags)

            online_flags = gui.build_arcade_flags(cfg, root, online=True)
            self.assertIn("--texture-pack", online_flags)
            self.assertIn("--audio-pack", online_flags)
            self.assertNotIn("--vram-2mb", online_flags)
            self.assertNotIn("--option", online_flags)

            # Status badge detects built arcade packs under <work_dir>/arcade/.
            (root / "arcade" / "texpack").mkdir(parents=True)
            (root / "arcade" / "texpack" / "texpack-manifest.json").write_text("{}", encoding="utf-8")
            (root / "arcade" / "audio-pack").mkdir(parents=True)
            (root / "arcade" / "audio-pack" / "audio-pack-manifest.json").write_text("{}", encoding="utf-8")
            (root / "arcade" / "allbin").mkdir(parents=True)
            (root / "arcade" / "allbin" / "arcade-allbin.bin").write_bytes(b"")
            (root / "arcade" / "allbin" / "arcade-allbin.toc").write_bytes(b"EZAT")
            with mock.patch.object(gui.headless, "find_cc", return_value=None), \
                    mock.patch.object(gui, "detect_sdl3", return_value=(False, "offline")):
                st = gui.inspect_status(cfg)
            self.assertTrue(st["arcade_ok"])
            self.assertTrue(st["arcade_texpack_ok"])
            self.assertTrue(st["arcade_audio_ok"])
            self.assertTrue(st["arcade_allbin_ok"])
            self.assertFalse(st["arcade_target_ok"])

    def test_gui_native_arcade_mode_build_launch_status_and_web_api(self) -> None:
        # Stock defaults must remain unchanged (PSX Cold Boot Chain, auto renderer, 1x, 4:3).
        cfg = gui.default_config()
        self.assertEqual(cfg["mode"], "chain")
        self.assertEqual(cfg["renderer"], "auto")
        self.assertEqual(cfg["res_scale"], 1)
        self.assertEqual(cfg["aspect"], "4:3")
        self.assertFalse(cfg["widescreen"])
        self.assertIn('value="arcade"', gui.WEB_HTML)
        self.assertIn("build_arcade_target", gui.WEB_HTML)

        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp) / "work"
            work.mkdir()
            rom_zip = Path(tmp) / "ehrgeiz.zip"
            clone_zip = Path(tmp) / "ehrgeizua.zip"
            rom_zip.write_bytes(b"PK")
            clone_zip.write_bytes(b"PK")

            cfg["work_dir"] = str(work)
            cfg["disc_path"] = ""  # Pure Native Arcade requires zero PSX disc image.
            cfg["mode"] = "arcade"

            # Missing arcade_zip raises cleanly when a build is needed.
            with self.assertRaisesRegex(ValueError, "ehrgeiz.zip"):
                gui.build_arcade_target_command(cfg, work)

            cfg["arcade_zip"] = str(rom_zip)
            cfg["arcade_clone_zip"] = str(clone_zip)
            cfg["sdl_dir"] = str(Path(tmp) / "sdl3")
            cfg["renderer"] = "gpu"
            cfg["res_scale"] = 4
            cfg["aspect"] = "16:9-wide"
            cfg["widescreen"] = True
            cfg["kb_layout"] = "wasd"
            cfg["stick_dpad"] = True
            cfg["mute"] = True
            cfg["online_mode"] = "local_pad2"

            # Before build: inspect_status reports arcade_target_ok=False; play auto-prepends build_arcade_target.py.
            with mock.patch.object(gui.headless, "find_cc", return_value=None), \
                    mock.patch.object(gui, "detect_sdl3", return_value=(False, "offline")), \
                    mock.patch.object(gui.platform, "system", return_value="Linux"):
                st_before = gui.inspect_status(cfg)
                self.assertFalse(st_before["arcade_target_ok"])
                self.assertIn("ehrgeiz.zip", st_before["arcade_target_detail"])

                cmds_auto = gui.build_play_commands(cfg, run=True)
                self.assertEqual(len(cmds_auto), 2)
                bcmd, lcmd = cmds_auto
                self.assertTrue(bcmd[2].endswith("build_arcade_target.py"))
                self.assertEqual(bcmd[bcmd.index("--arcade-zip") + 1], str(rom_zip.resolve()))
                self.assertEqual(bcmd[bcmd.index("--clone-zip") + 1], str(clone_zip.resolve()))
                self.assertEqual(bcmd[bcmd.index("--work-dir") + 1], str((work / "arcade-target").resolve()))
                self.assertEqual(bcmd[bcmd.index("--target") + 1], "play")
                self.assertEqual(bcmd[bcmd.index("--sdl") + 1], cfg["sdl_dir"])

                self.assertEqual(lcmd[0], str((work / "arcade-target" / "build" / "ehrgeiz-arcade-play").resolve()))
                self.assertEqual(lcmd[1], str((work / "arcade-target" / "arcade_main.exe").resolve()))
                self.assertEqual(lcmd[lcmd.index("--target") + 1], "system12")
                self.assertEqual(lcmd[lcmd.index("--renderer") + 1], "gpu")
                self.assertEqual(lcmd[lcmd.index("--res-scale") + 1], "4")
                self.assertEqual(lcmd[lcmd.index("--aspect") + 1], "16:9-wide")
                self.assertIn("--widescreen", lcmd)
                self.assertIn("--mute", lcmd)
                self.assertIn("--p2", lcmd)
                self.assertEqual(lcmd[lcmd.index("--gamepad-port") + 1], "2")
                self.assertEqual(lcmd[lcmd.index("--kb-layout") + 1], "wasd")
                self.assertIn("--stick-dpad", lcmd)
                self.assertNotIn("--disc", lcmd)
                self.assertNotIn("--option", lcmd)

                # Once built: status turns OK and launch skips auto-build.
                target_dir, binary_path, exe_path = gui.arcade_target_paths(work)
                binary_path.parent.mkdir(parents=True, exist_ok=True)
                binary_path.write_bytes(b"player")
                exe_path.write_bytes(b"exe")
                self.assertFalse(gui.inspect_status(cfg)["arcade_target_ok"])
                (target_dir / "roms").mkdir()
                for rom in gui.arcade_cache.ROM_FILES:
                    (target_dir / rom).write_bytes(b"test")
                gui.arcade_cache.seal(target_dir, "EG3", "source-1")
                self.assertFalse(gui.inspect_status(cfg)["arcade_target_ok"])
                gui.arcade_cache.seal(target_dir, "EG3", gui.arcade_cache.SOURCE_VERSION)
                self.assertFalse(gui.inspect_status(dict(cfg, arcade_clone_zip=""))["arcade_target_ok"])
                st_after = gui.inspect_status(cfg)
                self.assertTrue(st_after["arcade_target_ok"])
                self.assertIn("ehrgeiz-arcade-play", st_after["arcade_target_detail"])

                cmds_ready = gui.build_play_commands(cfg, run=True)
                self.assertEqual(len(cmds_ready), 1)
                self.assertEqual(cmds_ready[0][0], str(binary_path))

                # Online modes (--host, --join, --relay) stay in Native Arcade mode (never rewritten to ez00)
                # and drop local P2 flags while forwarding display + online flags cleanly.
                for omode, expected_flag in (
                    ("host_direct", "--host"),
                    ("join_direct", "--join"),
                    ("host_relay", "--relay"),
                    ("join_relay", "--relay"),
                ):
                    ocfg = dict(cfg, online_mode=omode, net_port=7891, net_host="10.0.0.2:7891",
                                relay_server="127.0.0.1:7847", room_code=2025, input_delay=3)
                    ocmds = gui.build_play_commands(ocfg, run=True)
                    self.assertEqual(len(ocmds), 1)
                    ocmd = ocmds[0]
                    self.assertEqual(ocmd[0], str(binary_path))
                    self.assertIn(expected_flag, ocmd)
                    self.assertEqual(ocmd[ocmd.index("--renderer") + 1], "gpu")
                    self.assertNotIn("--p2", ocmd)
                    self.assertNotIn("--gamepad-port", ocmd)
                    self.assertNotIn("--option", ocmd)
                    if omode == "host_direct":
                        self.assertEqual(ocmd[ocmd.index("--host") + 1], "7891")
                        self.assertEqual(ocmd[ocmd.index("--input-delay") + 1], "3")
                    elif omode == "join_direct":
                        self.assertEqual(ocmd[ocmd.index("--join") + 1], "10.0.0.2:7891")
                    elif omode == "host_relay":
                        self.assertIn("--relay-host", ocmd)
                        self.assertEqual(ocmd[ocmd.index("--room") + 1], "2025")

            # Web UI API: /api/status + /api/run for build_arcade_target & launching "arcade" without PSX disc.
            ran: list[list[str]] = []
            tasks = gui.TaskManager()

            def fake_subproc(cmd: list[str]) -> int:
                ran.append(cmd)
                return 0

            with (mock.patch.object(gui, "CONFIG_FILE", Path(tmp) / "gui-config.json"),
                  mock.patch.object(gui.headless, "find_cc", return_value=None),
                  mock.patch.object(gui, "detect_sdl3", return_value=(False, "offline")),
                  mock.patch.object(gui.platform, "system", return_value="Linux"),
                  mock.patch.object(tasks, "_run_subprocess", side_effect=fake_subproc),
                  mock.patch.object(tasks, "_start_announcer", return_value=None) as announcer):
                httpd = socketserver.ThreadingTCPServer(("127.0.0.1", 0), gui.make_web_handler(tasks))
                port = httpd.server_address[1]
                th = threading.Thread(target=httpd.serve_forever, daemon=True)
                th.start()
                try:
                    def post(path: str, payload: dict) -> dict:
                        req = urllib.request.Request(
                            f"http://127.0.0.1:{port}{path}",
                            data=json.dumps(payload).encode("utf-8"),
                            headers={"Content-Type": "application/json"},
                            method="POST",
                        )
                        return json.loads(urllib.request.urlopen(req).read())

                    def wait_done() -> dict:
                        for _ in range(200):
                            snap = json.loads(urllib.request.urlopen(f"http://127.0.0.1:{port}/api/logs?since=0").read())
                            if not snap["running"]:
                                return snap
                            threading.Event().wait(0.01)
                        self.fail("TaskManager worker did not finish in time")

                    api_status = post("/api/status", cfg)
                    self.assertTrue(api_status["arcade_target_ok"])
                    self.assertIn("ehrgeiz-arcade-play", api_status["arcade_target_detail"])

                    res_build = post("/api/run", {"action": "build_arcade_target", "config": cfg})
                    self.assertTrue(res_build["ok"])
                    snap_b = wait_done()
                    self.assertEqual(snap_b["last_rc"], 0)
                    self.assertEqual(len(ran), 1)
                    self.assertTrue(ran[0][2].endswith("build_arcade_target.py"))

                    # Remove built binary so play auto-builds then launches, with online host enabled & no PSX disc.
                    ran.clear()
                    binary_path.unlink()
                    play_cfg = dict(cfg, disc_path="", mode="arcade", online_mode="host_direct", net_port=7899)
                    res_play = post("/api/run", {"action": "play", "config": play_cfg})
                    self.assertTrue(res_play["ok"])
                    snap_p = wait_done()
                    self.assertEqual(snap_p["last_rc"], 0)
                    self.assertEqual(len(ran), 2)
                    self.assertTrue(ran[0][2].endswith("build_arcade_target.py"))
                    self.assertTrue(ran[1][0].endswith("ehrgeiz-arcade-play"))
                    self.assertIn("--host", ran[1])
                    announcer.assert_called_once()
                finally:
                    httpd.shutdown()
                    httpd.server_close()


if __name__ == "__main__":
    unittest.main()
