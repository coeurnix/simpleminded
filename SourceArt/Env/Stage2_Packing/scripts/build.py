import bpy as b, os, json,random
from math import *
from mathutils import Vector as V
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
b.ops.wm.read_factory_settings(use_empty=True)
S=b.context.scene
S.render.engine='CYCLES'
S.view_settings.exposure=-.15
S.cycles.samples=10
S.cycles.use_denoising=True
S.cycles.max_bounces=3
S.world=b.data.worlds.new('Night')
S.world.color=(.045,.06,.09)
S.view_settings.view_transform='AgX'
S.view_settings.look='AgX - Medium High Contrast'
random.seed(32)
M={};O=[];manifest={}
def mat(n,c,metal=0,r=.48,e=0,tex=None):
 m=M[n]=b.data.materials.new(n);m.use_nodes=True
 t=m.node_tree;p=t.nodes.get('Principled BSDF').inputs
 col=tuple((i/255)**2.2 for i in bytes.fromhex(c))+(1,)
 p['Base Color'].default_value=col;p['Metallic'].default_value=metal;p['Roughness'].default_value=r
 if e:p['Emission Color'].default_value=col;p['Emission Strength'].default_value=e
 if tex:
  q=t.nodes.new('ShaderNodeTexImage');q.image=b.data.images.load(os.path.abspath('textures/'+tex+'.png'),check_existing=True)
  t.links.new(q.outputs[0],p['Base Color'])
for n in ['wall','floor','brand','taffy','hazard','kitchen','notes']+['key'+str(i) for i in range(12)]:mat(n,'ffffff',0,.39 if n=='floor' else .59,0,n)
for n,c in zip('mint dark ivory rose pink red blue gold wood tape black green'.split(),'79b4a1 344450 f4ead3 d87894 f3afc1 c33535 174b91 eab23d ae8056 d1ae85 222731 48995e'.split()):mat(n,c)
mat('alloy','c2cacc',.78,.3);mat('iron','5f7179',.65);mat('rubber','20232a',0,.73)
mat('LED','ff1121',0,.23,5);mat('lamp','fff4dc',0,.23,9)
mat('film','ebfbff',0,.14)
for name in ['alloy','iron','mint','rose','gold','floor','wall']:
 t=M[name].node_tree
 bs=t.nodes.get('Principled BSDF').inputs
 def image_node(file,raw=False):
  q=t.nodes.new('ShaderNodeTexImage');q.image=b.data.images.load(os.path.abspath('textures/'+file),check_existing=True)
  if raw:q.image.colorspace_settings.name='Non-Color'
  return q.outputs[0]
 if name not in ('floor','wall'):t.links.new(image_node(name+'.jpg'),bs['Base Color'])
 if name in ('floor','iron'):t.links.new(image_node('rough.png',True),bs['Roughness'])
 if name in ('floor','wall','mint'):
  normal=t.nodes.new('ShaderNodeNormalMap')
  t.links.new(image_node('grain.png',True),normal.inputs['Color'])
  normal.inputs['Strength'].default_value=.57
  t.links.new(normal.outputs[0],bs['Normal'])
p=M['film'].node_tree.nodes.get('Principled BSDF').inputs;p['Alpha'].default_value=.17
M['film'].surface_render_method='BLENDED'
verts=[];faces=[];uv=[];mats=[];smooth=[]
def face(f,m,coords=None,sm=False):
 faces.append(f);mats.append(m);smooth.append(sm)
 if coords is None:
  a=[V(verts[i]) for i in f];normal=(a[1]-a[0]).cross(a[2]-a[0])
  k=max(range(3),key=lambda i:abs(normal[i]))
  coords=[(v[1 if k==0 else 0]/(.29 if m=='alloy' else 2.4),v[1 if k==2 else 2]/(.29 if m=='alloy' else 2.4)) for v in a]
 uv.extend(coords)
