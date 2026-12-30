# 闪擂 · 迷你军团｜本地对战与复核

以下命令从仓库根目录执行。只想看原赛果，可以直接打开[回放页](../replays/index.html)。复核对局、挑战选手和重打赛程都在本机运行，无需模型服务。

## 怎么选

| 想做什么 | 命令 | 会发生什么 |
|---|---|---|
| 核对交卷原件 | `python build_engine.py --check` | 检查 23 份参赛源码、5 份陪练源码和原始训练包。只用 Python |
| 确认一局为何这样判 | `python build_engine.py --verify-only`，然后 `python engine/verify_game.py replays/cn/481.json.gz` | 用原始指令重算状态、判罚和名次，不启动选手程序 |
| 验证所有精选局 | 编译校验器后运行 `python engine/verify_replays.py` | 另与正式地图、赛季种子、座次和逐局结果核对 |
| 自己写对手 | `python challenge.py player.cpp --opponent DS-CC` | 编译本地提交，双方交换座位各打一局 |
| 按正式赛程重打 | `python tournament/rerun.py --season cn --game 481 --html` | 用原地图、种子和程序重新决策，并列出与存档的差异 |
| 看自己重打的比赛 | `python engine/watch.py local/rerun/cn/481.json.gz` | 生成 `local/watch.html`，双击离线播放 |

**原始回放与重打的区别**　原回放保留每步实际生效的方向，包含超时与重启判定。重算可核对每帧及名次，不能再次测量过去的 CPU 时间。重新运行程序时，部分选手按本机时间决定搜索多深。硬件、后台负载、调度、编译器和标准库都可能改变结果。重打只写入 `local/`，官方榜单仍依据比赛存档。若要从原始结果重算排名，见[赛程与评分](../tournament/README.md)。

## 环境与构建

- Python 3.10 或更新版本，Python 脚本仅用标准库。原版裁判与选手入口调用 Windows 进程和计时接口，实战使用 Windows x64 和 MinGW-w64 g++。实测 GCC 16.2.0，编译参数为 `-std=c++17 -O2 -static -s -I.`，选手提交与 `workspace/main.cpp` 一同编译。
- 把编译器所在的 `bin` 目录加入 PATH，或配置环境变量 `CXX` 指向 g++ 可执行文件。原版训练包的 `run.cmd` 还可以用 `ARENA_PYTHON` 指定 Python。编译器、运行时和预编译文件均由使用者准备。
- 仅编译离线校验器支持使用普通 g++，不依赖 Windows 定时接口。建议使用 GCC 和 libstdc++，其他标准库的随机分布实现可能不同。完整构建和逐帧复核在 Windows 下测试。
- 对局会编译和执行本地 C++ 源码。请先检查源码，仅运行可信程序。裁判的时间和内存限制不能替代系统隔离。避免多个命令同时写入同一套构建和输出目录。

```powershell
python build_engine.py --check
python build_engine.py
python workspace/arena.py list
python workspace/arena.py test
```

默认构建裁判、离线校验器和五位陪练。`--all` 还会编译所有参赛程序，`--force` 可忽略缓存。原始训练包将五个陪练的路径写在 [bots.json](../workspace/bots.json)。构建后这些程序在 `workspace/bots/`，裁判在 `workspace/build/`。训练结果放在 `workspace/results/`，首局离线页面在 `workspace/replays/first.html`。

## 用自己的程序挑战

先看[规则](../workspace/RULES.md)、[接口](../workspace/API.md)和[九行示例](../workspace/submission/player.cpp)。在仓库外另存一份 `player.cpp`，实现全局 `snake::Dir decide(const snake::State& s)`。只提交这一个 UTF-8 文件，最大 500 KiB，无需写 main。以下第三个命令开始使用自己的文件。

```powershell
python challenge.py --list
python challenge.py
python challenge.py player.cpp --opponent Kimi-KC
python challenge.py player.cpp --opponent DS-CC,Kimi-KC,elite --map snow --rounds 2
python challenge.py player.cpp --mode 8 --map inferno --seed 2026
```

省略文件时用题包示例，省略对手时单挑入门陪练。`--opponent` 使用[全球赛 ID](../tournament/global/players.json)，可填 1、3 或 7 个不同对手，按逗号分隔。`--mode 4` 和 `--mode 8` 可以使用默认阵容。`--rounds` 每轮先固定地图与随机种子，再循环换座，下一轮种子加一。四人两轮会运行八局。

`local/challenge/results.json` 记录本次逐局结果、独胜数和平均名次。每局有对应的 `局号.json.gz`，首局另存 `first.html`。重新运行会覆盖同名输出。实测默认模板对入门陪练在种子 42 的风铃草原上换座后各赢一局。

## 按正式赛程重新比赛

```powershell
python tournament/rerun.py --season cn --game 481 --game 482 --html
python tournament/rerun.py --season global --range 1 4
```

`cn` 和 `global` 使用独立局号。`--range` 包含起止局。选择 `--all` 时会按局号顺序串行重打整个赛季，国内为 17,100 局，全球为 18,900 局，需要充足时间和磁盘。可先按范围分批。

每局先运行原生裁判，再用校验器独立复算。输出在 `local/rerun/<赛季>/`。`latest.jsonl`、`differences.json` 和可选的 `first.html` 对应最近一次调用，再次执行前请另存要保留的汇总。每局压缩文件按局号命名。差异表列出变化字段，包括名次、步数、判罚和终局状态。对比字段一致仍不能说明中间路线相同。

## 题包与正式赛的差别

| 地形 | 单挑 | 四人及八人 |
|---|---|---|
| 草原 · meadow | 风铃草原 13×13 | 萌芽草原 29×29 |
| 雪原 · snow | 冰晶雪原 17×17 | 四叶雪原 29×29 |
| 炼狱 · inferno | 赤岩炼狱 15×15 | 双湖炼狱 29×29 |

1. [workspace](../workspace/) 保留两场公共题包中逐字节相同的 18 个非可执行文件，包括 [PROMPT.md](../workspace/PROMPT.md)、[原始说明](../workspace/README.md)、模板、规则、训练工具、查看器、裁判和 SDK。原题包只开放草原与雪原，[正式地图](season.json)同时包含炼狱。
2. 赛时发放的五个陪练可执行程序改为[源码](../sparring/README.md)和本地构建命令。原始 [SHA256SUMS.txt](../workspace/SHA256SUMS.txt) 保留历史指纹。新编译文件的时间戳等元数据可能变化，不能拿旧二进制哈希要求重编结果逐字节相同。核对原始输入请运行 `python build_engine.py --check`。
3. 原题包中的计时和收卷说明描述正式比赛环境。此处不含主办端、账号、会话工具或计时服务。本地练习不会自动封卷。
4. [runner.py](runner.py) 沿用赛时进程限制、裁判协议和审计格式，按公开目录适配路径，使用已发布赛程，移除旧版裁判分支并补齐终局统计。[verify.cpp](verify.cpp) 和 [verify_game.py](verify_game.py) 负责复算。每局首步 2,000 CPU 毫秒，后续每步 10 CPU 毫秒，墙钟上限分别为 4 秒和 2 秒。常规 10 毫秒 CPU 超时仅当步沿原有效方向前进，存活时重启并继续按 10 毫秒处理。正式赛每进程提交内存上限 512 MiB。
