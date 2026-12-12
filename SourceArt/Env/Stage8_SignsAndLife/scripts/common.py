import bpy,os,json,sys,glob,numpy as np
from math import *
from mathutils import Vector,Matrix
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
def save(n,points={}):
 obs=list(bpy.context.scene.objects)
 v=np.array([v.co[:] for o in obs for v in o.data.vertices])
 f='SM_'+n+'.glb'
 bpy.ops.export_scene.gltf(filepath=os.path.abspath('export/'+f),export_format='GLB',export_apply=True)
 return dict(file=f,objects=[o.name for o in obs],min=v.min(0).tolist(),max=v.max(0).tolist(),triangles=sum(len(o.data.loop_triangles) for o in obs),points=points)
def material(n,c,metal=0,rough=.55):
 m=bpy.data.materials.new(n);m.use_nodes=True
 p=m.node_tree.nodes['Principled BSDF'].inputs
 p['Base Color'].default_value=(*c,1);p['Metallic'].default_value=metal;p['Roughness'].default_value=rough
 return m
