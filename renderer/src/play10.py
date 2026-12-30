"""Render archived games with V10 only. One Blender 4.5 factory process per match.
See ../README.md. No call to the simulation, old Replay, biomes, Props or victory.
"""
import argparse, bisect, importlib.util, math, os, sys, time
from pathlib import Path
sys.dont_write_bytecode=True
os.environ.update(DART_VOX_OUTLINE='0',OPENBLAS_NUM_THREADS='1',MKL_NUM_THREADS='1',OMP_NUM_THREADS='1')
sys.path.insert(0,str(Path(__file__).resolve().parent))
from spec6 import *
import bpy, numpy as np
from mathutils import Vector
import arena10 as A
from math import pi,cos,sin,radians

DIR={'L':(-1,0),'D':(0,1),'R':(1,0),'U':(0,-1)}
ANGLE={(-1,0):-pi/2,(0,1):0,(1,0):pi/2,(0,-1):pi}

def configure(args):
    sc=bpy.context.scene; r=sc.render; cy=sc.cycles
    assert bpy.app.background and bpy.app.version[:2]==(4,5) and not bpy.data.filepath
    assert sc.unit_settings.scale_length==1 and 1<=args.threads<=6 and args.width%16==0
    assert {o.name for o in sc.objects}=={'Light','Camera','Cube'}
    sc.name=PREFIX+'OfficialReplay';r.engine='CYCLES';r.threads_mode='FIXED';r.threads=args.threads
    r.use_persistent_data=True; r.resolution_percentage=100; r.fps=24 if args.intro else FPS
    r.resolution_x=args.width;r.resolution_y=args.width*9//16
    r.image_settings.file_format='JPEG';r.image_settings.quality=98;r.use_file_extension=False
    sc.view_settings.view_transform='Standard';sc.view_settings.exposure=-.06
    cy.samples=args.samples;cy.max_bounces=2;cy.use_denoising=True
    if args.device=='OPTIX':
        cp=bpy.context.preferences.addons['cycles'].preferences;cp.compute_device_type='OPTIX';cp.refresh_devices()
        for dv in cp.devices: dv.use=dv.type=='OPTIX'
        assert any(d.use and d.type=='OPTIX' for d in cp.devices)
        cy.device='GPU';cy.denoiser='OPTIX';cy.denoising_use_gpu=True
    else:
        cy.device='CPU';cy.denoiser='OPENIMAGEDENOISE';cy.denoising_use_gpu=False
    assert cy.device==('GPU' if args.device=='OPTIX' else 'CPU') and r.use_persistent_data
    bg=sc.world.node_tree.nodes['Background']; bg.inputs['Color'].default_value=(.78,.88,1.,1.); bg.inputs['Strength'].default_value=.61
    sun=bpy.data.objects['Light'];sun.name=PREFIX+'Sun';sun.data.type='SUN';sun.data.energy=2.32
    sun.data.angle=radians(10);sun.rotation_euler=(.53,-.54,-.25);sun.data.color=(1,.94,.83)
    cam=sc.camera; cam.name=PREFIX+'Camera';cam.data.type='ORTHO';cam.data.clip_end=240
    # Keep the original pickup glints. Reuse the factory cube, sharing two colour variants.
    cube=bpy.data.objects['Cube']; boxes=[]
    for k,rgb in enumerate(((1.,.83,.15,1.),(1.,1.,1.,1.))):
        mesh=cube.data.copy();mesh.name=PREFIX+f'Pickup-{k}';m=bpy.data.materials.new(mesh.name);m.use_nodes=True
        p=m.node_tree.nodes['Principled BSDF'].inputs;p['Base Color'].default_value=rgb
        p['Emission Color'].default_value=rgb;p['Emission Strength'].default_value=.85
        mesh.materials.clear();mesh.materials.append(m);boxes.append(mesh)
    bpy.data.objects.remove(cube,do_unlink=True)
    return sc,boxes

def load_cast(keys):
    import actors, voxchars
    assert Path(actors.__file__).resolve()==FILM/'actors.py'
    for k in keys:
        assert Path(voxchars.mod(k).__file__).resolve()==role_path(k)
    return actors

def point(cam,shot):
    x,y,w,el,az,z=shot; el,az=radians(el),radians(az);target=Vector((x,-y,z))
    cam.location=target+Vector((sin(az)*cos(el),-cos(az)*cos(el),sin(el)))*60
    cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.ortho_scale=w

