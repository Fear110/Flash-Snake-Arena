# 迷你军团｜C++17 公开训练包 V4

Windows x64，Python 3.10+ 与 MinGW-w64 g++。命令行在本目录执行；可用 ARENA_PYTHON 和 CXX 指定完整路径。本包不含工具链或其他选手作品。

先读 PROMPT.md、RULES.md 和 API.md。限时工作区有 DESK_TASK.md 时以它为正式任务书。唯一参赛文件是 submission/player.cpp；用 snake.hpp 公开接口实现全局 decide，不写 main。可在工作区内自行写辅助脚本进行本地开发、测试或复盘，辅助文件不提交。不要更改平台、规则、地图、SDK、入口、裁判和陪练。

## PowerShell 常用命令

```powershell
.\run.cmd list
.\run.cmd build
.\run.cmd test
.\run.cmd run --mode 2 --games 4 --map all --opponent greedy
.\run.cmd run --mode 4 --games 8 --map all --opponent mixed
.\run.cmd run --mode 8 --games 16 --map all --seed 42
.\run.cmd report
```

- `list` 查看五个陪练的标识、路径及指纹：rookie（入门，Astra 6.3 基础陪练 V3d）、greedy（简单，GPT-6.0 Sol Low）、normal（中等，GPT-6.1 Terra Low）、hard（困难，GPT-6.2 Sol Low）、elite（顶尖，Astra 6.3 Low 十分钟）。`mixed` 是轮换模式，不是第六位陪练。多人训练可能有同程序多个独立实例。
- `build` 重编选手和训练裁判；`test` 重编选手并训练一局，任一席异常则非零退出。`run` 重编选手并批量训练；裁判缺失时自动构建。`report` 读取上批结果。不要并发执行训练命令。
- 每局第一步 2000 CPU 毫秒，其后默认 10 CPU 毫秒。`--ms` 仅用于调整本地训练，不能变更正式时限。局内时间预算与整场开发时间不同。
- 默认四人、四局，起始种子 42。`--mode 2` 使用单挑小图 `duel_meadow`、`duel_snow`；`--mode 4` 或 `--mode 8` 使用 `field_meadow`、`field_snow`。`--map meadow` 选草甸，`--map snow` 选雪原，`--map all` 按完整轮座组轮换两张适用地图。训练时每组按人数轮座，下一组种子加一。
- `results/latest.json` 是最近一批训练结果；`replays/first.json` 与 `replays/first.html` 是该批首局数据与离线回放。后续训练会替换这些文件。`PLAYER` 表示你的程序。训练分不是正式联赛积分。

只在分配的独立环境中训练。训练工具不是操作系统沙箱，不能代替主办方隔离。不要以公开地图或已知种子硬编码策略。
