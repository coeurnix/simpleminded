import bpy,bmesh,os,json,glob,sys,random
from math import *
from mathutils import Vector,Matrix,Euler
import numpy as np
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
H=pi/2
cams=[[],[((7.7,-2.7,2.8),(2,1.5,.8)),((.3,2.7,2.8),(7,-.5,1))], [((8.4,-4.6,5),(16,2,.5)),((13,4.75,3.6),(12,-5,1.5)),((20,-1.6,3),(21.9,2.4,1.3))],[((22.4,-4.6,5.5),(29,2,1)),((33.6,4.6,4),(30.5,-4.5,1.2)),((28.4,-2.4,2.6),(31,-4.8,1.3))],[((34.4,-.4,2.9),(39,-4,1)),((40.6,-5.6,2.9),(35.5,-1,1.2))]]
paths=[[],[(3,2.25),(3,1.6),(6.62,-1.3),(6.4,2.1),(1.55,-1.5),(.85,-1.4),(7.15,0)],[(9,0),(15,-.6),(18,1),(8.95,-2.15),(14,1.4),(15,4.1),(21.1,1.95),(21.15,3),(12,-4)],[(22.9,3),(25.5,.3),(24.3,-2.4),(29.4,-3.5),(22.85,1.6),(31,-3.9),(33,-3)],[(34.9,-3),(38,-1.2),(39.6,-1),(35.9,-4.9),(34.85,-1.2),(37.5,-4.6),(39.9,-4.5),(36.5,-1),(39.8,-1.6)]]
targets=[[],[(.2,-1.4,1.45)],[(15,4.8,1.45),(21.8,1.95,1.4),(12,-4.8,1.55)],[(22.2,1.6,1.45),(31,-4.81,1.3),(29.4,-4.24,1.8)],[(34.2,-1.2,1.45),(40.8,-4.5,1.4),(36.5,-.2,1.45),(40.7,-1.6,1.2),(37.5,-5.42,.76)]]
palette=dict(iron='889495',chrome='dbe0d9',coal='262429',cream='fff0cd',kraft='be8a54',wood='99643f',pink='dc5880',red='ed1925',gold='ffbe0d',orange='ff540b',blue='165aba',mint='37998c',wine='822436')
def mat(k):
 if k in mats:return mats[k]
 m=mats[k]=bpy.data.materials.new('SB_'+k);m.use_nodes=True
 n=m.node_tree;p=n.nodes.get('Principled BSDF')
 def tex(file,slot):
  t=n.nodes.new('ShaderNodeTexImage');t.image=bpy.data.images.load(os.path.abspath('scripts/'+file+'.png'),check_existing=True);n.links.new(t.outputs[0],p.inputs[slot]);return t.image
 tex(k,'Base Color')
 tex('rough','Roughness').colorspace_settings.name='Non-Color'
 if k in ['chrome','iron']:p.inputs['Metallic'].default_value=.72
 return m
def start(name):
 global verts,faces,keys,uvs,title,cols
 verts=[];faces=[];keys=[];uvs=[];cols=[];title=name
def finish():
 me=bpy.data.meshes.new(title);me.from_pydata(verts,[],faces);me.update()
 ob=bpy.data.objects.new(title,me);bpy.context.collection.objects.link(ob)
 ids=list(dict.fromkeys(keys))
 for k in ids:me.materials.append(mat(k))
 me.polygons.foreach_set('material_index',np.array([ids.index(k) for k in keys],dtype='i'))
 me.uv_layers.new().data.foreach_set('uv',np.array(uvs,'f').ravel())
 objs.append(ob)
