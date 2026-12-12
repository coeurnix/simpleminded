import bpy as b,json,os,numpy as np
from math import *
from mathutils import Vector
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
b.ops.wm.read_factory_settings(use_empty=True)
s=b.context.scene
O=b.ops.object
M=b.ops.mesh
im=b.data.images.load(os.path.abspath('scripts/atlas.png'))
a=np.array(im.pixels[:],dtype='f').reshape(im.size[1],im.size[0],4)
mats={}
for n,h in zip('wpfgkrsctbyledau',['ac835e','edd4ac','906849','ffffff','191c20','be2119','818987','fff0cb','b7bab6','d19645','ffdb47','138254','091e49','ff2910','453029','d5fff9']):
 m=mats[n]=b.data.materials.new(n)
 m.use_nodes=True
 nt=m.node_tree; q=nt.nodes.get('Principled BSDF').inputs
 col=[(v/255)**2.2 for v in bytes.fromhex(h)]+[1]
 q['Base Color'].default_value=col
 if n in 't b':q['Metallic'].default_value=.76
 q['Roughness'].default_value=.84 if n in 'pf' else .38
 if n in 'edu':q['Emission Color'].default_value=col;q['Emission Strength'].default_value=2
 if n in 'wpfgst ra'.replace(' ',''):
  i='fgwp'.index(n) if n in 'fgwp' else 3
  L=len(a)//2;x=i%2*L;z=i//2*L
  ar=a[z+6:z+L-6,x+6:x+L-6].copy()
  if n not in 'fgwp':ar[:,:,:3]=(ar[:,:,0:1]*.35+.69)*np.array(list(bytes.fromhex(h)))/255
  if n!='g':ar=np.vstack([ar,ar[::-1]]);ar=np.hstack([ar,ar[:,::-1]])
  img=b.data.images.new(n,len(ar),len(ar),alpha=False);img.pixels.foreach_set(ar.flatten());img.pack()
  tex=nt.nodes.new('ShaderNodeTexImage');tex.image=img;nt.links.new(tex.outputs[0],q[0])
font=b.data.fonts.load('C:/Windows/Fonts/arialbd.ttf')
parts=[];assets={};manifest=[]
H=pi/2;F=(H,0,0);T=(0,0,pi)
def add(p,n,r=(0,0,0),bev=0):
 o=b.context.object;o.location=p;o.rotation_euler=r;o.data.materials.append(mats[n])
 if bev:
  j=o.modifiers.new('Edge','BEVEL');j.width=bev;j.segments=3
 parts.append(o);return o
def B(x,y,z,w,d,h,n,v=.003,r=(0,0,0)):
 M.primitive_cube_add(size=1);o=b.context.object
 for pt in o.data.vertices:pt.co=Vector((pt.co.x*w,pt.co.y*d,pt.co.z*h))
 uv=o.data.uv_layers.active.data
 for face in o.data.polygons:
  i,j=(0,1) if abs(face.normal.z)>.5 else (0 if abs(face.normal.y)>.5 else 1,2)
  for l in face.loop_indices:
   p=o.data.vertices[o.data.loops[l].vertex_index].co
   uv[l].uv=(p[i]/w+.5,p[j]/h+.5) if n=='g' else ((p[i]+(y if i else x))/(1 if n=='f' else 2),(p[j]+(z if j==2 else y))/(1 if n=='f' else 2))
 return add((x,y,z),n,r,min(v,min(w,d,h)*.45))
def C(x,y,z,r,h,n,f=False,N=24):
 M.primitive_cylinder_add(vertices=N,radius=r,depth=h);return add((x,y,z),n,F if f else (0,0,0),min(.003,h*.2))
def R(x,y,z,r,d,n,f=False):
 M.primitive_torus_add(major_radius=r,minor_radius=d,major_segments=36,minor_segments=8);add((x,y,z),n,F if f else (0,0,0))
def L(x,y,z,t,w,n='k',r=F):
 O.text_add();o=add((x,y,z),n,r);o.data.font=font;o.data.body=t;o.data.align_x='CENTER';o.data.align_y='CENTER';b.context.view_layer.update();o.scale*=w/o.dimensions.x
