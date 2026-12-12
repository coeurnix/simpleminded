import bpy as b,os,json,random
from math import *
from mathutils import Vector as V
b.ops.wm.read_factory_settings(use_empty=True)
s=b.context.scene
random.seed(17)
mats=[]
S,C,I,R,B,Y,W,M,P,H,A,F,T,G,L=range(15)
for i,name in enumerate('Steel Copper Iron Red Blue Yellow Ivory Mint Berry Chocolate Syrup Quarry Ceramic Block Light'.split()):
 m=b.data.materials.new(name);mats.append(m);m.use_nodes=True
 nt=m.node_tree;p=nt.nodes.get('Principled BSDF')
 p.inputs['Metallic'].default_value=.78 if i<2 else .34 if i<6 else .08
 if i==L:
  p.inputs['Emission Color'].default_value=(1,1,.9,1);p.inputs['Emission Strength'].default_value=6;continue
 for suffix,socket in [('.jpg','Base Color'),('R.jpg','Roughness'),('N.png','Normal')]:
  path=os.path.abspath('textures/'+name+suffix)
  if not os.path.exists(path):continue
  t=nt.nodes.new('ShaderNodeTexImage');t.image=b.data.images.load(path,check_existing=True)
  if suffix!='.jpg':t.image.colorspace_settings.name='Non-Color'
  if socket=='Normal':
   n=nt.nodes.new('ShaderNodeNormalMap');nt.links.new(t.outputs[0],n.inputs[1]);t=n
  nt.links.new(t.outputs[0],p.inputs[socket])
verts=[];faces=[];ids=[];smooth=[];parts=[];assets={};manifest={}
def mesh(v,f,m,sm=False):
 k=len(verts);verts.extend(v)
 for a in f:faces.append(tuple(k+j for j in a));ids.append(m);smooth.append(sm and len(a)==4)
def box(q,d,m=S):
 x,y,z=q;a,h,c=[i/2 for i in d]
 mesh([(x+i*a,y+j*h,z+l*c) for l in (-1,1) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],[(3,2,1,0),(4,5,6,7)]+[(i,(i+1)%4,(i+1)%4+4,i+4) for i in range(4)],m)
def tube(a,d,r,m=S,n=16,end=None):
 a=V(a);d=V(d);u=(d-a).normalized();v=u.orthogonal().normalized();w=u.cross(v)
 ring=[v*cos(t*tau/n)+w*sin(t*tau/n) for t in range(n)]
 mesh([a+j*r for j in ring]+[d+j*(r if end==None else end) for j in ring],[tuple(reversed(range(n))),tuple(range(n,n*2))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)],m,True)
def cyl(x,y,z,r,h,m=S,n=24,e=None):tube((x,y,z-h/2),(x,y,z+h/2),r,m,n,e)
def ball(q,d,m,n=16):
 x,y,z=q;a,h,c=d
 mesh([(x+a*cos(t*pi/10)*cos(i*tau/n),y+h*cos(t*pi/10)*sin(i*tau/n),z+c*sin(t*pi/10)) for t in range(-5,6) for i in range(n)],[(j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i) for j in range(10) for i in range(n)],m,True)
font=b.data.fonts.load('C:/Windows/Fonts/arialbd.ttf')
def label(q,string,width,height,m=W,angle=0):
 f=b.data.curves.new('Lettering','FONT');f.font=font;f.body=string;f.align_x='CENTER';f.align_y='CENTER';f.resolution_u=3;f.extrude=.001
 o=b.data.objects.new('Type',f);s.collection.objects.link(o);b.context.view_layer.update()
 o.scale=(width/o.dimensions.x,height/o.dimensions.y,1);o.location=q;o.rotation_euler=(pi/2,0,angle);b.context.view_layer.update()
 me=o.evaluated_get(b.context.evaluated_depsgraph_get()).to_mesh()
 mesh([o.matrix_world@v.co for v in me.vertices],[p.vertices[:] for p in me.polygons],m);b.data.objects.remove(o,do_unlink=True)
def flush(name,bev=0):
 me=b.data.meshes.new(name);me.from_pydata(verts,[],faces);me.update()
 obj=b.data.objects.new(name,me);s.collection.objects.link(obj);parts.append(obj)
 used=sorted(set(ids))
 for j in used:me.materials.append(mats[j])
 uv=me.uv_layers.new()
 for p,j,sm in zip(me.polygons,ids,smooth):
  p.material_index=used.index(j);p.use_smooth=sm
  k=max(range(3),key=lambda i:abs(p.normal[i]))
  for l in p.loop_indices:
   x,y,z=verts[me.loops[l].vertex_index];uv.data[l].uv=((y if k==0 else x)/2,(y if k==2 else z)/2)
 verts.clear();faces.clear();ids.clear();smooth.clear()
 if bev:
  mod=obj.modifiers.new('Edge','BEVEL');mod.width=bev;mod.segments=2;mod.harden_normals=True
  b.context.view_layer.objects.active=obj;b.ops.object.modifier_apply(modifier=mod.name)