def turn_time(a,b,n,i):
    """Integer-centre samples at every turn. Per-edge duration rounded, not positions."""
    if a==b:return a,0.
    assert n>b-a>=1 and 0<=i<n
    knots=[round(j*(n-1)/(b-a)) for j in range(b-a+1)]
    j=bisect.bisect_right(knots,i)-1
    return a+j,0. if j==b-a else (i-knots[j])/(knots[j+1]-knots[j])

def mat2d(obj):
    return np.asarray(obj.matrix_world,dtype=np.float64)

class Take:
    def __init__(self,args,frames,meta):
        self.args=args;self.frames=frames;self.meta=meta;self.keys=meta['keys']
        self.sc,self.boxes=configure(args);self.cam=self.sc.camera
        self.field=A.build(frames[args.start]);self.sc['official']=json.dumps(meta,ensure_ascii=False)
        self.sc['note']='INTRO6 / 1 BU=1格，+Z上；坐标原点见正式回放；按本工程 play10.py 再生成。'
        self.pool={};self.current=set();self.apples=[];self.sparks=[];self.vtx={}
        if self.keys:
            self.cast=load_cast(self.keys);self.history=identity.trace(frames)
        self.events={}
        for k,(f,g) in enumerate(zip(frames,frames[1:]),1):
            self.events[k]=[tuple(q['body'][0]) for p,q in zip(f['players'],g['players'])
                             if q['alive'] and len(q['body'])>len(p['body']) and q['body'][0] in f['food']]
        self.sc.frame_start=1;self.sc.frame_end=args.n

    def pose(self,owner,j,origin,xy,step,u,phase,scale=1):
        # Never turn a character to face the photographer. R,L are exactly +/- pi/2.
        ident=owner,j,origin
        if ident not in self.pool:
            k=self.keys[origin];dest=None if owner is None else self.keys[owner]
            runner=self.cast.make(k,dest,f'{PREFIX}seat{owner}-slot{j}-from{origin}',j!=0)
            self.pool[ident]=runner
            runner.root['origin']=self.meta['names'][origin];runner.root['owner']='neutral' if owner is None else self.meta['names'][owner]
        actor=self.pool[ident];self.current.add(ident)
        x0,y0=xy;dx,dy=step;x=x0+dx*u;y=y0+dy*u;ang=ANGLE[step]
        h=self.field.height(x0,y0);dest=(x0+dx,y0+dy)
        if dest in self.field.land:h=mix(h,self.field.height(*dest),ease((u-.18)/.64))
        actor.pose(x,-y,h,ang,phase,scale)
        for label in ('body','head','face_open'):
            actor.parts[label].rotation_euler.y=0;actor.parts[label].rotation_euler.z=0
        self.live.append((ident,actor,x,y,step,u,ang))

    def teams(self,n,u):
        m=min(n+1,len(self.frames)-1);f,g=self.frames[n],self.frames[m]
        teams,free=self.history[n]; self.live=[]; old=self.current;self.current=set()
        for idx,(xy,origin) in enumerate(sorted(free.items()),1):
            self.pose(None,idx,origin,xy,(0,1),0,0)
        for a,b in zip(f['players'],g['players']):
            if not a['alive']:continue
            k=a['id'];body=a['body'];target=b['body'];dying=not b['alive']
            for j,pt in enumerate(body):
                if j:
                    dx,dy=body[j-1][0]-pt[0],body[j-1][1]-pt[1]
                else:
                    dx,dy=DIR[b['dir'] if u else a['dir']]
                assert (dx,dy) in ANGLE
                if u and not dying: assert (pt[0]+dx,pt[1]+dy)==tuple(target[j])
                if dying:
                    # No guessed new positions for dropped neutral followers.
                    amount=0. if j else .38*u
                    scale=1. if j and tuple(pt) in self.history[m][1] else 1-.95*ease((u-.50)*2)
                else:amount=u;scale=1.
                if n and j>=len(self.frames[n-1]['players'][k]['body']):
                    scale*=.58+.42*ease(2*u)+.12*sin(pi*u)
                self.pose(k,j,teams[k][j],pt,(dx,dy),amount,pi*(n+u)+j*.61,scale)
        for ident in old-self.current:self.pool[ident].pose(0,0,-40,0,0,0)

    def effects(self,t):
        used=0
        if self.keys:
            for n in (int(t)-1,int(t)):
                age=(t-n)/1.15
                if not 0<=age<1: continue
                for x,y in self.events.get(n,[]):
                    for j in range(6):
                        if used==len(self.sparks):
                            ob=bpy.data.objects.new(f'{PREFIX}spark-{used:02}',self.boxes[j%2]);self.sc.collection.objects.link(ob)
                            self.sparks.append(ob)
                        ob=self.sparks[used];used+=1
                        a=j*2.4;rad=(.2+.75*age)*(.83+.17*cos(a*5))
                        ob.location=x+rad*cos(a),-y+rad*sin(a),self.field.height(x,y)+.38+sin(age*pi)*(.8+.25*cos(a))
                        ob.rotation_euler=age*5,a,age*3;ob.scale=(.085*(1-age),)*3
        for ob in self.sparks[used:]:ob.scale=(0.,)*3

    def apply(self,i):
        a=self.args;n,u=turn_time(a.start,a.end,a.n,i); t=n+u;f=self.frames[n];seconds=i/self.sc.render.fps
        self.sc.frame_set(i+1);data=self.field.update(f);self.field.animate(seconds)
        shot=camera(a.game,i) if a.intro else a.camera or overview(f);point(self.cam,shot)
        assert self.field.land==data['land'] and self.field.walls==set(map(tuple,f['walls']))
        for j,(x,y) in enumerate(f['food']):
            if j==len(self.apples):self.apples.append(self.field.apple(f'{PREFIX}apple-{j}'))
            ob=self.apples[j];ob.location=(x,-y,self.field.height(x,y)+.048+.028*sin(seconds*3.36+x+y))
            ob.scale=(1.,)*3;ob.rotation_euler.z=.13*sin(seconds*2+x*.65+y*.1)
        for ob in self.apples[len(f['food']):]: ob.scale=(0.,)*3
        self.live=[]
        if self.keys:self.teams(n,u)
        self.effects(t);bpy.context.view_layer.update()
        assert [ [round(o.location.x),round(-o.location.y)] for o in self.apples if o.scale.x>0 ]==f['food']
        record=dict(i=i,turn=n,u=round(u,8),shot=shot,food=f['food'],walls=f['walls'],land_count=len(data['land']),
                    actor_count=len(self.live),neutral=f['neutral'],poses=[],leaders={},angle_error_deg=0.)
        proj=mat2d(self.cam);inv=np.linalg.inv(proj)
        for (owner,j,origin),actor,x,y,step,v,ang in self.live:
            assert max(abs(actor.root.location.x-x),abs(actor.root.location.y+y))<1e-5
            for part in (actor.root,actor.parts['head'],actor.parts['body'],actor.parts['face_open']):
                front=part.matrix_world.to_3x3()@Vector((0,-1,0));yaw=math.atan2(front.x,-front.y)
                err=abs(math.degrees(math.remainder(yaw-ang,2*pi)));assert err<.0001,(part.name,yaw,ang)
                record['angle_error_deg']=max(record['angle_error_deg'],err)
            record['poses'].append([owner,j,origin,round(x,7),round(y,7),round(math.degrees(ang)),round(v,7)])
            if j:continue
            # Full vertex projection, not a world-space bbox. Named focus actors stay on screen.
            pts=[]
            for part in actor.parts.values():
                mesh=part.data
                if mesh.name not in self.vtx:
                    co=np.empty(len(mesh.vertices)*3,dtype=np.float32);mesh.vertices.foreach_get('co',co)
                    self.vtx[mesh.name]=co.reshape(-1,3)
                mv=inv@mat2d(part); pts.append(self.vtx[mesh.name]@mv[:2,:3].T+mv[:2,3])
            p=np.concatenate(pts); px=.5+p[:,0]/shot[2];py=.5-p[:,1]/shot[2]*16/9
            box=[round(float(v),5) for v in (px.min(),py.min(),px.max(),py.max())]
            record['leaders'][self.meta['names'][owner]]=box
            if a.intro and (a.game==481 or owner!=2):
                assert min(box[:2])>=0.0 and max(box[2:])<=1.0,(i,owner,box)
        return record

