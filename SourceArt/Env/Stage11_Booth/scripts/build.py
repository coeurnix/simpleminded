import bpy as b,bmesh,os,json,random,numpy as np
from math import *
from mathutils import Vector as V,Matrix
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
b.ops.wm.read_factory_settings(use_empty=True)
S=b.context.scene
random.seed(23)
def source(n,w,h):
 a=b.data.images.load(os.path.abspath('textures/'+n+'.png'));a.scale(w,h)
 v=np.empty(w*h*4,np.float32);a.pixels.foreach_get(v)
 return v.reshape(h,w,4)[:,:,:3]
def tex(n,v):
 h,w,_=v.shape;a=b.data.images.new(n,w,h,alpha=False)
 a.pixels.foreach_set(np.dstack((v,np.ones((h,w)))).astype('f').ravel());a.filepath_raw=os.path.abspath('textures/'+n+'.png');a.save();return a
rust=source('iron',1024,1024)
g=rust.mean(2,keepdims=True)
def mat(n,c,m=0,r=.44,e=0):
 a=b.data.materials.new(n);a.use_nodes=True;t=a.node_tree;p=t.nodes.get('Principled BSDF').inputs
 p['Metallic'].default_value=m;p['Roughness'].default_value=r;p['Emission Strength'].default_value=e
 if isinstance(c,np.ndarray):
  i=t.nodes.new('ShaderNodeTexImage');i.image=tex(n,c.clip(0,1))
  for k in ['Base Color']+(['Emission Color'] if e else []):t.links.new(i.outputs[0],p[k])
  if not e:
   q=t.nodes.new('ShaderNodeBump');q.inputs['Distance'].default_value=.0018;t.links.new(i.outputs[0],q.inputs['Height']);t.links.new(q.outputs[0],p['Normal'])
 else:
  for k in ['Base Color','Emission Color']:p[k].default_value=(*c,1)
 return a
iron=mat('Foundry',rust,.62,.39);dark=mat('Oxide',rust*.52,.45)
hide=mat('Oxblood',(g*.62+.09)*[1,.57,.44],0,.34)
iv=mat('Bakelite',(g*.28+.69)*[1,.88,.69])
black=mat('Rubber',(.009,.007,.006));gold=mat('Bronze',(.19,.091,.038),.78,.31)
red=mat('Enamel',(.34,.002,.004),.26,.23,.045);led=mat('Pilot',(1,.017,.002),0,.32,4)
fire=mat('Fissures',(1,.09,.002),0,.5,1.35);white=mat('Print',(.94,.8,.56),0,.45,.28)
groups={};G='Architecture'
def mesh(m,v,f,uv=None,smooth=False):
 vs,fs,ms,us,sm=groups.setdefault(G,([],[],[],[],[]));k=len(vs);vs.extend(v)
 for face in f:
  fs.append(tuple(k+i for i in face));ms.append(m);sm.append(smooth)
  if uv is not None:us.extend(uv[i] for i in face)
  else:
   a,c,d=[V(v[i]) for i in face[:3]];N=(c-a).cross(d-a);j=max(range(3),key=lambda i:abs(N[i]))
   us.extend((v[i][(j+1)%3]*1.55,v[i][(j+2)%3]*1.55) for i in face)
def box(m,x,y,z,w,d,h,r=0,tilt=0):
 bm=bmesh.new();bmesh.ops.create_cube(bm,size=1)
 for a in bm.verts:a.co=V((a.co.x*w,a.co.y*d,a.co.z*h))
 if r:bmesh.ops.bevel(bm,geom=list(bm.edges)+list(bm.verts),profile=.5,offset=min(r,min(w,d,h)*.48),segments=5 if r>.009 else 1,affect='EDGES')
 bm.verts.index_update();R=Matrix.Rotation(tilt,3,'X')
 mesh(m,[R@a.co+V((x,y,z)) for a in bm.verts],[[a.index for a in p.verts] for p in bm.faces]);bm.free()
def tube(m,pts,r,n=8):
 P=list(map(V,pts));v=[];f=[];A=None
 for i,p in enumerate(P):
  t=(P[min(i+1,len(P)-1)]-P[max(0,i-1)]).normalized()
  if A is None:A=t.orthogonal()
  B=t.cross(A).normalized();A=B.cross(t)
  for j in range(n):
   u=tau*j/n;v.append(p+(A*cos(u)+B*sin(u))*(r[i] if type(r)==list else r))
   if i:
    k=i*n+j;l=i*n+(j+1)%n;f.append((k-n,l-n,l,k))
 mesh(m,v,f,smooth=True);mesh(m,v,[list(reversed(range(n))),list(range(len(v)-n,len(v)))])
