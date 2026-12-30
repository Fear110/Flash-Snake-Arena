"""胜者欢呼层。每帧在 Runner.pose 后调用，时间为胜利后的秒数。
Motion reference: meow-ai-arena boomerang/renderer/src/pose.py (MIT).
"""
from math import sin, cos, pi, exp
import bpy
import voxchars
import flash_cast
from chars_voxel import build_part

_faces = {}


def _happy(runner):
    # All rigs use identical open/happy pivots. Swap this instance only.
    key = runner.key
    ck = flash_cast.cache_key(key, runner.mini)
    if ck not in _faces:
        model = voxchars.build(key, mini=runner.mini) if flash_cast.is_flash(key) else voxchars.build(key)
        part = model.parts.get('face_happy')
        if part is None:
            return
        tmp = build_part(part, bpy.context.scene.collection, 'victory_' + key)
        _faces[ck] = tmp.data
        bpy.data.objects.remove(tmp, do_unlink=True)
    face = runner.parts['face_open']
    if not hasattr(runner, '_cheer_face'):
        runner._cheer_face = face.data
    if face.data != _faces[ck]:
        face.data = _faces[ck]


def apply(runner, j, seconds):
    if not runner.visible:
        return
    P = runner.parts
    u = seconds - .23 - (0 if j == 0 else .04 + .028*((j*5) % 6))
    if u <= 0:
        P['armA'].scale.z = P['armB'].scale.z = 1.
        if hasattr(runner, '_cheer_face'):
            P['face_open'].data = runner._cheer_face
        return
    _happy(runner)
    w = min(1., u/.18)
    w = w*w*(3-2*w)
    p = (u/.48) % 1.
    jump = sin(pi*p)
    land = exp(-9*p) + exp(-9*(1-p))
    sway = sin(pi*u/.48)
    root = runner.root
    k = root.scale.z
    height = k / runner.factor
    root.location.z += height * w * (.35 if not j else .245) * jump
    root.scale.z *= 1 + w*(.085*jump - .155*land)
    root.scale.x = root.scale.y = k*(1 + w*(.092*land-.043*jump))
    def rotate(part,x,y,z):
        ob=P[part]
        ob.rotation_euler=tuple(a+(b-a)*w for a,b in zip(ob.rotation_euler,(x,y,z)))
    rotate('body',-.055,.027*sway,0)
    rotate('head',-.22-.062*jump,.066*sway,.085*sway)
    for side,sign in [('A',1),('B',-1)]:
        arm='arm'+side
        # Broad V, hands just forward of the ears so even the big heads read.
        rotate(arm,-.31,-sign*(2.10+.24*jump+.065*sign*sway),0)
        P[arm].scale.z=1+.22*w
        foot='foot'+side
        rotate(foot,.28*jump*sign,-.21*jump*sign,0)
        P[foot].location.z += w*(runner.rest[foot].z-P[foot].location.z)
    for name in ('tailL','tailR','hairback'):
        if name in P:
            rotate(name,.15*jump,.10*sway,.08*cos(2*pi*p))
