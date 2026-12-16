"""Render the three transparent turntables. Run from the project root with Blender."""
import bpy as b
import math as m
import sys
from pathlib import Path
film = "--film" in sys.argv

b.ops.wm.read_factory_settings(use_empty=True)
scene = b.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 48 if film else 64
scene.cycles.use_denoising = False
scene.cycles.max_bounces = 5
scene.render.film_transparent = True
scene.render.use_persistent_data = True
scene.render.resolution_x = scene.render.resolution_y = 1024 if film else 256
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.world = b.data.worlds.new('Studio')
scene.world.color = (.36, .38, .45)
if '--gpu' in sys.argv:
    prefs = b.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type = 'OPTIX'
    for dev in prefs.get_devices_for_type('OPTIX'):
        dev.use = dev.type == 'OPTIX'
    scene.cycles.device = 'GPU'

def material(name, color, rough=.3, metal=0):
    mat = b.data.materials.new(name)
    mat.use_nodes = True
    node = mat.node_tree.nodes.get('Principled BSDF')
    node.inputs['Base Color'].default_value = (*color, 1)
    node.inputs['Metallic'].default_value = metal
    node.inputs['Roughness'].default_value = rough
    return mat

white = material('Gloss ceramic', (.92,.95,1), .19)
silicone = material('Silicone', (.77,.78,.8), .48)
black = material('Grille', (.006,.007,.01), .42)
steel = material('Chrome', (.69,.72,.8), .17, 1)
silver = material('Aluminium', (.65,.69,.77), .36, .83)
fabric = material('Woven cushion', (.31,.36,.43), .94)
mesh = material('Canopy', (.52,.57,.64), .9)

def attach(obj, parent, mat=None):
    obj.parent = parent
    if mat:
        obj.data.materials.append(mat)
        for face in obj.data.polygons:
            face.use_smooth = True
    return obj

def group(parent, loc=(0,0,0)):
    obj = b.data.objects.new('Pivot', None)
    scene.collection.objects.link(obj)
    obj.location = loc
    return attach(obj, parent)

def oval(parent, mat, loc, size, rot=(0,0,0), power=1):
    b.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=40, location=loc, rotation=rot)
    obj = b.context.object
    if power != 1:
        for v in obj.data.vertices:
            v.co = [m.copysign(abs(c)**power, c) for c in v.co]
    obj.scale = size
    return attach(obj, parent, mat)

def tube(parent, mat, points, radius):
    data = b.data.curves.new('Tube', 'CURVE')
    data.dimensions = '3D'
    data.bevel_depth = radius
    data.bevel_resolution = 6
    data.use_fill_caps = True
    path = data.splines.new('POLY')
    path.points.add(len(points)-1)
    for pt, xyz in zip(path.points, points):
        pt.co = (*xyz, 1)
    obj = b.data.objects.new('Tube', data)
    scene.collection.objects.link(obj)
    obj.parent = parent
    data.materials.append(mat)

def earbud(parent, pro):
    # The stem leans away from the tip.
    stem = group(parent, (.24,0,.29))
    stem.rotation_euler.y = -.23
    end = -1.2 if pro else -1.53
    oval(stem,white,(0,0,end/2),(.127,.138,-end/2+.023),power=.27)
    oval(stem,steel,(0,0,end),(.127,.138,.063),power=.65)
    oval(stem,black,(0,0,end-.058),(.079,.089,.012))
    oval(parent,white,(-.02,0,.34),(.48,.427,.43))
    oval(parent,black,(.159,-.395,.425),(.149,.025,.064),(.21,-.09,.39))
    oval(parent,black,(.418,.06,.452),(.032,.073,.131),(0,-.28,.12))
    oval(parent,black,(-.17,.395,.35),(.1,.023,.077),(0,0,.31))
    if pro:
        oval(parent,silicone,(-.515,0,.26),(.231,.367,.335),(0,-.25,0),.82)
        oval(parent,fabric,(-.74,0,.205),(.013,.134,.118),(0,-.25,0))
    else:
        oval(parent,black,(-.472,0,.24),(.028,.215,.143),(0,-.25,0))
        oval(parent,black,(-.02,0,.769),(.139,.052,.012))

