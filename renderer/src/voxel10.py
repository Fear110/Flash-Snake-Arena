"""V10 surface primitives derived from the approved R3/场地/field3.py (MD5 d178e4116406f63daac706c54a1b31b3).
Independent of the teaching map. See arena10.py for the official replay adapter.
"""
from functools import lru_cache
from math import cos, sin, floor
from random import Random

import bpy
import numpy as np

from spec10 import SEA, PREFIX, PITCH_MM, RIM_MM, FLAT_MM, BEVEL_MM, APPLE_PIXEL_MM
_ATTR = PREFIX+'Pigment'


@lru_cache(None)
def _rgb(code):
    if isinstance(code, tuple):
        return code
    v = (int(code[i:i+2], 16) / 255 for i in (0, 2, 4))
    return tuple(c/12.92 if c <= .04045 else ((c+.055)/1.055)**2.4 for c in v) + (1.,)


def _tint(code, factor):
    c = _rgb(code)
    return (c[0]*factor, c[1]*factor, c[2]*factor, 1.)


def _mat(role):
    name = PREFIX + role
    m = bpy.data.materials.get(name)
    if m is None:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        bs = m.node_tree.nodes.get('Principled BSDF')
        col = m.node_tree.nodes.new('ShaderNodeVertexColor')
        col.layer_name = _ATTR
        col.location = (-450, 300)
        m.node_tree.links.new(col.outputs['Color'], bs.inputs['Base Color'])
        bs.inputs['Roughness'].default_value = {'Sea': .56, 'Fruit': .64, 'Magma':.76}.get(role, .91)
        bs.inputs['Specular IOR Level'].default_value = .17 if role != 'Sea' else .24
        if role=='Magma':
            m.node_tree.links.new(col.outputs['Color'], bs.inputs['Emission Color'])
            bs.inputs['Emission Strength'].default_value=.36
    return m


def _new_collection(label):
    c = bpy.data.collections.new(PREFIX + label)
    bpy.context.scene.collection.children.link(c)
    return c