def save(name,pos,ang=0,**pts):
 name='SM_'+name
 O.select_all(action='DESELECT')
 for o in parts:o.select_set(True)
 b.context.view_layer.objects.active=parts[0];O.convert(target='MESH');O.join();O.transform_apply(location=True,rotation=True,scale=True)
 o=b.context.object;o.name=o.data.name=name;parts.clear()
 o.data.calc_loop_triangles()
 file=name+'.glb'
 b.ops.export_scene.gltf(filepath=os.path.abspath('export/'+file),export_format='GLB',use_selection=True,export_apply=True)
 assets[name]=o;o.location=pos;o.rotation_euler.z=ang
 manifest.append(dict(file=file,objects=[name],triangles=len(o.data.loop_triangles),bounds=[list(o.bound_box[i]) for i in (0,6)],previewWorld=pos,yawDegrees=degrees(ang),worldPoints=pts))
D=(37.5,-5.42,0)
for x in [-.55,.55]:
 B(x,0,.37,.36,.68,.68,'s',.015);B(x,0,.03,.33,.63,.06,'k')
 for i in range(3):
  z=.16+i*.216;B(x,.345,z,.34,.02,.21,'s');B(x,.362,z+.04,.14,.018,.025,'t')
B(0,-.3,.43,1,.035,.46,'s');B(0,0,.716,1.5,.75,.046,'t',.01);B(0,0,.749,1.5,.75,.022,'w',.009)
B(0,.05,.762,.69,.43,.004,'a')
C(.53,-.15,.78,.104,.04,'b');C(.53,-.15,.94,.013,.3,'b');B(.53,-.15,1.09,.29,.16,.11,'l',.052);B(.53,-.15,1.038,.26,.14,.015,'c')
C(.46,.18,.771,.069,.022,'t');R(.46,.18,.785,.062,.009,'t')
B(-.5,0,.81,.23,.22,.1,'k',.025);C(-.5,.04,.865,.071,.015,'t')
for i in range(10):C(-.5+.05*cos(i*.628),.04+.05*sin(i*.628),.874,.011,.005,'k')
B(-.5,-.067,.932,.28,.055,.044,'k',.02)
for x in [-.61,-.39]:C(x,-.067,.897,.043,.079,'k')
B(0,.14,.766,.154,.134,.003,'y')
for i,t in enumerate(['DO NOT TOUCH','ANYTHING!!!','- GRUBB']):L(0,.108+i*.032,.768,t,.13-i*.018,'k',T)
save('Desk',D,stand=[37.5,-4.67,0])
B(0,0,0,.72,.56,.012,'s')
for x in [-.35,.35]:B(x,0,.049,.018,.56,.1,'s')
B(0,-.27,.05,.7,.02,.1,'s');B(0,.28,.046,.73,.026,.122,'s');B(0,.303,.05,.22,.024,.027,'t')
save('Desk_Drawer',(37.5,-5.36,.579),grab=[37.5,-5.057,.629])
B(-.023,0,0,.056,.032,.006,'r',.003);L(-.026,0,.0031,'ALARM',.039,'c',(0,0,0));R(.012,0,0,.01,.002,'b');B(.035,0,0,.035,.006,.004,'b')
for x in [.042,.05]:B(x,-.005,0,.004,.009,.004,'b')
save('AlarmKey',(37.27,-5.26,.768))

B(0,-.115,0,.6,.23,.9,'s',.013);B(0,-.234,0,.574,.03,.87,'s');B(0,-.25,.328,.49,.005,.108,'k');L(0,-.254,.328,'MAIN POWER',.444,'c')
B(-.06,-.25,-.048,.257,.01,.58,'k')
for i in range(8):
 for x in [-.121,.001]:
  z=.19-i*.068;B(x,-.264,z,.115,.026,.061,'a');B(x,-.29,z,.052,.032,.03,'k');B(x,-.308,z,.031,.004,.006,'c')
for x in [-.26,.26]:
 for z in [-.4,.4]:C(x,-.252,z,.011,.008,'t',1,6)