cache={}
def part(pos,d,k,b=0,r=(0,0,0),typ=0):
 key=(d,b,typ)
 if key not in cache:
  m=bmesh.new()
  if typ==0:bmesh.ops.create_cube(m,size=1)
  elif typ==-1:bmesh.ops.create_grid(m,x_segments=1,y_segments=1,size=.5)
  elif typ==-2:bmesh.ops.create_uvsphere(m,u_segments=16,v_segments=10,radius=.5)
  else:bmesh.ops.create_cone(m,cap_ends=True,segments=16,radius1=.5,radius2=.5*typ,depth=1)
  bmesh.ops.scale(m,vec=d,verts=list(m.verts))
  if b:bmesh.ops.bevel(m,geom=list(m.edges),offset=b,segments=2,affect='EDGES')
  m.normal_update();m.verts.index_update()
  ff=[]
  for f in m.faces:
   a=max(range(3),key=lambda j:abs(f.normal[j]));i,j=[(1,2),(0,2),(0,1)][a]
   ff.append(([v.index for v in f.verts],[(v.co.x/d[0]+.5,v.co.y/d[1]+.5) if typ==-1 else (v.co[i]+.5,v.co[j]+.5) for v in f.verts]))
  cache[key]=([v.co.copy() for v in m.verts],ff);m.free()
 vv,ff=cache[key];off=len(verts);M=Euler(r).to_matrix();P=Vector(pos)
 verts.extend(tuple(P+M@v) for v in vv)
 c=bytes.fromhex(palette.get(k,'ffffff'));cols.extend([tuple((x/255)**2.2 for x in c)+(1,)]*len(vv))
 for f,u in ff:faces.append([off+i for i in f]);keys.append(k);uvs.extend(u)
def B(x,y,z,w,d,h,k,b=0,r=(0,0,0)):part((x,y,z),(w,d,h),k,b,r)
def C(x,y,z,r,h,k,t=1,rot=(0,0,0)):part((x,y,z),(r*2,r*2,h),k,0,rot,t)
def L(x,y,z,w,h,k,a=0,p=H):part((x,y,z),(w,h,1),k,0,(p,0,a),-1)
def rod(a,b,r,k):
 v=Vector(b)-Vector(a);C(*((Vector(a)+Vector(b))/2),r,v.length,k,1,v.to_track_quat('Z','Y').to_euler())
def pallet(x,y):
 for i in [-1,0,1]:
  B(x+i*.49,y,.075,.095,.94,.11,'wood',.004);B(x+i*.49,y,.01,.14,.94,.02,'kraft')
 for i in range(7):B(x,y+(i-3)*.14,.144,1.15,.121,.028,'kraft',.003)
def carton(x,y,z):
 B(x,y,z+.153,.55,.438,.306,'kraft',.008)
 for s in [-1,1]:
  L(x,y+s*.220,z+.154,.536,.29,'candy',pi if s>0 else 0)
  L(x+s*.276,y,z+.154,.42,.275,'candy',s*H)
 B(x,y,z+.307,.547,.063,.002,'cream');L(x,y-.114,z+.307,.21,.105,'candy',0,0)
def load(x,y,n,sugar=False):
 pallet(x,y)
 for i in range(n):
  for u in [-.28,.28]:
   for v in [-.225,.225]:
    a=x+u;b=y+v
    if sugar:
     z=.263+i*.194
     B(a,b,z,.555,.445,.228,'cream',.103)
     B(a,b,z,.562,.45,.019,'kraft',.008)
     L(a,b,z+.115,.32,.09,'sugar',pi,0)
     L(a,b+.224,z,.31,.079,'sugar',pi)
    else:carton(a,b,.158+.309*i)
def cone(x,y):
 B(x,y,.027,.367,.367,.054,'coal',.02)
 C(x,y,.32,.146,.54,'orange',.22)
 for z in [.31,.46]:
  r=.147-(z-.09)*.211;C(x,y,z,r,.08,'cream',1-.0169/r)
 C(x,y,.594,.027,.01,'coal')

