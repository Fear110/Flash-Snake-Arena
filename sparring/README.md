# 五档陪练

| ID | 程序 | 本场配置 |
|---|---|---|
| [rookie](rookie.cpp) | 入门 | GPT-6.3 Astra Low，基础陪练 V3d |
| [greedy](greedy.cpp) | 简单 | GPT-6.0 Sol Low，评分零点 |
| [normal](normal.cpp) | 中等 | GPT-6.1 Terra Low |
| [hard](hard.cpp) | 困难 | GPT-6.2 Sol Low |
| [elite](elite.cpp) | 顶尖 | GPT-6.3 Astra Low，十分钟版 |

赛时，选手拿到五个预编译程序进行训练。这里发布经原始构建记录及正式赛可执行文件指纹核对的五份源文件。`greedy` 等名称是赛场 ID，策略实际行为请看源码。陪练参与比赛与评分拟合，不计入正式名次。正式参赛的 [Astra Max](../bots/Astra63.cpp) 是独立提交。

在 Windows x64 下，从仓库根目录运行 `python build_engine.py`，即可生成题包所需的五个本地程序。随后执行 `python workspace/arena.py test` 试跑一局。仅想挑战一位陪练时，可直接运行 `python challenge.py --opponent rookie`。详细环境和训练规则见[本地对战](../engine/README.md)。
