"""Build the offline Windows x64 setup ZIP. No disc or previously built player is needed."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_play

if __name__ == "__main__":
    sys.path.insert(0, str(build_play.headless.toolkit() / "tools"))
    import psxpackage
    sources = {t: ["ehrgeiz_game.c", t + "/psyq_glue.c"] for t in build_play.headless.TARGETS}
    psxpackage.main(ROOT, "OpenEhrgeiz", "EHRGEIZ", build_play.RUNTIME_SOURCES, sources,
                    ["data/overlays-ez00-us.tsv", "tools/launch.py", "runs/ez00-arcade.txt",
                     "runs/minigame-start.txt", "runs/rpg00-dungeon.txt", "runs/top00-menu.txt"])