def save(name,points):
 name='SM_'+name;b.ops.object.select_all(action='DESELECT')
 for o in parts:o.select_set(True)
 bounds=[v for o in parts for v in o.bound_box]
 manifest[name]=dict(file=name+'.glb',objects=[o.name for o in parts],min=list(map(min,zip(*bounds))),max=list(map(max,zip(*bounds))),points=points,triangles=sum(len(p.vertices)-2 for o in parts for p in o.data.polygons))
 b.ops.export_scene.gltf(filepath=os.path.abspath('export/'+name+'.glb'),export_format='GLB',use_selection=True,export_apply=True)
 assets[name]=parts.copy();parts.clear()
 for o in assets[name]:o.hide_render=True
colors=['Red','Blue','Yellow'];points={}
for i,col in enumerate(colors):
 x=(i-1)*.42;points[col]=[x,-.155,-.072]
 tube((-.076,0,0),(.076,0,0),.03,S,32)
 for u in (-.026,.026):box((u,0,.102),(.018,.034,.204),C)
 cyl(0,0,.182,.043,.036,I);ball((0,0,.242),(.077,)*3,R+i,32)
 flush(col+'Switch',.003);save('Lever_'+col,dict(pivot=[0]*3,grab=[0,0,.242],worldPivot=[31-x,-4.655,1.228],worldGrab=[31-x,-4.655,1.47]))
box((0,-.05,0),(1.3,.1,.6));box((0,-.104,0),(1.27,.016,.565),I)
for i,x in enumerate([-.42,0,.42]):
 box((x,-.116,.064),(.392,.016,.395),S);box((x,-.128,.067),(.105,.012,.31),I)
 for u in [-.064,.064]:box((x+u,-.143,-.072),(.022,.07,.082),C)
 box((x,-.124,-.204),(.397,.02,.13),R+i);box((x,-.137,-.204),(.38,.01,.11),W)
 for u in [-.17,.17]:tube((x+u,-.12,.23),(x+u,-.135,.23),.014,I,6)
flush('SwitchCabinet',.004)
for x,t in zip([-.42,0,.42],['STEAM VENT','SHUTTER','TAFFY MIXER']):label((x,-.144,-.204),t,.354,.052,I)
flush('Engraving');points.update(worldOrigin=[31,-4.81,1.3],stand=[31,-3.9,0]);save('LeverPanel_Base',points)
box((0,.023,1.5),(2.4,.03,3),I)
for j in range(30):
 box((0,0,.05+j*.1),(2.396,.052,.098),M)
 if j in [3,7,20,25]:ball((.72*(-1)**j,-.025,.05+j*.1),(.155,.009,.025),S)
box((0,-.007,.066),(2.4,.095,.132),S)
for x in [-.24,.24]:box((x,-.085,.1),(.045,.12,.05),I)
tube((-.26,-.14,.1),(.26,-.14,.1),.025)
flush('SlattedCurtain',.008)
label((0,-.03,1.48),'KEEP CLEAR',1.89,.242,I);flush('Stencil');save('RollingShutter',dict(grab=[0,-.14,.1],worldOrigin=[33.9,-3,0],stand=[33,-3,0]))
mesh([(22,-5,0),(34,-5,0),(34,5,0),(22,5,0)],[(0,1,2,3)],F);box((28,0,6.96),(12,10,.08),I)
for a,h,m in [(0,.25,P),(.25,2.25,T),(2.25,2.5,P),(2.5,6.92,G)]:
 for y in [-4.9,4.9]:box((28,y,(a+h)/2),(12,.2,h-a),m)
 for x,y,w,z in [(22.1,3,.6,2.2),(33.9,-3,1.2,3)]:
  for l,r,k in [(-4.8,y-w,a),(y+w,4.8,a),(y-w,y+w,max(z,a))]:
   if h>k:box((x,(l+r)/2,(h+k)/2),(.2,r-l,h-k),m)
flush('KitchenShell')
for x,y,w,z in [(22.23,3,.6,2.2),(33.77,-3,1.2,3)]:
 for u in [-1,1]:box((x,y+u*(w+.057),z/2),(.12,.114,z))
 box((x,y,z+.08),(.14,2*w+.23,.16))