def args_parse():
    p=argparse.ArgumentParser();p.add_argument('--league',required=True);p.add_argument('--game',type=int,required=True)
    p.add_argument('--out',type=Path)
    p.add_argument('--intro',action='store_true');p.add_argument('--field-only',action='store_true')
    p.add_argument('--start',type=int,default=0); p.add_argument('--end',type=int);p.add_argument('--n',type=int)
    p.add_argument('--camera',type=float,nargs=6);p.add_argument('--ids',type=str);p.add_argument('--width',type=int,default=800)
    p.add_argument('--samples',type=int,default=3);p.add_argument('--device',choices=('CPU','OPTIX'),default='CPU')
    p.add_argument('--threads',type=int,default=4);p.add_argument('--force',action='store_true')
    p.add_argument('--mode',choices=('check','preview','final','bake'),default='preview')
    a=p.parse_args(sys.argv[sys.argv.index('--')+1:]);a.league=archive.league(a.league)
    if a.intro:
        assert a.game in TAKES and a.league=='国内' and not a.field_only and not a.camera
        a.start,a.end,a.n=TAKES[a.game][:3]
    else:
        a.end=a.start if a.end is None else a.end;a.n=a.n or (1+(a.end-a.start)*8)
    if a.mode in ('final','bake'):
        assert a.width==1920 and a.samples>=7
    return a

