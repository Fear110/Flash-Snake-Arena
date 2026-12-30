"""Rebuild JSON, vertex-coloured GLB and transparent model previews in Blender 4.5.
Adapted from meow-ai-arena (see CREDITS.md and LICENSE.meow-ai-arena).
Run Blender with --factory-startup in background mode. This script clears the scene.
"""
import argparse
import json
import math
import sys
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import chars_voxel as CV
import scene_lib as SL
import voxchars
import voxkit as VK
from geom import MeshBuilder

def export_glb(key, path, M):
    """干净的版本：没有描边，每个部件一个节点，顶点色 = 颜色。"""
    SL.clear_scene()
    SL._MATS.clear()
    mat = bpy.data.materials.new("vox_" + key)
    nb = SL.NB(mat)
    p = nb.principled(nb.out(nb.attr('col'), 'Color'), rough=0.92, spec=0.04)
    nb.output(p)
    root = bpy.data.objects.new(key, None)
    bpy.context.scene.collection.objects.link(root)
    obs = {}
    for nm, part in M.parts.items():
        if nm.startswith("face_") and nm != "face_open":
            continue
        d = part.mesh()
        mb = MeshBuilder()
        mb.add(d["V"], d["F"], 0, vcolors=d["C"], smooth=False)
        ob = mb.build(nm, [mat], None)
        try:
            ob.data.color_attributes.active_color = ob.data.color_attributes["col"]
            ob.data.color_attributes.render_color_index = 0
        except Exception:
            pass
        obs[nm] = ob
    for nm, ob in obs.items():
        piv = np.array(M.parts[nm].pivot) * VK.U
        par, ref = root, None
        if nm in ("hairback", "tailL", "tailR", "face_open", "face_tight", "face_happy"):
            par, ref = obs["head"], "head"
        elif nm in ("armA", "armB", "tail"):
            par, ref = obs["body"], "body"
        ob.parent = par
        ob.location = tuple(piv - (np.array(M.parts[ref].pivot) * VK.U if ref else 0))
    kw = dict(filepath=path, export_format='GLB', export_yup=True, export_apply=False, use_visible=False)
    try:
        bpy.ops.export_scene.gltf(export_vertex_color='ACTIVE', export_all_vertex_colors=True, **kw)
    except TypeError:
        try:
            bpy.ops.export_scene.gltf(export_vertex_color='ACTIVE', **kw)
        except TypeError:
            bpy.ops.export_scene.gltf(**kw)


def preview(out, models):
    SL.clear_scene()
    SL._MATS.clear()
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE_NEXT'
    sc.render.film_transparent = True
    sc.render.resolution_x = 1000
    sc.render.resolution_y = 740
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGBA'
    sc.render.use_stamp = False
    sc.render.use_stamp_note = False
    sc.view_settings.view_transform = 'Standard'
    sc.eevee.taa_render_samples = 10
    SL.setup_world(strength=.75)
    SL.add_sun(azimuth_deg=235, elevation_deg=48, energy=3.2, color=(1, .97, .94), angle_deg=10)
    roots, objects = [], []
    for tier, model in models.items():
        root = bpy.data.objects.new(tier, None)
        sc.collection.objects.link(root)
        roots.append(root)
        for label, part in model.parts.items():
            if label.startswith('face_') and label != 'face_open':
                continue
            ob = CV.build_part(part, sc.collection, tier + '_' + label)
            ob.parent = root
            objects.append(ob)
        is_mini = tier == 'mini'
        bounds = [z for part in model.parts.values() for _, _, z in part.vox]
        scale = (.86 if is_mini else 1.45) / ((max(bounds) - min(bounds) + 1) * VK.U)
        root.scale = (scale,) * 3
        x = (.75 if is_mini else -.56) if len(models) > 1 else 0.
        root.location = (x, 0, -scale * min(bounds) * VK.U)
    cam = bpy.data.objects.new('Preview', bpy.data.cameras.new('Preview'))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = 'ORTHO'
    for view, angle, pitch in [('front', 0, 8), ('angle', -32, 14), ('back', 152, 24)]:
        for ob in roots:
            ob.rotation_euler.z = math.radians(angle)
        cam.location = (0, -9, .76 + 9 * math.tan(math.radians(pitch)))
        cam.rotation_euler = (Vector((0, 0, .76)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
        bpy.context.view_layer.update()
        inv = cam.matrix_world.inverted()
        edge = max(max(abs(p.x), abs(p.y) * 1000 / 740)
                   for obj in objects for v in obj.data.vertices for p in [inv @ obj.matrix_world @ v.co])
        cam.data.ortho_scale = 2 * edge / .92
        sc.render.filepath = str(out / (view + '.png'))
        bpy.ops.render.render(write_still=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True, type=Path)
    ap.add_argument('--roles', nargs='+', choices=voxchars.ALL, default=voxchars.ALL)
    ap.add_argument('--no-preview', action='store_true')
    a = ap.parse_args(sys.argv[sys.argv.index('--') + 1:])
    for key in a.roles:
        out = a.out.resolve() / key
        out.mkdir(parents=True, exist_ok=True)
        models = {'leader': voxchars.build(key)}
        if key in voxchars.FLASH:
            models['mini'] = voxchars.build(key, mini=True)
        for tier, model in models.items():
            (out / (tier + '.json')).write_text(json.dumps(model.to_json(), ensure_ascii=False, indent=1) + '\n', 'utf8')
            export_glb(key + '_' + tier, str(out / (tier + '.glb')), model)
        if not a.no_preview:
            preview(out, models)
        print('Exported', key, flush=True)


if __name__ == '__main__':
    main()