box((33.58,-3,3.29),(.44,2.84,.56),M)
box((33.54,-3,3.29),(.48,2.59,.41),I)
label((33.294,-3,3.29),'CONTROL ROOM  >',2.32,.25,W,-pi/2)
box((26.6,4.28,3.43),(8.75,1.03,.14))
for x in range(23,31):
 box((x,4.26,3.3),(.11,1,.14),I)
 tube((x,4.75,2.6),(x,3.86,3.31),.058)
 tube((x,3.82,3.5),(x,3.82,4.56),.036,R)
for z in [4,4.55]:
 for j in range(44):tube((22.2+j*.2,3.82,z),(22.4+j*.2,3.82,z),.044,[R,W][j%2],12)
for y in [-4.57,4.58]:
 for j in range(3):
  z=5.15+.44*j;r=.075+.038*j
  tube((25.5 if y<0 else 22.2,y,z),(33.8,y,z),r,[C,S,S][j],24)
  for x in range(26 if y<0 else 23,34):tube((x,y,z),(x+.08,y,z),r+.035,I)
for x in [22.48,33.5]:
 for z in [4.5,4.9]:tube((x,-3.3 if x<23 else -4.57,z),(x,3.5,z),.106)
 for y in [-1.32,-.94,1.46]:
  cyl(x,y,2.52,.1,4.96)
  for z in [.24,1.4,2.8,4.4]:cyl(x,y,z,.14,.09,I)
for x in (24,28,32):
 box((x,0,6.75),(.19,9.6,.29))
 for y in [-2.65,2.65]:
  for v in [-.8,.8]:cyl(x+v,y,6.54,.016,.76)
  box((x,y,6.17),(2.05,.47,.12))
  for v in [-.12,.12]:tube((x-.95,y+v,6.075),(x+.95,y+v,6.075),.046,L)
for y in [-2.5,2.5]:
 box((28,y,.002),(.34,3.6,.004),I)
 for j in range(60):box((28,y-1.77+j*.06,.005),(.32,.025,.006))
for z in [4,4.55]:tube((31,3.82,z),(31,4.8,z),.044,R)
tube((31,3.82,3.5),(31,3.82,4.56),.04,R)
for x in [25.5,33.67]:
 cyl(x,-4.57,5.56,.17,1.2)
for x,y in [(25.5,-2),(31,2)]:
 for j in range(8):
  t=j*pi/4
  def cap(r,z):return (x+r*cos(t),y+r*sin(t),z)
  for a,d in [((.34,3.19),(.81,3.08)),((.81,3.08),(1.32,2.82)),((1.32,2.82),(1.48,2.67))]:tube(cap(*a),cap(*d),.017,C,8)
 u=x+.84;v=y-.53
 cyl(u,v,3.01,.41,.095,S,40);cyl(u,v,3.077,.363,.054,C,40)
 for i in [-1,1]:cyl(u+i*.14,v,3.15,.026,.11,I)
 tube((u-.16,v,3.2),(u+.16,v,3.2),.027,I)
for x in [22.48,33.5]:
 for y in [3.5,-3.3 if x<23 else -4.57]:
  for z in [4.5,4.9]:
   tube((x,y,z),(22.2 if x<23 else 33.8,y,z),.106)
   ball((x,y,z),(.109,)*3,S,12)
for x in [23,26,29,32]:
 tube((x,4.59,4.93),(x,4.59,6.3),.04,I)
 tube((x,4.59,6.3),(x,4.8,6.3),.04,I)
for x,y in [(25.5,-2),(31,2)]:
 tube((x,y,4.28),(x,y,5.27),.047,I)
 tube((x,y,5.27),(x,4.57 if y>0 else -4.57,5.27),.047,I)
 for i in [-1,1]:
  tube((x+i*.16,y,3.35),(x+i*.16,y,3.54),.036)
 for j in range(12):
  t=j*pi/6
  cyl(x+.84+.325*cos(t),y-.53+.325*sin(t),3.113,.023,.026,S,6)
flush('Utilities')
label((28,4.791,2.97),'SUGARBELLE CANDY CO.',5.32,.51,P)
label((33.79,1.6,3.35),'SUGARBELLE',3.7,.65,P,-pi/2)
label((33.79,1.6,2.78),'CANDY CO.',1.84,.29,P,-pi/2)
for j in range(80):
 t=j*.18;r=.024+.005*j
 tube((33.77,3.99+r*cos(t),3.2+r*sin(t)),(33.77,3.99+(r+.005)*cos(t+.18),3.2+(r+.005)*sin(t+.18)),.045,P,8)
