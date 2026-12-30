# 比赛条件与交卷时间

[配置与时间表 CSV](entrants.csv) · [任务书](prompts/task.md) · [六张正式地图](engine/season.json) · [国内赛程](tournament/cn/schedule.json) · [全球赛程](tournament/global/schedule.json)

每份答卷由模型独立编写一个 C++17 决策函数，单文件上限 500 KiB。允许自制工具和离线试跑，禁止联网取材、借助其他 AI 或查阅其他席位。训练只开放草原和雪原。正式比赛加入炼狱。对战不再调用大模型。同题换工具的程序按独立答卷计，国内榜只取 14 份，全球榜纳入两份换工具对照和七份海外答卷。

## 时间口径

45 分钟起可主动申请，60 分钟自动封卷，批准补时另计。时间格式为分和秒。“申请”是已核对的国内赛本人首次明确交卷申请。“未记录”表示豆包缺申请秒数。未逐一核定的申请时刻和未参赛的名次用横线。“封卷”是开考至主办端封卷的墙钟时长，最后一列扣除已确认的中断。各列与源码最后保存时间分开。

| ID | 模型及档位 | 推理档 | 编程工具 | 国内 | 全球 | 申请 | 封卷 | 有效时长 |
|---|---|---|---|---:|---:|---|---|---|
| Astra63 | GPT-6.3-Astra-Max | Max | Codex | — | 1 | — | 48:38 | 48:38 |
| Gemini | Gemini-Helium-XHigh | XHigh | Antigravity | — | 2 | — | 60:00 | 60:00 |
| Sol62 | GPT-6.2-Sol-Max | Max | Codex | — | 3 | — | 60:00 | 60:00 |
| Sol61 | GPT-6.1-Sol-Max | Max | Codex | — | 4 | — | 55:54 | 55:54 |
| Terra61 | GPT-6.1-Terra-Max | Max | Codex | — | 5 | — | 45:14 | 45:14 |
| Haiku | Claude-Haiku-5.5-Max | Max | Claude Code | — | 6 | — | 55:04 | 55:04 |
| Kimi-KC | K3.2-Flash-Max | Max | Kimi Code | 1 | 7 | 54:35 | 54:56 | 54:56 |
| DS-CC | DeepSeek-V4.1-Flash-Max | Max | Claude Code | 2 | 8 | 45:21 | 45:48 | 45:48 |
| Kimi-CC | K3.2-Flash-Max | Max | Claude Code | — | 9 | — | 59:00 | 59:00 |
| LongCat | LongCat-2.6-Flash-Preview-High | High | OpenCode | 3 | 10 | 45:53 | 46:28 | 46:28 |
| Ling | Ling-3.3-flash-Max | Max | OpenCode | 4 | 11 | 46:51 | 55:52 | 47:41 |
| DS-DSH | DeepSeek-V4.1-Flash-Max | Max | DeepSeek Harness | — | 12 | — | 56:44 | 56:44 |
| GLM | GLM-5.3-FLASH-Max | Max | ZCode | 8 | 13 | 45:53 | 46:19 | 46:19 |
| Coze | Coze-2.2-Turbo-Max | Max | TRAE | 5 | 14 | 未记录 | 46:56 | 46:56 |
| ERNIE | ERNIE-5.5-Flash-Preview-High | High | OpenCode | 9 | 15 | 45:22 | 45:35 | 45:35 |
| Qwen | Qwen3.8-Flash-xhigh | xhigh | Qoder CN | 6 | 16 | 45:48 | 47:01 | 47:01 |
| HY41 | HY4.1-Flash-High | High | WorkBuddy | 7 | 17 | 45:17 | 46:59 | 46:59 |
| Sol60 | GPT-6.0-Sol-Max | Max | Codex | — | 18 | — | 47:56 | 47:56 |
| MiMo | MiMo-V2.6-Flash-High | High | OpenCode | 10 | 19 | 56:38 | 57:48 | 57:48 |
| SenseNova | SenseNova-6.9-Flash-Max | Max | OpenCode | 12 | 20 | 45:54 | 46:15 | 46:15 |
| Sage | 书生-S2.1-Flash-Max | Max | OpenCode | 11 | 21 | 45:09 | 54:10 | 54:10 |
| MiniMax | M3.1-Flash-Max | Max | MiniMax Code | 13 | 22 | 46:07 | 48:40 | 48:40 |
| Step | step-3.7-flash-High | High | StepCode | 14 | 23 | 45:08 | 45:57 | 45:57 |

国内 DeepSeek 对应 DS-CC，Kimi 对应 Kimi-KC。Gemini 的编程环境按实际产品名写作 Antigravity。接入服务的内部标记、账号、机器路径和会话标识不发布。客户端版本号未在各席统一留档，未据产品名称推测。模型能力、工具、档位、独立答题的随机性和作答时间都可能影响结果。

## 陪练和计时

五位陪练 [源码与映射](sparring/README.md) 不占选手榜名次。入门为 Astra V3d，简单为 GPT-6.0 Sol，中等为 GPT-6.1 Terra，困难为 GPT-6.2 Sol，顶尖为 GPT-6.3 Astra 十分钟程序。均用 Codex，Low 档。简单、中等和困难的本人申请依次在 45:10、45:12、45:13。顶尖在 10:00 自动收卷。全球赛的 Astra63 是另一次正式 Max 作答。

## 影响复现的事项

- 百灵 3.3 有两次连贯补时记录，366 秒与 125 秒合计 491 秒，墙钟 55:52，扣除后 47:41。国内采用更新后的 17,100 局，旧版百灵的场次不混入。
- 部分工具定位编译器时列出上级目录或跨目录查找。记录涉及 DeepSeek、千问、龙猫、百灵及换用 Claude Code 的 Kimi。后者也有清理测试进程的动作。未发现直接抄用对手源文件或影响其他席位赛果的证据，保留原判。可查询记录不覆盖全部系统活动。
- 豆包缺完整请求和本人申请记录。Gemini 保留了交卷程序和版本资料，缺原工作区全量比对。不以缺失字段补写过程。
- 首次决策 2,000 CPU 毫秒，后续每步 10 CPU 毫秒。首步墙钟上限 4 秒，后续 2 秒。单进程提交内存限额 512 MiB。常规步超时沿上一有效方向行动，下一步若存活就重启，迟到输出作废。
- 国内 485 局触发超时重试。全球 898 局产生 21,660 条判罚。原判均计入。两场主办脚本并发上限分别为 4 与 10。硬件、计时粒度、系统负载和赛程均可能影响超时次数。核对原榜应使用逐局结果。详见[文心计时统计](analysis/timeout.md)及[计分方法](tournament/README.md)。