def cyl(m,x,y,z,r,h,n=16):tube(m,[(x,y,z-h/2),(x,y,z+h/2)],r,n)
def bolt(x,y,z,r=.009):tube(gold,[(x,y,z),(x,y-.008,z)],r,8)
def label(s,x,y,z,size,m=white,angle=0):
 c=b.data.curves.new('type','FONT');c.body=s;c.size=size;c.align_x='CENTER';c.align_y='CENTER';c.offset=size*.017;c.resolution_u=3
 o=b.data.objects.new('temp',c);S.collection.objects.link(o);b.context.view_layer.update();a=b.data.meshes.new_from_object(o.evaluated_get(b.context.evaluated_depsgraph_get()))
 mesh(m,[Matrix.Rotation(angle,3,'X')@q.co+V((x,y,z)) for q in a.vertices],[list(p.vertices) for p in a.polygons]);b.data.objects.remove(o,do_unlink=True)
box(dark,0,0,-.1,5,5,.2);box(dark,0,0,3.1,5,5,.2)
for s in [-1,1]:
 box(dark,s*2.4,0,1.5,.2,5,3)
 for y in [-1,0,1,2]:
  cyl(iron,s*2.18,y,1.5,.1,3,24)
  for z in [.2,1.3,1.36,2.7]:cyl(gold,s*2.18,y,z,.123,.034)
box(dark,0,-2.4,1.5,4.6,.2,3);box(iron,0,2.4,.42,4.6,.2,.84)
for i in range(-4,5):
 x=i*.51;box(iron,x,2.32,1.91,.045,.12,2.18,.005)
 for z in [.9,1.6,2.3]:bolt(x,2.26,z,.016)
for z in [.87,1.6,2.3,2.97]:box(dark,0,2.36,z,4.6,.08,.05)
for x in [-1.8,-1.14,-.57,.48,1.28,1.54]:
 for j in range(38):
  a=j*pi/2+x;z=3-j*.059
  tube(iron,[(x+.021*cos(t)*cos(a),1.68+.021*cos(t)*sin(a),z+.04*sin(t)) for t in [i*tau/12 for i in range(13)]],.006,6)
for j in range(16):
 x=random.choice([-1,1])*random.uniform(.8,2);y=random.uniform(-2,1)
 tube(fire,[(x+random.uniform(-.06,.06),y+i*.062,.0004) for i in range(16)],[random.uniform(.0003,.004) for i in range(16)],4)
G='Procession'
mesh(mat('Inferno',source('hell',2048,1024),e=.53),[(-6.45,3,-.46),(3.55,3,-.46),(3.55,3,4.54),(-6.45,3,4.54)],[(0,1,2,3)],[(0,0),(1,0),(1,1),(0,1)])
G='Console'
box(iron,0,.86,.725,2.16,1.16,.07,.012)
for s in [-1,1]:
 x=s*.8;box(dark,x,.87,.345,.46,1,.69,.018)
 for i in range(3):
  z=.15+i*.21;box(iron,x,.35,z,.43,.04,.197,.008);box(gold,x,.305,z,.18,.026,.024,.005)
  for k in [-1,1]:box(gold,x+k*.08,.32,z,.021,.05,.025)
 box(iron,s*1.023,1.12,1.05,.045,.52,.58,.006)
for i in range(23):bolt((i-11)*.094,.28,.725)
for z in [.895,1.345]:
 box(iron,0,1.12,z,2.1,.53,.045,.005)
 for i in range(21):bolt((i-10)*.1,.855,z)
