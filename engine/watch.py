"""Create a portable offline page from a match JSON or JSON.GZ file."""
from pathlib import Path
import argparse
import gzip
import json

ROOT = Path(__file__).resolve().parents[1]


def read_game(path):
    with (gzip.open if path.suffix == ".gz" else open)(path, "rt", encoding="utf-8-sig") as f:
        return json.load(f)


def page(game, path):
    work = ROOT / "workspace"
    template = (work / "viewer.template").read_text("utf-8-sig")
    draw = (work / "draw.js").read_text("utf-8-sig")
    view = {k: game[k] for k in ("seed", "frames", "names", "faults")}
    data = json.dumps([view], ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(template.replace("/*DRAW*/", draw).replace("/*DATA*/", data), encoding="utf-8")
    return path


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("replay", type=Path)
    parser.add_argument("--out", type=Path, default=ROOT / "local" / "watch.html")
    args = parser.parse_args()
    if args.out.suffix.lower() != ".html":
        parser.error("Output must end with .html")
    print(page(read_game(args.replay), args.out))
