"""Flash character materials and shared Blender meshes."""
from functools import lru_cache

import bpy
import cast3d
import flash_cast
import cheer as victory
import variants
import voxchars
from chars_voxel import build_part


_GEMINI = {'blue': 'hair', 'vio': 'mid', 'pink': 'tip', 'hi': 'hair_hi'}
_ALIASES = {
    'gemini': _GEMINI, 'gemini_s': _GEMINI,
    'grok': {'gold': 'hair', 'gold_d': 'hair_d'},
    'kimi': {'shade': 'hair_d'},
    'deepseek': {'hi': 'hair_hi'},
}
_HAIR = {'head', 'hairback', 'tailL', 'tailR'}
_TONES = {'hair', 'hair_d', 'hair_hi', 'mid', 'tip'}


@lru_cache(None)
def _palette(key):
    aliases = _ALIASES.get(key, {})
    return {aliases.get(k, k): rgb for k, rgb in voxchars.mod(key).PAL.items()
            if k in _TONES or k in aliases}


def _protected(key, cell, hz):
    x, y, z = cell[:3]
    if flash_cast.is_flash(key):
        return flash_cast.protected_cell(key, cell)
    if key == 'deepseek':  # whale clip
        return y == -4 and x in (2, 3) and z == hz + 5
    if key == 'kimi':      # silver crown, same RGB as hair shadow
        return z >= hz + 7
    if key in ('gemini', 'gemini_s'):  # cat ears, not the side buns
        return z >= hz + 7
    return False


def _dye(model, origin, owner):
    if owner is None:
        variants._dye(model, None)  # original V3 silver, including painted faces and slabs
        return
    dst = _palette(owner)
    base = dst['hair']
    high = dst.get('hair_hi', dst.get('tip', {'sol': '#ECFFF6'}.get(owner, base)))
    ramp = dict(hair=base, hair_hi=high, mid=dst.get('mid', high),
                hair_d=dst.get('hair_d', {'doubao': '#40271F', 'deepseek': '#173AAB'}.get(owner, base)),
                tip=dst.get('tip', {'qwen': '#B7ABFF', 'doubao': '#A17D65'}.get(owner, high)))
    swap = {rgb: ramp[tone] for tone, rgb in _palette(origin).items()}
    for label in _HAIR.intersection(model.parts):
        part = model.parts[label]
        for layer in (part.vox, part.paint):
            for cell, rgb in layer.items():
                if rgb in swap and not (label == 'head' and _protected(origin, cell, model.hz)):
                    layer[cell] = swap[rgb]
        part.slabs = [s if label == 'head' and flash_cast.protected_slab(origin, s)
                      else (*s[:-1], swap.get(s[-1], s[-1])) for s in part.slabs]


@lru_cache(None)
def _meshes(origin, owner, mini=False):
    model = voxchars.build(origin, mini=mini) if flash_cast.is_flash(origin) else voxchars.build(origin)
    _dye(model, origin, owner)
    meshes = {}
    for label, part in model.parts.items():
        if owner is not None and label not in _HAIR:
            continue
        if label.startswith('face_') and label != 'face_open':
            continue
        tmp = build_part(part, bpy.context.scene.collection, f'{origin}_{owner}_{label}')
        meshes[label] = tmp.data
        bpy.data.objects.remove(tmp, do_unlink=True)
    return meshes


def make(originKey, ownerKey, name, mini=False):
    runner = cast3d.make(originKey, name, mini)
    if originKey != ownerKey:
        for label, mesh in _meshes(originKey, ownerKey, mini and flash_cast.is_flash(originKey)).items():
            runner.parts[label].data = mesh
    return runner


def cheer(runner, j, seconds):
    victory.apply(runner, j, seconds)
