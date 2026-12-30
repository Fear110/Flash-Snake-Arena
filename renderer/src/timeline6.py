"""Bake the selected game into a portable Blender file."""
import bpy,sys,os,hashlib,json,time
from array import array
from collections import defaultdict
import numpy as np
from spec6 import *

def bake(take,out):
    """Sample transforms from the same independent solver, then build and re-open the native clip."""
    sc=take.sc;cam=take.cam;args=take.args;game=args.game; start=time.monotonic()
    sc.render.use_file_extension=True;sc.render.filepath='//复拍/';sc.render.fps_base=1.
    sc['note']='空格播放，Numpad 0 相机。正式回放重演，1BU/格；无旁白或剪辑叠字。'
    sc['map_version']=getattr(sys.modules['arena10'],'VERSION','V10');sc.frame_step=1
    bpy.context.preferences.filepaths.save_version=0
    # A first pass builds all object pools. On a second pass unused slots begin hidden.
    truth=[]
    for i in range(args.n):truth.append(take.apply(i))
    tracks=defaultdict(dict);refs=[]; nkeys=0;ncurves=0
    def sample(obj,attr,t):
        v=getattr(obj,attr);v=v if hasattr(v,'__len__') else [v]
        for index,value in enumerate(v):
            data=tracks[obj].setdefault((attr,index),array('f'))
            if not data or data[-1]!=value:data.extend((t,value))
    def matrix(names):
        return np.asarray([tuple(tuple(r) for r in bpy.data.objects[name].matrix_world) for name in names],dtype=np.float32)
    groups=list(take.field._waves)+list(take.field._walls.values())+take.apples+take.sparks
    for actor in take.pool.values():groups.extend([actor.root,*actor.parts.values()])
    names=[obj.name for obj in groups]+[cam.name]
    for i in range(args.n):
        r=take.apply(i);num=i+1
        if r['u']==0:sc.timeline_markers.new(f"R{r['turn']:03d}   {take.field.island}",frame=num)
        if args.intro and game==481 and i==44:sc.timeline_markers.new('西北反打',frame=num)
        if args.intro and game==10800 and i==68:sc.timeline_markers.new('MiMo 进入画幅',frame=num)
        for obj in groups:
            for attr in ('location','rotation_euler','scale','hide_render','hide_viewport'):sample(obj,attr,num)
        sample(cam,'location',num);sample(cam,'rotation_euler',num);sample(cam.data,'ortho_scale',num)
        show=[not o.hide_render for o in groups];active=[o.name for o in groups if not o.hide_render];active.append(cam.name)
        refs.append((active,matrix(active),cam.data.ortho_scale,show))
    for obj,channels in tracks.items():
        if not any(len(vals)>2 for vals in channels.values()):continue
        act=bpy.data.actions.new(PREFIX+obj.name);anim=obj.animation_data_create()
        slot=act.slots.new(id_type=obj.id_type,name=obj.name);anim.action=act;anim.action_slot=slot
        for (attr,index),data in channels.items():
            if len(data)==2:continue
            fc=act.fcurves.new(data_path=attr,index=index);fc.keyframe_points.add(len(data)//2)
            fc.keyframe_points.foreach_set('co',data)
            for key in fc.keyframe_points:key.interpolation='CONSTANT'
            fc.update();fc.update_autoflags(obj);nkeys+=len(data)//2;ncurves+=1
    for screen in bpy.data.screens:
        for ar in screen.areas:
            if ar.type=='VIEW_3D':
                space=ar.spaces.active;space.region_3d.view_perspective='CAMERA';space.overlay.show_overlays=False
                space.shading.type='MATERIAL';space.shading.use_scene_world=True;space.shading.use_scene_lights=True
                space.region_3d.view_camera_zoom=7.
    sc.frame_set(2);sc.frame_set(1);bpy.context.view_layer.update()
    path=out/f'{game}_{take.field.island}_实拍.blend';bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False);sc=bpy.context.scene
    assert sc.frame_end==len(refs)==args.n and sc.render.fps==(24 if args.intro else FPS)
    count=0;worst=0.
    for num,(active,orig,span,show) in enumerate(refs,1):
        sc.frame_set(num);bpy.context.view_layer.update();actual=matrix(active)
        err=float(np.max(np.abs(orig-actual)));assert err<.00001,(num,err,active[int(np.argmax(np.max(np.abs(orig-actual),axis=(1,2))))])
        assert sc.camera.data.ortho_scale==span and [not bpy.data.objects[k].hide_render for k in names[:-1]]==show
        count+=len(active);worst=max(worst,err)
    receipt=dict(clip=path.name,md5=hashlib.md5(path.read_bytes()).hexdigest(),sha256=sha(path),units='mm',mm_per_BU=1000,
                 frames=len(refs),fps=sc.render.fps,channels=ncurves,keyframes=nkeys,objects=names,readback_matrix_count=count,
                 worst_abs_error=worst,version=bpy.app.version_string,opening_camera=args.intro,seconds=round(time.monotonic()-start,3))
    dump(out/'工程回读.json',receipt);print('BAKED',game,count,worst,path,flush=True)