tube((33.77,3.99,2.32),(33.77,3.99,2.79),.034,W)
flush('FoundrySigns')
def wheel(x,y,z,r):
 for j in range(24):
  t=j*pi/12;a=(x+r*cos(t),y,z+r*sin(t))
  tube(a,(x+r*cos(t+pi/12),y,z+r*sin(t+pi/12)),.018,R,8)
  if j%6==0:tube((x,y,z),a,.014,R,8)
 tube((x,y-.18 if x==29.4 else y-.03,z),(x,y+.03 if x==29.4 else y+.19,z),.035)
for number,(x,y) in enumerate([(25.5,-2),(31,2)],1):
 for i in [-1,1]:
  for j in [-1,1]:
   u=x+i*.84;v=y+j*.84
   cyl(u,v,.44,.094,.88,S,16,.15);cyl(u,v,.04,.19,.08,I)
 cyl(x,y,.78,.82,.48,C,64,1.47);cyl(x,y,1.83,1.47,1.62,C,64)
 for z,r,h in [(1,1.49,.1),(1.39,1.49,.124),(2.32,1.49,.13),(2.64,1.53,.073)]:
  cyl(x,y,z,r,h,S,64)
  for j in range(36):
   t=j*pi/18;u=cos(t);v=sin(t)
   tube((x+u*(r-.02),y+v*(r-.02),z),(x+u*(r+.024),y+v*(r+.024),z),.026,S,6)
 for z,r,h,e in [(2.74,1.48,.15,1.32),(2.94,1.32,.25,.81),(3.12,.81,.11,.34)]:cyl(x,y,z,r,h,C,64,e)
 for z,r,h,m in [(3.2,.4,.1,S),(3.37,.16,.28,I),(3.53,.31,.16,B),(3.86,.244,.55,B),(4.17,.273,.09,I),(4.24,.239,.065,B)]:cyl(x,y,z,r,h,m,32)
 for j in range(20):cyl(x+.245*cos(j*pi/10),y+.245*sin(j*pi/10),3.87,.024,.48,B,8)
 box((x+.28,y,3.81),(.2,.3,.24),B)
 box((x,y-1.47,1.96),(.86,.074,.38),S);box((x,y-1.513,1.96),(.8,.02,.33),I)
 label((x,y-1.53,2.02),'KETTLE  0'+str(number),.68,.116)
 label((x,y-1.53,1.88),'SUGARBELLE',.46,.063)
 tube((x,y-1.1,.84),(x,y-1.79,.84),.098);cyl(x,y-1.76,.69,.1,.36)
 wheel(x,y-1.81,1.12,.127)
 tube((x,y-1.63,.85),(x,y-1.63,1.15),.043)
 for r,v,m in [(.17,1.55,I),(.145,1.575,W)]:tube((x-.63,y-1.24,1.66),(x-.63,y-v,1.66),r,m,32)
 tube((x-.63,y-1.59,1.66),(x-.56,y-1.59,1.74),.012,I)
 side=-1 if number==1 else 1
 for j in [-1,1]:
  u=x+side*1.59;v=y+j*.31
  tube((u,v,0),(u,v,3.03),.04,Y);tube((u,v,3.03),(x+side*1.29,v,2.79),.04,Y)
 for j in range(10):tube((u,y-.31,.21+j*.28),(u,y+.31,.21+j*.28),.036)
 for j in range(17):
  t=random.uniform(-1.24,-.69);h=random.uniform(.1,.77)
  ball((x+1.47*cos(t),y+1.47*sin(t),2.61-h/2),(.029,.03,h/2),H,10)
 for j in range(28):
  ball((x+random.uniform(-.53,.53),y-1.73+random.uniform(-.22,.22),.003),(.18*random.random(),.13*random.random(),.003),A if j%3 else H,10)
 flush('Cooker0'+str(number))
x=29.4;y=-4.45
cyl(x,y,2.6,.096,5.2)
for z in [.23,1.52,1.99,3.6,4.9]:cyl(x,y,z,.135,.077,C)
tube((x,y,1.8),(x,-4.34,1.8),.088);tube((x,-4.36,1.8),(x,-4.24,1.8),.09,S,24,.145)
tube((x,-4.24,1.8),(x,-4.235,1.8),.119,I)
wheel(x,-4.29,1.2,.16)
box((23.41,-3.98,.13),(1.94,1.16,.26),I);box((23.41,-4,.52),(1.8,.9,.65),Y)
for j in [-1,1]:
 x=23.41+j*.59
 box((x,-4.21,1.11),(.42,.5,1.03),Y)
 tube((x,-4.5,1.58),(x,-3.91,1.58),.22,Y,32)
 tube((x,-3.89,1.58),(x+j*.21,-3.89,1.58+j*.43),.099,Y)
 for u,z in [(x,1.58),(x+j*.21,1.58+j*.43)]:
  tube((u,-4,z),(u,-3.37,z),.074);tube((u,-3.4,z),(u,-3.35,z),.094,I)