def room1():
 start('Returns_and_cleanup')
 for i in range(3):carton(.61,1.31,.309*i)
 for i in range(2):carton(.61,.84,.309*i)
 x=3.53;y=-1.87
 for s in (-1,1):
  B(x,y+s*.098,.323,.406,.026,.666,'gold',.01,(s*.29,0,0))
  L(x,y+s*.115,.323,.37,.452,'wet',pi if s>0 else 0,H-.29)
  B(x,y+s*.025,.596,.217,.031,.047,'coal',.012)
 C(x-.44,y-.49,.155,.154,.31,'gold',1.19);C(x-.44,y-.49,.311,.17,.005,'coal')
 rod((3.09,-2.36,.31),(2.88,-2.53,1.45),.017,'wood')
 for i in range(16):
  t=i*.393;rod((3.09,-2.36,.396),(3.09+.119*cos(t),-2.36+.119*sin(t),.315),.015,'cream')
 finish()
 start('Lunch_and_radio')
 B(1.37,-2.604,1.067,.625,.18,.294,'iron',.023)
 for x in [1.18,1.56]:
  for y,r,k in [(-2.506,.108,'chrome'),(-2.495,.098,'coal'),(-2.485,.036,'iron')]:C(x,y,1.056,r,.018,k,1,(H,0,0))
  B(x,-2.61,1.25,.023,.024,.107,'coal')
 B(1.37,-2.61,1.303,.4,.028,.022,'coal')
 B(1.37,-2.508,1.066,.155,.018,.17,'coal');B(1.37,-2.496,1.1,.13,.009,.038,'gold')
 for i in range(6):B(1.305+i*.026,-2.502,1.177,.019,.032,.023,'cream')
 rod((1.6,-2.66,1.21),(.985,-2.66,1.63),.006,'chrome')
 C(4.93,-1.75,.778,.151,.02,'cream')
 for i,k in enumerate(['kraft','mint','pink','gold','kraft']):B(4.93,-1.75,.799+i*.016,.15,.146,.018,k,.007,(0,0,i*.064))
 for i in range(13):
  C(1.06+random.random(),.3+random.random()*.67,.018,.032,.036,random.choice(['wine','pink','gold','blue']))
 finish()
 start('Shift_aprons')
 B(1.626,2.749,1.578,.698,.078,.123,'wood',.009)
 for i in range(4):
  x=1.352+i*.159
  rod((x,2.72,1.58),(x,2.594,1.61),.017,'chrome')
  if i in [1,3]:
   for side in [-1,1]:rod((x,2.594,1.61),(x+side*.082,2.566,1.34),.008,'cream')
   for j in range(9):
    u=x+(j-4)*.037
    B(u,2.571+.024*sin(j*2),.937+.025*sin(j),.068,.065,.866,'mint' if i==1 else 'pink',.031,(0,-.039*(j-4),0))
   B(x,2.508,1.131,.272,.027,.044,'cream',.007)
 finish()
def room2():
 start('Outbound_taffy')
 for x,y,n in [(10,3.85,3),(11.25,3.85,2),(12.55,2.34,3),(20.94,-.27,3)]:load(x,y,n)
 idx=len(verts)
 pallet(9.48,2.55)
 verts[idx:]=[(9.48+(v-2.55),2.55-(u-9.48),z) for u,v,z in verts[idx:]]
 for x,y in [(12,1.47),(13.39,2.76),(19.91,.47),(21.42,.61)]:cone(x,y)
 finish()
 start('Quality_banner')
 B(16.7,-4.72,3.22,5.25,.048,1.24,'wine');L(16.7,-4.692,3.22,5.19,1.18,'banner',pi)
 for x in [14.15,19.25]:rod((x,-4.72,3.82),(x,-4.72,5.95),.012,'coal')
 finish()
 start('Sugar_pop_carts')
 for x,y in [(16.57,2.04),(19.24,-.69)]:
  for s in [-1,1]:
   for t in [-1,1]:
    C(x+s*.34,y+t*.22,.079,.079,.044,'coal',1,(H,0,0));B(x+s*.34,y+t*.22,.153,.043,.05,.105,'iron')
  B(x,y,.449,.888,.583,.53,'mint',.038);B(x,y,.705,.92,.614,.064,'chrome',.014);B(x,y,.739,.85,.554,.01,'coal')
  for s in [-1,1]:L(x,y+s*.293,.47,.59,.298,'candy',pi if s>0 else 0)
  for i in range(6):
   for j in range(4):
    u=x+(i-2.5)*.133;v=y+(j-1.5)*.129;z=random.uniform(.85,1.09)
    rod((u,v,.73),(u+.026,v,z),.009,'cream')
    part((u+.026,v,z),(.123,.123,.123),['pink','gold','red','orange','blue'][(i+j)%5],typ=-2)
 finish()
 start('Manual_pallet_jack')
 for y in [2.337,2.763]:
  B(9.601,y,.078,1.282,.144,.058,'gold',.017)
  C(9.082,y,.044,.044,.148,'coal',1,(H,0,0))
 B(10.267,2.55,.16,.27,.613,.254,'gold',.042)
 C(10.443,2.55,.088,.088,.192,'coal',1,(H,0,0))
 C(10.418,2.55,.272,.081,.225,'iron')
 rod((10.42,2.55,.36),(10.805,2.55,.897),.034,'coal')
 for d in [-1,1]:
  rod((10.805,2.55,.897),(10.89,2.55+.182*d,1.066),.022,'coal')
 rod((10.89,2.368,1.066),(10.89,2.732,1.066),.025,'coal')
 finish()
