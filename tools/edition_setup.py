"""Optional one-time setup shared by both packaged launchers and their local MCP adapter."""
from __future__ import annotations

import json
import os
from pathlib import Path
import shutil
import tempfile
import zipfile

import arcade_cache as cache
import arcade_rom
import psxhost

WORLD = "ehrgeiz.zip"
USA = "ehrgeizua.zip"
NATIVE = {"arcade": "EG2", "arcade-us": "EG3"}
PACK_REVISION = "5"
MEDIA_LIMIT = 128 * 1024 * 1024


def add_arguments(parser):
    parser.add_argument("--edition", choices=("psx", "enhanced", *NATIVE))
    parser.add_argument("--arcade-zip", type=Path, help="World EG2 parent archive")
    parser.add_argument("--clone-zip", type=Path, help="USA EG3 program archive, requires World")
    for feature in ("textures", "geometry", "sfx"):
        parser.add_argument("--no-" + feature, dest=feature, action="store_false")
    parser.add_argument("--fighter-detail", action="store_true", help="Local fighter lighting and HD materials")
    parser.add_argument("--smooth-fighters", action="store_true", help="Steady selected fighters and round Koji's joints")
    parser.add_argument("--music", choices=("psx", "mixed", "arcade"), default="mixed")


def import_media(folder, args):
    """Validate the exact staged files before replacing a local archive. Original media stays read-only."""
    media = folder / "media"
    parent = media / WORLD
    clone = media / USA
    if args.arcade_zip or args.clone_zip:
        media.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=media) as tmp:
            pending = {}
            for source, dest in ((args.arcade_zip, parent), (args.clone_zip, clone)):
                if source is None:
                    continue
                if not source.is_file() or not 0 < source.stat().st_size <= MEDIA_LIMIT:
                    raise ValueError(f"Select a valid {dest.name} archive (up to 128 MiB).")
                path = Path(tmp) / dest.name
                shutil.copyfile(source, path)
                pending[dest] = path
            try:
                arcade_rom.load_arcade_roms(pending.get(parent, parent), pending.get(clone))
            except zipfile.BadZipFile as exc:
                raise ValueError("Select the original arcade ZIP, without unpacking it.") from exc
            for dest, path in pending.items():
                path.replace(dest)
    return parent, clone


def native_files(setup):
    return [cache.PROGRAM, *cache.ROM_FILES, setup.player("arcade"), psxhost.SDL]


def native_root(folder, edition):
    return folder / ("arcade-" + NATIVE[edition].lower())


def native_command(setup, root):
    return [root / setup.player("arcade"), cache.PROGRAM, "--target", "system12"]


def native_smoke(setup, root):
    import psxruns
    env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    with tempfile.TemporaryDirectory(dir=root) as d:
        report = Path(d).name + "/check.txt"
        setup.invoke([*native_command(setup, root), "--renderer", "cpu", "--unthrottled",
                      "--input", os.devnull, "--frames", "5", "--report", report],
                     root, env, "Arcade player check", expected=6)
        result = psxruns.parse_stop((root / report).read_text(encoding="utf-8", errors="replace"))
        if result["stop"] != psxruns.STOPS[6] or result["frames"] != 5 or not result["cycles"]:
            raise RuntimeError("The arcade player did not reach the startup checkpoint.")
        setup.say("Verified System 12 startup at frame 5.")


def ensure_native(setup, folder, parent, clone, version, args):
    variant = NATIVE[args.edition]
    root = native_root(folder, args.edition)
    cache.recover(root)
    if cache.valid(root, variant, version, native_files(setup)):
        if args.smoke_test:
            native_smoke(setup, root)
        return root
    if not parent.is_file() or (variant == "EG3" and not clone.is_file()):
        setup.say("Select ehrgeiz.zip" + (" and ehrgeizua.zip" if variant == "EG3" else "") + " for this edition.")
        return None
    setup.say(f"Checking the {variant} System 12 program and board files...")
    roms = arcade_rom.load_arcade_roms(parent, clone if variant == "EG3" else None)
    with cache.staged(root) as new:
        cache.save_roms(new, roms)
        setup.compile_target("arcade", new / cache.PROGRAM, None)
        shutil.copyfile(setup.ENGINE / psxhost.SDL, new / psxhost.SDL)
        native_smoke(setup, new)
        cache.seal(new, variant, version, native_files(setup))
    setup.say(f"Arcade setup complete ({variant}).")
    return root