for j in range(8):
 y=-3.78+j*.048
 def pull(t):return (22.82+1.18*t,y,1.68-.39*sin(pi*t))
 for k in range(14):tube(pull(k/14),pull((k+1)/14),.039,W,10)
for i in [-1,1]:
 for j in [-1,1]:
  x=33+.38*i;y=4+.485*j;cyl(x,y,.64,.03,1.14);tube((x-.06,y,.092),(x+.06,y,.092),.092,I)
for z in [.22,.64,1.06]:
 box((33,4,z),(.87,1.08,.065))
 for i in range(4):
  for j in range(6):box((32.71+i*.192,3.57+j*.17,z+.064),(.173,.154,.067),H)
for j in range(6):
 x=22.72+j%2*.72;y=.18+j//2*.56
 ball((x,y,.43),(.38,.304,.43),W);cyl(x,y,.82,.08,.16,W,16,.16);cyl(x,y,.78,.105,.036,R)
flush('ConfectioneryEquipment',.006)
cams=[((22.4,-4.6,5.5),(29,2,1)),((33.6,4.6,4),(30.5,-4.5,1.2)),((26.5,-4.75,2.4),(31,-4.9,1.2))]
save('KettleRoom',dict(entry=[22,3,0],exit=[34,-3,0],vent=[29.4,-4.24,1.8],cameras=cams))
json.dump(manifest,open('export/manifest.json','w'),indent=2)
s.render.engine='CYCLES';s.view_settings.look='AgX - Medium High Contrast';s.view_settings.exposure=-.75;s.cycles.samples=4;s.cycles.max_bounces=3;s.cycles.use_denoising=True
s.render.resolution_x=1280;s.render.resolution_y=720;s.render.resolution_percentage=100
s.world=b.data.worlds.new('Night');s.world.color=(.22,.24,.26)
b.ops.object.camera_add();cam=s.camera=b.context.object;cam.data.clip_start=.006
def aim(o,t):o.rotation_euler=(V(t)-o.location).to_track_quat('-Z','Y').to_euler()
def light(q,t,en,size,color=(1,.94,.84)):
 b.ops.object.light_add(type='AREA',location=q);o=b.context.object;o.data.energy=en;o.data.shape='RECTANGLE';o.data.size=size;o.data.size_y=size*.48;o.data.color=color;aim(o,t);return o
def render(name,q,t,lens=18):
 cam.location=q;aim(cam,t);cam.data.lens=lens;s.render.filepath=os.path.abspath('preview/'+name+'.png');b.ops.render.render(write_still=True)
a=light((-2,-3,3),(0,0,0),280,3);d=light((2,0,2),(0,0,0),160,2)
for name,objs in assets.items():
 if name.endswith('Room'):continue
 for o in objs:o.hide_render=False
 if 'Base' in name:render(name,(.31,-2,.28),(0,0,0),47)
 elif 'Shutter' in name:render(name,(1,-7,2.4),(0,0,1.5),43)
 else:render(name,(.42,-.84,.33),(0,0,.14),42)
 for o in objs:o.hide_render=True
a.hide_render=d.hide_render=True;s.render.engine="BLENDER_EEVEE";s.eevee.taa_render_samples=16;s.eevee.shadow_pool_size="1024"
for name,objs in assets.items():
 for o in objs:
  o.hide_render=False
  if 'Room' in name:continue
  if 'Shutter' in name:o.location=(33.9,-3,0);o.rotation_euler.z=-pi/2
  else:o.location=manifest[name]['points'].get('worldPivot',(31,-4.81,1.3));o.rotation_euler.z=pi
for x in [24,28,32]:
 for y in [-2.65,2.65]:light((x,y,5.99),(x,y,0),205,2.2,(.83,1,.95))
light((28,0,4),(32,-4,1),95,3)
light((27,1,4),(25,-2,1),120,2)
light((28,-3.9,3.1),(26,-2,1.6),105,2)
light((31,-1.6,3.6),(31,2,1.8),125,2)
for i,(q,t) in enumerate(cams):render('CAM'+str(i+1),q,t)
render('Overview',(33.3,-4.5,3.35),(27,1,1.95),16)
render('Puller',(23.22,-1.44,2.18),(23.41,-4,1.14),26)
s.view_settings.exposure=0.25;render('PanelDetail',(30.38,-3.13,1.62),(31,-4.7,1.3),39)



