import bpy as b, math, random, json, os,struct
from math import *
from mathutils import Vector as V
random.seed(31)
b.ops.wm.read_factory_settings(use_empty=True)
s=b.context.scene
def mat(n,c,met=0,r=.35,t=None,e=0,a=1):
 m=b.data.materials.new(n);m.use_nodes=True
 nt=m.node_tree;p=nt.nodes.get('Principled BSDF');q=p.inputs
 q['Base Color'].default_value=(*c,1);q['Metallic'].default_value=met;q['Roughness'].default_value=r;q['Alpha'].default_value=a
 q['Emission Color'].default_value=(*c,1);q['Emission Strength'].default_value=e
 def tex(name,k):
  u=nt.nodes.new('ShaderNodeTexImage');u.image=b.data.images.load(os.path.abspath('textures/'+name+'.png'),check_existing=True)
  nt.links.new(u.outputs[0],q[k]);return u
 if t:
  u=tex(t,'Emission Color' if e else 'Base Color')
  if not e:tex(t+'R','Roughness').image.colorspace_settings.name='Non-Color'
  if t=='Glory':nt.links.new(u.outputs[1],q['Alpha'])
 if a<1 or t=='Glory':m.surface_render_method='BLENDED'
 return m
black=(0,0,0)
iron=mat('Mill scale',black,.73,t='Iron')
stone=mat('Calacatta',black,t='Marble')
brass=mat('Old bronze',(.32,.145,.05),.82,.28)
steel=mat('Pewter',(.44,.395,.32),.88,.23)
dark=mat('Blackened steel',(.044,.032,.026),.74)
glass=mat('Crystal',(.45,.64,.69),.35,.07,a=.11)
rim=mat('Polished lip',(.8,.9,.95),.65,.09,e=.18,a=.67)
gold=mat('Halo',(1,.68,.34),e=1.25)
fire=mat('Cinder',(1,.065,.004),e=6)
hell=mat('Caldera',black,t='Inferno',e=.42)
cloud=mat('Sunrise',black,t='Glory',e=1.48)
groups={};files=[]
def face(key,vs,uv=None,smooth=False):
 vv,ff,uu,ss=groups.setdefault(key,([],[],[],[]))
 ff.append(tuple(range(len(vv),len(vv)+len(vs))));vv.extend(vs);ss.append(smooth)
 if uv==None:
  normal=(V(vs[1])-V(vs[0])).cross(V(vs[-1])-V(vs[0]))
  ax=max(range(3),key=lambda i:abs(normal[i]))
  uv=[tuple(v[i]/(2 if key[0]==stone else .65) for i in range(3) if i!=ax) for v in vs]
 uu.extend(uv)
def box(m,x,y,z,w,d,h,bev=0,slope=0):
 v=[(x+i*w/2,y+j*d/2,z+k*h/2+j*d*slope/2) for k in (-1,1) for j in (-1,1) for i in (-1,1)]
 for f in [(0,2,3,1),(4,5,7,6),(0,1,5,4),(2,6,7,3),(0,4,6,2),(1,3,7,5)]:face((m,bev),[v[i] for i in f])
def skin(m,rows):
 for a,c in zip(rows,rows[1:]):
  for j in range(len(a)):face((m,0),[a[j-1],a[j],c[j],c[j-1]],smooth=True)
def lat(m,x,y,z,prof,n=24,jug=False):
 def pt(r,h,u):
  if jug:
   r+=.061*max(0,-cos(u))**13*max(0,(h-.29)/.06)
   for angle,H in [(4.4,.14),(5.1,.21),(3.7,.24)]:
    r-=.027*exp(-((u-angle)/.34)**2-((h-H)/.043)**2)
  return x+r*cos(u),y+r*sin(u),z+h
 skin(m,[[pt(r,h,tau*i/n) for i in range(n)] for r,h in prof])
def tube(m,points,axis,r,n=6):
 rows=[]
 for i,p in enumerate(points):
  d=(V(points[(i+1)%len(points)])-V(points[i-1])).normalized()
  side=d.cross(axis).normalized()
  rows.append([V(p)+r*(cos(tau*j/n)*axis+sin(tau*j/n)*side) for j in range(n)])
 skin(m,rows+rows[:1])
