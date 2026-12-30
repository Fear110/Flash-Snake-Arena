# 把正式回放渲染成三维比赛镜头

![本目录实渲，国内第 481 局第 35 至 36 步之间](example.jpg)

从仓库根目录执行，使用 Python 3.10+ 和 Blender 4.5 LTS。需要生成 MP4 时另装带 libx264 的 FFmpeg。程序从 PATH 寻找可执行文件，也可用参数 `--blender`、`--ffmpeg` 或环境变量 `BLENDER`、`FFMPEG` 指定完整路径。无需在线服务或额外 Blender 插件。

## 先试一小段

```sh
python renderer/render.py --league cn --game 481 --start 35 --end 36 --frames 3 --mode check
python renderer/render.py --league cn --game 481 --start 35 --end 36 --frames 3 --video
```

第一条构建场景并核对轨迹。第二条渲染 3 帧并生成短视频，适合检查安装。输出目录是 `local/renderer/` 下对应赛季、局号与回合范围的文件夹，包含逐帧 JPG、场记及可选的无声 MP4。默认预览为 800 × 450、3 采样。命令成功后会显示输出目录。已有 MP4 时默认不覆盖，先另存旧结果或显式指定 `--force`。

## 选镜头

```sh
python renderer/render.py --game 481 --start 35 --end 45 --frames 121 --mode final --video
python renderer/render.py --game 481 --start 35 --end 36 --frames 3 --mode bake
python renderer/render.py --game 481 --intro --mode preview --video
python renderer/render.py --league global --game 1 --start 0 --end 2 --frames 17 --mode check
python renderer/src/inspect10.py --league 国内 --game 481 --turn 35
```

- `--start` 与 `--end` 为从 0 起的原始回合，含首尾。`--frames` 为输出帧数，至少保留每回合一个格心。一般镜头 60 fps。正式拍摄为 1920 × 1080、7 采样。烘焙模式另存可打开的 Blender 动画工程并验证变换矩阵。
- `--intro` 仅用于国内 481 和 10800 两个原始开场机位，分别为 84 与 80 帧，保留 24 fps。常规镜头默认全景，`--camera X Y W PITCH AZIMUTH Z` 依次为格心、画宽、俯角、方位角与高度。角度用度，场地格距 1 米。默认 CPU，使用兼容显卡可指定 `--device OPTIX`。
- [回放索引](../replays/index.csv)标出收录的 97 局。含 Haiku 的对局目前能在网页查看完整比赛，三维模式请加 `--field-only` 只看地形与苹果。当前没有该角色的正式三维绑定。
- 绘制前按清单核对文件 SHA-256、种子、地图、座次和回合。查看逻辑见 [replay10.py](src/replay10.py)。[play10.py](src/play10.py) 驱动相机、人物、果子和光点，人物原型与收编关系由 [identity.py](src/identity.py) 跟踪。模型脚本复用 [characters/src](../characters/src/)。角色面向随原始格点变化，画面不重跑裁判。
- 开源整理采用本期 V10.1 场景和正式回放摄影代码，移除了内部工程路径及额外验收插件。此工具渲染比赛画面，不含节目的剪辑、字幕、配音及音轨。

![六张赛场地图](themes/maps.jpg)

[依赖与来源](THIRD_PARTY_NOTICES.md) · [体素图鉴](../characters/README.md) · [原始对局与重新比赛的区别](../engine/README.md)
