# 闪擂正式赛结果

| 赛季 | 正式答卷 | 陪练 | 双人局 | 四人局 | 八人局 | 合计 | 每席出场 | 正式冠军 |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| [国内赛](cn/standings.csv) | 14 | 5 | 10,260 | 2,280 | 4,560 | 17,100 | 3,480 | Kimi · Kimi Code，300.86 分 |
| [全球赛](global/standings.csv) | 23 | 5 | 6,804 | 6,048 | 6,048 | 18,900 | 3,078 | GPT-6.3 Astra Max，602.97 分 |

[复算命令与评分细节](../tournament/README.md) · [国内赛程](../tournament/cn/schedule.json) · [全球赛程](../tournament/global/schedule.json)

每个赛季独立编号。引用一场比赛时请同时写赛季和局号，如 `cn / 481`。国内的 `DeepSeek` 与全球的 `DS-CC` 共用同一份程序，国内 `Kimi` 对应全球 `Kimi-KC`。全球赛还加入了 `DS-DSH` 和 `Kimi-CC` 两份换工具答卷。十分钟陪练 `elite` 和正式答卷 `Astra63` 各占一个席位，前者只参与全榜。

## 查数据

| 国内 | 全球 | 内容 |
|---|---|---|
| [全榜](cn/standings.csv) | [全榜](global/standings.csv) | 同时给出正式名次、综合与分项得分、出场、独胜、并列第一、击杀、存活和受罚统计 |
| [双人](cn/matrix_2.csv) | [双人](global/matrix_2.csv) | 行选手对列选手的胜率，单位为百分比 |
| [四人](cn/matrix_4.csv) | [四人](global/matrix_4.csv) | 同场相对名次，平手计半胜 |
| [八人](cn/matrix_8.csv) | [八人](global/matrix_8.csv) | 同上 |
| [合并](cn/matrix_all.csv) | [综合](global/matrix_all.csv) | 国内按同场局数合并，全球按三项胜率等权平均 |
| [胜平负](cn/pairs.csv) | [胜平负](global/pairs.csv) | 每个赛制内每对程序一行，按表中甲的视角 |
| [判罚](cn/penalties.csv) | [判罚](global/penalties.csv) | 一次超时一行，回合从 0 计 |
| [逐局](cn/verified.jsonl.gz) | [逐局](global/verified.jsonl.gz) | 全量核验后的逐局结果，Gzip 压缩，每行一个 JSON 对象 |
| [基准](cn/official.json) | [基准](global/official.json) | 各赛季原始评分中的完整精度榜单。键 0 代表综合，2、4、8 为分项 |

**举例**　全球赛 `DS-CC` 对 `Kimi-KC` 单挑 14 胜、1 平、3 负，计平胜率为 (14 + 0.5) / 18 ≈ 80.56%。相同两份程序在四人局和八人局中的相对胜率为 43.75% 和 24.22%。多人局看的是谁排在另一人前面。某人排第二、对手排第三时，也会给前者记一胜。

**计时**　国内 485 局出现 7,402 条超时事件，全球 898 局出现 21,660 条。超时后迟到答复作废，在下一步仍存活时重启程序。同一局可以多次超时，所有对局保留原判。

## 用 Python 读取任意一局

从仓库根目录执行下列代码。打开压缩流后按局号读取即可，不需要完整解压到磁盘。

```python
import gzip
import json

with gzip.open("results/cn/verified.jsonl.gz", "rt", encoding="utf-8-sig") as stream:
    game = next(g for g in map(json.loads, stream) if g["id"] == 481)

for seat, (player, rank, final) in enumerate(zip(game["seats"], game["ranks"], game["final"])):
    print(seat, player, rank, final)
```

每行的 `id / mode / map / round / seed / seats` 对应赛程，`turns` 是本局总回合数。`ranks` 和 `final` 都按 `seats` 的顺序排列。终局字段 `alive`、`length`、`death`、`kills` 分别表示存活状态、队伍长度、出局回合和击杀数，存活者的 `death` 为 −1。判罚列表 `faults` 中每项由“回合 座位下标 事件名”组成，回合和座位下标均从 0 开始。

赛程和逐局结果中没有逐帧动画。要看选定场次的动作，请查[回放目录](../replays/)。
