"""Recolour fresh voxel definitions, never the shared source meshes."""
from functools import lru_cache
import bpy
import cast3d
import voxchars
from voxkit import hex_lin
from chars_voxel import build_part

_variants = {}
_HAIR = {'head', 'hairback', 'tailL', 'tailR'}

@lru_cache(None)
def _silver(h):
    r, g, b, _ = hex_lin(h)
    y = (.2126*r + .7152*g + .0722*b)**.48
    # Lift dark hair while retaining the eyes and the original value contrast.
    v = 34 + 194*y + 34*min(1., y*4)*(1-y)
    return '#%02X%02X%02X' % (round(v*.95), round(v), round(min(255,v*1.045+4)))


def _dye(model, owner):
    if owner is None:
        for part in model.parts.values():
            for data in (part.vox, part.paint):
                for cell, h in data.items():
                    data[cell] = _silver(h)
            part.slabs = [(*s[:-1], _silver(s[-1])) for s in part.slabs]
        return
    src, dst = model.pal, voxchars.build(owner).pal
    base = dst['hair']
    dark = dst.get('hair_d', {'doubao':'#40271F','deepseek':'#173AAB'}.get(owner,base))
    high = dst.get('hair_hi',dst.get('hi','#E3FFF1'))
    ramp = {'hair':base,'hair_d':dark,'hair_hi':high,'hi':high,
            'mid':dst.get('mid',high), 'tip':dst.get('tip',{'sol':'#ECFFF6','qwen':'#B7ABFF','doubao':'#A17D65'}.get(owner,high))}
    swap = {src[k]:h for k,h in ramp.items() if k in src}
    for label in _HAIR.intersection(model.parts):
        part = model.parts[label]
        for data in (part.vox,part.paint):
            for cell,h in data.items():
                # DeepSeek's whale clip uses the exact hair RGB but sits ahead of the bangs.
                if label=='head' and cell[:3] in ((2,-4,model.hz+5),(3,-4,model.hz+5)):
                    continue
                data[cell] = swap.get(h,h)


def make(origin, owner, name):
    runner = cast3d.make(origin,name,True)
    if origin == owner:
        return runner
    key = (origin,owner)
    if key not in _variants:
        model = voxchars.build(origin)
        _dye(model, owner)
        meshes = {}
        for label in runner.parts:
            if owner is not None and label not in _HAIR:
                continue
            tmp = build_part(model.parts[label], bpy.context.scene.collection,
                             f'{origin}_{owner or "silver"}_{label}')
            meshes[label] = tmp.data
            bpy.data.objects.remove(tmp,do_unlink=True)
        _variants[key] = meshes
    for label,mesh in _variants[key].items():
        runner.parts[label].data = mesh
    return runner
