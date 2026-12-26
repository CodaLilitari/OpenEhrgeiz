"""Installation, playback and network choices without commercial game files."""
from __future__ import annotations

import contextlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "launcher"), str(ROOT / "tools")]
import build_headless  # noqa: E402
sys.path.insert(0, str(build_headless.toolkit() / "tools"))
import arcade_cache as cache  # noqa: E402
import arcade_rom  # noqa: E402
import edition_setup as editions  # noqa: E402
import gui  # noqa: E402
import setup_game as setup  # noqa: E402


class Editions(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = Path(temp.name) / "Test ü" / "us"
        self.home.mkdir(parents=True)
        self.root = self.home / "packs"
        self.media = self.home / "media"
        self.media.mkdir()
        self.world = self.media / editions.WORLD

    def test_file_inference_and_mismatched_selections(self):
        disc = ["--disc", "console.cue"]
        world = ["--arcade-zip", "world.zip"]
        usa = ["--clone-zip", "us.zip"]
        for options, expected in [([], "psx"), (disc, "psx"), (world, "arcade"),
                                  (world + usa, "arcade-us"), (usa, "arcade-us"),
                                  (disc + world, "enhanced")]:
            self.assertEqual(setup.parse_args(options).edition, expected)
        for options in (disc + usa, ["--edition", "arcade"] + disc, ["--edition", "psx"] + world,
                        ["--edition", "enhanced"] + usa, ["--edition", "arcade-us", "--verify-reference"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                setup.parse_args(options)

    def test_local_fighter_choices_are_independent_and_opt_in(self):
        for detail, smooth, style in [(False, False, None), (True, False, "detail"),
                                      (False, True, "smooth"), (True, True, "both")]:
            switches = (["--fighter-detail"] if detail else []) + (["--smooth-fighters"] if smooth else [])
            args = setup.parse_args(["--edition", "enhanced", *switches])
            expect = ["--option", "fighter_pack=../packs/detail/fighters.bin",
                      "--option", "fighter_style=" + style] if style else []
            textures = ["--texture-pack", "../packs/detail" if detail else "../packs/textures"]
            self.assertEqual(editions.enhanced_flags(self.home, args), textures + expect)
            self.assertEqual(editions.enhanced_flags(self.home, args, online=True),
                             ["--texture-pack", "../packs/textures"])
            args.textures = False
            self.assertEqual(editions.enhanced_flags(self.home, args), expect)
            self.assertEqual(editions.enhanced_flags(self.home, args, online=True), [])
            cfg = dict(fighter_detail=detail, smooth_fighters=smooth)
            flags = gui.build_arcade_flags(cfg, self.home)
            self.assertEqual("fighter_style=" + (style or "") in flags, bool(style))
            self.assertEqual(gui.build_arcade_flags(cfg, self.home, online=True), [])
        for name in ("psx", "arcade", "arcade-us"):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                setup.parse_args(["--edition", name, "--fighter-detail"])

    def test_audio_choice_is_independent_of_geometry_textures_and_network(self):
        args = setup.parse_args(["--edition", "enhanced"])
        self.assertEqual(editions.enhanced_flags(self.home, args), ["--texture-pack", "../packs/textures"])
        self.world.touch()
        for music, effects, outputs in [
                ("psx", False, []), ("psx", True, ["sfx"]),
                ("mixed", True, ["sfx", "arcade"]), ("arcade", False, ["arcade", "arrange"])]:
            args.music, args.sfx = music, effects
            for online in (True, False):
                flags = editions.enhanced_flags(self.home, args, online)
                self.assertEqual([flags[i+1] for i, f in enumerate(flags) if f == "--audio-pack"],
                                 ["../packs/audio/" + group for group in outputs])
                for opt in ("--vram-2mb", "--ram-4mb", "arcade_assets=../packs/geometry"):
                    self.assertEqual(opt in flags, not online)
        args.music, args.textures, args.geometry, args.sfx = "psx", False, False, False
        self.assertEqual(editions.enhanced_flags(self.home, args), [])

    def test_bad_parent_or_clone_cannot_replace_working_archives(self):
        self.world.write_bytes(b"keep parent")
        clone = self.media / editions.USA
        clone.write_bytes(b"keep clone")
        source = self.home / "bad.zip"
        source.write_bytes(b"not a zip")
        args = setup.parse_args(["--arcade-zip", str(source)])
        with self.assertRaisesRegex(ValueError, "original arcade ZIP"):
            editions.import_media(self.home, args)
        with zipfile.ZipFile(source, "w") as z:
            z.writestr("../bad", b"ignored")
        with self.assertRaises(arcade_rom.ArcadeROMError):
            editions.import_media(self.home, args)
        self.assertFalse((self.media / "bad").exists())
        args = setup.parse_args(["--arcade-zip", str(source), "--clone-zip", str(source)])
        with mock.patch.object(arcade_rom, "load_arcade_roms", side_effect=arcade_rom.ArcadeROMError("bad clone")):
            with self.assertRaisesRegex(arcade_rom.ArcadeROMError, "bad clone"):
                editions.import_media(self.home, args)
        self.assertEqual(self.world.read_bytes(), b"keep parent")
        self.assertEqual(clone.read_bytes(), b"keep clone")

    def test_offline_agents_get_only_options_understood_by_the_stdio_player(self):
        self.world.touch()
        presets = json.loads((ROOT / "launcher/agent.json").read_text())
        with (mock.patch.object(setup, "APP", ROOT), mock.patch.object(setup, "cached", return_value=True),
              mock.patch.object(cache, "valid", return_value=True),
              mock.patch.object(setup, "title_state")):
            for name, entry in presets.items():
                with self.subTest(preset=name):
                    cmd = editions.agent_command(setup, self.home, entry, "4", self.home / "session")
                    self.assertEqual(cmd[-1], "--agent")
                    self.assertEqual(cmd.count("--agent"), 1)
                    flags = {arg for arg in cmd[2:-1] if str(arg).startswith("--")}
                    self.assertFalse(flags - {"--disc", "--stack", "--disable-device", "--vram-in",
                                              "--option", "--ram-4mb", "--vram-2mb", "--target"}, cmd)
                    self.assertEqual("--disc" in flags, entry["target"] != "arcade")
                    self.assertEqual("--target" in flags, entry["target"] == "arcade")
                    if "--target" in flags:
                        self.assertEqual(cmd[cmd.index("--target") + 1], "system12")
                    for key in ("--ram-4mb", "--vram-2mb"):
                        self.assertEqual(key in flags, name == "enhanced")

    def test_board_version_and_every_rom_required_before_agent_launch(self):
        root = editions.native_root(self.home, "arcade")
        self.assertNotEqual(root, editions.native_root(self.home, "arcade-us"))
        names = editions.native_files(setup)
        for name in names:
            (root / name).parent.mkdir(exist_ok=True, parents=True)
            (root / name).write_text(name)
        cache.seal(root, "EG2", "4", names)
        self.assertFalse(cache.valid(root, "EG3", "4", names))
        self.assertFalse(cache.valid(root, "EG2", "3", names))
        cmd = editions.agent_command(setup, self.home, {"edition": "arcade"}, "4", None)
        self.assertIn("roms=../arcade-eg2/roms", cmd)
        self.assertNotIn("--disc", cmd)
        for name in cache.ROM_FILES:
            (root / name).write_bytes(b"different")
            with self.assertRaisesRegex(RuntimeError, "EG2"):
                editions.agent_command(setup, self.home, {"edition": "arcade"}, "4", None)
            (root / name).write_text(name)
        with self.assertRaisesRegex(RuntimeError, "EG3"):
            editions.agent_command(setup, self.home, {"edition": "arcade-us"}, "4", None)

    def test_staged_rebuild_recovers_and_removes_stale_tracks(self):
        def build(name, version):
            with cache.staged(self.root) as new:
                (new / name).write_bytes(b"sound")
                cache.seal(new, "audio", version)

        build("old.wav", "1")
        self.root.rename(self.root.with_name("packs.previous"))
        cache.recover(self.root)
        with self.assertRaisesRegex(RuntimeError, "interrupted"):
            with cache.staged(self.root) as new:
                (new / "new.wav").write_bytes(b"partial")
                raise RuntimeError("interrupted")
        self.assertTrue(cache.valid(self.root, "audio", "1"))
        with self.assertRaisesRegex(ValueError, "checking"):
            with cache.staged(self.root):
                pass
        build("new.wav", "2")
        self.assertTrue(cache.valid(self.root, "audio", "2"))
        self.assertFalse((self.root / "old.wav").exists())
        (self.root / "extra.wav").write_bytes(b"private")
        self.assertFalse(cache.valid(self.root, "audio", "2"))
        with contextlib.redirect_stdout(io.StringIO()):
            build("third.wav", "3")
        self.assertEqual(next(self.home.glob("preserved-*/packs/extra.wav")).read_bytes(), b"private")
        self.assertFalse((self.root / "extra.wav").exists())

    def test_reject_foreign_output_directory_and_source_checkout(self):
        self.root.mkdir()
        note = self.root / "note"
        note.write_bytes(b"mine")
        with self.assertRaisesRegex(ValueError, "fresh output"):
            with cache.staged(self.root):
                self.fail()
        self.assertEqual(note.read_bytes(), b"mine")
        (self.home / ".git").touch()
        with self.assertRaisesRegex(ValueError, "outside"):
            cache.external(self.home / "nested/output")

    def test_controller_settings_and_lobby_identity(self):
        ids = set()
        self.world.touch()
        for mode in ("chain", "rpg00", "batflg00", "ez00", "arcade"):
            cfg = dict(gui.default_config(), mode=mode, work_dir=str(self.home), online_mode="local_pad2",
                       arcade_zip=str(self.world), arcade_clone_zip="",
                       kb_layout="wasd", stick_dpad=False, arcade_geometry_2mb=True)
            ids.add(gui.lobby_game(cfg))
            cmd = gui.build_play_commands(cfg, self.home / "test.bin", self.home)[-1]
            self.assertEqual(cmd[cmd.index("--kb-layout")+1], "wasd")
            self.assertEqual(cmd[cmd.index("--gamepad-port")+1], "2")
            self.assertNotIn("--stick-dpad", cmd)
            if mode != "arcade":
                self.assertIn("--no-stick-dpad", cmd)
            cfg.update(online_mode="host_direct", stick_dpad=True)
            cmd = gui.build_play_commands(cfg, self.home / "test.bin", self.home)[-1]
            self.assertIn("--stick-dpad", cmd)
            self.assertIn("--host", cmd)
            self.assertNotIn("--gamepad-port", cmd)
            self.assertFalse(any(str(arg).startswith("arcade_assets=") for arg in cmd))
        ids.add(gui.lobby_game({"mode": "arcade", "arcade_clone_zip": "clone.zip"}))
        self.assertEqual(ids, {"SLUS-00809", "EHR-EG2", "EHR-EG3"})
        for key in ("arcade", "arcade-us"):
            opts = setup.controls(setup.parse_args(["--edition", key, "--mode", "mixed"]))
            self.assertNotIn("--card", opts)
            region = "US" if key == "arcade-us" else "World"
            self.assertEqual(opts[opts.index("--title") + 1], "OpenEhrgeiz - Arcade " + region)
            self.assertIn("--gamepad-port", opts)

    def test_only_fighter_uses_packs_when_returning_to_title_and_quest(self):
        self.world.touch()
        game = self.home / "game"
        game.mkdir()
        manifest = json.loads((ROOT / "data/disc-us.json").read_text())
        args = setup.parse_args(["--edition", "enhanced", "--mode", "mixed", "--fighter-detail", "--smooth-fighters"])
        seen = []
        steps = ["SLUS_008.09", "TOP00.EXE", "EZ00.EXE", "TOP00.EXE", "RPG00.EXE"]

        def run(cmd, cwd, **kwargs):
            pos = len(seen)
            seen.append(cmd[1])
            self.assertEqual(cmd[1], steps[pos])
            self.assertEqual(cmd[cmd.index("--title") + 1], "OpenEhrgeiz")
            for opt in ("--texture-pack", "--audio-pack", "--vram-2mb", "--ram-4mb", "fighter_style=both",
                        "fighter_pack=../packs/detail/fighters.bin", "../packs/detail"):
                self.assertEqual(opt in cmd, pos == 2)
            self.assertIn("../save.mcd", cmd)
            self.assertIn("../save2.mcd", cmd)
            if pos:
                old = cwd / cmd[cmd.index("--vram-in") + 1]
                self.assertEqual(old.stat().st_size, (2 if pos == 3 else 1) * 1024**2)
            if pos + 1 == len(steps):
                return subprocess.CompletedProcess(cmd, 0)
            new = cwd / cmd[cmd.index("--vram-out") + 1]
            new.write_bytes(bytes((2 if pos == 2 else 1) * 1024**2))
            return subprocess.CompletedProcess(cmd, 7, f"exec: cdrom:\\{steps[pos+1]};1 (stack 801ffff0+0)\n")

        with mock.patch.object(subprocess, "run", side_effect=run), mock.patch.object(setup, "say"):
            setup.play(game, manifest, args)
        self.assertEqual(seen, steps)


if __name__ == "__main__":
    unittest.main()