B(.19,-.268,0,.144,.045,.392,'k');L(.19,-.293,.15,'MAIN',.113,'c');L(.19,-.293,-.16,'OFF',.075,'c')
save('BreakerBox',(40.8,-4.5,1.4),-H,stand=[39.9,-4.5,0])
B(0,0,0,.1,.08,.07,'t',.02);B(0,-.039,-.056,.043,.042,.139,'r');B(0,-.044,-.113,.145,.06,.05,'r',.014)
save('BreakerBox_Handle',(40.49,-4.69,1.4),-H,pivot=[40.49,-4.69,1.4],grab=[40.446,-4.69,1.287])
B(0,-.075,0,.5,.15,.6,'r',.014);B(0,-.153,-.034,.455,.015,.447,'c');L(0,-.152,.24,'FIRE ALARM CONTROL',.441,'c')
for i in range(4):
 for j in range(5):
  x=-.16+j*.08;z=.139-i*.062;C(x,-.164,z,.021,.014,'k',1);C(x,-.174,z,.014,.013,'ruyy'[i],1)
C(-.123,-.17,-.153,.042,.038,'t',1);B(-.123,-.19,-.153,.009,.004,.049,'k');C(.11,-.17,-.153,.071,.03,'k',1)
save('AlarmPanel',(36.5,-.2,1.45),stand=[36.5,-1,0],switch=[36.377,-.39,1.297])
C(0,0,0,.055,.048,'d',1);save('AlarmPanel_KeyLight',(36.61,-.4,1.297))
C(0,0,1.6,.075,3.2,'r')
for z in [.04,.81,.86,1.51,1.56,2.88,3.16]:
 C(0,0,z,.115,.045,'r')
 for i in range(8):C(.096*cos(i*pi/4),.096*sin(i*pi/4),z,.011,.068,'t',0,6)
C(0,0,1.18,.109,.46,'r');C(0,-.124,1.2,.084,.167,'r',1);C(0,-.23,1.2,.033,.116,'b',1)
C(0,-.105,1.85,.093,.08,'t',1);C(0,-.147,1.85,.081,.008,'c',1)
for i in range(13):B(.066*sin(i*.37-2.22),-.153,1.85+.066*cos(i*.37-2.22),.004,.004,.013,'k',0,(0,i*.37-2.22,0))
B(.016,-.158,1.87,.006,.004,.065,'r',0,(0,.67,0))
B(0,-.083,2.19,.39,.016,.196,'c');L(0,-.093,2.23,'FIRE SPRINKLER',.35,'r');L(0,-.093,2.15,'MAIN VALVE',.29,'r')
save('SprinklerValve',(40.7,-1.6,0),-H,stand=[39.8,-1.6,0])
R(0,0,0,.183,.017,'r',1)
for i in range(3):B(0,0,0,.36,.022,.023,'r',.006,(0,i*pi/3,0))
C(0,0,0,.047,.057,'r',1);C(0,-.034,0,.022,.02,'t',1,6)
save('SprinklerValve_Wheel',(40.41,-1.6,1.2),-H,hub=[40.41,-1.6,1.2],grab=[40.41,-1.6,1.383])

for i in range(1,14):B(34+i*.5,-3,-.001,.005,6,.002,'a',0)
for i in range(1,12):B(37.5,-6+i*.5,-.001,7,.005,.002,'a',0)
for i in range(14):
 for j in range(12):B(34.25+i*.5,-5.75+j*.5,-.025,.497,.497,.05,'f',.002,(0,0,H*((i+j)%2)))
for i in range(12):
 for j in range(10):B(34+(i+.5)*7/12,-5.7+j*.6,3.18,.583,.6,.04,'p',.005)
for x in [35.8,39.2]:
 for y in [-1.5,-4.5]:
  B(x,y,3.13,1.26,.54,.06,'s')
  for j in range(3):B(x,y+.15*(j-1),3.09,1.19,.115,.035,'u',.017)