def flush(name):
 objs=[]
 b.ops.object.select_all(action='DESELECT')
 for (m,w),(v,f,u,sm) in groups.items():
  me=b.data.meshes.new(m.name);me.from_pydata(v,[],f);me.update()
  me.uv_layers.new().data.foreach_set('uv',[a for pair in u for a in pair])
  me.polygons.foreach_set('use_smooth',sm)
  o=b.data.objects.new(name+'_'+m.name,me);s.collection.objects.link(o);objs.append(o);me.materials.append(m)
  o.select_set(True);b.context.view_layer.objects.active=o
  md=o.modifiers.new('Weld','WELD');md.merge_threshold=.00001;b.ops.object.modifier_apply(modifier=md.name)
  if w:
   md=o.modifiers.new('Rolled edges','BEVEL');md.width=w;md.segments=2;md.harden_normals=True;b.ops.object.modifier_apply(modifier=md.name)
 groups.clear()
 path='export/'+name+'.glb'
 b.ops.export_scene.gltf(filepath=os.path.abspath(path),export_format='GLB',use_selection=True,export_apply=True,export_yup=True)
 with open(path,'rb') as fp:
  fp.seek(12);l=struct.unpack('<I',fp.read(4))[0];fp.read(4);g=json.loads(fp.read(l))
 count=sum(g['accessors'][p['indices']]['count']//3 for mesh in g['meshes'] for p in mesh['primitives'])
 print(name,count,flush=True)
 files.append(dict(file=name+'.glb',objects=[o.name for o in objs],triangles=count,bounds={fn.__name__:[round(fn(v[i] for o in objs for v in o.bound_box),4) for i in range(3)] for fn in [min,max]}))
# Surround
def card(m,x,y,z,dx,dy,h):
 face((m,0),[(x+i*dx/2,y+i*dy/2,z+j*h/2) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],[(0,0),(1,0),(1,1),(0,1)])
for i in range(-1,2):
 card(hell,i*28,13,-1,28,0,28);card(hell,i*28,-29,3,-28,0,28)
for i in [-1,1]:card(hell,42*i,-8,4,0,-42*i,42)
for x in range(-42,42,14):
 for y in range(-29,13,7):
  face((hell,0),[(x,y,-7),(x+14,y,-7),(x+14,y+7,-7),(x,y+7,-7)],[(0,0),(1,0),(1,.29),(0,.29)])
flush('SM_HellSky')
# platform
for i in range(101):
 p=(i-50)*.0597
 box(iron,p,0,-.036,.023,6,.072)
 box(dark,0,p,-.05,6,.019,.08)
for i in range(-2,3):
 box(iron,1.44*i,0,-.058,.13,6,.116,.007)
 box(iron,0,1.44*i,-.14,6,.14,.18)
for side in [-1,1]:
 box(iron,0,1+side*.34,.949,60,.084,.17,.009)
 box(brass,0,1+side*.34,1.034,60,.06,.009)
 for i in range(-30,31):box(dark,i,1+side*.32,.38,.08, .08,1.02)
for i in range(-40,41):
 x=i*.75;near=abs(i)<=4
 box(iron,x,1,1,.742,.59,.079,.006 if near else 0)
 for k in range(-1,2):
  lat(brass,x+k*.25,.66,1.039,[(.019,0),(.019,.009),(0,.009)],8)
 lat(brass,x,1,1.04,[(.118,0),(.116,.012),(.098,.014),(.093,.044),(.077,.044),(.077,0)] if near else [(.1,0),(.09,.04),(0,.04)],32 if near else 10)
 lat(glass,x,1,1.065,[(0,0),(.066,0),(.07,.01),(.082,.21),(.078,.21),(.065,.027),(0,.027)] if near else [(.07,0),(.082,.21)],40 if near else 10)
 if near:
  for h,r in [(.209,.08),(.026,.068),(.018,.068)]:
   lat(rim,x,1,1.065+h,[(r-.002,-.002),(r+.002,0),(r-.002,.002)],40)
 if near:
  for j in range(12):
   lat(brass,x+.104*cos(j*pi/6),1+.104*sin(j*pi/6),1.052,[(.006,0),(.006,.005),(0,.007)],6)
# jug shelf
box(iron,.39,.545,1.006,.51,.31,.088,.009)
x,y,z=.339,.549,1.05
lat(steel,x,y,z,[(.001,0),(.128,0),(.131,.012)]+[(.128-.04*sin(h*5),h) for h in [.02+i*.01 for i in range(30)]]+[(.104,.35),(.099,.35),(.079,.28),(.065,.12),(.091,.02),(.001,.02)],64,True)
lat(brass,x,y,z,[(.132,.004),(.132,.016),(.124,.018)],56)
lat(steel,x,y,z,[(.103,.344),(.108,.35),(.105,.355),(.099,.35)],64,True)
tube(steel,[(x+.116+.087*cos(tau*i/32),y,z+.207+.121*sin(tau*i/32)) for i in range(32)],V((0,1,0)),.016,10)
for side in [-1,1]:
 for x,y in [(1.03,1.62),(2.4,3.8),(2.52,-2.65),(2.8,-6),(3,-10),(3,-15)]:
  for h in [-1,13.46]:
   box(iron,side*(x+4)/2,y,h,4.32-x,.31,.28,.016)
   lat(brass,side*x,y,h-.16,[(.14,0),(.14,.32),(.06,.32)],16)
  for j in range(62):
   a=.38+pi/2*(j%2)
   tube(iron,[(side*x+.079*cos(a)*cos(u),y+.079*sin(a)*cos(u),-.9+j*.233+.147*sin(u)) for u in [tau*k/10 for k in range(10)]],V((-sin(a),cos(a),0)),.028,5)
 for y in [-15,-10,-6,-2.65,1.62,3.8]:
  box(dark,side*4,y,5.32,.34,.39,16.64)
 for y in [-5,-1,3,7,11,13]:
  box(iron,side*4,y,-3,.42,.52,8)
 for z in [-.65,.85,1.05]:
  box(iron,side*4,-7,z,.22,41,.15)
 for x in range(-12,13,2):
  box(iron,x,4,-2,.28,.32,5)
 box(iron,0,4,.5,30,.42,.24)
 box(fire,side*5,-7,-5,1.2,39,.1)
for i in range(450):
 x=random.uniform(-9,9);y=random.uniform(-19,9)
 if abs(x)<2.1 and y<2:continue
 z=random.uniform(-3,6);r=random.uniform(.003,.019)
 face((fire,0),[(x-r,y,z),(x+r,y,z),(x+r,y,z+3*r)])
flush('SM_HellLine')
for i in range(60):
 y=-2.5-.32*i;z=.18*(i+1)
 box(stone,0,y-.16,z-.174,3,.32,.348,.008)
 box(gold,0,y-.004,z-.018,2.99,.008,.009)
 if i%3==0:
  for side in [-1,1]:
   box(stone,side*1.59,y-.48,z+.09,.18,.96,.62,.012,-.5625)
   box(gold,side*1.59,y-.48,z+.402,.095,.96,.007,0,-.5625)
card(cloud,0,-23,7,-42,0,42)
flush('SM_Stairway')
lights=[]
def light(pos,c,p,r,target=None):
 d=b.data.lights.new('Light','AREA' if target else 'POINT');d.energy=p;d.color=c
 o=b.data.objects.new('Light',d);s.collection.objects.link(o);o.location=pos
 if target:d.size=r;o.rotation_euler=(V(target)-V(pos)).to_track_quat('-Z','Y').to_euler()
 else:d.shadow_soft_size=r
 lights.append(dict(position=pos,rgb=c,watts=p,radius_or_size=r,target=target))
warm=(1,.68,.39)
light((-.7,.23,2.8),warm,48,1,(0,1,1))
light((.5,2,2.1),(1,.8,.58),52,.7,(0,1,1))
for side in [-1,1]:
 for y in [3,-4,-10,-16]:light((side*3,y,-1),(1,.063,.006),385,1)
for i in range(5):
 light((0,-6-4*i,4+2.24*i),warm,200*1.62**i,3,(0,-3-4*i,.4+2.24*i))
json.dump(dict(files=files,units='meters Z up',eye=[0,0,1.65],stair_start=[0,-2.5,0],stair_top=[0,-21.7,10.8],lights=lights),open('export/manifest.json','w'),indent=2)
s.world=b.data.worlds.new('Ash');s.world.color=(.055,.032,.025)
s.render.engine='BLENDER_EEVEE';s.eevee.shadow_pool_size='1024';s.eevee.taa_render_samples=32
s.render.resolution_x=1280;s.render.resolution_y=720;s.render.resolution_percentage=100
s.view_settings.look='AgX - Medium High Contrast'
tree=b.data.node_groups.new('Bloom','CompositorNodeTree');s.compositing_node_group=tree
tree.interface.new_socket(name='Image',in_out='OUTPUT',socket_type='NodeSocketColor')
gl=tree.nodes.new('CompositorNodeGlare');gl.inputs['Type'].default_value='Bloom'
tree.links.new(tree.nodes.new('CompositorNodeRLayers').outputs['Image'],gl.inputs[0]);tree.links.new(gl.outputs[0],tree.nodes.new('NodeGroupOutput').inputs[0])
b.ops.object.camera_add();cam=s.camera=b.context.object
for name,y,z,dy,dz,l in [('look_line',0,1.65,1,-.59,16),('look_stairs',0,1.65,-1,-.043,16),('mid_climb',-12.1,7.05,-1,.32,21)]:
 cam.location=(0,y,z);cam.rotation_euler=V((0,dy,dz)).to_track_quat('-Z','Y').to_euler();cam.data.lens=l
 s.render.filepath=os.path.abspath('preview/'+name+'.png');b.ops.render.render(write_still=True)

