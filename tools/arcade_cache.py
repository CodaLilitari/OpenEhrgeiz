"""External, verified System 12 installs. No game data belongs in a checkout."""
from __future__ import annotations

from contextlib import contextmanager
from functools import wraps
import hashlib
import inspect
import json
from pathlib import Path
import tempfile

ROM_NAMES = ("mainrom", "bankedroms_raw", "sub_h83002", "c352_wave0")
ROM_FILES = tuple("roms/" + name + ".bin" for name in ROM_NAMES)
PROGRAM = "arcade_main.exe"
MARKER = "ready.json"


def external(folder: Path) -> Path:
    path = folder.resolve()
    if path == Path(path.anchor) or any((parent / ".git").exists() for parent in (path, *path.parents)):
        raise ValueError("Choose a dedicated output folder outside any Git checkout.")
    return path


def digest(path: Path) -> str:
    sha = hashlib.sha256()
    with path.open("rb") as stream:
        for data in iter(lambda: stream.read(1024 * 1024), b""):
            sha.update(data)
    return sha.hexdigest()


def save_roms(folder, roms, wrap):
    (folder / "roms").mkdir(parents=True, exist_ok=True)
    for name in ROM_NAMES:
        (folder / "roms" / (name + ".bin")).write_bytes(getattr(roms, name))
    (folder / PROGRAM).write_bytes(wrap(roms.mainrom))


def files(root):
    for path in root.rglob("*"):
        if path.is_symlink() or getattr(path, "is_junction", lambda: False)():
            raise ValueError("Unexpected link in setup output")
        if path.is_file() and path != root / MARKER:
            yield path.relative_to(root).as_posix()


def describe(root: Path, kind: str, version: str, names=None) -> dict:
    records = {}
    for name in sorted(files(root) if names is None else names):
        path = root / name
        if not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing or empty setup file: {name}")
        records[name] = digest(path)
    if not records:
        raise ValueError("Empty setup")
    return dict(project="OpenEhrgeiz", kind=kind, version=version, files=records)


def seal(root: Path, kind: str, version: str, names=None):
    data = describe(root, kind, version, names)
    (root / MARKER).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def valid(root: Path, kind: str, version: str, names=None) -> bool:
    try:
        record = json.loads((root / MARKER).read_text(encoding="utf-8"))
        return (isinstance(record, dict) and record.get("kind") == kind and record.get("version") == version
                and record == describe(root, kind, version, names))
    except (ValueError, OSError, TypeError):
        return False


def recover(dest: Path):
    old = dest.with_name(dest.name + ".previous")
    if not dest.exists() and (old / MARKER).is_file():
        old.rename(dest)
    return old


@contextmanager
def staged(dest: Path):
    """Promote a complete generated directory. Never remove a foreign or modified tree."""
    if dest.is_symlink() or getattr(dest, "is_junction", lambda: False)():
        raise ValueError("Setup needs a regular folder.")
    dest = external(dest)
    dest.parent.mkdir(parents=True, exist_ok=True)
    old = recover(dest)
    if dest.exists() and any(dest.iterdir()) and not any((dest / name).is_file() for name in
            (MARKER, "audio-pack-manifest.json", "texpack-manifest.json", "arcade-allbin-manifest.json", PROGRAM)):
        raise ValueError(f"Choose a fresh output directory. Existing files in {dest} do not belong to setup.")
    if old.exists():
        raise ValueError(f"Check the previous installation at {old} before retrying.")
    with tempfile.TemporaryDirectory(prefix="build-", dir=dest.parent) as scratch:
        new = Path(scratch) / dest.name
        new.mkdir()
        yield new
        if not (new / MARKER).is_file():
            raise ValueError("Setup did not finish checking its files.")
        disposable = False
        if dest.exists():
            try:
                record = json.loads((dest / MARKER).read_text(encoding="utf-8"))
                disposable = valid(dest, record["kind"], record["version"])
            except (OSError, KeyError, ValueError, TypeError):
                pass
            dest.rename(old)
        try:
            new.rename(dest)
        except OSError:
            if old.exists():
                old.rename(dest)
            raise
        if old.exists():
            if disposable:
                old.rename(Path(scratch) / "retired")
            else:
                keep = Path(tempfile.mkdtemp(prefix="preserved-", dir=dest.parent)) / dest.name
                old.rename(keep)
                print(f"Your previous files were preserved in {keep}.", flush=True)


def source_ready(root: Path, binary: Path, us: bool) -> bool:
    names = [binary.relative_to(root).as_posix(), PROGRAM, *ROM_FILES]
    try:
        record = json.loads((root / MARKER).read_text(encoding="utf-8"))
        expected = describe(root, "EG3" if us else "EG2", "source-1", names)
        return {**record, "files": {n: record["files"][n] for n in names}} == expected
    except (ValueError, OSError, TypeError, KeyError):
        return False


def complete_pack(builder):
    """An interrupted rebuild leaves the previous pack playable, with no stale files on success."""
    signature = inspect.signature(builder)

    @wraps(builder)
    def run(*args, **kwargs):
        bound = signature.bind(*args, **kwargs)
        dest = Path(bound.arguments["out_dir"])
        for arg, value in bound.arguments.items():
            if arg != "out_dir" and isinstance(value, Path) and value.resolve().is_relative_to(dest.resolve()):
                raise ValueError("Select a pack directory separate from your source files.")
        with staged(dest) as temp:
            bound.arguments["out_dir"] = temp
            result = builder(*bound.args, **bound.kwargs)
            seal(temp, builder.__name__, "pack-1")
        return result
    return run
