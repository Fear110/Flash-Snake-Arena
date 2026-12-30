"""Rebuild API cost and the non-dominated cost/score sets. Python 3.10+."""
from collections import defaultdict
import csv
from pathlib import Path
from decimal import Decimal as N

ROOT = Path(__file__).resolve().parent
def load(name):
    with (ROOT / "data" / name).open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))

def verify(ok, what):
    if not ok: raise ValueError(what)

def frontier(candidates, values, scores):
    best = N("-Infinity")
    points = []
    for key in sorted(candidates, key=lambda k:(values[k],-scores[k],k)):
        if scores[key] > best:
            points.append(key)
            best=scores[key]
    return points

def main():
    costs={r["答卷 ID"]:r for r in load("costs.csv")}
    with (ROOT.parent / "results/global/standings.csv").open(encoding="utf-8-sig") as f:
        scores={r["ID"]:N(r["综合"]) for r in csv.DictReader(f)}
    price=defaultdict(N)
    fields=[("普通输入","普通输入价/百万"),("缓存读","缓存读取价/百万"),
            ("单列写","单列写入价/百万"),("输出","输出价/百万")]
    for row in load("pricing.csv"):
        amount=N(0)
        for usage,rate in fields:
            if int(row[usage]):
                amount += N(row[usage])*N(row[rate])/N(1000000)
        key=row["ID"]
        price[key]+=amount*{"USD":N("6.6791"),"CNY":N(1)}[row["币种"]]
    verify(set(price)=={k for k,v in costs.items() if v["按答题时段（元）"]},"Missing entries")
    for k,v in price.items():
        verify(abs(v-N(costs[k]["按答题时段（元）"]))<N("0.000000001"),k)
        verify(abs(scores[k]-N(costs[k]["实力分"]))<=N("0.000001"),k)
    verify(sum(N(r["当次估价元"]) for r in load("qwen_estimate.csv"))==price["Qwen"],"Qwen")
    official=sorted(set(price)-{"elite"},key=price.get)
    for k in official:
        print(f"{k:<14} CNY {price[k]:>7.2f}    {scores[k]:>8.2f}")
    cases={"答题时段":"按答题时段（元）","全峰":"全峰（元）","全谷":"全谷（元）","峰谷各半":"峰谷各半（元）"}
    for scene,col in cases.items():
        values=price if scene=="答题时段" else {k:N(costs[k][col]) for k in price}
        for kind,ids in (("正式答卷",official),("加入 Astra Low",list(price))):
            actual=frontier(ids,values,scores)
            expected=[v["ID"] for v in load("frontiers.csv") if v["范围"]==kind and v["情景"]==scene]
            verify(actual==expected,(kind,scene,actual))
            print(scene,kind,len(actual)," -> ".join(actual))
    print("OK: API costs and 8 frontiers")
if __name__=="__main__":main()
