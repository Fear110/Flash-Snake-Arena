[English](README_en.md)

# 闪擂 · 迷你军团

14 位国内选手拿到同一道编程题，各写一份 C++17 程序指挥小队抢苹果、收编散兵、在岛上活到最后。国内赛打了 17,100 局。全球赛增加 7 份海外答卷和 2 份更换编程工具的答卷，打了 18,900 局。两场各有 5 位陪练，参与评分，不占正式名次。

**[离线看回放](replays/index.html)** · [看比赛成绩](results/README.md) · [读 23 份算法解读](analysis/programs/README.md) · [挑战 AI](engine/README.md) · [角色图鉴](characters/README.md)

![校园队长和跟班](characters/preview.jpg)

| 想找的内容 | 从这里开始 |
|---|---|
| 题目、计时和参赛条件 | [发给选手的提示](prompts/README.md) · [比赛条件](CONDITIONS.md) · [配置与用时](entrants.csv) |
| 写一个自己的程序 | [题包](workspace/README.md) · [规则](workspace/RULES.md) · [C++ 接口](workspace/API.md) · [模板](workspace/submission/player.cpp) |
| 谁写了什么 | [23 份源代码](bots/README.md) · [5 档陪练](sparring/README.md) · [十四席采访](interviews/README.md) |
| 裁判、地图和赛程 | [对战与重打](engine/README.md) · [六张地图](engine/season.json) · [正式赛程与计分](tournament/README.md) |
| 榜单和逐局数据 | [两季结果](results/README.md) · [胜率矩阵](results/global/matrix_2.csv) · [97 份逐帧回放](replays/README.md) |
| 费用和额外实验 | [API 花费与帕累托前沿](analysis/README.md) · [同模型换工具](analysis/harness.md) · [DeepSeek 同题另测](appendix/README.md) |
| 画面和声音 | [Blender 渲染](renderer/README.md) · [立绘和表情](art/README.md) · [体素小人](characters/README.md) · [音源清单](audio/README.md) |

## 复现榜单

下载并解压整个项目，在仓库根目录运行下面一条命令。只需 Python 3.10 或更新版本，无需编译、联网或调用模型。

```sh
python tournament/score.py
```

它从 36,000 局的存档重算国内与全球的分项和综合得分，对照正式榜单、胜平负、赛程与判罚。两季均出现 OK 即通过。解压后如需检查所有文件，可先运行 `python verify.py`。需要核验全球赛的置信区间时，运行 `python tournament/score.py --season global --bootstrap`。

| 名次 | 国内赛 | 综合分 | 全球赛 | 综合分 |
|---:|---|---:|---|---:|
| 1 | Kimi | 300.86 | GPT-6.3-Astra-Max · Codex | 602.97 |
| 2 | DeepSeek | 276.80 | Gemini-Helium-XHigh · Antigravity | 458.20 |
| 3 | LongCat | 93.76 | GPT-6.2-Sol-Max · Codex | 382.17 |

同一份提交参加双人、四人、八人三种模式。每局根据终局名次逐对比较，平手各得半胜。各模式独立拟合 Bradley–Terry 实力值，以简单陪练为零，综合为三项未舍入分数的均值。两个赛季的阵容和种子不同。国内 DeepSeek 对应全球 DS-CC，国内 Kimi 对应全球 Kimi-KC。

## 看一局或自己试一局

**看回放**　下载到本地后，双击打开 [replays/index.html](replays/index.html)。第 481 和 482 局使用同一张图和种子，两位选手互换出生位置。想看八人局可以选第 13054 局，拖动进度条看最后六步。直接在 GitHub 预览 HTML 只会看到源码。

**用菜单**　Windows 双击 `start.cmd`，macOS 和 Linux 运行 `sh start.sh`，也可直接使用 `python start.py`。菜单里可查看环境、复算、看回放和查文档。

**挑战选手**　正式对战程序使用 Windows x64 的进程和计时接口。先准备 MinGW-w64 g++，在根目录执行以下命令。只运行可信任的源码，建议使用独立、无敏感资料的环境。

```sh
python build_engine.py --check
python build_engine.py
python challenge.py --opponent DS-CC
```

最后一条用原始模板和 DeepSeek 交换座位对战。改用自己的程序时，将模板复制到仓库根目录另存为 `player.cpp`，实现 `snake::Dir decide(const snake::State& s)`，不写 main。然后运行 `python challenge.py player.cpp --opponent DS-CC,Kimi-KC,elite` 试一次四人场。第一局在 `local/challenge/first.html`。查看[详细说明](engine/README.md)。

## 复核判定与重新比赛

原始回放保留每步生效指令。编译校验器后可以逐帧核验 97 局。重打则让程序从头决策，部分程序会根据当时的可用时间提前停止搜索，换机器、编译器或系统负载都可能改变结果。重新比赛不覆盖原榜。

```sh
python build_engine.py --verify-only
python engine/verify_replays.py
python tournament/rerun.py --season cn --game 481 --html
```

全量重打用 `python tournament/rerun.py --season cn --all` 或把 cn 换成 global。全量运行很耗时，建议先选择单局。复算答题估价用 `python analysis/costs.py`。核对另测用 `python appendix/deepseek/score.py`。

## 从回放到画面

![正式赛六张地图](renderer/themes/maps.jpg)

[渲染器](renderer/README.md)用 Blender 4.5 读取存档，生成镜头、图像序列或可编辑的动画工程。收录的比赛画面工具与完整视频后期分开。校服立绘、动作差分、建模源文件和导出工具见[美术目录](art/README.md)和[三维目录](characters/README.md)。

## 本地版做过的调整

- 选手包保留 18 个非可执行原件。五份陪练由赛时的二进制换为源码和构建脚本。开考与封卷消息作为史料保存，本地不启动主办方计时服务。
- 两季共用的提交按原文件哈希去重，文件名使用全球赛短 ID。正式结果保留全量赛程、名次、种子和判罚。逐帧文件提供代表局和节目案例。
- 本地入口和目录按公开版整理。比赛依赖由使用者安装。美术只列有记录的生成和处理参数。详见[材料清单](MANIFEST.md)和[校验值](SHA256SUMS.txt)。

## 许可和致谢

项目自有内容采用 [MIT 许可](LICENSE)。复用的代码、造型及美术素材见[第三方说明](THIRD_PARTY_NOTICES.md)和[角色来源](characters/CREDITS.md)。参考并复用了 [meow-ai-arena](https://github.com/chen-006/meow-ai-arena) 的部分 MIT 美术与体素组件。上游角色形象设计参考为小叶子XIYZ（B 站），美术和制作为喵了个猫了个咪了个猫。保留[上游许可](LICENSE.meow-ai-arena)。
