"""Challenge a team of AI-written programs with your own C++17 strategy."""
import argparse
import json
from pathlib import Path
import statistics

import build_engine as build
from engine import runner, verify_game, watch

DEFAULTS = ["rookie", "greedy", "normal", "hard", "elite", "DS-CC", "Kimi-KC"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=build.WORK / "submission" / "player.cpp")
    parser.add_argument("--list", action="store_true", help="show all possible opponents")
    parser.add_argument("--opponent", help="one ID or comma-separated distinct IDs, e.g. DS-CC,Kimi-KC,elite")
    parser.add_argument("--mode", type=int, choices=(2, 4, 8), help="number of seats, inferred from opponents by default")
    parser.add_argument("--map", choices=["meadow", "snow", "inferno"], default="meadow")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--rounds", type=int, default=1, help="full seat rotations, one seed each")
    args = parser.parse_args()
    if args.list:
        roster = build.ROOT / "tournament" / "global" / "players.json"
        for key, name in json.loads(roster.read_text("utf-8-sig")).items():
            print(f"{key:12}  {name}")
        return
    opponents = [s.strip() for s in args.opponent.split(",")] if args.opponent else []
    mode = args.mode or (len(opponents) + 1 if opponents else 2)
    if not opponents:
        opponents = DEFAULTS[:mode - 1]
    if mode not in (2, 4, 8) or len(opponents) != mode - 1 or len(set(opponents)) != len(opponents):
        parser.error("Pass 1, 3 or 7 distinct opponents matching the seat count.")
    if any(key not in build.ENTRIES for key in opponents):
        parser.error("Unknown opponent. Run challenge.py --list for the official IDs.")
    if not 1 <= args.rounds <= 100 or not 0 <= args.seed <= 2**32 - args.rounds:
        parser.error("Expected 1 to 100 rounds and unsigned 32-bit seeds.")
    if not args.source.is_file() or args.source.suffix.lower() != ".cpp":
        parser.error("Provide a C++17 .cpp file implementing decide().")
    if not 0 < args.source.stat().st_size <= 500 * 1024:
        parser.error("Source must be non-empty and at most 500 KiB.")
    source = args.source.resolve()
    source.read_text(encoding="utf-8-sig")
    build.ensure_engine()
    paths = {k: build.official(k) for k in opponents}
    paths["PLAYER"] = build.build(source, build.BUILD / "challenger.exe", bot=True)
    output = build.ROOT / "local" / "challenge"
    map_id = ("duel_" if mode == 2 else "field_") + args.map
    rows, ranks = [], []
    initial = ["PLAYER", *opponents]
    for rnd in range(args.rounds):
        for offset in range(mode):
            seats = initial[offset:] + initial[:offset]
            gid = len(rows) + 1
            plan = dict(id=gid, mode=mode, seed=args.seed + rnd, round=rnd + 1, map=map_id, seats=seats)
            row = runner.play(plan, paths, 10, output, audited=True)
            game = watch.read_game(output / f"{gid}.json.gz")
            audit = verify_game.verify(game)
            if not audit["ok"]:
                raise SystemExit(audit["message"])
            if gid == 1:
                watch.page(game, output / "first.html")
            rows.append(row)
            rank = row["ranks"][seats.index("PLAYER")]
            ranks.append(rank)
            print(f"#{gid}  {map_id}  seed={plan['seed']}  {dict(zip(seats, row['ranks']))}  faults={len(row['faults'])}")
    summary = {"source_sha256": build.sha(source), "games": rows,
               "wins": ranks.count(1), "mean_rank": statistics.mean(ranks)}
    (output / "results.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(f"PLAYER: {summary['wins']}/{len(rows)} solo wins, mean rank {summary['mean_rank']:.2f}")
    print("Training only. Open local/challenge/first.html for the replay.")


if __name__ == "__main__":
    main()
