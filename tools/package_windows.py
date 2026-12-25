"""Build the offline Windows x64 setup ZIP. No disc or previously built player is needed."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_play  # noqa: E402

TITLE = "OpenEhrgeiz"
EXTRAS = ["data/overlays-ez00-us.tsv", "tools/launch.py", "runs/ez00-arcade.txt",
          "runs/minigame-start.txt", "runs/rpg00-dungeon.txt", "runs/top00-menu.txt"]


def sources():
    """The same files the source build compiles, so a new one cannot be left out of a release."""
    table = {t: [p.relative_to(ROOT / "src").as_posix() for p in build_play.headless.target_sources(t)]
             for t in build_play.headless.TARGETS}
    table["arcade"] = ["arcade/s12_glue.c", "arcade/c352_quattro.c"]
    return table


if __name__ == "__main__":
    sys.path.insert(0, str(build_play.headless.toolkit() / "tools"))
    import psxpackage
    psxpackage.main(ROOT, TITLE, "EHRGEIZ", build_play.RUNTIME_SOURCES, sources(), EXTRAS)
