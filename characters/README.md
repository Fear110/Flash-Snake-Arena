# 闪擂 · 体素小人

![队长与跟班的斜侧预览](preview.jpg)

[署名与使用范围](CREDITS.md) · [上游许可](LICENSE.meow-ai-arena)

17 款校园造型各有独立的队长和跟班。Gemini 沿用上游的单一模型，跟班由渲染器缩放。35 个 GLB 都从这套公开代码重新导出。整套脚本可以离线工作。

## 选手和模型

回放按 `names[player.id]` 取身份，同一模型在不同局的座位会变。国内和全球答卷可能共用造型。Claude Haiku 在这一版有[校服立绘](../art/portraits/haiku.png)，没有正式三维绑定。含 Haiku 的对局可用回放查看器或渲染器的 `--field-only` 查看场地。

|角色|回放 ID|建模源文件|模型及预览|
|---|---|---|---|
|商汤|SenseNova|[`flash_sensenova_v2`](src/voxchars/flash_sensenova_v2.py)|[队长](flash_sensenova_v2/leader.glb) · [跟班](flash_sensenova_v2/mini.glb) · [正面](flash_sensenova_v2/front.png) · [斜侧](flash_sensenova_v2/angle.png) · [背面](flash_sensenova_v2/back.png)|
|DeepSeek|DeepSeek / DS-CC / DS-DSH|[`flash_deepseek_v2`](src/voxchars/flash_deepseek_v2.py)|[队长](flash_deepseek_v2/leader.glb) · [跟班](flash_deepseek_v2/mini.glb) · [正面](flash_deepseek_v2/front.png) · [斜侧](flash_deepseek_v2/angle.png) · [背面](flash_deepseek_v2/back.png)|
|豆包|Coze|[`flash_doubao_v2`](src/voxchars/flash_doubao_v2.py)|[队长](flash_doubao_v2/leader.glb) · [跟班](flash_doubao_v2/mini.glb) · [正面](flash_doubao_v2/front.png) · [斜侧](flash_doubao_v2/angle.png) · [背面](flash_doubao_v2/back.png)|
|千问|Qwen|[`flash_qwen_v2`](src/voxchars/flash_qwen_v2.py)|[队长](flash_qwen_v2/leader.glb) · [跟班](flash_qwen_v2/mini.glb) · [正面](flash_qwen_v2/front.png) · [斜侧](flash_qwen_v2/angle.png) · [背面](flash_qwen_v2/back.png)|
|智谱|GLM|[`flash_glm_v2`](src/voxchars/flash_glm_v2.py)|[队长](flash_glm_v2/leader.glb) · [跟班](flash_glm_v2/mini.glb) · [正面](flash_glm_v2/front.png) · [斜侧](flash_glm_v2/angle.png) · [背面](flash_glm_v2/back.png)|
|文心|ERNIE|[`flash_ernie_v2`](src/voxchars/flash_ernie_v2.py)|[队长](flash_ernie_v2/leader.glb) · [跟班](flash_ernie_v2/mini.glb) · [正面](flash_ernie_v2/front.png) · [斜侧](flash_ernie_v2/angle.png) · [背面](flash_ernie_v2/back.png)|
|MiniMax|MiniMax|[`flash_minimax_v2`](src/voxchars/flash_minimax_v2.py)|[队长](flash_minimax_v2/leader.glb) · [跟班](flash_minimax_v2/mini.glb) · [正面](flash_minimax_v2/front.png) · [斜侧](flash_minimax_v2/angle.png) · [背面](flash_minimax_v2/back.png)|
|混元|HY41|[`flash_hy4_v2`](src/voxchars/flash_hy4_v2.py)|[队长](flash_hy4_v2/leader.glb) · [跟班](flash_hy4_v2/mini.glb) · [正面](flash_hy4_v2/front.png) · [斜侧](flash_hy4_v2/angle.png) · [背面](flash_hy4_v2/back.png)|
|百灵|Ling|[`flash_ling_v2`](src/voxchars/flash_ling_v2.py)|[队长](flash_ling_v2/leader.glb) · [跟班](flash_ling_v2/mini.glb) · [正面](flash_ling_v2/front.png) · [斜侧](flash_ling_v2/angle.png) · [背面](flash_ling_v2/back.png)|
|小米|MiMo|[`flash_mimo_v2`](src/voxchars/flash_mimo_v2.py)|[队长](flash_mimo_v2/leader.glb) · [跟班](flash_mimo_v2/mini.glb) · [正面](flash_mimo_v2/front.png) · [斜侧](flash_mimo_v2/angle.png) · [背面](flash_mimo_v2/back.png)|
|龙猫|LongCat|[`flash_longcat_v2`](src/voxchars/flash_longcat_v2.py)|[队长](flash_longcat_v2/leader.glb) · [跟班](flash_longcat_v2/mini.glb) · [正面](flash_longcat_v2/front.png) · [斜侧](flash_longcat_v2/angle.png) · [背面](flash_longcat_v2/back.png)|
|阶跃|Step|[`flash_step_v2`](src/voxchars/flash_step_v2.py)|[队长](flash_step_v2/leader.glb) · [跟班](flash_step_v2/mini.glb) · [正面](flash_step_v2/front.png) · [斜侧](flash_step_v2/angle.png) · [背面](flash_step_v2/back.png)|
|Kimi|Kimi / Kimi-KC / Kimi-CC|[`flash_kimi_v2`](src/voxchars/flash_kimi_v2.py)|[队长](flash_kimi_v2/leader.glb) · [跟班](flash_kimi_v2/mini.glb) · [正面](flash_kimi_v2/front.png) · [斜侧](flash_kimi_v2/angle.png) · [背面](flash_kimi_v2/back.png)|
|书生|Sage|[`flash_sage_v2`](src/voxchars/flash_sage_v2.py)|[队长](flash_sage_v2/leader.glb) · [跟班](flash_sage_v2/mini.glb) · [正面](flash_sage_v2/front.png) · [斜侧](flash_sage_v2/angle.png) · [背面](flash_sage_v2/back.png)|
|Astra|rookie / elite / Astra63|[`flash_astra_v2`](src/voxchars/flash_astra_v2.py)|[队长](flash_astra_v2/leader.glb) · [跟班](flash_astra_v2/mini.glb) · [正面](flash_astra_v2/front.png) · [斜侧](flash_astra_v2/angle.png) · [背面](flash_astra_v2/back.png)|
|Sol|greedy / hard / Sol60 / Sol61 / Sol62|[`flash_sol_v2`](src/voxchars/flash_sol_v2.py)|[队长](flash_sol_v2/leader.glb) · [跟班](flash_sol_v2/mini.glb) · [正面](flash_sol_v2/front.png) · [斜侧](flash_sol_v2/angle.png) · [背面](flash_sol_v2/back.png)|
|Terra|normal / Terra61|[`flash_terra_v2`](src/voxchars/flash_terra_v2.py)|[队长](flash_terra_v2/leader.glb) · [跟班](flash_terra_v2/mini.glb) · [正面](flash_terra_v2/front.png) · [斜侧](flash_terra_v2/angle.png) · [背面](flash_terra_v2/back.png)|
|Gemini|Gemini|[`gemini`](src/voxchars/gemini.py)|[队长](gemini/leader.glb) · [正面](gemini/front.png) · [斜侧](gemini/angle.png) · [背面](gemini/back.png)|