def room3():
 start('Washdown_hose')
 def coil(t):
  r=.117+.0078*t
  return (32.226+r*cos(t),-4.377+r*sin(t),.025)
 for i in range(108):rod(coil(i*.23),coil((i+1)*.23),.022,'mint')
 rod(coil(0),(32.177,-4.38,.025),.025,'kraft')
 finish()
 start('Cooling_rack')
 for x in [24.475,25.616]:
  for y in [2.87,3.512]:
   B(x,y,.626,.048,.045,1.047,'iron',.005)
   C(x,y,.073,.073,.051,'coal',1,(H,0,0))
 for i in range(4):
  z=.206+i*.281
  B(25.045,3.19,z,1.17,.68,.049,'chrome',.009)
  for j in range(7):
   y=2.917+.091*j
   rod((24.555,y,z+.062),(25.535,y,z+.062),.037,['pink','cream','gold'][i%3])
 finish()

 start('Cane_sugar')
 load(26.76,2.77,4,True);load(28.45,.03,3,True)
 finish()
 start('Colour_station')
 for x,y in [(26.83,-4.39),(28.02,3.91)]:
  for s in [-1,1]:
   for t in [-1,1]:B(x+s*.833,y+t*.265,.571,.049,.05,1.142,'chrome',.005)
  for j in range(3):
   z=.1+j*.361;B(x,y,z,1.72,.573,.055,'iron',.008)
   for i in range(7):
    u=x+(i-3)*.229
    C(u,y,z+.153,.102,.251,['red','orange','gold','mint','blue','wine','pink'][(i+j*2)%7])
    C(u,y,z+.29,.102,.026,'iron',.72);C(u,y,z+.319,.079,.032,'coal')
    for s in [-1,1]:L(u,y+s*.103,z+.168,.145,.067,'dye',pi if s>0 else 0)
 finish()
 start('Steam_instruments')
 B(30.98,-4.738,2.444,1.47,.092,.622,'iron',.02)
 L(30.98,-4.687,2.267,1.38,.183,'hot',pi)
 for i in range(3):
  x=30.5+i*.48
  for y,r,k in [(-4.655,.176,'coal'),(-4.614,.157,'chrome'),(-4.603,.14,'cream')]:C(x,y,2.541,r,.047,k,1,(H,0,0))
  for j in range(13):
   t=(j-6)*.37;B(x+.115*sin(t),-4.575,2.541+.115*cos(t),.009,.011,.033,'coal' if j>2 else 'red',0,(0,t,0))
  t=i-.64;rod((x,-4.565,2.541),(x+.108*sin(t),-4.565,2.541+.108*cos(t)),.009,'red')
  C(x,-4.557,2.541,.022,.023,'coal',1,(H,0,0))
 finish()
