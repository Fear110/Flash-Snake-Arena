"""Replay scheduled matches with newly built native programs on Windows x64."""
import argparse
import gzip
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import build_engine as build
from engine import runner, verify_game, watch


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--season", required=True, choices=["cn", "global"])
    subset = parser.add_mutually_exclusive_group(required=True)
    subset.add_argument("--game", type=int, action="append", help="repeat for several games")
    subset.add_argument("--all", action="store_true", help="run a complete season sequentially")
    subset.add_argument("--range", type=int, metavar=("FIRST", "LAST"), nargs=2,
                        help="inclusive game interval")
    parser.add_argument("--html", action="store_true", help="export first selected match as HTML")
    args = parser.parse_args()
    schedule = ROOT / "tournament" / args.season / "schedule.json"
    plans = json.loads(schedule.read_text("utf-8-sig"))["plans"]
    if args.range:
        first, last = args.range
        if not 1 <= first <= last <= len(plans):
            parser.error(f"Use 1 <= FIRST <= LAST <= {len(plans)}")
        plans = plans[first-1:last]
    elif args.game:
        if any(not 1 <= n <= len(plans) for n in args.game):
            parser.error(f"Use game IDs 1 to {len(plans)}")
        plans = [plans[i-1] for i in dict.fromkeys(args.game)]
    with gzip.open(ROOT / "results" / args.season / "verified.jsonl.gz", "rt", encoding="utf-8-sig") as f:
        archived = {r["id"]: r for r in map(json.loads, f)}
    for plan in plans:
        if not all(archived[plan["id"]][key] == value for key, value in plan.items()):
            raise SystemExit(f"Schedule and archive disagree at #{plan['id']}.")
    build.ensure_engine()
    paths = {name: build.official(name, args.season)
             for name in sorted({name for plan in plans for name in plan["seats"]})}
    output = ROOT / "local" / "rerun" / args.season
    output.mkdir(parents=True, exist_ok=True)
    different = []
    with (output / "latest.jsonl").open("w", encoding="utf-8", newline="\n") as rows:
        for i, plan in enumerate(plans):
            gid = plan["id"]
            row = runner.play(plan, paths, 10, output, audited=True)
            game = watch.read_game(output / f"{gid}.json.gz")
            proof = verify_game.verify(game)
            if not proof["ok"] or proof["ranks"] != row["ranks"]:
                raise SystemExit(f"Local replay verification failed at #{gid}: {proof}")
            if i == 0 and args.html:
                watch.page(game, output / "first.html")
            print(json.dumps(row, separators=(",", ":")), file=rows, flush=True)
            changed = [k for k, v in archived[gid].items() if v != row[k]]
            if changed:
                different.append(dict(id=gid, fields=changed))
            print(f"{args.season} #{gid}  {row['turns']} turns  {dict(zip(plan['seats'], row['ranks']))}  "
                  f"archive: {', '.join(changed) + ' differ' if changed else 'match'}", flush=True)
    (output / "differences.json").write_text(json.dumps(different, indent=2), encoding="utf-8")
    print(f"{len(plans)} local replays verified, {len(different)} results differ from archive.")
    print(f"Local output: local/rerun/{args.season}/")


if __name__ == "__main__":
    main()
