"""正式比赛 V10 · real frames only. Add this directory to sys.path before importing.

    field = build(frame)       # no actor, food, camera, light or renderer changes
    field.update(next_frame)   # wall pool + current food, neutral and players data
    ob = field.apple('A0')     # independent object / shared mesh; base centre at 0
    ob.location = field.world(x, y)
    field.animate(seconds)     # deterministic ripples, no game-state updates

Do not append the static review snapshot to another match. Build once per scene.
"""
import math
from pathlib import Path
from random import Random
import sys

_HERE=str(Path(__file__).resolve().parent)
if _HERE not in sys.path:
    sys.path.insert(0,_HERE)
import spec10 as S
from replay10 import check_map, load_match, read_frame, read_json, snapshot, template

PREFIX, SEA = S.PREFIX, S.SEA
VERSION='10.1'
_current = None

def sample_frame(map_id):
    """Actual domestic turn zero archived for review, never a substitute for another game."""
    mid=template(map_id)['id']
    path=S.INDEX/'首帧'/f'{mid}.json'
    return read_json(path)['frame'] if path.is_file() else read_frame('国内',S.SAMPLE[mid])

def height(x,y):
    return _current.height(x,y) if _current is not None else S.level(x,y)

def apple(name):
    if _current is not None:
        return _current.apple(name)
    import voxel10
    return voxel10.apple(name)

def animate(seconds):
    if _current is not None:
        _current.animate(seconds)

def build(frame):
    global _current
    _current = Arena(frame)
    return _current