def room4():
 start('Reserve_gas_and_matches')
 for x,y in [(34.868,-4.441),(34.859,-4.876)]:
  B(x,y,.246,.237,.402,.492,'red',.045)
  for z in [.058,.409]:B(x,y,z,.248,.414,.029,'red',.012)
  for s in [-1,1]:
   rod((x,y+s*.129,.47),(x,y+s*.084,.574),.027,'red')
   rod((x+.114,y+s*.143,.104),(x+.114,y-s*.143,.372),.012,'wine')
  rod((x,y-.091,.574),(x,y+.091,.574),.027,'red')
  C(x,y-.151,.493,.042,.061,'coal')
  L(x+.13,y,.24,.315,.092,'gas',H)
  L(x,y+.203,.24,.19,.077,'gas',pi)
 B(35.034,-4.329,.024,.131,.177,.048,'wine',.004);L(35.034,-4.329,.049,.164,.11,'match',H,0)
 for i in range(4):
  y=-4.493+i*.016;B(35.027,y,.006,.103,.008,.011,'kraft');C(35.074,y,.008,.008,.016,'red')
 finish()
 start('Inspection_log')
 B(40.766,-3.076,1.657,.052,1.249,.868,'wood',.016)
 B(40.733,-3.076,1.657,.018,1.19,.807,'kraft')
 for i in range(3):
  y=-3.434+i*.354
  B(40.719,y,1.668,.008,.315,.541,'cream')
  B(40.71,y,1.891,.006,.29,.053,['red','mint','wine'][i])
  for j in range(11):B(40.71,y,1.81-j*.032,.004,.247,.005,'iron')
  C(40.702,y,1.92,.019,.024,'coal',1,(0,H,0))
 verts[:]=[(x,y,z+.926) for x,y,z in verts]
 finish()
 start('Policy_and_archives')
 B(37.481,-5.64,.770,.337,.277,.020,'kraft',.004);L(37.481,-5.64,.782,.306,.249,'policy',pi,0)
 for i in range(6):
  x=38.659+i%2*.541;y=-5.566;z=i//2*.319
  B(x,y,z+.145,.511,.404,.29,'kraft',.008);B(x,y,z+.29,.529,.423,.058,'cream',.007)
  B(x,y+.206,z+.199,.127,.009,.037,'coal',.004);L(x,y+.205,z+.092,.302,.085,'archive',pi)
 B(37.5,-5.776,1.931,.882,.04,.929,'wood');L(37.5,-5.753,1.93,.844,.89,'date',pi)
 finish()

def check(ob):
 me=ob.data
 t=np.array([v.co[:] for v in me.vertices])[np.array([f.vertices[:] for f in me.loop_triangles])]
 lo=t.min(1);hi=t.max(1);p=np.array(paths[s]);low=lo[:,2]<=2.1
 def test(label,mask):
  if mask.any():report.append(f'{ob.name} {label}: {mask.sum()} potential overlaps near {t[mask][0].mean(0)}')
 def dist(a,n):return np.linalg.norm(np.maximum(0,np.maximum(lo[:,:n]-a,a-hi[:,:n])),axis=1)
 def segment(a,b,n,r):
  a=np.array(a);v=np.array(b)-a
  with np.errstate(divide='ignore',invalid='ignore'):
   v=np.where(v==0,1e-12,v)
   u=(lo[:,:n]-r-a)/v;w=(hi[:,:n]+r-a)/v
  return np.maximum(0,np.minimum(u,w).max(1))<=np.minimum(1,np.maximum(u,w).min(1))
 for a in p:test(str(a),low&(dist(a,2)<=.9))
 for a,b in zip(p,p[1:]):
  v=b-a;v=np.array([-v[1],v[0]])/np.linalg.norm(v)
  proj=(t[:,:,:2]-a)@v
  test('lane '+str(a),low&segment(a,b,2,.5)&(proj.min(1)<=.5)&(proj.max(1)>=-.5))
 for x,y,w in [(8,0,.6),(22,3,.6),(34,-3,1.2)]:
  test('opening', (lo[:,2]<=(3 if x==34 else 2.2))&segment((x-1.4,y),(x+1.4,y),2,np.array([0,w])))
 for a,_ in cams[s]:
  test('camera',dist(a,3)<=1.5)
  for b in targets[s]:test('view '+str(b),(hi[:,2]>1.2)&segment(a,b,3,.07))
 return len(t)