def run(a):
    frames,meta=load(a.league,a.game,intro=a.intro,field_only=a.field_only)
    assert 0<=a.start<=a.end<len(frames) and a.n>a.end-a.start
    base=B/'对战' if a.intro else ROOT/'local/renderer'/a.league/f'{a.start:03}-{a.end:03}'/('场地' if a.field_only else '对战')
    out=base/{'check':'校验','preview':'预检','final':'成片','bake':'工程'}[a.mode]/str(a.game)
    if a.out: out=a.out.resolve()
    out.mkdir(exist_ok=True,parents=True)
    ids=list(range(a.n)) if not a.ids else list(map(int,a.ids.split(',')))
    assert all(0<=i<a.n for i in ids)
    print('INTRO6',meta['season'],meta['game'],meta['map'],meta['keys'],len(ids),a.device,flush=True)
    clock=time.monotonic();take=Take(a,frames,meta);records=[];times=[]
    meta.update(start=a.start,end=a.end,n=a.n,version=bpy.app.version_string,device=a.device,threads=a.threads,
                width=a.width,samples=a.samples,camera=a.camera,source_files={p.relative_to(ROOT).as_posix():sha(p) for p in [
                HERE/'play10.py',HERE/'spec6.py',MAPS/'arena10.py',MAPS/'voxel10.py',MAPS/'spec10.py',MAPS/'replay10.py',
                FILM/'actors.py',FILM/'cast3d.py',FILM/'identity.py',CAST/'chars_voxel.py']})
    if take.field.theme!='meadow':meta['source_files']['renderer/src/biomes10.py']=sha(MAPS/'biomes10.py')
    if a.mode in ('preview','final'):
        cfg=out/'拍摄锁.json'
        if cfg.exists() and not a.force:assert json.loads(cfg.read_text('utf8'))==meta,'拍摄参数变化；禁止混帧。'
        dump(cfg,meta)
    if a.mode=='bake':
        from timeline6 import bake
        return bake(take,out)
    for rank,i in enumerate(ids):
        t=time.monotonic();dest=out/f'{i:03}.jpg';r=take.apply(i);records.append(r)
        if a.mode!='check':
            cached=not a.force and dest.is_file() and dest.stat().st_size>2000 and dest.read_bytes()[-2:]==b'\xff\xd9'
            if not cached:
                temp=dest.with_suffix('.part');take.sc.render.filepath=str(temp)
                assert 'FINISHED' in bpy.ops.render.render(write_still=True)
                assert temp.stat().st_size>2000 and temp.read_bytes()[-2:]==b'\xff\xd9';temp.replace(dest)
                times.append(round(time.monotonic()-t,4))
            r['jpg']=sha(dest);r['cached']=cached
            if rank<3 or (rank+1)%12==0 or rank+1==len(ids):
                print('PICTURE',i,'count',rank+1,'/',len(ids),'s',round(time.monotonic()-t,3),'ETA',
                      round(sum(times)/max(1,len(times))*(len(ids)-rank-1),1),flush=True)
    receipt=dict(meta=meta,records=records,elapsed=round(time.monotonic()-clock,3),renders=times)
    dump(out/('场记.json' if not a.ids else f'场记_{ids[0]}-{ids[-1]}.json'),receipt)
    print('DONE',a.game,len(ids),'s',receipt['elapsed'],'renders',len(times),'objects',len(take.sc.objects),flush=True)

if __name__=='__main__':run(args_parse())
