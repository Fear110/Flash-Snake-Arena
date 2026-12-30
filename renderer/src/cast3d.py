"""Instanced runners for Blender 4.5. Assets: https://github.com/chen-006/meow-ai-arena
Copyright (c) 2026 meow-ai-arena contributors, MIT (see ../../LICENSE.meow-ai-arena).
角色形象设计参考：小叶子XIYZ（B 站）；美术和制作：喵了个猫了个咪了个猫。
"""
from math import sin, cos
import bpy
from mathutils import Vector
import voxchars, voxkit
import flash_cast
from chars_voxel import build_part

_cache = {}
_HEAD = {'face_open', 'hairback', 'tailL', 'tailR'}
_BODY = {'armA', 'armB', 'tail'}


def _parts(key, name, coll, mini=False):
    # First runner creates the actual upstream meshes; all followers only link data.
    ck = flash_cast.cache_key(key, mini)
    if ck in _cache:
        templates, rest, bounds, tail_rest = _cache[ck]
        parts = {}
        for label, mesh in templates.items():
            obj = bpy.data.objects.new(name + '_' + label, mesh)
            coll.objects.link(obj)
            parts[label] = obj
        return parts, rest, bounds, tail_rest
    model = voxchars.build(key, mini=mini) if flash_cast.is_flash(key) else voxchars.build(key)
    rest, parts, bounds = {}, {}, {}
    for label, part in model.parts.items():
        if label.startswith('face_') and label != 'face_open':
            continue
        parts[label] = build_part(part, coll, name + '_' + label)
        rest[label] = Vector(part.pivot) * voxkit.U
        zs = [p[2] for p in part.vox]
        if zs:
            bounds[label] = (min(zs)*voxkit.U, (max(zs)+1)*voxkit.U)
    tail_rest = getattr(model, 'tail_rest', 0.)
    _cache[ck] = ({k:v.data for k,v in parts.items()}, rest, bounds, tail_rest)
    return parts, rest, bounds, tail_rest


class Runner:
    def __init__(self, key, name, mini):
        coll = bpy.context.scene.collection
        self.root = bpy.data.objects.new(name, None)
        coll.objects.link(self.root)
        self.root.empty_display_size = .06
        self.key, self.mini = key, mini
        P, R, bounds, self.tail_rest = _parts(key, name, coll, mini)
        self.parts, self.rest = P, R
        for label, obj in P.items():
            parent = 'head' if label in _HEAD else 'body' if label in _BODY else None
            obj.parent = P[parent] if parent else self.root
            obj.location = R[label] - R[parent] if parent else R[label]
        ratio = 1.115 if mini else 1.
        P['head'].scale = (ratio,)*3
        hz = R['head'].z
        hi = max(hz+(b-hz)*ratio if k in _HEAD or k=='head' else b for k,(_,b) in bounds.items())
        self.bottom = min(bounds[k][0] for k in ('footA', 'footB'))
        self.factor = (.86 if mini else 1.45)/(hi-self.bottom)
        self.visible = None
        self.pose(0,0,0,0,0,1)

    def pose(self, x, y, z, yaw, phase, scale):
        P, R = self.parts, self.rest
        show = scale > 0
        if self.visible != show:
            for ob in P.values():
                ob.hide_render = ob.hide_viewport = not show
            self.visible = show
        if not show:
            self.root.scale = (0.,)*3
            return
        stride = sin(phase)
        hop = stride*stride
        k = self.factor * scale
        self.root.scale = (k,)*3
        self.root.rotation_euler.z = yaw
        self.root.location = (x, y, z + k*(.012 + .043*hop - self.bottom))
        P['body'].rotation_euler = (.035, .034*stride, -.075*stride)
        P['head'].location.z = R['head'].z + .021*hop
        P['head'].rotation_euler = (-.085 + .027*hop, .038*stride, .043*stride)
        for side, sign in (('A',1),('B',-1)):
            P['arm'+side].rotation_euler = (.77*stride*sign, -.13*sign, 0)
            foot = 'foot'+side
            P[foot].rotation_euler.x = -.62*stride*sign
            P[foot].location.z = R[foot].z + .033*max(0,sign*cos(phase))
        for hair in ('hairback','tailL','tailR'):
            if hair in P:
                P[hair].rotation_euler = (.053+.059*hop, .048*stride, 0)
        if 'tail' in P:
            P['tail'].rotation_euler = (self.tail_rest+.07*hop,0,.20*stride)


def make(key, name, mini=False):
    return Runner(key, name, mini)
