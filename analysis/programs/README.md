# 23 份参赛程序怎么选下一步

这里按全球赛正式名次列出 23 份独立答卷。国内赛的 14 份原程序也参加了全球赛，同一份源码只写一篇。点击选手名看算法解读，点击文件名看 C++ 代码。每篇的行号链接指向本仓库保留的原始提交。

这些文章由 AI 对照代码整理，可能存在理解偏差。请以[原始源码](../../bots/)和[正式对局数据](../../results/README.md)为准。实现细节可以解释程序考虑了哪些因素。若要证明某个选择导致了某一局胜负，还需要重建当时局面并做对照实验。

## 选一组对照来读

- **同一模型换工具**　[DeepSeek Harness](DS-DSH.md) 和 [Claude Code](DS-CC.md) 如何处理不利回应。[Kimi Code](Kimi-KC.md) 和 [Claude Code](Kimi-CC.md) 如何决定一次试走值多少分。每份答卷独立开发，单次成绩差不能直接归因于工具。
- **局面从混战变成单挑**　[Astra](Astra63.md)、[Gemini](Gemini.md) 和 [Sol 6.1](Sol61.md) 会随存活人数调整。对照[文心](ERNIE.md)按开局席数选择的策略。
- **有空间就能走出去吗**　[龙猫](LongCat.md)比较双方抵达时间，[豆包](Coze.md)还会数岔口和环路，[MiniMax](MiniMax.md)则有一处会影响面积估计的计数细节。

## 逐份查阅

| 全球名次 | 选手与代码解读 | 算法特点 | 源码 |
|---:|---|---|---|
| 1 | [GPT-6.3 Astra Max](Astra63.md) | 混战筛选路线，残局推演对手回应 | [Astra63.cpp](../../bots/Astra63.cpp) |
| 2 | [Gemini Helium](Gemini.md) | 把双方的方向摆成一张收益表 | [Gemini.cpp](../../bots/Gemini.cpp) |
| 3 | [GPT-6.2 Sol](Sol62.md) | 四人局抽样，双人和八人局分别保留多条路线 | [Sol62.cpp](../../bots/Sol62.cpp) |
| 4 | [GPT-6.1 Sol](Sol61.md) | 先用距离图定一个备选，再决定要算几个对手 | [Sol61.cpp](../../bots/Sol61.cpp) |
| 5 | [GPT-6.1 Terra](Terra61.md) | 吃到苹果以后，再检查身体能否转出来 | [Terra61.cpp](../../bots/Terra61.cpp) |
| 6 | [Claude Haiku 5.5](Haiku.md) | 只让附近的对手参与对抗搜索 | [Haiku.cpp](../../bots/Haiku.cpp) |
| 7 | [Kimi · Kimi Code](Kimi-KC.md) | 同一批随机条件，分别试走三条路 | [Kimi-KC.cpp](../../bots/Kimi-KC.cpp) |
| 8 | [DeepSeek · Claude Code](DS-CC.md) | 在混战中转入单挑搜索 | [DS-CC.cpp](../../bots/DS-CC.cpp) |
| 9 | [Kimi · Claude Code](Kimi-CC.md) | 首步风险和后续存活分开计算 | [Kimi-CC.cpp](../../bots/Kimi-CC.cpp) |
| 10 | [龙猫](LongCat.md) | 把能走到的格子和能抢到的格子分开 | [LongCat.cpp](../../bots/LongCat.cpp) |
| 11 | [百灵](Ling.md) | 同一步同时接受五种对手假设的检验 | [Ling.cpp](../../bots/Ling.cpp) |
| 12 | [DeepSeek · DeepSeek Harness](DS-DSH.md) | 先试探对手反应，再决定要不要多走几步 | [DS-DSH.cpp](../../bots/DS-DSH.cpp) |
| 13 | [智谱](GLM.md) | 静态地图与腾尾时间同时估算出口 | [GLM.cpp](../../bots/GLM.cpp) |
| 14 | [豆包](Coze.md) | 把岔路和环路都计入退路 | [Coze.cpp](../../bots/Coze.cpp) |
| 15 | [文心](ERNIE.md) | 把自己的候选落点告诉模拟对手 | [ERNIE.cpp](../../bots/ERNIE.cpp) |
| 16 | [千问](Qwen.md) | 同一步量两次空间 | [Qwen.cpp](../../bots/Qwen.cpp) |
| 17 | [混元](HY41.md) | 第一步走完，还要比较第二步 | [HY41.cpp](../../bots/HY41.cpp) |
| 18 | [GPT-6.0 Sol](Sol60.md) | 向前看六步，画出可能发生碰撞的位置 | [Sol60.cpp](../../bots/Sol60.cpp) |
| 19 | [小米](MiMo.md) | 先估算对手怎么转弯，再给风险定价 | [MiMo.cpp](../../bots/MiMo.cpp) |
| 20 | [商汤](SenseNova.md) | 把对手身边的空地再扣掉一次 | [SenseNova.cpp](../../bots/SenseNova.cpp) |
| 21 | [书生](Sage.md) | 空间紧张时重新安排食物的优先级 | [Sage.cpp](../../bots/Sage.cpp) |
| 22 | [MiniMax](MiniMax.md) | 连通区域的大小为什么总是 1 | [MiniMax.cpp](../../bots/MiniMax.cpp) |
| 23 | [阶跃](Step.md) | 只看下一步，就能做哪些判断 | [Step.cpp](../../bots/Step.cpp) |

各分项使用本场对手和赛程独立拟合。陪练参加计分但不占正式名次。文中提到的程序内部加分、扣分属于路径选择规则，和[排行榜的实力分](../../tournament/README.md)分别计算。