class Arena:
    def __init__(self,frame):
        import bpy, voxel10 as V
        self.v=V
        if abs(bpy.context.scene.unit_settings.scale_length-1.)>1e-6:
            raise ValueError('正式地图需 1 BU=1 m=1 格；请调用方先设置单位')
        d=snapshot(frame)
        self.id=d['id'];self.island=d['island'];self.theme=d['theme'];self.size=d['size']
        self.land=d['land'];self.sea=d['sea'];self.starts=d['starts']
        self.collection=V._new_collection(self.id)
        self.collection['map_id']=self.id; self.collection['island']=self.island
        self.collection['logic']='grid(x,y) -> world(x,-y,height); 1 BU = 1000 mm'
        self.collection['shore_only']='Outer islets are scenery, not walkable cells'
        self._walls={};self._waves=[];self._fruit=None;self._support={}
        self._palette=palette(self.id)
        self._stage()
        self.update(frame)

    def height(self,x,y):
        """Top at the logical grid centre. Outside land, return the actual waterline."""
        i,j=math.floor(x+.5),math.floor(y+.5)
        return S.level(i,j) if (i,j) in self.land else SEA

    def world(self,x,y):
        return (x,-y,self.height(x,y))

    def apple(self,name):
        if self._fruit is None:
            self._fruit=self.v._new_collection('Food-'+self.id)
        return self.v.apple(name,self._fruit)

    def animate(self,seconds):
        for obj in self._waves:
            i=obj['ripple_group']
            obj.location.x=.055*math.sin((1.1+.24*i)*seconds)*(-1 if i==1 else 1)
            obj.location.y=.018*math.sin(1.4*seconds*i)

    def update(self,frame):
        """Synchronize terrain, never spawn missing actors or supply guessed fruit.
        Replay fields remain in grid space. world() converts one pair to Blender XYZ.
        """
        d=snapshot(frame)
        if (d['id'],d['land'],d['starts'])!=(self.id,self.land,self.starts):
            raise ValueError('切换赛场或模式请在独立场景重新 build(frame)')
        self.walls=frozenset(d['walls']);self.food=d['food'];self.neutral=d['neutral']
        self.players=d['players'];self.turn=d['turn'];self.events=d['events']
        for xy in self.walls-self._walls.keys():
            x,y=xy;b=self.v._Batch()
            self.v._rock(b,0,0,0,self.theme=='snow',Random(f'wall:{x}:{y}'))
            ob=b.finish(f'Wall-{x}-{y}',self.collection)
            ob.location=self.world(x,y);self._walls[xy]=ob
        for xy,ob in self._walls.items():
            ob.hide_render=ob.hide_viewport=xy not in self.walls
        return d

    def _stage(self):
        V=self.v; cfg=self._palette; coll=self.collection
        snow=self.theme=='snow'; hot=self.theme=='inferno'
        boards=[];shores=[]
        for k,xy in enumerate(sorted(self.land)):
            x,y=xy
            if k%180==0:
                boards.append(V._Batch())
            b=boards[-1];rng=Random(f'V10:{self.id}:{x}:{y}')
            h=self.height(x,y)
            base=cfg['tiles'][(x+y)&1]
            col=V._tint(base,rng.uniform(.965,1.035)*(1+.032*math.sin(.41*x-.65*y)))
            rim=any((x+i,y+j) not in self.land for i,j in ((0,1),(0,-1),(1,0),(-1,0)))
            V._tile(b,x,-y,h,col,snow,rim,rng,inferno=hot)
            shores.append((x,-y,.5))
        for i,b in enumerate(boards):
            ob=b.finish(f'Board-{i:02}',coll);ob['cells']=min(180,len(self.land)-180*i)
            ob['cell_centers']=';'.join(f'{x},{y}' for x,y in sorted(self.land)[180*i:180*(i+1)])
            self._support[ob.name]=['Ocean']
            # Group herbs by support, never join cross-support disconnected pieces.
            grasses=V._Batch();flowers=V._Batch()
            for x,y in sorted(self.land)[180*i:180*(i+1)]:
                h=self.height(x,y);rng=Random(f'Verdure:{self.id}:{x}:{y}')
                rim=any((x+u,y+v) not in self.land for u,v in ((0,1),(0,-1),(1,0),(-1,0)))
                if self.theme=='meadow':
                    if rng.random() < (.88 if rim else .38):
                        u,v = rng.choice((-.368,.368)),rng.choice((-.368,.368))
                        V._grass(grasses,x+u,-y+v,h,False,rng,rng.uniform(.64,1.05))
                        if rng.random()<(.55 if rim else .14):
                            V._flower(flowers,x-u,-y+v,h,False,rng,rng.uniform(.75,1.07),cfg['petals'])
                else:
                    from biomes10 import ground_cover
                    ground_cover(self,x,-y,h,rim,rng,grasses,flowers)
            for g in grasses.finish_boxes(f'Brush-{i:02}',coll):
                self._support[g.name]=[ob.name.removeprefix(PREFIX)]
            f=flowers.finish(f'Flowers-{i:02}',coll)
            if f:self._support[f.name]=[ob.name.removeprefix(PREFIX)]
        self._islands(shores)
        water=V._Batch();glints=[V._Batch() for i in range(3)]
        V._ocean(water,glints,self.land,shores,cfg['sea'],cfg['foam'],hot)
        role='Magma' if hot else 'Sea'
        water.finish('Ocean',coll,role)
        for i,b in enumerate(glints):
            for ob in b.finish_boxes(f'Ripple-{i}',coll,role):
                self._support[ob.name]=['Ocean']
                if i:
                    ob['ripple_group']=i;self._waves.append(ob)

    def _islands(self,shores):
        """Every reef has a water corridor; none replaces even a fraction of a land cell."""
        V=self.v;cfg=self._palette;coll=self.collection
        bank,trees,stones,grass,flowers=[V._Batch() for _ in range(5)]
        occupied=[];n=self.size-1;hot=self.theme=='inferno';snow=self.theme=='snow'
        for index,(u0,v0,r,kind,size) in enumerate(cfg['sites']):
            x=math.floor(u0*4)/4+.125;y=math.floor(-v0*4)/4+.125;radius=(r+.5)*.25
            if any(max(abs(x-u),abs(y+v)) < radius+1.08 for u,v in self.land):continue
            if any(max(abs(x-u),abs(y-v)) < radius+t+.22 for u,v,t in occupied):continue
            occupied.append((x,y,radius))
            rng=Random(f'Keys-{self.id}-{index}');tiles={};blocks={}
            for u in range(-r,r+1):
                for v in range(-r,r+1):
                    k=max(abs(u),abs(v),abs(u)+abs(v)-r//2)
                    if k>r:continue
                    layers=min(4,r-k+1) if kind is not None else min(2,r-k+1)
                    px=x+u*.25;py=y+v*.25;shores.append((px,py,.125))
                    for j in range(layers):
                        blocks[u,v,j]=V._tint(cfg['shelf'][j],rng.uniform(.89,1.1))
                    tiles[u,v]=(px,py,SEA+layers*.175)
            V._skin(bank,blocks,(x,y,SEA),(.25,.25,.175))
            bases=[]
            if kind is not None:
                # A large paired crown needs a six-pixel pitch on its plateau.
                # 1.21 * .7105 * (1 + .68) = 1.4443 BU, leaving >55 mm air.
                bases=([(0,0,kind,size)] if r<6 else
                       [(-3 if size>1.04 else -2,0,kind,size), (3,1,1 if kind!=1 else 0,size*.68)])
                for a,b,order,scale in bases:
                    if hot or (snow and order==2):
                        from biomes10 import pillar
                        pillar(self,trees,*tiles[a,b],order,scale,rng)
                    else:
                        V._tree(trees,*tiles[a,b],snow,order,scale,rng)
            for (u,v),(px,py,z) in tiles.items():
                if any(max(abs(u-a),abs(v-b))<=1 for a,b,_,_ in bases) or rng.random()>.22:continue
                p=rng.random()
                if p<.36 or hot or snow:
                    c=rng.choice(cfg['pebbles'])
                    stones.box(px,py,z,.18,.16,rng.uniform(.055,.15),c,V._tint(c,1.19))
                elif p<.74:
                    V._grass(grass,px,py,z,False,rng,rng.uniform(.72,1.03))
                else:
                    V._flower(flowers,px,py,z,False,rng,rng.uniform(.75,1.07),cfg['petals'])
        for b,name,parent in [(bank,'OuterKeys','Ocean'),(trees,'Grove','OuterKeys'),(flowers,'CoastBlooms','OuterKeys')]:
            ob=b.finish(name,coll)
            if ob:self._support[ob.name]=[parent]
        for b,name in ((stones,'Shingle'),(grass,'CoastBrush')):
            for ob in b.finish_boxes(name,coll):self._support[ob.name]=['OuterKeys']
        coll['offshore_count']=len(occupied)

def palette(mid):
    if not mid.endswith('meadow'):
        from biomes10 import biome
        return biome(mid)
    # World centres written as logical coordinates, radii in quarter tiles.
    # Crown varieties: 0 fruit grove, 1 evergreen, 2 cherry, None sand only.
    duel=mid=='duel_meadow'
    return dict(
        tiles=('A0D15C','83BD4E') if duel else ('A8D05E','8CBB4C'),
        petals=('FFF8D1','FFE176','E3CCFF','DDD5FF') if duel else ('FFF2C2','FFDA70','FFD3B6'),
        shelf=('E9BE78','F6D995','ACCD51','7BAE3F'),pebbles=('B69C73','D2AF7A','B3AC8D','9C9A82'),
        sea=('8DE9DF','59DFDA','39CBCE','27BCCD','1BABCC','209BC7','218AC5') if duel else
            ('9CEACA','60DCC2','3ACEC0','1BBFBF','19AEBD','1D9FC0','238CC0'),
        foam=('CAFBF2','E5FFFD','7AE1F1'),
        sites=[(-1.8,.25,6,2,.97),(1.5,-2.2,4,1,.71),(6.1,-3.8,4,0,.95),
               (11.25,-1.7,5,0,1.04),(14.5,2.5,4,1,.78),(14.8,7.6,5,2,.86),
               (12.8,12.4,6,0,.83),(9.85,14.15,3,None,0),(2.35,14.6,3,None,0),
               (-1.,11.85,5,1,.69),(-3.,6.1,4,0,.87),(-5.3,9.1,3,None,0),
               (-5.75,2.3,4,0,.72),(17.5,10.8,4,1,.9),(17.65,.25,3,None,0),
               (-6.85,13.7,5,2,.95),(18.65,5.9,4,0,.82),(-8.7,6.6,4,1,.9)] if duel else
              [(-1,3,6,1,1.11),(3.25,.75,6,0,.98),(7.3,-1.65,5,2,1.16),(15,-3.25,4,0,.9),
               (21.2,-1.6,5,1,1.02),(26.5,.8,6,0,1.15),(30.6,4.1,5,2,.86),
               (31.55,10.,6,1,1.07),(31.9,17.4,5,0,.89),(30.55,22.75,6,2,.92),
               (26.1,27.9,5,1,.81),(21.5,29.4,4,0,.7),(13,31.,3,None,0),
               (7,30.4,5,1,.76),(2.25,27.6,6,0,.85),(-1.5,24.2,4,2,.79),
               (-2.5,19.,5,0,1.06),(-3.5,13.45,5,2,.88),(-3.8,8.1,5,1,1.07),
               (-6,.25,4,None,0),(2,-3.7,4,None,0),(27,-3.4,4,2,.93),(35,6.3,6,0,1.),
               (35.6,20.,4,None,0),(-7,20.5,5,None,0),(-7.6,4.65,4,2,1.04),
               (-10.,12.,6,0,1.1),(39.,15.,6,1,1.1)])
