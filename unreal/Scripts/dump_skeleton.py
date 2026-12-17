"""Dump Manny's reference pose (component space) and animation info to JSON for tuning."""
import json
import os
import unreal

out = {}
mesh = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
skel = mesh.get_editor_property('skeleton')
out['skeleton'] = skel.get_path_name()
pose = unreal.AnimPoseExtensions.get_reference_pose(skel)
bones = {}
for name in unreal.AnimPoseExtensions.get_bone_names(pose):
    t = unreal.AnimPoseExtensions.get_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD)
    loc = t.translation
    rot = t.rotation
    lt = unreal.AnimPoseExtensions.get_bone_pose(pose, name, unreal.AnimPoseSpaces.LOCAL)
    bones[str(name)] = {
        'cs': [round(loc.x, 2), round(loc.y, 2), round(loc.z, 2)],
        'q': [round(rot.x, 4), round(rot.y, 4), round(rot.z, 4), round(rot.w, 4)],
        'local': [round(lt.translation.x, 2), round(lt.translation.y, 2), round(lt.translation.z, 2)],
        'parent': str(unreal.AnimPoseExtensions.get_parent_bone_name(pose, name)) if hasattr(unreal.AnimPoseExtensions, 'get_parent_bone_name') else '',
    }
out['bones'] = bones
mats = []
for m in mesh.get_editor_property('materials'):
    mats.append({'slot': str(m.get_editor_property('material_slot_name')),
                 'mat': m.get_editor_property('material_interface').get_path_name() if m.get_editor_property('material_interface') else None})
out['materials'] = mats
bb = mesh.get_bounds()
out['bounds'] = {'origin': [bb.origin.x, bb.origin.y, bb.origin.z], 'extent': [bb.box_extent.x, bb.box_extent.y, bb.box_extent.z]}
out['physics'] = mesh.get_editor_property('physics_asset').get_path_name() if mesh.get_editor_property('physics_asset') else None
try:
    out['post_anim'] = str(mesh.get_editor_property('post_process_anim_blueprint'))
except Exception as e:  # noqa
    out['post_anim'] = 'n/a ' + str(e)

anims = {}
reg = unreal.AssetRegistryHelpers.get_asset_registry()
for d in ['/Game/Characters/Mannequins/Anims/Unarmed', '/Game/Characters/Mannequins/Anims/Death', '/Game/Characters/Mannequins/Anims/Rifle/HitReact']:
    for a in reg.get_assets_by_path(d, recursive=True):
        obj = a.get_asset()
        if isinstance(obj, unreal.AnimSequence):
            info = {'len': round(obj.get_play_length(), 3),
                    'root_motion': obj.get_editor_property('enable_root_motion')}
            try:
                rp0 = unreal.AnimPoseExtensions.get_anim_pose_at_time(obj, 0.0, unreal.AnimPoseEvaluationOptions())
                rp1 = unreal.AnimPoseExtensions.get_anim_pose_at_time(obj, obj.get_play_length() * 0.999, unreal.AnimPoseEvaluationOptions())
                for b in ['root', 'pelvis', 'foot_l', 'foot_r', 'hand_r', 'head']:
                    p0 = unreal.AnimPoseExtensions.get_bone_pose(rp0, b, unreal.AnimPoseSpaces.WORLD).translation
                    p1 = unreal.AnimPoseExtensions.get_bone_pose(rp1, b, unreal.AnimPoseSpaces.WORLD).translation
                    info[b] = [[round(p0.x, 1), round(p0.y, 1), round(p0.z, 1)], [round(p1.x, 1), round(p1.y, 1), round(p1.z, 1)]]
            except Exception as e:  # noqa
                info['err'] = str(e)
            anims[obj.get_path_name()] = info
out['anims'] = anims

path = os.path.join(unreal.Paths.project_dir(), 'Saved', 'skeleton.json')
os.makedirs(os.path.dirname(path), exist_ok=True)
with open(path, 'w') as f:
    json.dump(out, f, indent=1)
unreal.log('EL_DUMP written ' + path)