def folder(i):return glob.glob('../Stage%d_*/export/'%i)[0]
def context():
 def put(i,name,pos=(0,0,0),yaw=0):
  bpy.ops.import_scene.gltf(filepath=os.path.abspath(folder(i)+'SM_'+name+'.glb'))
  for o in bpy.context.selected_objects:
   if not o.parent:o.matrix_world=Matrix.Translation(pos)@Matrix.Rotation(yaw,4,'Z')@o.matrix_world
 if s!=4:put(s,['','BreakRoom','PackingFloor','KettleRoom'][s])
 x,y,z=targets[s][0];a=0 if s==2 else H
 put(1,'WallPhone_Base',(x,y,z),a);put(1,'WallPhone_Receiver',(x+.086,y-.034,z) if a else (x-.034,y-.086,z),a)
 if s==1:put(1,'Couch',(3,2.5,0))
 if s<=2:put(1,'Door_Industrial',(7.9 if s==1 else 8.1,.575,0),-H)
 if s in [2,3]:put(1,'Door_Industrial',(21.9 if s==2 else 22.1,3.575,0),-H)
 if s==2:put(2,'Keypad',targets[2][1],-H);put(2,'Whiteboard',targets[2][2],pi)
 if s==3:
  put(3,'LeverPanel_Base',targets[3][1],pi)
  for i,k in enumerate(['Red','Blue','Yellow']):put(3,'Lever_'+k,(31.42-i*.42,-4.655,1.228),pi)
 if s>=3:put(3,'RollingShutter',(33.9 if s==3 else 34.1,-3,0),-H)
 if s==4:
  for entry in json.load(open(folder(4)+'manifest.json'))['assets']:put(4,entry['file'][3:-4],entry['previewWorld'],radians(entry['yawDegrees']))
 sc=bpy.context.scene;sc.render.engine='BLENDER_EEVEE';sc.cycles.samples=10;sc.cycles.max_bounces=2;sc.cycles.use_denoising=True
 sc.render.resolution_x=1280;sc.render.resolution_y=720;sc.render.resolution_percentage=100
 sc.world=bpy.data.worlds.new('Night');sc.world.color=(.04,.04,.05)
 for x in [[],[2,6],[10,15,20],[24,28,32],[35.8,39.2]][s]:
  for y in [[],[-1.25,1.25],[-2.5,2.5],[-2.5,2.5],[-1.5,-4.5]][s]:
   bpy.ops.object.light_add(type='AREA',location=(x,y,[0,2.78,4.7,5,2.98][s]))
   l=bpy.context.object.data;l.energy=[0,36,88,96,40][s];l.size=1.55;l.color=(.76,1,.93)
 bpy.ops.object.camera_add();c=sc.camera=bpy.context.object;c.data.lens=18
 for j,(a,b) in enumerate(cams[s]):
  c.location=a;c.rotation_euler=(Vector(b)-Vector(a)).to_track_quat('-Z','Y').to_euler()
  sc.render.filepath=os.path.abspath(f'preview/S{s}_CAM{j+1}.png');bpy.ops.render.render(write_still=True)
manifest={};report=['Conservative per-triangle bounds in Blender meters. Standing cylinders, lane strips, door approaches, camera spheres and 3D sightlines with 7 cm margin.']
for s in range(1,5):
 bpy.ops.wm.read_factory_settings(use_empty=True);objs=[];mats={};random.seed(94)
 [None,room1,room2,room3,room4][s]()
 n=len(report);count=sum(check(o) for o in objs)
 report.append(f'S{s}: {count} triangles, {len(report)-n} flagged tests')
 open('preview/clearance_check.txt','w').write('\n'.join(report))
 f=f'SM_Dressing_S{s}.glb';v=np.array([v.co[:] for o in objs for v in o.data.vertices])
 manifest[f]=dict(file=f,objects=[o.name for o in objs],min=v.min(0).tolist(),max=v.max(0).tolist(),triangles=count,points={},units='Blender world meters, Z up')
 bpy.ops.export_scene.gltf(filepath=os.path.abspath('export/'+f),export_format='GLB',export_apply=True)
 json.dump(manifest,open('export/manifest.json','w'),indent=2)
 if 'render' in sys.argv or ('--' in sys.argv and str(s) in sys.argv[sys.argv.index('--')+1:]):
  bpy.ops.wm.read_factory_settings(use_empty=True)
  bpy.ops.import_scene.gltf(filepath=os.path.abspath('export/'+f))
  for ob in bpy.context.scene.objects:
   if ob.type=='MESH':
    assert ob.matrix_world==Matrix.Identity(4)
    check(ob)
  assert len(report)==n+1,report
  context()