feeds=source('feeds',1024,1024);centers={}
for i,x in enumerate([-.862,-.601,-.34,0,.34,.601,.862]):
 w=.412 if i==3 else .26;h=.4 if i==3 else .344
 box(dark,x,1.09,1.12,w,.44,h,.014)
 box(black,x,.869,1.14,w-.022,.012,h-.067,.005)
 for k in [-1,1]:box(iron,x+k*(w/2-.01),.862,1.14,.015,.022,h-.046,.004)
 z=1.12-h/2+.023
 box(black,x,.858,z,w-.024,.025,.037,.004)
 for j in range(4):bolt(x+w*.26-j*.026,.845,z,.007)
 tube(led,[(x+w*.38,.846,z),(x+w*.38,.841,z)],.004)
 for j in range(5):box(dark,x-w*.34+j*.009,.843,z,.005,.005,.018)
 a=[2,1,0,3,1,2,0][i];u=a%2*512;v=a//2*512
 img=feeds[v+6:v+506,u+6:u+506].copy()
 if i>3:img=img[:,::-1].copy()
 img=img[np.ix_(np.linspace(0,499,512).astype(int),np.linspace(0,499,512).astype(int))];img[::3]*=.73
 m=mat('Screen_'+str(i),img,0,.24,.89);centers[m.name]=[x,.835,1.14]
 p=[];f=[];uv=[]
 for j in range(17):
  for k in range(21):
   a=k/10-1;c=j/8-1
   p.append((x+a*(w-.04)*.5*(1-.085*c**8),.835+.013*(a*a+c*c),1.14+c*(h-.078)*.5*(1-.085*a**8)));uv.append((k/20,j/16))
   l=len(p)-1
   if j*k:f.append((l-22,l-21,l,l-1))
 mesh(m,p,f,uv,True)
x=-.36;y=.46
for z,r,h,m in [(.776,.119,.032,iron),(.796,.097,.009,gold),(.803,.082,.014,black)]:cyl(m,x,y,z,r,h,48)
for i in range(8):cyl(gold,x+.107*cos(i*pi/4),y+.107*sin(i*pi/4),.794,.007,.006,6)
pivot=(x,y,.804);G='CallButton'
tube(red,[(x,y,.804+i) for i in [0,.033,.043,.055,.064,.068]],[.065,.067,.079,.079,.073,.065],48)
label('CALL',x,y,.8724,.042)
G='Telephone'
x=.435
box(black,x,.52,.778,.241,.252,.034,.012)
box(iv,x,.52,.811,.25,.26,.068,.016,.14)
box(black,x,.487,.842,.121,.124,.008,.003,.14)
for i,s in enumerate('123456789*0#'):
 y=.532-i//3*.03;z=.853+(y-.52)*.14;xx=x+(i%3-1)*.038
 box(dark,xx,y,z,.031,.024,.016,.004,.14);label(s,xx,y-.001,z+.0084,.014,white,.14)
for k in [-1,1]:
 box(iv,x+k*.091,.606,.874,.063,.076,.05,.014)
G='Receiver'

v=[];f=[]
for j in range(49):
 u=j/24-1
 q=abs(u);w=.026+.012*q**3;h=.014+.015*q**4
 for i in range(20):
  a=i*tau/20
  def sq(t):return copysign(abs(t)**.48,t)
  v.append((x+.127*u,.61+w*sq(cos(a)),.943-.029*u*u+h*sq(sin(a))))
  if j:
   k=j*20+i;l=j*20+(i+1)%20;f.append((k-20,l-20,l,k))
mesh(iv,v,f,smooth=True)
mesh(iv,v,[list(reversed(range(20))),list(range(960,980))])
for k in [-1,1]:box(iv,x+k*.098,.61,.902,.058,.07,.022,.01)
G='Telephone'
tube(iv,[(.561,.61,.912),(.596,.61,.902)]+[(.604+.009*cos(i*.63),.608-i*.00083,.888-.112*sin(i*pi/520)+.009*sin(i*.63)) for i in range(260)]+[(.55,.393,.804)],.003,6)
G='Lamp'
cyl(iron,-.97,.57,.782,.088,.044)
tube(gold,[(-.97,.57,.8),(-1.04,.55,1.38),(-.73,.49,1.63),(-.73,.49,1.56)],.013)
for x,y,z in [(-1.04,.55,1.38),(-.73,.49,1.63)]:tube(iron,[(x,y-.029,z),(x,y+.029,z)],.037,24)
tube(iron,[(-.73,.49,z) for z in [1.46,1.47,1.52,1.55,1.57,1.6]],[.116,.115,.087,.056,.034,.034],32)
cyl(mat('Tungsten',(1,.52,.16),0,.4,7),-.73,.49,1.456,.105,.009,32)
G='Chair'
box(hide,0,-.061,.426,.602,.54,.127,.06)
box(iron,0,-.061,.344,.592,.528,.054,.018)
box(hide,0,-.342,.834,.612,.138,.94,.067,.12)
for s in [-1,1]:
 for y in [-.28,.15]:
  cyl(iron,s*.24,y,.17,.033,.34);cyl(gold,s*.24,y,.03,.04,.054)
 box(hide,s*.296,-.067,.516,.079,.488,.32,.034)
 box(hide,s*.296,-.055,.687,.108,.536,.093,.045)
 box(hide,s*.262,-.342,.89,.11,.182,.798,.05,.12)
 for i in range(15):bolt(s*.257,-.392-i*.006,.47+i*.051,.008)
