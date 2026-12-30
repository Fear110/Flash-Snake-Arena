# 发布材料与原赛差异

本包对应《闪擂 · 迷你军团》。参照 [meow-ai-arena 的开源范围](https://github.com/chen-006/meow-ai-arena/blob/a57b0d6648f1650ab90e2b5b0aacb4cfee815a78/docs/open-source-scope.md)整理。下表给出读者能在本地复核的材料。两季按赛季和局号共同定位，19 席国内榜与 28 席全球榜独立评分。

| 材料 | 本地入口 | 取舍和校验 |
|---|---|---|
| 题目和参赛环境 | [workspace](workspace/) · [prompts](prompts/) · [CONDITIONS](CONDITIONS.md) | 保留公共训练包 18 个非二进制原件，收录统一任务书、开场与续跑文字、实际档位和时间差异 |
| 交卷 | [bots](bots/) · [sparring](sparring/) | 两季 37 次正式上场记录对应 23 份独立源码，另有 5 份陪练。按全球回放 ID 命名，[文件指纹](engine/sources.json)可查 |
| 本地工具 | [engine](engine/) · [入口菜单](start.py) | 原版训练工具、正式六图、裁判、校验器、重打和本地挑战，无需主办方服务 |
| 结果与计分 | [results](results/) · [tournament](tournament/) | 两季 36,000 局原始赛程和用于评分的逐局结果，国内及全球积分、对位、超时、置信区间复核 |
| 逐帧回放 | [replays](replays/) | 国内 26 局，全球 71 局。代表局固定按中位数选取，另加案例与对照。浏览器播放器可离线运行 |
| 补录采访 | [interviews](interviews/) | 14 人三轮采访。剧情演绎和完整视频对白不收录 |
| 统计和源码分析 | [analysis](analysis/) · [appendix](appendix/) | 23 份程序解读、分地图统计、API 估价和两张前沿图、900 局独立实验中的四份同题答卷。异题席位只保留计算需要的占位名次 |
| 三维与美术 | [renderer](renderer/) · [characters](characters/) · [art](art/) | 六套地形、比赛摄影与角色动作脚本，35 个 GLB 和配套方块数据。19 张立绘、17 张 Q 版、36 张头像、123 张差分。保留可核实的生图参数与处理程序 |
| 音源 | [audio](audio/README.md) | 只给音乐与拟音清单 |
| 许可与依赖 | [MIT](LICENSE) · [第三方说明](THIRD_PARTY_NOTICES.md) | 保留美术和渲染器上游署名及原有许可，角色形象的权利边界见[署名说明](characters/CREDITS.md) |

## 核对下载内容

[SHA256SUMS.txt](SHA256SUMS.txt) 记录包内文件的相对路径和 SHA-256，清单自身除外。从仓库根目录执行 `python verify.py`。要核对的文件缺失或内容有变化时程序返回非零状态。用户自己生成的本地文件不参与。

## 未随包提供

只保留与比赛、公开分析和素材使用有关的文件。未附选手原始会话、思考或工具调用记录，账号、余额、服务凭据、主办台运维程序，未播内容，第三方参考图、外部依赖二进制，语音合成相关实现、配置和任何音轨，视频台本、字幕、剪辑工程和成片。此包提供离线回放及本地对战，无线上服务或投稿后台。