class _Batch:
    """Palette baked per polygon corner; all colours share one draw material."""
    def __init__(self):
        self.v, self.f, self.c = [], [], []

    def verts(self, points):
        i = len(self.v)
        self.v.extend(points)
        return list(range(i, len(self.v)))

    def face(self, ids, c):
        self.f.append(ids)
        self.c.append(_rgb(c))

    def band(self, a, b, c):
        for i in range(len(a)):
            self.face((a[i-1], a[i], b[i], b[i-1]), c[i] if isinstance(c, list) else c)

    def box(self, x, y, z, w, d, h, c, top=None, lean=0):
        pts = [(x-w/2, y-d/2), (x+w/2, y-d/2), (x+w/2, y+d/2), (x-w/2, y+d/2)]
        a = self.verts((u,v,z) for u,v in pts)
        b = self.verts((u+lean,v,z+h) for u,v in pts)
        self.face(a[::-1], c)
        self.band(a,b,c)
        self.face(b,top or c)

    def finish(self, label, coll, role='Matte'):
        if not self.v:
            return None
        name = PREFIX + label
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.v, [], self.f)
        # Blender can reorder a polygon's loop indices, but not the face order.
        a = mesh.color_attributes.new(name=_ATTR, type='FLOAT_COLOR', domain='CORNER')
        sizes = np.fromiter(map(len, self.f), np.int32)
        values = np.repeat(np.asarray(self.c, dtype=np.float32), sizes, axis=0)
        a.data.foreach_set('color', values.ravel())
        mesh.materials.append(_mat(role))
        mesh.update()
        ob = bpy.data.objects.new(name, mesh)
        coll.objects.link(ob)
        return ob

    def finish_boxes(self, label, coll, role='Matte'):
        # The audit kernel certifies at most 256 shells in a single mesh.
        # Split only box populations (deterministic 8 verts / 6 faces per shell).
        for index,k in enumerate(range(0, len(self.v)//8, 240)):
            b = _Batch()
            b.v = self.v[8*k:8*(k+240)]
            b.f = [tuple(v-8*k for v in f) for f in self.f[6*k:6*(k+240)]]
            b.c = self.c[6*k:6*(k+240)]
            yield b.finish(label+('-%02d'%index if index else ''),coll,role)


def _fruit():
    # One connected pixel sculpture: keep only the outer skin of occupied cells.
    # Profile rows are left-to-right half widths of each fruit slice, viewed
    # along the camera's -Y axis. The two shoulders notch below the stem.
    blocks = {}
    for z, (wx,wy) in enumerate(((3,2),(4,3),(5,4),(6,4),(6,5),(6,5),(6,5),
                                 (6,5),(6,4),(5,4),(4,3))):
        for x in range(-wx,wx+1):
            depth = wy - max(0, abs(x)-wx+2)
            for y in range(-depth,depth+1):
                if z==10 and abs(x)<2 and abs(y)<3 or z==9 and x==0 and abs(y)<2:
                    continue
                color = ('B90D31' if z<2 else 'DB102C' if z<4 else 'F61D31' if z<8 else 'FF3830')
                if (x,z) in {(-4,7),(-4,8),(-3,8),(-3,9),(-2,9)} and y<=-3:
                    color = 'FFD79B' if z>7 else 'FF8960'
                if z>=8 and abs(x)<=1 and abs(y)<=1:
                    color='971227'
                blocks[x,y,z] = color
    for z in range(9,15):
        for x in ((-1,0) if z<13 else (-2,-1)):
            for y in (0,1):
                blocks[x,y,z] = '63301A' if z<14 else '9B5B29'
    for x,lo,hi in ((1,11,12),(2,11,13),(3,12,14),(4,12,14),(5,13,14),(6,14,14)):
        for y in range(-1 if 2<=x<=5 else 0, 3 if 2<=x<=5 else 2):
            for z in range(lo,hi+1):
                blocks[x,y,z] = ('9DE32B' if z==hi and y<=0 else '57BD21' if z==hi else '168436')
    obj = _Batch()
    _skin(obj,blocks,(0,0,0),tuple(v/PITCH_MM for v in APPLE_PIXEL_MM))
    return obj


def _skin(obj, blocks, origin, scale):
    """Shared outward skin for stepped forms. Never stack hidden cube faces."""
    ox,oy,oz = origin
    sx,sy,sz = scale
    table = {}
    offsets = ((-1,0,0),(1,0,0),(0,-1,0),(0,1,0),(0,0,-1),(0,0,1))
    cube = ((0,0,0),(1,0,0),(1,1,0),(0,1,0),(0,0,1),(1,0,1),(1,1,1),(0,1,1))
    faces = ((3,0,4,7),(1,2,6,5),(0,1,5,4),(2,3,7,6),(3,2,1,0),(4,5,6,7))
    for (x,y,z),c in blocks.items():
        for (dx,dy,dz),f in zip(offsets,faces):
            if (x+dx,y+dy,z+dz) in blocks:
                continue
            ids = []
            for i in f:
                u,v,w = cube[i]
                key = (x+u,y+v,z+w)
                if key not in table:
                    table[key] = len(obj.v)
                    obj.v.append((ox+(x+u-.5)*sx,oy+(y+v-.5)*sy,oz+(z+w)*sz))
                ids.append(table[key])
            obj.face(ids, c)


def apple(name,coll=None):
    """Return one independent object at (0,0,0); set its location in world XYZ."""
    if coll is None:
        coll = bpy.context.scene.collection.children.get(PREFIX+'Apples') or _new_collection('Apples')
    label = str(name).removeprefix(PREFIX)
    data = bpy.data.meshes.get(PREFIX+'AppleSkin')
    if data is None:
        ob = _fruit().finish('AppleSkin', coll, 'Fruit')
        ob.name = PREFIX + label
    else:
        ob = bpy.data.objects.new(PREFIX+label, data)
        coll.objects.link(ob)
    return ob


def _tile(b, x, y, h, grass, snow, rim, rng, inferno=False):
    # 9x9 pixel inlays, 13 mm chamfer, vertical exposed soil/sand strata.
    # The contact surface and its pixel freckles are a single flush tessellation.
    n = 9 if rim else 7
    def ring(r,z):
        return b.verts((x+r*(2*i/n-1), y+r*(2*j/n-1), z) for i,j in edge)
    edge = ([(i,0) for i in range(n)] + [(n,i) for i in range(n)] +
            [(n-i,n) for i in range(n)] + [(0,n-i) for i in range(n)])
    rad=FLAT_MM/(2*PITCH_MM)
    top = b.verts((x+rad*(2*i/n-1), y+rad*(2*j/n-1), h)
                  for j in range(n+1) for i in range(n+1))
    marks = {}
    for _ in range(rng.randrange(3,7)):
        u,v = rng.randrange(n-1), rng.randrange(n)
        color = _tint(grass,rng.choice((.89,1.08) if snow else (.81,1.15,1.23)))
        marks[u,v] = color
        if rng.random()<.37:
            marks[u+1,v] = color
    for j in range(n):
        for i in range(n):
            k = top[j*(n+1)+i]
            b.face((k,k+1,k+n+2,k+n+1),marks.get((i,j),grass))
    prev = [top[j*(n+1)+i] for i,j in edge]
    zrim = ring(RIM_MM/(2*PITCH_MM),h-BEVEL_MM/PITCH_MM)
    b.band(zrim,prev,_tint(grass,1.06))
    prev = zrim
    strata = [(-.095, 'D0E7FA' if snow else '70AE42'),
              (-.170, 'ACCBE7' if snow else '539138'),
              (-.236, '779ABA' if snow else '915633'),
              (-.310, '678FB2' if snow else 'BE7544'),
              (-.412, '719ABC' if snow else 'D09356'),
              (-.505, '4E799A' if snow else 'B36B43'),
              (-.558, '7BBCDC' if snow else 'EBAB64'),
              (SEA, 'B9E8F5' if snow else 'FFDD98')] if rim else [(SEA, '92AFCA' if snow else '558439')]
    if inferno:
        layers=('985259','6F3E54','50334E','3F2B45','663653','AC4840','EF653B','FFAE46')
        strata=[(z,layers[k]) for k,(z,c) in enumerate(strata)]
    for level,(z,c) in enumerate(strata):
        now = ring(RIM_MM/(2*PITCH_MM),z)
        if rim:
            palette = []
            for i in range(len(now)):
                j = level
                if 0<level<7 and rng.random()<.3:
                    j += rng.choice((-1,1))
                palette.append(_tint(strata[j][1],rng.choice((.86,1.,1.,1.,1.1))))
            b.band(now,prev,palette)
        else:
            b.band(now,prev,c)
        prev = now
    p = b.verts([(x,y,SEA)])[0]
    for i in range(len(prev)):
        b.face((p,prev[i],prev[i-1]),strata[-1][1])


def _rock(b,x,y,h,snow,rng):
    # Blue slate with mineral chips: a broken corner, inset foot and pale top.
    vox = {}
    slope = rng.choice((-1,1))
    for i in range(-5,6):
        for j in range(-5,6):
            r = max(abs(i),abs(j)); q = abs(i)+abs(j)
            if q>8 or slope*i-j>7: continue
            zh = 10 - (r==5) - (q>=7) - (slope*i-j>5) - (i*slope>=3 and j<1)
            for k in range(zh):
                if k==0 and (r==5 or q>7): continue
                t = rng.random()
                c = ('334250' if k==0 else '435667' if k<3 else
                     '5A6D7D' if k<6 else '6E8194' if k<8 else '8E9FB1')
                if k==zh-1:
                    c = 'F6FCFF' if snow else ('9DAEBE' if zh>8 else '798FA1')
                elif snow and k>6:
                    c = 'ABC6DC'
                elif k<2 and t<.14:
                    c = '668557' if not snow else '6694B1'
                elif k==4 and j<0 and -4<=slope*i<0:
                    c = '495663'
                vox[i,j,k] = _tint(c,rng.choice((.82,1.,1.,1.,1.,1.12,1.25)))
    _skin(b,vox,(x,y,h),(.079,.077,.085))


def _grass(b,x,y,h,snow,rng,size=1):
    # Roots stand on the tile. Blades fan outward, not through their neighbours.
    shades = ('97B6CD','BDD8E8','C3DDE9') if snow else ('609F32','76B53B','A4CE3D','C2E659')
    for i in (-1,0,1):
        c = rng.choice(shades)
        b.box(x+i*.051*size,y+(i==0)*.012*size,h,.038*size,.047*size,
              (.122 if i==0 else .077)*size*rng.uniform(.8,1.12),c,_tint(c,1.24),i*.028*size)


def _flower(b,x,y,h,snow,rng,size,palette=None):
    c = rng.choice(palette or (('FFEFC2','FFD965','EDD5FF') if not snow else ('99C5E2','EBDCFB')))
    vox = {(0,0,0):'477F3D',(0,0,1):'629B3C',(0,0,2):'679B37',(0,0,3):'FFD033',
           (1,0,1):'98C941',(-1,0,3):c,(1,0,3):c,(0,1,3):c,(0,-1,3):c}
    _skin(b,vox,(x,y,h),(.057*size,.057*size,.052*size))


def _tree(b,x,y,z,snow,kind,size,rng):
    # Three silhouettes: an orchard dome, a tiered spruce, a flowering cherry.
    # Each crown and trunk is a single voxel solid, not a cloud of cubes.
    cells = {}
    pine = kind==1 or snow
    leaves = (('235D60','29716D','39867A','419986','6CBC90') if pine else
              ('995165','CE6D73','EC8A91','FAABB0','FFD3AB') if kind==2 else
              ('356F39','428D39','64AE39','86C443','ACD650'))
    profile = (3,3,2,2,1,2,2,1,1,0,0) if pine else (2,3,3,3,3,2,1)
    trunk = 3 if pine else 4
    for k in range(trunk):
        cells[0,0,k] = ('6B4128','895333','995E3B','694632')[k]
    for k,r in enumerate(profile):
        for u in range(-r,r+1):
            for v in range(-r,r+1):
                q=abs(u)+abs(v)
                if q>r+(r>1) or (r>=2 and q>r and v>0 and u<0):
                    continue
                if pine:
                    idx = (0,1,2,2,3,1,2,3,3,4,4)[k]
                else:
                    idx = (0,1,1,2,3,3,4)[k]
                cells[u,v,trunk+k] = _tint(leaves[idx],rng.choice((.88,1.,1.,1.,1.12,1.24)))
    for (u,v,k) in cells:
        if k<trunk or (u,v,k+1) in cells:
            continue
        if snow:
            cells[u,v,k] = rng.choice(('D1EDFF','E9FAFF','F9FEFF'))
        elif not pine and rng.random()<.16:
            cells[u,v,k] = 'FFE2BC' if kind==2 else 'D1E65C'
    _skin(b,cells,(x,y,z),(.203*size,.203*size,(.184 if pine else .207)*size))


def _ocean(water,glints,land,shores,ramp,foam,inferno=False):
    # Raster the distance to *cell boxes*, not just grid-centre distance: the
    # turquoise shelf follows all four sides of every inlet and satellite island.
    left = min(p[0] for p in land)-12
    south = -max(p[1] for p in land)-11
    nx = (max(p[0] for p in land)+12-left)*4
    ny = (-min(p[1] for p in land)+11-south)*4
    xs = np.arange(nx+1)*.25+left
    ys = np.arange(ny+1)*.25+south
    xx = (xs[1:]+xs[:-1])*.5; yy = (ys[1:]+ys[:-1])*.5
    d = np.full((ny,nx),16.)
    for x,y,r in shores:
        dx = np.maximum(abs(xx-x)-r,0.)**2
        dy = np.maximum(abs(yy-y)-r,0.)**2
        # Limit updates to the 4 BU near-field; the outer colour is constant.
        u=slice(max(0,int((x-r-left-4)*4)),int((x+r-left+4)*4)+1)
        v=slice(max(0,int((y-r-south-4)*4)),int((y+r-south+4)*4)+1)
        np.minimum(d[v,u],dx[None,u]+dy[v,None],out=d[v,u])
    d = np.sqrt(d)
    rng = Random(58841)
    # A single closed ocean mesh. Outer ring is padded for whip pans & cutaways.
    xs[0]-=85;xs[-1]+=85;ys[0]-=85;ys[-1]+=85
    ids=water.verts((x,y,SEA) for y in ys for x in xs)
    base = [_rgb(c) for c in ramp]
    for j in range(ny):
        for i in range(nx):
            k = ids[j*(nx+1)+i]
            v = d[j,i]
            v1 = v*(1+(.065*cos(i*.91+j)+.073*sin(i*.29+j*1.07)))
            t = sum(v1>q for q in (.19,.44,.83,1.22,1.95,3.32))
            tone = 1+.035*sin(.178*i+1.56*j)+.026*sin(.65*i-.58*j)+rng.uniform(-.018,.018)
            if inferno:
                tone+=.12*sin(.7*j+.2*i)*sin(.75*i-.48*j)
            c = _tint(base[t],tone)
            water.face((k,k+1,k+nx+2,k+nx+1),c)
            if not v or i in (0,nx-1) or j in (0,ny-1): continue
            x,y=xx[i],yy[j]
            if v<=.16:
                if rng.random()>.67: continue
                # Short horizontal or vertical foam marks follow the local shore.
                orient = d[j+1,i]==0 or d[j-1,i]==0
                length = rng.uniform(.076,.24);width = rng.uniform(.037,.108)
                w,l = (length,width) if orient else (width,length)
                offset = rng.uniform(-.056,.047)
                glints[0].box(x+(0 if orient else offset),y+(offset if orient else 0),
                              SEA,w,l,.009,foam[0] if rng.random()<.65 else foam[1])
            elif v>.38 and i%3==1 and j%2 and rng.random()<.21:
                grade = rng.random()
                b=glints[1+(i+j)%2]
                c = (foam[1] if grade<.09 else foam[2] if grade<.29 else _tint(base[t],1.32))
                w = rng.uniform(.115,.415);l=rng.uniform(.036,.092)
                b.box(x,y,SEA,w,l,.011,c)
                if grade<.32:
                    b.box(x+.115,y+.092,SEA,.092,.062,.017,_tint(c,1.19))
                elif grade>.89:
                    b.box(x-.104,y-.104,SEA,.15,.06,.014,_tint(base[t],1.22))
    border = ([(i,0) for i in range(nx)]+[(nx,j) for j in range(ny)]+
              [(nx-i,ny) for i in range(nx)]+[(0,ny-j) for j in range(ny)])
    up = [ids[j*(nx+1)+i] for i,j in border]
    dn = water.verts((xs[i],ys[j],SEA-.4) for i,j in border)
    water.band(dn,up,base[-1])
    mid=water.verts([((xs[0]+xs[-1])/2,(ys[0]+ys[-1])/2,SEA-.4)])[0]
    for i in range(len(dn)):
        water.face((mid,dn[i],dn[i-1]),base[-1])