for i in range(6):
 for j in range(4):
  x=(j-1.5)*.105;z=.494+i*.133;y=-.342-(z-.834)*.12
  box(hide,x,y-.052,z,.11,.08,.139,.038,.12)
  if i and j:bolt(x-.052,y-.079,z-.066)
box(hide,0,-.395,1.238,.56,.193,.14,.066,.12)
objects=[]
for name,(v,f,ms,uv,sm) in groups.items():
 a=b.data.meshes.new(name);a.from_pydata(v,[],f);a.update()
 o=b.data.objects.new(name,a);S.collection.objects.link(o);objects.append(o)
 mats=list(dict.fromkeys(ms))
 for m in mats:a.materials.append(m)
 for p,m,q in zip(a.polygons,ms,sm):p.material_index=mats.index(m);p.use_smooth=q
 a.uv_layers.new().data.foreach_set('uv',np.array(uv,dtype='f').ravel())
cap=next(o for o in objects if o.name=='CallButton')
cap.data.transform(Matrix.Translation(-V(pivot)))
lights=[('Bounce',(-1.35,-1.55,1.3),(1,.48,.27),16,1.4,(0,0,.67)),('Task',(-.72,.48,1.44),(1,.57,.3),16,.19,(0,.6,.76)),('Gate',(.5,2.15,2.15),(1,.065,.009),125,2,(0,0,1)),('Fill',(.85,-.85,1.8),(.56,.69,1),12,1.2,(0,.45,1)),('Rim',(-1.6,.3,1.7),(1,.27,.08),28,.6,(0,-.3,.8))]
info=dict(units='meters Blender Z up',eye=[0,0,1.2],forward=[0,1,0],screens=centers,receiver_grab=[.435,.61,.943],cap_world_pivot=pivot,press_direction=[0,0,-1],area_lights=['name, position, rgb, watts, size, target',*lights],assets=[])
for name,obs in [('SM_Booth',[o for o in objects if o!=cap]),('SM_Booth_CallButton',[cap])]:
 for o in objects:o.select_set(o in obs)
 pts=np.array([p.co[:] for o in obs for p in o.data.vertices])
 info['assets'].append(dict(file=name+'.glb',objects=[o.name for o in obs],min=pts.min(0).tolist(),max=pts.max(0).tolist(),triangles=sum(len(p.vertices)-2 for o in obs for p in o.data.polygons)))
 b.ops.export_scene.gltf(filepath=os.path.abspath('export/'+name+'.glb'),use_selection=True,export_apply=True,export_format='GLB')
json.dump(info,open('export/manifest.json','w'),indent=2)
cap.location=pivot
def aim(o,p,t):o.location=p;o.rotation_euler=(V(t)-V(p)).to_track_quat('-Z','Y').to_euler()
for n,p,c,w,size,t in lights:
 a=b.data.lights.new(n,'AREA');a.energy=w;a.color=c;a.size=size;o=b.data.objects.new(n,a);S.collection.objects.link(o);aim(o,p,t)
S.world=b.data.worlds.new('Ash');S.world.color=(.012,.008,.007)
S.render.engine='CYCLES';S.cycles.samples=16;S.cycles.use_denoising=True;S.cycles.max_bounces=3
S.render.resolution_x=1440;S.render.resolution_y=810;S.render.resolution_percentage=100
S.camera=b.data.objects.new('Eye',b.data.cameras.new('Lens'));S.collection.objects.link(S.camera)
for n,p,t,l in [('seated',info['eye'],(0,1,.925),13.85),('wide',(-1.54,-1.83,1.73),(.04,.52,1.025),24)]:
 aim(S.camera,p,t);S.camera.data.lens=l;S.render.filepath=os.path.abspath('preview/'+n+'.png')
 b.ops.render.render(write_still=True)
