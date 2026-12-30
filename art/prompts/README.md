# 图像制作参数

[jobs.csv](jobs.csv)列出每个角色的识别特征、实际成图尺寸、两张课桌母图的尺寸和切图结果。全身立绘与 Q 版交付图中有标记 Banana3 的版本。项目留存了课桌制作要求和图像处理程序，没有留存足够的信息逐张还原生图服务的请求、种子、采样和质量设置。下文区分存档摘录和离线处理步骤。

## 课桌动作

制作记录使用的模型名为 `gemini-nano-banana-3`。留存的美术要求原文节选如下。

> 只取图一角色和服饰特征，保留发饰、特色道具、鞋，正式立绘非Q版，差异化表情，绝不能照搬DeepSeek的鲸鱼帽、蓝辫、鲸鱼书包或尾巴。图二仅用作相同木质课桌椅、镜头视角、全身比例、动作格位，鞋和桌腿不裁。背景纯绿，四格无边框无字…

这是其余角色参照 DeepSeek 课桌构图的美术要求。每人两张 2×2，按左上、右上、左下、右下的顺序排。成品收录在 [expressions](../expressions/)。原始参考图、生成中间图和未采用的试稿没有随包分发。

## 有自己的母图时

下面各命令从仓库根目录执行。填写实际的输入路径。处理坐标针对本期版面和姿势，替换构图时请一并调整。新图先检查透明边缘和桌腿间隙。

```sh
python art/tools/desk.py GLM first.jpg second.jpg --out local/glm
python art/tools/deepseek.py cheer.png proud.png upset-pair.png quiet-pair.png --out local/deepseek
python art/tools/astra.py path/to/classic --out local/astra
```

1. [desk.py](../tools/desk.py) 依据服饰和发色调整去绿边方法，参数用原始席位代号，如 `Coze`、`HY41`。用 `--help` 查看全部代号。除 DeepSeek 为两幅方图外，其余输入为 832 × 1248。
2. [deepseek.py](../tools/deepseek.py) 读取四张 832 × 1248 白底图，前两张分别为欢呼、得意，后两张各含左右两个角色姿态，依次为震惊与崩溃、沉思与犯困。用连通区域和局部蒙版分离白底，得到站姿 02–07。
3. [astra.py](../tools/astra.py) 用原立绘和经典 Astra 的两张表情图 `震惊.png`、`开心.png` 对齐五官。参考图可从[上游经典表情目录](https://github.com/chen-006/meow-ai-arena/tree/8368186ced430649a8d615022792804e96727209/art/expressions/GPT_大_Astra)核对。参考图遵从上游署名和许可。

整理时用本期留存的源图验证了 112 张课桌、6 张 DeepSeek 站姿和 3 张 Astra 近景的输出像素。仅凭已切好的成品无法复原原先的生图输入。
