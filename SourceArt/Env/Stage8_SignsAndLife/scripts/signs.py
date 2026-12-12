import os
exec(open(os.path.join(os.path.dirname(__file__),'common.py'),encoding='utf-8-sig').read())
src=open(glob.glob('../Stage9_*/scripts/build.py')[0],encoding='utf-8-sig').read()
exec(src[src.index('H=pi/2'):src.index('palette=')])
exec(src[src.index('def folder'):src.index('manifest={}')].replace("sc=bpy.context.scene","put(9,'Dressing_S'+str(s));sc=bpy.context.scene").replace("c.data.lens=18","c.data.lens=18;sc.view_settings.exposure=.65;sc.eevee.taa_render_samples=12"))
assets=[]
for s,items in enumerate(json.load(open('scripts/layout.json')),1):
 bpy.ops.wm.read_factory_settings(use_empty=True)
 n='Signs_S'+str(s);m=material(n,(1,1,1));nt=m.node_tree
 tex=nt.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(os.path.abspath(f'scripts/S{s}.png'));nt.links.new(tex.outputs[0],nt.nodes['Principled BSDF'].inputs[0])
 v=[];uv=[];faces=[]
 for side,x,y,z,w,h,u,t,a,b,label in items:
  faces.append(tuple(range(len(v),len(v)+4)))
  for i,j in [(0,0),(1,0),(1,1),(0,1)]:
   d=w*(i-.5);v.append((x+(j-.5)*h,y-d,z) if side=='F' else (x+d*((side=='N')-(side=='S')),y+d*((side=='W')-(side=='E')),z+h*(j-.5)));uv.append(((u+i*a)/tex.image.size[0],1-(t+(1-j)*b)/tex.image.size[1]))
 me=bpy.data.meshes.new(n);me.from_pydata(v,[],faces);me.materials.append(m)
 layer=me.uv_layers.new()
 for loop in me.loops:layer.data[loop.index].uv=uv[loop.vertex_index]
 bpy.context.scene.collection.objects.link(bpy.data.objects.new(n,me))
 assets.append(save(n))
 if s<5 and ('render' in sys.argv or str(s) in sys.argv):context()
json.dump(assets,open('scripts/signs.json','w'))