def box(m,x,y,z,w,d,h):
 i=len(verts)
 verts.extend([(x+a*w/2,y+c*d/2,z+g*h/2) for g in (-1,1) for a,c in [(-1,-1),(1,-1),(1,1),(-1,1)]])
 for f in [(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]:face([i+j for j in f],m)
def panel(m,x,y,z,w,h,side=0):
 u,v=[((1,0,0),(0,0,1)),((-1,0,0),(0,0,1)),((0,-1,0),(0,0,1)),((0,1,0),(0,0,1))][side]
 i=len(verts);coords=[(0,0),(1,0),(1,1),(0,1)]
 verts.extend([tuple(V((x,y,z))+V(u)*((a-.5)*w)+V(v)*((c-.5)*h)) for a,c in coords])
 face(list(range(i,i+4)),m,coords)
def rod(m,a,c,r,n=12,r2=None):
 i=len(verts);v=(V(c)-V(a)).normalized();u=v.orthogonal().normalized();w=v.cross(u)
 for pt,R in [(a,r),(c,r if r2==None else r2)]:
  verts.extend([tuple(V(pt)+R*(u*cos(j*tau/n)+w*sin(j*tau/n))) for j in range(n)])
 for j in range(n):
  k=(j+1)%n;face([i+j,i+k,i+k+n,i+j+n],m,None,True)
 face(list(reversed(range(i,i+n))),m);face(list(range(i+n,i+n*2)),m)
def flush(name,bev=0):
 mesh=b.data.meshes.new(name);mesh.from_pydata(verts,[],faces)
 layer=mesh.uv_layers.new()
 layer.data.foreach_set('uv',[s for pair in uv for s in pair])
 names=list(dict.fromkeys(mats))
 for n in names:mesh.materials.append(M[n])
 for f,m,s in zip(mesh.polygons,mats,smooth):f.material_index=names.index(m);f.use_smooth=s
 obj=b.data.objects.new(name,mesh);S.collection.objects.link(obj);O.append(obj)
 if bev:
  mod=obj.modifiers.new('Radius','BEVEL');mod.width=bev;mod.segments=2;mod.harden_normals=True
  b.context.view_layer.objects.active=obj;b.ops.object.modifier_apply(modifier=mod.name)
 for l in [verts,faces,mats,smooth,uv]:l.clear()
def export(n,points):
 if os.environ.get('SM_EXPORT_ONLY') and n!='PackingFloor':return
 b.ops.object.select_all(action='DESELECT')
 for o in O:o.select_set(True)
 file='SM_'+n+'.glb'
 b.context.view_layer.update()
 a=[v for o in O for v in o.bound_box]
 count=sum(len(o.data.loop_triangles) for o in O)
 manifest[n]=dict(file=file,objects=[o.name for o in O],min=[round(min(c),6) for c in zip(*a)],max=[round(max(c),6) for c in zip(*a)],points=points,triangles=count)
 print(manifest[n],flush=True)
 b.ops.export_scene.gltf(filepath=os.path.abspath('export/'+file),export_format='GLB',use_selection=True,export_apply=True)
def light(pt,en,size,color=(1,1,1),target=None):
 l=b.data.lights.new('Softbox','AREA');l.use_shadow=size<3;l.energy=en;l.shape='DISK';l.size=size;l.color=color
 o=b.data.objects.new('Light',l);S.collection.objects.link(o);o.location=pt
 if target:o.rotation_euler=(V(target)-V(pt)).to_track_quat('-Z','Y').to_euler()
 return o
def render(n,pt,target,width=1440,fov=90):
 if os.environ.get('SM_EXPORT_ONLY'):return
 c=b.data.cameras.new(n);o=b.data.objects.new(n,c);S.collection.objects.link(o);S.camera=o;o.location=pt;o.rotation_euler=(V(target)-V(pt)).to_track_quat('-Z','Y').to_euler();c.angle=radians(fov);c.clip_start=.01
 S.render.resolution_x=width;S.render.resolution_y=width*9//16;S.render.resolution_percentage=100
 S.render.filepath=os.path.abspath('preview/'+n+'.png')
 b.ops.render.render(write_still=True)
box('alloy',0,-.015,0,.12,.03,.18)
box('black',0,-.031,.066,.091,.004,.017)
for i in range(12):
 x=(i%3-1)*.031;z=.034-i//3*.03
 box('rubber',x,-.034,z,.027,.01,.023)
for x in [-.05,.05]:
 for z in [-.08,.08]:
  rod('iron',(x,-.03,z),(x,-.031,z),.0035)
  box('black',x,-.0311,z,.004,.0003,.0007)
flush('KeypadBody',.0017)
for i in range(12):panel('key'+str(i),(i%3-1)*.031,-.0391,.034-i//3*.03,.023,.017)
flush('Legends')
box('LED',0,-.034,.066,.076,.003,.006);flush('KeypadLED',.001)
export('Keypad',{'mount':[21.8,1.95,1.4],'specified':[21.9,1.95,1.4],'stand':[21.1,1.95,0]})
L=light((-.18,-.35,.25),5,.32,target=(0,0,0))
render('SM_Keypad',(.075,-.39,.04),(0,-.02,0),1088,56)
L.hide_render=True
K=O;O=[]
for o in K:o.hide_render=True
box('ivory',0,-.014,0,1.78,.027,1.08)
for s in [-1,1]:
 box('alloy',0,-.021,s*.534,1.8,.042,.032)
 box('alloy',s*.884,-.021,0,.032,.042,1.068)
 for t in [-1,1]:box('dark',t*.879,-.023,s*.532,.042,.046,.036)
box('alloy',0,-.065,-.538,1.15,.095,.012);box('alloy',0,-.11,-.527,1.15,.009,.024)
for x,m in [(-.39,'red'),(-.2,'blue')]:
 rod('ivory',(x,-.072,-.52),(x+.11,-.072,-.52),.011)
 rod(m,(x+.11,-.072,-.52),(x+.15,-.072,-.52),.012)
flush('WhiteboardFrame',.003)
panel('notes',0,-.028,0,1.742,1.04);flush('ShiftNotes')
export('Whiteboard',{'mount':[12,-4.8,1.55],'specified':[12,-5,1.55],'stand':[12,-4,0]})
L=light((-1,-2,1),140,2,target=(0,0,0))
render('SM_Whiteboard',(.2,-2.45,.12),(0,0,0),1600,50)
L.hide_render=True
W=O;O=[]
for o in K:o.hide_render=False;o.rotation_euler.z=-pi/2;o.location=(21.8,1.95,1.4)
for o in W:o.rotation_euler.z=pi;o.location=(12,-4.8,1.55)
def flat(m,x,y,z,w,d):
 i=len(verts);coords=[(0,0),(1,0),(1,1),(0,1)]
 verts.extend([(x+(a-.5)*w,y+(c-.5)*d,z) for a,c in coords]);face(list(range(i,i+4)),m,coords if m=='hazard' else None)
flat('floor',15,0,0,14,10)
box('iron',15,0,5.97,14,10,.06)
for s in [-1,1]:
 box('wall',15,4.9*s,3,14,.2,6)
 box('rose',15,4.797*s,1.22,13.6,.005,.42)
 box('dark',15,4.784*s,.075,13.6,.032,.15)
for x,y,s in [(8.1,0,1),(21.9,3,-1)]:
 for a,c in [(-4.8,y-.6),(y+.6,4.8)]:
  box('wall',x,(a+c)/2,3,.2,c-a,6)
  box('rose',x+s*.103,(a+c)/2,1.22,.005,c-a,.42)
  box('dark',x+s*.116,(a+c)/2,.075,.032,c-a,.15)
 box('wall',x,y,4.1,.2,1.2,3.8)
 for j in [-1,1]:
  box('iron',x+s*.11,y+j*.66,1.1,.09,.12,2.2)
  box('alloy',x+s*.157,y+j*.611,1.1,.014,.022,2.2)
 box('iron',x+s*.11,y,2.265,.09,1.44,.13)
flush('Hall')
panel('brand',15,4.796,3.08,8.5,2.45)
box('dark',21.05,2.41,2.62,1.45,.083,.47)
panel('kitchen',21.05,2.367,2.62,1.42,.42)
for x in [20.43,21.61]:
 rod('iron',(x,2.41,2.85),(x,2.41,5.94),.019)
flat('hazard',21.31,3,.002,.94,1.8)
for y in [-.72,1.05]:flat('gold',14.45,y,.001,12.4,.064)
for x in [18.92,20.62]:flat('gold',x,2.62,.001,.064,3.06)
flat('gold',14.42,4.16,.001,12.4,.064)
for x in [10,14,18]:
 for j in [-1,1]:
  a=V((x,.16,.002));c=V((x-.29,.16+j*.24,.002));u=V((.085,0,0))
  i=len(verts);verts.extend([tuple(p) for p in [a,c,c+u,a+u]])
  face(list(range(i,i+4))[:: -j],'gold')
rod('iron',(21.778,1.95,1.49),(21.778,1.95,5.9),.013)
for h in [1.66,2.55,3.45,4.35,5.25]:box('alloy',21.78,1.95,h,.04,.074,.019)
flush('Wayfinding')
for x in [8.38,11.7,15,18.3,21.59]:
 for z in [5.14,5.84]:
  for dz in [-.07,.07]:box('iron',x,0,z+dz,.19,9.6,.022)
  box('dark',x,0,z,.03,9.6,.14)
 for j in range(12):
  y=-4.8+.8*j
  rod('iron',(x,y,5.2 if j%2 else 5.78),(x,y+.8,5.78 if j%2 else 5.2),.055,6)
 for s in [-1,1]:box('dark',x,4.71*s,4.98,.32,.17,.36)
for j in range(33):box('dark',15,-4.64+.29*j,5.927,13.6,.055,.025)
for y,z,r,m in [(3.78,4.77,.235,'alloy'),(-3.85,4.74,.23,'iron'),(-.25,4.85,.075,'red'),(.03,4.85,.054,'alloy'),(4.38,4.68,.067,'red')]:
 start=12.35 if y<-3 else 8.2
 rod(m,(start,y,z),(21.8,y,z),r,28)
 if y<-3:
  box('iron',12.42,y,5.17,.57,.57,1.4)
  for z0 in [4.55,5.05,5.73]:box('alloy',12.42,y,z0,.59,.59,.04)
 for j in range(22):
  x=8.4+j*.625
  if x<start:continue
  rod('iron',(x,y,z),(x+.035,y,z),r+.017,24)
  if j%4==1:rod('iron',(x,y,z),(x,y,5.94),.022)
 if r>.2:
  for x in [10,14,18,20]:
   if x<start:continue
   box('alloy',x,y,z-.23,.67,.34,.18)
   box('black',x,y,z-.324,.59,.29,.012)
   for j in range(11):box('iron',x-.25+j*.05,y,z-.335,.018,.285,.02)
for x in [10.3,13.4,16.6,19.8]:
 for y in [-2.55,2.1]:
  if x==10.3 and y<0: continue
  rod('dark',(x,y,4.38),(x,y,5.94),.017)
  rod('iron',(x,y,4.31),(x,y,4.55),.075,20)
  rod('mint',(x,y,4.14),(x,y,4.38),.326,32,.105)
  rod('iron',(x,y,4.11),(x,y,4.15),.334,32)
  rod('lamp',(x,y,4.095),(x,y,4.11),.308,32)
  rod('lamp',(x,y,4.03),(x,y,4.1),.065,20,.098)
  light((x,y,4.01),70,.55,(.79,.89,1))
flush('RoofServices')
def carton(x,y,z):
 box('pink',x,y,z+.14,.52,.375,.28)
 box('tape',x,y,z+.2805,.077,.376,.001)
 for s in [-1,1]:
  panel('taffy',x,y+s*.188,z+.14,.515,.274,int(s>0))
  panel('taffy',x+s*.261,y,z+.14,.35,.196,2+int(s>0))
for y in [-1.6,-3.4]:
 for s in [-1,1]:
  Y=y+s*.375
  box('mint',15,Y,.804,10,.07,.151)
  box('alloy',15,Y,.885,10,.071,.013)
  box('iron',15,Y,.28,9.78,.035,.045)
  for j in range(7):
   x=10.16+j*1.61
   box('mint',x,Y,.402,.082,.074,.76)
   box('iron',x,Y,.026,.176,.131,.052)
   box('mint',x,Y+s*.04,.807,.131,.016,.15)
   for z in [.77,.84]:rod('iron',(x,Y,z),(x,Y+s*.059,z),.014,6)
   if s==1:box('iron',x,y,.39,.06,.75,.066)
 for j in range(117):
  x=10.065+j*.085
  rod('alloy',(x,y-.345,.865),(x,y+.345,.865),.035,12)
 for x in [10.4,19.6]:
  rod('iron',(x-.19,y,.62),(x+.19,y,.62),.128,16)
  box('dark',x,y,.717,.24,.69,.08)
  box('ivory',x,y+.44,.72,.19,.12,.23)
  for j,m in enumerate(['green','red']):rod(m,(x,y+.5,.76-j*.09),(x,y+.53,.76-j*.09),.03)
flush('RollerLines')
for y in [-1.6,-3.4]:
 for j in range(11):
  if j in ([3,8] if y==-1.6 else [1,5]):continue
  x=10.42+j*.91+(.36 if j==2 and y==-3.4 else 0);Y=y+random.uniform(-.115,.115)
  for k in range(2 if j in [2,6,9] else 1):carton(x,Y,.9+k*.281)
for x,y in [(20.67,-4.09),(21.14,-2.83)]:
 for j in [-1,0,1]:box('wood',x+j*.46,y,.066,.111,1.19,.132)
 for j in range(8):box('tape',x,y-.52+j*.149,.15,1.12,.13,.036)
 for j in range(6):
  for dx in [-.264,.264]:
   for dy in [-.38,0,.38]:carton(x+dx,y+dy,.168+j*.281)
for x,y in [(14.7,-2.32),(15.28,-2.44),(18.4,-.95)]:carton(x,y,0)
flush('TaffyFreight',.004)
for x,y in [(20.67,-4.09),(21.14,-2.83)]:
 box('film',x,y,1.012,1.068,1.16,1.69)
 for j in range(17):box('film',x,y,.22+j*.098,1.078,1.17,random.uniform(.013,.048))
flush('StretchFilm',.007)
for j in range(60):
 x=18+random.uniform(-.69,.09);y=random.uniform(-1.15,-.65);a=random.random()*pi
 v=V((cos(a),sin(a),0))*.012;pt=V((x,y,.011))
 m=random.choice(['red','blue','green','gold','rose'])
 rod(m,pt-v,pt+v,.011,8)
 for s in [-1,1]:rod(m,pt+s*v,pt+1.6*s*v,.011,8,.004)
flush('JellyBeans')
box('mint',9.85,-4.31,.53,1.52,.79,.73)
for x in [9.23,10.47]:
 for y in [-4.62,-4.02]:
  box('dark',x,y,.1,.115,.11,.2)
  box('alloy',x,y,1.46,.057,.058,1.19)
 box('mint',x,-4.32,2.05,.09,.71,.12)
box('iron',9.85,-4.31,.94,1.62,.82,.09)
for j in range(14):
 x=9.16+j*.105
 rod('alloy',(x,-4.67,.995),(x,-3.94,.995),.046)
for z in [1.68,1.94]:
 rod('iron',(9.17,-4.32,z),(10.55,-4.32,z),.045)
 rod('ivory' if z>1.7 else 'alloy',(9.41,-4.32,z),(10.29,-4.32,z),.126,32)
box('mint',9.85,-4.31,1.43,1.16,.55,.16)
box('gold',9.85,-4.31,1.32,1.1,.45,.06)
box('mint',9.19,-3.92,1.39,.35,.26,.49)
box('dark',9.19,-3.78,1.48,.247,.023,.108)
for j,m in enumerate(['green','gold','red']):rod(m,(9.1+j*.09,-3.79,1.31),(9.1+j*.09,-3.74,1.31),.033)
for j in range(12):box('dark',9.48+j*.057,-3.91,.49,.02,.015,.28)
box('iron',8.32,-2.15,1.49,.24,.36,.49)
box('dark',8.44,-2.15,1.49,.04,.34,.47)
rod('ivory',(8.46,-2.15,1.56),(8.475,-2.15,1.56),.128,36)
for j in range(12):
 a=j*pi/6
 box('dark',8.476,-2.15+.105*cos(a),1.56+.105*sin(a),.004,.009,.015)
for y,z in [(-2.19,1.61),(-2.06,1.54)]:rod('black',(8.481,-2.15,1.56),(8.481,y,z),.005)
box('black',8.471,-2.15,1.346,.04,.235,.024)
box('iron',8.23,-2.81,1.47,.06,.69,.89)
for j in range(3):
 for k in range(9):
  y=-3.03+j*.22;z=1.08+k*.091
  box('ivory' if k%3 else 'tape',8.277,y,z+.04,.015,.184,.104)
  box('dark',8.289,y,z+.062,.01,.119,.006)
  box('mint',8.31,y,z,.06,.211,.055)
flush('TimeStationAndWrapper',.004)
export('PackingFloor',dict(entry=[8.1,0,0],exit=[21.9,3,0],clockStand=[8.95,-2.15,0]))
if os.environ.get('SM_EXPORT_ONLY'):
 manifest={**json.load(open('export/manifest.json')),**manifest}
json.dump(manifest,open('export/manifest.json','w'),indent=2)
light((15,.3,3.75),78,4,(.85,.9,1),(15,4.8,3))
light((20.8,3,.95),25,1,(1,.77,.54),(21.8,2,1.5))
light((12,-4,2.7),20,1,(1,.94,.84),(12,-4.8,1.5))
S.render.engine='BLENDER_EEVEE'
S.eevee.taa_render_samples=48
S.eevee.shadow_pool_size='1024'
for x in [10,15,20]:
 light((x,0,3.2),48,6,(.74,.84,1),(x,0,5.8))
 light((x,.4,2.65),34,3,(1,.87,.76),(x,-3,.5))
S.view_settings.exposure=-.42
light((10,-2.9,3.7),47,1.4,(.87,.94,1))
render('CAM1',(8.4,-4.6,5),(16,2,.5))
render('CAM2',(13,4.75,3.6),(12,-5,1.5))
render('CAM3',(21.7,-.5,3),(21.9,3,1.3))
