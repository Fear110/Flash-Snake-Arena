"""Build the match referee, replay verifier, and contestant binaries offline."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
WORK = ROOT / "workspace"
BUILD = WORK / "build"
ENGINE = ROOT / "engine"
SOURCES = json.loads((ENGINE / "sources.json").read_text("utf-8"))
ENTRIES = SOURCES["entries"]
COACHES = [key for key, entry in ENTRIES.items() if entry["path"].startswith("sparring/")]
WIN = os.name == "nt"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_sources():
    for entry in ENTRIES.values():
        src = ROOT / entry["path"]
        if sha(src) != entry["sha256"]:
            raise SystemExit(f"Source checksum mismatch: {src.name}")
    # The contest kit included compiled opponents. Here they are rebuilt from source.
    for line in (WORK / "SHA256SUMS.txt").read_text("utf-8-sig").splitlines():
        expected, name = line.split("  ", 1)
        if name.startswith("bots/"):
            if ENTRIES[Path(name).stem]["official_exe_sha256"] != expected:
                raise SystemExit(f"Opponent identifier mismatch: {name}")
            continue
        if sha(WORK / name) != expected:
            raise SystemExit(f"Workspace checksum mismatch: {name}")
    print("Verified 23 official sources, 5 sparring sources and original player kit.")


def compiler():
    exe = shutil.which(os.environ.get("CXX") or "g++")
    if exe is None:
        raise SystemExit("Install g++ or set CXX to the compiler executable.")
    return str(Path(exe).resolve())


def build(source, target, *, bot=False, force=False):
    """Use an ASCII staging name so MinGW can also compile non-ASCII submissions."""
    exe = compiler()
    flags = ["-std=c++17", "-O2", *(["-static", "-s"] if WIN else []), "-I."]
    files = [source, WORK / "snake.hpp", WORK / "wire.hpp"]
    if bot:
        files.append(WORK / "main.cpp")
    if source.name == "referee.cpp" and not bot:
        files.append(WORK / "process.hpp")
    identity = [exe, os.stat(exe).st_mtime_ns, flags, [sha(p) for p in files]]
    stamp = target.with_name(target.name + ".build.json")
    if not force and target.is_file() and stamp.is_file():
        if stamp.read_text("utf-8") == json.dumps([identity, sha(target)]):
            return target
    BUILD.mkdir(parents=True, exist_ok=True)
    target.parent.mkdir(parents=True, exist_ok=True)
    print(f"Compiling {target.name} ...", flush=True)
    with tempfile.TemporaryDirectory(prefix="compile-", dir=BUILD) as name:
        tmp = Path(name)
        unit = tmp / "unit.cpp"
        binary = tmp / ("out.exe" if WIN else "out")
        shutil.copyfile(source, unit)
        env = os.environ.copy()
        env["PATH"] = str(Path(exe).parent) + os.pathsep + env.get("PATH", "")
        subprocess.run([exe, *flags, *(["main.cpp"] if bot else []),
                        str(unit.relative_to(WORK)), "-o", str(binary.relative_to(WORK))],
                       cwd=WORK, env=env, check=True)
        binary.replace(target)
        stamp.write_text(json.dumps([identity, sha(target)]), encoding="utf-8")
    return target


def verify_binary(force=False):
    return build(ENGINE / "verify.cpp", BUILD / ("verify.exe" if WIN else "verify"), force=force)


def ensure_engine(force=False):
    if not WIN:
        raise SystemExit("Matches use the original Windows x64 timing API. "
                         "Use --verify-only for offline verification.")
    verify_binary(force)
    build(WORK / "referee.cpp", BUILD / "referee.exe", force=force)


def official(name, season="global", force=False):
    key = SOURCES["cn_alias"].get(name, name) if season == "cn" else name
    if key not in ENTRIES:
        raise SystemExit(f"Unknown program {name}. See engine/sources.json.")
    entry = ENTRIES[key]
    source = ROOT / entry["path"]
    if sha(source) != entry["sha256"]:
        raise SystemExit(f"Official source changed: {entry['path']}. Use a separate challenge file.")
    out = WORK / "bots" if key in COACHES else BUILD / "contestants"
    return build(source, out / (key + ".exe"), bot=True, force=force)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    targets = parser.add_mutually_exclusive_group()
    targets.add_argument("--all", action="store_true", help="also build the 23 official submissions")
    targets.add_argument("--verify-only", action="store_true", help="only build the offline replay verifier")
    targets.add_argument("--check", action="store_true", help="verify source hashes without compiling")
    parser.add_argument("--force", action="store_true", help="ignore build cache")
    args = parser.parse_args()
    if args.check:
        check_sources()
        return
    if args.verify_only:
        verify_binary(args.force)
    else:
        ensure_engine(args.force)
        for key in (ENTRIES if args.all else COACHES):
            official(key, force=args.force)
    print("Build complete.")


if __name__ == "__main__":
    main()
