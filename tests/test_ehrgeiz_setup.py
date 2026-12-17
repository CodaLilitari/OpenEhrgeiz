"""Clean-room repository checks for OpenEhrgeiz metadata, screenshots, configs, and GUI tools (no game data required)."""
from __future__ import annotations

import csv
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

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import check_online  # noqa: E402
import check_runs  # noqa: E402
import gui  # noqa: E402
import launch  # noqa: E402
import lobby_server  # noqa: E402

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
        self.assertEqual(set(manifest["disable_devices"]), {"sio0", "cdrom", "gpu", "mdec", "spu", "dma"})
        cases = manifest["cases"]
        self.assertEqual(len(cases), 8)
        self.assertEqual({c["target"] for c in cases}, set(TARGETS))
        for case in cases:
            if case.get("input"):
                self.assertTrue((ROOT / case["input"]).exists(), f"missing input script {case['input']}")
            exp = case.get("expected")
            self.assertIsInstance(exp, dict, f"case {case['name']} missing recorded expected block")
            self.assertEqual(len(exp["frame_sha256"]), 64)
            if case.get("sound"):
                self.assertEqual(len(exp["sound_sha256"]), 64)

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
        cfg["mode"] = "ez00"
        cmds_single = gui.build_play_commands(cfg, Path("/tmp/ehrgeiz.bin"), Path("/tmp/exes"), run=True)
        self.assertEqual(len(cmds_single), 1)
        self.assertIn("--run", cmds_single[0])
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
        cmds = gui.build_play_commands(cfg, Path("/tmp/ehrgeiz.bin"), Path("/tmp/exes"), run=True)
        self.assertEqual(len(cmds), 1)
        self.assertIn("ez00", cmds[0])
        self.assertIn("--relay-host", cmds[0])
        self.assertIn("--room", cmds[0])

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


if __name__ == "__main__":
    unittest.main()
