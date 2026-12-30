"""Recompute every included official replay from the archived effective moves."""
import gzip
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from engine import runner, verify_game, watch


def main():
    if not runner.VERIFIER.is_file():
        raise SystemExit("Run python build_engine.py --verify-only first.")
    checked = 0
    for season in ("cn", "global"):
        games = sorted((ROOT / "replays" / season).glob("*.json.gz"))
        if not games:
            raise SystemExit(f"No replays for {season}")
        ids = {int(path.name.split(".")[0]) for path in games}
        with gzip.open(ROOT / "results" / season / "verified.jsonl.gz", "rt", encoding="utf-8-sig") as f:
            archive = {r["id"]: r for r in map(json.loads, f) if r["id"] in ids}
        for path in games:
            gid = int(path.name.split(".")[0])
            game = watch.read_game(path)
            log = verify_game.verify(game)
            if not log["ok"]:
                raise SystemExit(f"{season} #{gid}: {log['message']}")
            result = archive[gid]
            final = [dict(alive=p["alive"], length=len(p["body"]), death=p["death"],
                          kills=p["kills"]) for p in game["frames"][-1]["players"]]
            layout = runner.MAPS[result["map"]]
            initial = dict(size=layout["size"], land=layout["land"], walls=layout["walls"],
                           starts=layout["starts"][:result["mode"]], island=layout["name"], theme=layout["theme"])
            if game["audit"]["initial"] != initial or game["audit"]["ms"] != 10:
                raise SystemExit(f"{season} #{gid}: map or time budget differs")
            observed = dict(map=game["audit"]["map"], seats=game["names"], seed=game["seed"],
                            mode=len(game["names"]), ranks=log["ranks"], turns=log["turns"],
                            faults=game["faults"], final=final)
            for key, value in observed.items():
                if result[key] != value:
                    raise SystemExit(f"{season} #{gid}: {key} differs from archived result")
            checked += 1
        print(f"{season}: verified {len(games)} supplied replays")
    print(f"OK. {checked} replays agree with the recorded moves, maps and results.")


if __name__ == "__main__":
    main()
