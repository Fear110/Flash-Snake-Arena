"""Reproduce the four same-task entries in the separate 900-game comparison."""
from pathlib import Path
import sys,json
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parents[1]/"tournament"))
from rating import compute
players='DS1 DS2 DS3 outside DS5 rookie greedy normal hard elite'.split()
games=json.loads((HERE/"games.json").read_text("utf8"))
if len(games)!=900:raise ValueError("Incomplete schedule")
expected={"DS1":140.3,"DS2":128.1,"DS3":202.0,"DS5":320.4}
for mode in (2,4,8,0):
    res=compute(players,[r for r in games if mode==0 or r["mode"]==mode],"rookie")
    scores={r["name"]:round(r["score"],1) for r in res["ranking"] if r["name"] in expected}
    print(mode or "average",scores)
    if not mode and scores!=expected:raise ValueError("Mismatch")