## 复用及导出

- 每个角色目录的 `leader.json` 和 `mini.json` 保留枢轴、方块、单面着色、贴片和可选表情。用 [voxkit.py](src/voxkit.py) 的 `from_json` 读回。Gemini 只提供一份 `leader`。
- GLB 使用顶点色 `COLOR_0` 和独立刚性节点。导入后旋转头、四肢或发束即可摆姿。导出时只保留睁眼表情，未附描边和贴图。预览图由 Blender 的 EEVEE 拍摄，含反向外壳描边。坐标在建模源中为 −Y 朝前、Z 朝上，每个方块边长 0.07，GLB 按 glTF 的 Y 朝上约定导出。
- 以仓库根目录为起点，安装 Python、NumPy 即可生成和读写 JSON。导出 GLB 和拍摄预览使用 [Blender 4.5.14 LTS](https://www.blender.org/download/lts/4-5/)。导出脚本重建空场景，在独立后台进程中运行。

```python
import json
import sys
from pathlib import Path
sys.path.insert(0, 'characters/src')
import voxchars, voxkit
model = voxchars.build('flash_deepseek_v2', mini=True)
saved = json.loads(Path('characters/flash_deepseek_v2/mini.json').read_text('utf-8'))
assert model.to_json() == voxkit.from_json(saved).to_json()
print(model.parts.keys())
```

```sh
blender -b --factory-startup --python-exit-code 1 -P characters/src/export.py -- --out local/models --roles flash_deepseek_v2
```

省略 `--roles` 导出完整角色库。只导出模型和方块数据可加 `--no-preview`。查阅[署名与来源](CREDITS.md)和[依赖](THIRD_PARTY_NOTICES.md)。
