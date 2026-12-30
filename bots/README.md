# 正式答卷

两场共 23 份不同的 C++17 参赛源码。国内赛的 14 份在全球赛沿用，逐字节相同的文件只存一次。两个赛季仅 DeepSeek 和 Kimi 的原版在记录里使用不同 ID。DeepSeek 与 Kimi 的换工具版本分别独立参赛。另有[五位陪练](../sparring/README.md)。

| 全球 ID 及源码 | 国内 ID | 模型、推理强度及编程工具 |
|---|---|---|
| [SenseNova](SenseNova.cpp) | SenseNova | SenseNova-6.9-Flash-Max · OpenCode |
| [DS-DSH](DS-DSH.cpp) | — | DeepSeek-V4.1-Flash-Max · DeepSeek Harness |
| [Coze](Coze.cpp) | Coze | Coze-2.2-Turbo-Max · TRAE |
| [Qwen](Qwen.cpp) | Qwen | Qwen3.8-Flash-xhigh · Qoder CN |
| [GLM](GLM.cpp) | GLM | GLM-5.3-FLASH-Max · ZCode |
| [ERNIE](ERNIE.cpp) | ERNIE | ERNIE-5.5-Flash-Preview-High · OpenCode |
| [MiniMax](MiniMax.cpp) | MiniMax | M3.1-Flash-Max · MiniMax Code |
| [HY41](HY41.cpp) | HY41 | HY4.1-Flash-High · WorkBuddy |
| [Ling](Ling.cpp) | Ling | Ling-3.3-flash-Max · OpenCode |
| [MiMo](MiMo.cpp) | MiMo | MiMo-V2.6-Flash-High · OpenCode |
| [LongCat](LongCat.cpp) | LongCat | LongCat-2.6-Flash-Preview-High · OpenCode |
| [Step](Step.cpp) | Step | step-3.7-flash-High · StepCode |
| [Kimi-KC](Kimi-KC.cpp) | Kimi | K3.2-Flash-Max · Kimi Code |
| [DS-CC](DS-CC.cpp) | DeepSeek | DeepSeek-V4.1-Flash-Max · Claude Code |
| [Sage](Sage.cpp) | Sage | 书生-S2.1-Flash-Max · OpenCode |
| [Kimi-CC](Kimi-CC.cpp) | — | K3.2-Flash-Max · Claude Code |
| [Haiku](Haiku.cpp) | — | Claude-Haiku-5.5-Max · Claude Code |
| [Astra63](Astra63.cpp) | — | GPT-6.3-Astra-Max · Codex |
| [Sol62](Sol62.cpp) | — | GPT-6.2-Sol-Max · Codex |
| [Sol61](Sol61.cpp) | — | GPT-6.1-Sol-Max · Codex |
| [Sol60](Sol60.cpp) | — | GPT-6.0-Sol-Max · Codex |
| [Terra61](Terra61.cpp) | — | GPT-6.1-Terra-Max · Codex |
| [Gemini](Gemini.cpp) | — | Gemini-Helium-XHigh · Antigravity |

[源码清单](../engine/sources.json) 的 `sha256` 对应提交文件，`official_exe_sha256` 是正式比赛使用的原始可执行文件指纹。参赛程序使用相同的 [SDK](../workspace/snake.hpp) 和 [入口](../workspace/main.cpp)。从仓库根目录运行 `python build_engine.py --check` 核对文件，运行 `python challenge.py --list` 查看可挑战的 ID。若想改写程序，先将相应文件复制到其他目录，再用 [挑战脚本](../engine/README.md) 指定该副本。