for x,y,w,d,dx,dy in [(37.5,-.1,7,.2,0,-1),(37.5,-5.9,7,.2,0,1),(40.9,-3,.2,5.6,-1,0),(34.1,-1,.2,1.6,1,0),(34.1,-5,.2,1.6,1,0)]:
 B(x,y,1.6,w,d,3.2,'p',0)
 for z,h,t,n in [(.54,1.08,.02,'w'),(.06,.12,.04,'a'),(1.09,.059,.05,'a'),(1.125,.012,.046,'b')]:
  B(x+dx*(.1+t/2),y+dy*(.1+t/2),z,t if dx else w,d if dx else t,h,n)
 for i in range(round(max(w,d)*7)):
  u=i/7-max(w,d)/2+.07;B(x+dx*.121+dy*u,y+dy*.121+dx*u,.57,.005,.005,.95,'a',0)
B(34.1,-3,3.1,.2,2.4,.2,'p')
for x in [35.77,36.26]:
 B(x,-5.5,.735,.484,.51,1.47,'s',.013)
 for i in range(4):
  z=.22+i*.35;B(x,-5.23,z,.46,.033,.337,'s',.008);B(x,-5.204,z,.177,.027,.033,'t');B(x,-5.21,z+.086,.162,.012,.073,'k');B(x,-5.201,z+.086,.148,.01,.058,'c')
 for i in range(5):
  q=x-.17+.08*i;B(q,-5.52,1.635,.074,.29,.33,'karrs'[i]);B(q,-5.37,1.69,.05,.01,.125,'c')
B(35.2,-5.55,.224,.371,.208,.448,'r',.043);B(35.2,-5.55,.509,.206,.042,.038,'r')
for x in [35.115,35.285]:B(x,-5.55,.465,.035,.042,.104,'r')
C(35.05,-5.55,.449,.04,.06,'k');L(35.2,-5.44,.25,'GASOLINE',.27,'c',(H,0,pi))
C(34.35,-5.2,1,.111,.54,'r');C(34.35,-5.2,1,.113,.22,'c');C(34.35,-5.2,1.29,.046,.08,'b');B(34.35,-5.2,1.35,.057,.24,.04,'k');C(34.35,-5.34,1.12,.02,.45,'k')
for y,w,n in [(-5.733,1.18,'a'),(-5.709,1.11,'b'),(-5.691,1.07,'k'),(-5.674,1,'g')]:B(38.95,y,1.993,w,.028,w,n,.003,T)
B(38.95,-5.7,1.28,1.15,.04,.147,'b');L(38.95,-5.674,1.28,'OUR FOUNDER - MR. GRUBB',1.044,'k',(H,0,pi))
B(37.55,-.232,1.93,.769,.018,1.04,'c');B(37.55,-.247,2.29,.73,.012,.247,'l');L(37.55,-.256,2.29,'SAFETY FIRST',.661,'c')
for w,h in [(.39,.138),(.138,.39)]:B(37.55,-.249-w*.003,1.89,w,.012,h,'l')
L(37.55,-.257,1.536,'SUGARBELLE CANDY CO.',.67,'r')
B(39.61,-.48,.46,2.171,.509,.92,'s',.023);B(39.61,-.512,.93,2.22,.57,.072,'k')
for i in range(4):
 x=38.804+i*.536
 B(x,-.739,.491,.515,.025,.77,'s')
 for j in range(5):B(x,-.754,.233+j*.032,.37,.01,.012,'k')
 for j in range(6):
  for k in range(2):C(x-.19+j*.071,-.739+k*.061,.984,.02,.031,'rrcyul'[j])
 for j in range(3):
  z=1.18+j*.426;B(x,-.423,z,.531,.391,.423,'k',.022);B(x,-.62,z+.022,.464,.035,.333,'s',.017);B(x,-.642,z+.022,.431,.04,.304,'e',.02)
  C(x+.183,-.626,z-.168,.02,.024,'t',1);C(x-.2,-.626,z-.168,.008,.024,'u',1)