def pack_kind(folder):
    # EG3 changes program identification only. Enhanced PSX uses the parent's shared assets.
    return "combined" if (folder / "media" / WORLD).is_file() else "console"


def ensure_packs(setup, folder, parent):
    from build_arcade_texpack import build_texpack
    from build_arcade_allbin import build_patched_allbin
    from build_arcade_audio import build_audio_pack
    root, disc = folder / "packs", folder / "game" / setup.DISC
    cache.recover(root)
    kind = pack_kind(folder)
    if cache.valid(root, kind, PACK_REVISION):
        return
    full = kind == "combined"
    with cache.staged(root) as new:
        setup.say("Matching fighter textures...")
        build_texpack(disc, new / "textures", parent if full else None, detail_dir=new / "detail")
        if full:
            setup.say("Restoring shared fighters and stages...")
            build_patched_allbin(disc, parent, new / "geometry", fighter_variant="best")
            setup.say("Preparing effects, voices and music from your arcade archive...")
            audio = new / "audio"
            info = build_audio_pack(parent, disc, audio, bgm_mode="all",
                                    renderer=setup.ENGINE / psxhost.program("c352_render"))
            # Keep each bank independently selectable without rebuilding or creating
            # extra copies. The raw pack always exports the two sets of music slots.
            for group in ("sfx", "arcade", "arrange"):
                (audio / group).mkdir()
            for entry in info["sfx_waves"] + info["bgm_tracks"]:
                name = entry["file"]
                dst = Path(entry.get("psx_mix_kind", "sfx")) / name
                (audio / name).rename(audio / dst)
                entry["file"] = dst.as_posix()
            (audio / "audio-pack-manifest.json").write_text(json.dumps(info, indent=2), encoding="utf-8")
            cache.seal(audio, "split-audio", PACK_REVISION)
        else:
            setup.say("Using higher-detail PlayStation textures. Add ehrgeiz.zip for System 12 enhancements.")
        cache.seal(new, kind, PACK_REVISION)
    setup.say("Enhancements ready.")


def enhanced_flags(folder, args, online=False):
    """Only the PSX fighter uses the additional banks. Paths are relative to game/ or an MCP session."""
    from build_fighter_detail import display_flags
    root = "../packs/"
    flags = display_flags(Path(root), args.textures, args.fighter_detail, args.smooth_fighters, online)
    if pack_kind(folder) != "combined":
        return flags
    if args.geometry and not online:
        flags += ["--vram-2mb", "--ram-4mb", "--option", "arcade_assets=" + root + "geometry"]
    if args.sfx:
        flags += ["--audio-pack", root + "audio/sfx"]
    if args.music in ("mixed", "arcade"):
        flags += ["--audio-pack", root + "audio/arcade"]
    if args.music == "arcade":
        flags += ["--audio-pack", root + "audio/arrange"]
    return flags


def agent_command(setup, folder, entry, version, cwd):
    """Only already-installed and verified editions are accessible to the offline adapter."""
    edition = entry.get("edition", "psx")
    if edition in NATIVE:
        root = native_root(folder, edition)
        if not cache.valid(root, NATIVE[edition], version, native_files(setup)):
            raise RuntimeError(f"Run {NATIVE[edition]} arcade setup first.")
        cmd = native_command(setup, root)
        cmd[1] = "../" + root.name + "/" + cache.PROGRAM
        return [*cmd, "--option", "roms=../" + root.name + "/roms", "--agent"]
    manifest = json.loads((setup.APP / "data/disc-us.json").read_text(encoding="utf-8"))
    game, target = folder / "game", entry["target"]
    if target not in setup.TARGETS or not setup.cached(game, manifest, version):
        raise RuntimeError("Set up the PlayStation disc with this package first.")
    cmd = setup.player_command(game, manifest, target)
    cmd[1] = "../game/" + cmd[1]
    cmd[cmd.index("--disc") + 1] = "../game/" + setup.DISC
    cmd += setup.start_options(game, manifest, target, cwd)
    if edition == "enhanced":
        if not cache.valid(folder / "packs", pack_kind(folder), PACK_REVISION):
            raise RuntimeError("Run Enhanced PlayStation setup first.")
        # The offline CPU agent has neither a GPU texture cache nor an audio sink.
        args = setup.parse_args(["--edition", "enhanced", "--no-textures", "--no-sfx", "--music", "psx"])
        cmd += enhanced_flags(folder, args)
    return [*cmd, "--agent"]