def headphones(base):
    def arch(t, y, r=1.016):
        return (r*m.sin(t),y,.20+1.03*m.cos(t))
    for y in [-.175,.175]:
        tube(base,silicone,[arch(i*.014,y) for i in range(-94,95)],.053)
    for i in range(-14,15):
        tube(base,mesh,[arch(j*.02,i*.012,.994) for j in range(-61,62)],.008)
    for s in [-1,1]:
        g = group(base)
        g.scale.x = s
        oval(g,silicone,(.995,0,.455),(.079,.232,.131),(0,.18,0),.68)
        tube(g,steel,[(1,0,.43),(1.032,0,.078)],.054)
        cup = group(g,(.812,0,-.55))
        cup.rotation_euler.y = .18
        oval(cup,silver,(.128,0,0),(.22,.52,.66),power=.71)
        oval(cup,mesh,(-.025,0,0),(.082,.51,.642),power=.7)
        oval(cup,fabric,(-.158,0,0),(.159,.50,.625),power=.69)
        oval(cup,black,(-.31,0,0),(.015,.316,.446),power=.8)
        for y in (-.33,.33):
            oval(cup,black,(.267,y,.373),(.014,.023,.076),(-y*1.4,-.36,y*1.52))
        if s == 1:
            oval(cup,steel,(.128,.23,.659),(.08,.08,.048),power=.32)
            oval(cup,silver,(.128,-.215,.635),(.035,.103,.03),power=.48)

def aim(obj):
    obj.rotation_euler = (-obj.location).to_track_quat('-Z','Y').to_euler()

b.ops.object.camera_add(location=(0,-11,1.8))
cam = scene.camera = b.context.object
cam.data.type = 'ORTHO'
aim(cam)
for loc, size, energy, color in [
    ((-3,-4,5),4,440,(1,.963,.92)), ((4,2,4),3,630,(.87,.93,1)),
    ((3,-4,1),2,97,(.88,.94,1)), ((-3,2,-2),2,160,(.78,.87,1))]:
    b.ops.object.light_add(type='AREA', location=loc)
    light = b.context.object
    light.data.energy, light.data.size, light.data.color = energy, size, color
    aim(light)

model = sys.argv[sys.argv.index('--')+1]
cam.data.ortho_scale = 2.85 if model == 'max' else 3.49
pivots = []
if model == 'max':
    pivots.append(group(None))
    headphones(pivots[0])
else:
    for s in [-1,1]:
        pivot = group(None, (.775*s,0,.125-.175*s))
        pivot.scale.x = s
        pivots.append(pivot)
        earbud(pivot, model=='pro')
if film:
    scene.render.image_settings.compression = 10
    # Cool rim lighting for the hero shots.
    light.data.color = (.42,.37,1)
    light.data.energy = 255
    cam.data.ortho_scale *= 1.07
out = Path('build/film' if film else 'build/render')/model
out.mkdir(exist_ok=True,parents=True)
for frame in range(0,240 if film else 144,24 if '--sample' in sys.argv else 1):
    for i, obj in enumerate(pivots):
        obj.rotation_euler.z = (.42 if model=='max' else .23) + 2*m.pi*frame/144
        if film:
            t = frame/239
            if model == "max":
                obj.rotation_euler = (.12*m.cos(4*t), .2*m.sin(5*t)-.07, -1.16+2.25*t)
            else:
                obj.rotation_euler = (.28*m.sin(6*t+i), .24*m.cos(5*t+i), -1.32 + 2.05*t + .42*m.sin(t*4))
                obj.location.z = .13 + (1 if i==0 else -1)*(.28+.11*m.sin(5*t))
    scene.render.filepath = str((out/f'{frame:03}.png').absolute())
    b.ops.render.render(write_still=True)