for i in range(1,12):B(34+i*7/12,-3,3.156,.021,5.6,.012,'s')
for i in range(1,10):B(37.5,-6+i*.6,3.156,6.6,.021,.012,'s')
for y in [-4.235,-1.765]:B(34.222,y,1.5,.044,.07,3,'a')
B(34.22,-3,3.04,.04,2.54,.08,'a')
for i in range(3):
 y=-4.38-i*.12
 C(40.746,y,2.5,.025,1.31,'t')
 for z in [2,2.68,3.09]:B(40.757,y,z,.078,.074,.04,'s')
C(36.5,-.235,2.45,.019,1.4,'s')
for i in range(6):
 x=38.6+i*.38
 B(x,-.23,2.65,.027,.046,.43,'s')
B(39.6,-.25,2.77,2.26,.08,.31,'a')
L(39.72,-.295,2.77,'SUGARBELLE CANDY CO.',1.86,'c')
C(38.64,-.3,2.79,.103,.014,'c',1)
for i in range(55):
 u=i*.235;r=.007+i*.00156
 C(38.64+r*cos(u),-.31,2.79+r*sin(u),.013,.005,'r',1,10)
B(38.64,-.3,2.666,.012,.018,.082,'c')
save('ControlRoom',(0,0,0),entry=[34,-3,0])
b.context.view_layer.update()
for item,o in zip(manifest,assets.values()):
 corners=[o.matrix_world@Vector(v) for v in o.bound_box]
 item['worldBounds']=[[f(c[i] for c in corners) for i in range(3)] for f in [min,max]]
json.dump(dict(requestedWorld={'Desk': [37.5,-5.55,0],'BreakerBox':[41,-4.5,1.4],'AlarmPanel':[36.5,0,1.45],'SprinklerValve':[40.9,-1.6,0]},placementNote='Preview offsets clear interior wall faces. Drawer opens outward along +Y. Requested -Y moves inward.',units='m',boundsSpace='local Blender',drawerClosedOffset=[0,.06,.579],drawerOutward='+Y',assets=manifest),open('export/manifest.json','w'),indent=2)

s.render.engine='BLENDER_EEVEE';s.eevee.taa_render_samples=8;s.cycles.samples=12;s.cycles.use_denoising=True
s.world=b.data.worlds.new('Night');s.world.use_nodes=True;s.world.node_tree.nodes.get('Background').inputs[0].default_value=(.012,.018,.03,1)
O.camera_add();cam=s.camera=b.context.object;cam.data.clip_start=.001
def light(p,power,size,col):
 O.light_add(type='AREA',location=p);l=b.context.object;l.data.use_shadow=power!=12;l.data.energy=power;l.data.shape='DISK';l.data.size=size;l.data.color=col;return l
lights=[light((x,y,3.035),31,1.21,(.76,1,.93)) for x in [35.8,39.2] for y in [-1.5,-4.5]]
lights.append(light((38.03,-5.57,1.003),12,.12,(1,.55,.2)))
def render(n,p,t,w=1280,h=720,l=18):
 cam.location=p;cam.rotation_euler=(Vector(t)-Vector(p)).to_track_quat('-Z','Y').to_euler();cam.data.lens=l
 s.render.resolution_x=w;s.render.resolution_y=h;s.render.filepath=os.path.abspath('preview/'+n+'.png');b.ops.render.render(write_still=True)
render('CAM1',(34.4,-.4,2.9),(39,-4,1))
render('CAM2',(40.6,-5.6,2.9),(35.5,-1,1.2))
for o in [*lights,*assets.values()]:o.hide_render=True
s.world.node_tree.nodes.get('Background').inputs[0].default_value=(.12,.14,.17,1)
light((1,-2,3),240,3,(1,.88,.73));light((-2,1,2),170,2,(.7,.89,1))
for n,o in list(assets.items())[:-1]:
 o.hide_render=False;o.location=(0,0,0);o.rotation_euler.z=0
 t=sum(map(Vector,o.bound_box),Vector())/8
 v=Vector((.37,1 if 'Desk' in n else -1,1.15 if n.endswith('Key') or 'Desk' in n else .26)).normalized()
 render(n,t+v*max(o.dimensions)*2,t,600,600,52)
 o.hide_render=True

