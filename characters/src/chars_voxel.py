"""Voxel mesh adapter, extracted from meow-ai-arena. See ../CREDITS.md."""
import bpy
import numpy as np
from mathutils import Matrix, Vector

import voxkit as VK
from geom import MeshBuilder
from scene_lib import hexc, NB, _MATS, _objcol

OUTLINE_W = float(__import__("os").environ.get("DART_VOX_OUTLINE", "0.0125"))          # 深色描边的宽度（角色局部单位；一个方块 0.07）
TEAM_W = 0.024              # 4v4：深色描边外那圈队伍色
TEAM_PARTS = ("body", "head", "hairback", "tailL", "tailR", "tail")
VOX_EMIT = 0.16             # 自发光一点点：背光面不发灰，颜色保持干净
OUTLINE_COL = np.array(hexc("#2E2238"))


def mat_vox():
    if 'vox' in _MATS:
        return _MATS['vox']
    m = bpy.data.materials.new("M_vox")
    nb = NB(m)
    col = _objcol(nb, nb.out(nb.attr('col'), 'Color'))
    p = nb.principled(col, rough=0.92, spec=0.04, emission=col, emis_strength=VOX_EMIT)
    nb.output(p)
    _MATS['vox'] = m
    return m


def build_part(part, coll, name, team=None, width=OUTLINE_W):
    d = part.mesh(outline_w=width if part.outline else 0.0)
    mb = MeshBuilder()
    mb.add(d["V"], d["F"], 0, vcolors=d["C"], smooth=False)
    if "OV" in d:
        oc = d["OC"] * 0.2 + OUTLINE_COL * 0.8
        oc[:, 3] = 1.0
        mb.add(d["OV"], d["OF"], 1, vcolors=oc, smooth=False)
        if team is not None:
            d2 = part.mesh(outline_w=width + TEAM_W)
            mb.add(d2["OV"], d2["OF"], 1, vcolors=np.tile(team, (len(d2["OV"]), 1)), smooth=False)
    ob = mb.build(name, [mat_vox(), mat_outline()], coll)
    ob.location = tuple(np.array(part.pivot) * VK.U)
    return ob


def mat_outline():
    if 'outline' in _MATS:
        return _MATS['outline']
    m = bpy.data.materials.new("M_outline")
    nb = NB(m)
    col = _objcol(nb, nb.out(nb.attr('col'), 'Color'))
    em = nb.node("ShaderNodeEmission")
    nb.link(col, em.inputs['Color'])
    em.inputs['Strength'].default_value = 1.0
    nb.output(em)
    m.use_backface_culling = True
    try:
        m.use_backface_culling_shadow = True
    except Exception:
        pass
    _MATS['outline'] = m
    return m
