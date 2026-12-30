# 角色来源与使用说明

《闪擂》校园版按照各角色的校园立绘制作体素队长和小跟班。人物外观、模型 ID 与造型的对应关系见[角色图集](../art/README.md)和[体素索引](README.md)。

## meow-ai-arena 上游素材署名

以下署名对应下文列出的上游组件和角色素材。校园版新增内容由《闪擂》项目另行制作。

角色形象设计参考：小叶子XIYZ（B 站）

美术和制作：喵了个猫了个咪了个猫

https://github.com/chen-006/meow-ai-arena

Copyright (c) 2026 meow-ai-arena contributors

使用上游角色与相关衍生成果时，请保留以上署名、仓库链接和 [MIT 许可原文](LICENSE.meow-ai-arena)。

- 体素工具参照并复用 [meow-ai-arena 的建模与渲染模块](https://github.com/chen-006/meow-ai-arena/tree/81c4b2797e4e488c4e98c51453d847347effd25b/boomerang/renderer/src)。`src/voxkit.py`、`geom.py`、`scene_lib.py`、Gemini 造型和部分装配导出函数来自该体系。本包精简了装配接口，增加校园角色注册表、独立的跟班模型、成对展示和批量导出。
- 立绘参考资料见上游[美术说明](https://github.com/chen-006/meow-ai-arena/tree/main/art)和[角色设计来源](https://github.com/chen-006/meow-ai-arena/blob/main/characters/CREDITS.md)。Astra 表情采用上游[经典版](https://github.com/chen-006/meow-ai-arena/tree/8368186ced430649a8d615022792804e96727209/art/expressions/GPT_大_Astra)与本期校服版合成。本包未分发经典母图、早期头像、官方商标图包和第三方设计原图。

## 形象及名称的权利边界

- 角色名、公司名、发饰中的标识和品牌形象用于说明角色所代表的模型。豆包的原形象等权利归各自权利人，不表示相关公司参与、认可或授权本项目。项目许可不授予商标或品牌背书权。
