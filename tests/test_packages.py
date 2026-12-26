"""What the release packages are made of, checked without building them."""
from __future__ import annotations

import json
from pathlib import Path
import runpy
import sys
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_headless  # noqa: E402

sys.path.insert(0, str(build_headless.toolkit() / "tools"))
import psxpackage  # noqa: E402
import psxpackage_linux  # noqa: E402


class WindowsPackage(unittest.TestCase):
    def setUp(self):
        with mock.patch.object(psxpackage, "main") as main:
            runpy.run_path(str(ROOT / "tools/package_windows.py"), run_name="__main__")
        _, _, _, self.runtime, self.sources, self.extras = main.call_args.args
        self.programs = main.call_args.kwargs["programs"]

    def test_every_native_function_the_configs_name_is_in_a_packaged_source(self):
        """Setup links what the config names against the objects in the ZIP, on the player's PC."""
        kit = build_headless.toolkit() / "runtime"
        runtime = "".join((kit / name).read_text(encoding="utf-8") for name in self.runtime)
        for target, names in self.sources.items():
            packaged = runtime + "".join((ROOT / "src" / name).read_text(encoding="utf-8") for name in names)
            config = json.loads((ROOT / f"config/{target}.json").read_text(encoding="utf-8"))
            overlays = config.get("overlay_overrides", {}).values()
            for function in {f for table in (config["overrides"], config.get("wrappers", {}), config.get("hooks", {}), *overlays) for f in table.values()}:
                with self.subTest(target=target, function=function):
                    self.assertRegex(packaged, rf"\b{function}\b")

    def test_every_source_in_src_is_packaged(self):
        packaged = {name for names in self.sources.values() for name in names}
        packaged.update(name for _, paths, _ in self.programs for name in paths)
        self.assertEqual(packaged, {p.relative_to(ROOT / "src").as_posix() for p in (ROOT / "src").rglob("*.c")})

    def test_viewer_and_versus_are_independent_of_game_and_runtime_objects(self):
        (name, files, flag), = self.programs
        self.assertEqual((name, flag), ("ehrgeiz-fighter", "EHR_WINDOW"))
        self.assertIn("viewer/window.c", files)
        self.assertIn("engine/rig.c", files)
        self.assertIn("versus/window.c", files)
        self.assertIn("versus/agent.c", files)
        self.assertIn("tools/native_mcp.py", self.extras)
        self.assertIn("engine/duel.c", files)
        self.assertTrue(all(p.startswith(("engine/", "viewer/", "versus/")) for p in files))
        for source in self.sources.values():
            self.assertFalse(any(p.startswith(("viewer/", "versus/")) for p in source))
            self.assertFalse({"engine/rig.c", "engine/blend.c", "engine/raster.c",
                              "engine/motion.c", "engine/combat.c", "engine/contact.c",
                              "engine/actions.c", "engine/duel.c", "engine/focus.c",
                              "engine/ring.c"}.intersection(source))

    def test_optional_fighter_support_is_in_both_setup_paths(self):
        self.assertIn("tools/build_fighter_detail.py", self.extras)
        self.assertIn("fighter_bridge.c", self.sources["ez00"])
        self.assertNotIn("fighter_bridge.c", self.sources["arcade"])
        self.assertFalse(any(name.endswith(("fighters.bin", "fighters.json")) for name in self.extras))

    def test_the_presets_have_their_input_scripts(self):
        cases = {c["name"]: c for c in json.loads((ROOT / "data/runs-us.json").read_text(encoding="utf-8"))["cases"]}
        presets = json.loads((ROOT / "launcher/agent.json").read_text(encoding="utf-8"))
        for name, preset in presets.items():
            case = cases[preset["case"]] if "case" in preset else {}
            for script in filter(None, (case.get("input"), case.get("input2"), preset.get("input"))):
                with self.subTest(preset=name):
                    self.assertIn(script, self.extras)

    def test_the_linux_package_has_the_same_contents(self):
        with mock.patch.object(psxpackage_linux, "main") as main:
            runpy.run_path(str(ROOT / "tools/package_linux.py"), run_name="__main__")
        self.assertEqual(main.call_args.kwargs["programs"], self.programs)
        self.assertEqual(main.call_args.args[2:], (self.runtime, self.sources, self.extras))

    def test_the_linux_launcher_has_its_look_and_texts(self):
        folder = ROOT / "launcher/linux"
        for picture in ("banner.png", "icon.png"):
            self.assertEqual((folder / picture).read_bytes()[:8], b"\x89PNG\r\n\x1a\n")
        version = (ROOT / "launcher/release.txt").read_text(encoding="ascii").strip()
        for page in ("Start here.txt", "linux/Start here.txt"):
            text = (ROOT / "launcher" / page).read_text(encoding="utf-8")
            self.assertIn(version, text.splitlines()[0])
            self.assertIn(f"/blob/{version}/docs/", text)
            self.assertIn("Play (recompiled)", text)
            self.assertIn("Native Versus", text)
            self.assertIn("native_mcp.py --print-config", text)
            self.assertIn("psxmcp.py --print-config", text)


if __name__ == "__main__":
    unittest.main()
