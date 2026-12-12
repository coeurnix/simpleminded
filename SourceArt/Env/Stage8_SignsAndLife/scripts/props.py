import os
exec(open(os.path.join(os.path.dirname(__file__),'common.py'),encoding='utf-8-sig').read())
O=bpy.ops.object;M=bpy.ops.mesh;V=Vector
assets=json.load(open('scripts/signs.json'))
def start():
 global mats
 bpy.ops.wm.read_factory_settings(use_empty=True)
 mats={}
 for n,h,m,r in [('Graphite','292727',.4,.42),('Nickel','bab4a4',.79,.32),('Enamel','367472',.42,.35),('Bakelite','e4cda1',.12,.41),('Brass','bd8546',.68,.36),('Dust','b3a78d',.25,.67),('Fur','706860',0,.87),('Rose','ce897c',0,.61),('Jet','110d0c',0,.19),('Wing','adbbbe',.5,.26),('Ruby','812420',.3,.34),('Slate','48423f',0,.8)]:
  mats[n[0] if n not in ('Rose',) else n[-1]]=material(n,[(v/255)**2.2 for v in bytes.fromhex(h)],m,r)
 for key in ['D','F','E']:
  mat=mats[key];tree=mat.node_tree;socket=tree.nodes['Principled BSDF'].inputs['Base Color']
  rgb=np.array(socket.default_value[:3])
  rng=np.random.default_rng(94)
  field=rng.normal(0,.14,(512,512))
  for step in [4,16,64]:
   samples=rng.normal(0,.06,(512//step,512//step))
   xx=np.arange(512)/step;idx=xx.astype(int);frac=xx-idx
   for axis in range(2):samples=(samples[:,idx]*(1-frac)+samples[:,(idx+1)%len(samples[0])]*frac).T
   field+=samples
  if key=='F':field=(field+np.roll(field,1,0)+np.roll(field,2,0))/2
  pixels=np.ones((512,512,4),dtype=np.float32)
  pixels[:,:,:3]=np.clip(rgb*(1+field[:,:,None]),0,1)**(1/2.2)
  img=bpy.data.images.new(mat.name+' grain',512,512,alpha=False)
  img.pixels.foreach_set(pixels.ravel());img.pack()
  tex=tree.nodes.new('ShaderNodeTexImage');tex.image=img;tree.links.new(tex.outputs[0],socket)
def finish(c,scale=None,rot=None,smooth=True):
 o=bpy.context.object;o.data.materials.append(mats[c])
 if scale:o.scale=scale
 if rot is not None:o.rotation_euler=rot
 if smooth:
  for p in o.data.polygons:p.use_smooth=len(p.vertices)<=4
 return o
def ball(c,p,r,n=16,k=10,rot=None):
 M.primitive_uv_sphere_add(segments=n,ring_count=k,radius=1,location=p)
 return finish(c,r,rot)
def rod(c,a,b,r,n=12,end=None):
 d=V(b)-V(a)
 M.primitive_cone_add(vertices=n,radius1=r,radius2=r if end==None else end,depth=d.length,location=(V(a)+V(b))/2)
 return finish(c,None,d.to_track_quat('Z','Y').to_euler())
def ring(c,p,r,t):
 M.primitive_torus_add(major_segments=56,minor_segments=6,major_radius=r,minor_radius=t,location=p,rotation=(pi/2,0,0));finish(c)
def emit(n,**points):
 O.select_all(action='SELECT');O.join();o=bpy.context.object;o.name=n;o.data.name=n
 O.transform_apply(location=True,rotation=True,scale=True)
 assets.append(save(n,points));print(n,assets[-1]['triangles'])
def detail(n,at,eye):
 sc=bpy.context.scene;sc.render.engine='CYCLES';sc.cycles.samples=10;sc.cycles.max_bounces=3;sc.cycles.use_denoising=True
 sc.render.resolution_x=sc.render.resolution_y=800;sc.render.resolution_percentage=100
 sc.world=bpy.data.worlds.new('Studio');sc.world.color=(.147,.177,.19)
 at=V(at);d=(V(eye)-at).length
 for vec,col,en in [((-1,-1,1.5),(1,.86,.74),86),((1,.6,.7),(.71,.91,1),112),((.4,-1,-.8),(.95,.94,1),31)]:
  bpy.ops.object.light_add(type='AREA',location=at+V(vec)*d)
  l=bpy.context.object;l.data.size=d;l.data.energy=en*d*d;l.data.color=col;l.rotation_euler=(-V(vec)).to_track_quat('-Z','Y').to_euler()
 bpy.ops.object.camera_add(location=eye);cam=sc.camera=bpy.context.object;cam.rotation_euler=(at-V(eye)).to_track_quat('-Z','Y').to_euler();cam.data.clip_start=.0001;cam.data.lens=50
 sc.render.filepath=os.path.abspath('preview/SM_'+n+'.png');bpy.ops.render.render(write_still=True)
start()
# dimensions in millimetres
def animal():
 O.select_all(action='SELECT')
 for o in bpy.context.selected_objects:o.location*=.001;o.scale*=.001
ball('F',(0,10,19),(18,35,18),16,11)
ball('F',(0,-17,19),(14,16,11),14,9)
rod('F',(0,-23,19),(0,-44,12),12,14,2.4)
ball('e',(0,-44,12),(2.7,2.2,2),10,6)
for i in [-1,1]:
 ball('F',(i*11,22,12),(9,15,11),12,8)
 rod('F',(i*10,-19,3),(i*9,-14,16),2.4,8,5)
 for x,y in [(10,-20),(14,17)]:
  ball('e',(i*x,y,2.2),(3.2,8,2.2),8,4)
  for j in [-1,0,1]:rod('e',(i*x+j*1.6,y-4,1.7),(i*x+j*2,y-10,1),.95,5,.4)
 ball('J',(i*9.8,-30,21),(2.75,3,3),10,7)
 for c,y,r in [('F',-19,8),('e',-21.1,6.7)]:
  ball(c,(i*12,y,31),(r,1.85,r*1.13),12,7,(.24,0,i*.5))
 for j in range(3):rod('B',(i*4,-39,13),(i*(18+j*3),-46+j*5,10+j*3),.19,4,.05)
def tail(u):return (28*sin(5*u)*u,39+83*u,2+10*exp(-10*u))
for j in range(22):rod('e',tail(j/22),tail((j+1)/22),2.25-j*.08,7,2.22-(j+1)*.08)
animal();emit('Mouse',nose=[0,-.046,.012]);detail('Mouse',(0,.024,.016),(.132,-.159,.112))
start()
ball('G',(0,.95,0),(1.23,2.08,1.12),6,4)
ball('J',(0,-.78,.25),(1.15,1.27,1.19),6,4)
ball('G',(0,-2,0),(1,.85,.93),5,3)
for i in (-1,1):
 ball('R',(.63*i,-2.21,.13),(.59,.69,.74),5,3)
 ball('W',(1.18*i,1.36,1.13),(.87,2.63,.1),5,3,(0,0,-i*.39))
 for j in (-1,0,1):
  a=(1.79*i,j*1.51,-.25)
  rod('J',(.7*i,-.65+j*.5,0),a,.115,3,.085);rod('J',a,(2.5*i,j*2.59,-1.45),.095,3,.04)
animal()

bpy.context.view_layer.update()
coords=np.array([(o.matrix_world@v.co)[:] for o in bpy.context.selected_objects for v in o.data.vertices])
for o in bpy.context.selected_objects:o.location-=V((coords.min(0)+coords.max(0))/2)
emit('Fly');detail('Fly',(0,0,0),(.007,-.0085,.009))
def blade(poly,angle,desk,c):
 # outline with pitch and rolled rim
 verts=[]
 for h in [-1,1]:
  for x,y in poly:
   z=.16*y+h*(.0012 if desk else .0024)
   verts.append((x,-z,y) if desk else (x,y,z))
 N=len(poly);faces=[list(reversed(range(N))),list(range(N,2*N))]+[(i,(i+1)%N,(i+1)%N+N,i+N) for i in range(N)]
 me=bpy.data.meshes.new('Foil');me.from_pydata(verts,[],faces);o=bpy.data.objects.new('Foil',me);bpy.context.collection.objects.link(o);O.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
 finish(c,None,(0,angle,0) if desk else (0,0,angle),False)
 mod=o.modifiers.new('Lip','BEVEL');mod.width=.00085 if desk else .002;mod.segments=2;O.modifier_apply(modifier=mod.name)
 bpy.ops.object.mode_set(mode='EDIT');M.select_all(action='SELECT');bpy.ops.uv.cube_project(cube_size=1);O.mode_set(mode='OBJECT')
def assemble(name,hub,at,eye):
 bpy.ops.import_scene.gltf(filepath=os.path.abspath('export/SM_'+name+'_Blades.glb'))
 for o in bpy.context.selected_objects:o.location=hub
 detail(name,at,eye)
start()
for j in range(3):blade([(.012,-.012),(.059,-.041),(.088,-.047),(.107,-.039),(.118,-.02),(.12,.006),(.108,.041),(.087,.07),(.061,.082),(.046,.077),(.043,.052),(.028,.026),(.012,.016)],2*pi*j/3,True,'B')
rod('G',(0,-.018,0),(0,.018,0),.028,32);ball('E',(0,-.014,0),(.029,.014,.029))
emit('DeskFan_Blades',axis=[0,1,0])
start()
z=.238;hub=(0,-.025,z)
ball('G',(0,0,.011),(.101,.09,.011),32)
ball('E',(0,0,.019),(.1,.089,.018),32)
rod('E',(0,.03,.025),(0,.046,z),.029,24,.016)
for h,r in [(.05,.03),(.175,.021)]:rod('N',(0,.034,h),(0,.034,h+.009),r,24)
for j in range(4):rod('B' if j else 'R',((j-1.5)*.018,-.05,.03),((j-1.5)*.018,-.05,.041),.007)
rod('E',(0,.012,z),(0,.095,z),.053,40,.047);ball('E',(0,.095,z),(.047,.028,.047),24)
rod('N',(0,.076,z+.045),(0,.076,z+.064),.006);ball('G',(0,.076,z+.064),(.011,.011,.006))
for y in [.031,.043,.055,.067,.079]:ring('G',(0,y,z),.052-(y-.012)*.072,.0016)
for s in (-1,1):
 for r in [.046,.079,.107,.127,.141]:
  ring('N',(0,-.025+s*(.048-.032*(r/.141)**2),z),r,.0013)
 for j in range(32):
  a=j*pi/16
  def pt(r):return (r*cos(a),-.025+s*(.048-.032*(r/.141)**2),z+r*sin(a))
  for r,t in [(.03,.085),(.085,.141)]:rod('N',pt(r),pt(t),.00105,5)
  if s>0:rod('N',pt(.141),(.141*cos(a),-.041,z+.141*sin(a)),.0011,5)
ring('E',(0,-.025,z),.142,.003)
for r,y,c in [(.033,-.075,'N'),(.03,-.078,'E'),(.015,-.081,'B')]:rod(c,(0,y,z),(0,y+.007,z),r,36)
emit('DeskFan_Base',hub=hub);assemble('DeskFan',hub,(0,0,.19),(.346,-.613,.339))
start()
for j in range(4):
 a=j*pi/2
 blade([(.06,-.023),(.155,-.036),(.19,-.064),(.57,-.078),(.595,-.062),(.595,.069),(.584,.078),(.19,.063),(.155,.036),(.06,.023)],a,False,'D')
 for r in [.12,.156]:rod('G',(r*cos(a),r*sin(a),-.008),(r*cos(a),r*sin(a),.008),.007)
rod('E',(0,0,-.024),(0,0,.022),.106,48);ball('D',(0,0,-.022),(.088,.088,.032),32)
emit('CeilingFan_Blades',axis=[0,0,1])
start()
for c,r,t,a,b in [('D',.043,.082,-.064,0),('G',.015,.015,-.41,-.058),('D',.064,.03,-.435,-.373),('E',.125,.08,-.484,-.43),('G',.128,.128,-.503,-.484),('D',.129,.129,-.511,-.503),('E',.106,.129,-.549,-.511),('G',.056,.056,-.58,-.54)]:rod(c,(0,0,a),(0,0,b),r,48,t)
for j in range(36):
 x=.105*cos(j*pi/18);y=.105*sin(j*pi/18)
 rod('G',(x,y,-.474),(x,y,-.45),.006,8)
hub=(0,0,-.58);emit('CeilingFan_Body',hub=hub);assemble('CeilingFan',hub,(0,0,-.455),(.84,-1.34,-1.35))

paths=[
 [(4.05,2.55),(4.2,2.1),(4.69,2.04),(5.21,2.03),(5.4,1.9)],
 [(13.25,-4.56),(14.8,-4.61),(16.3,-4.62),(18,-4.5),(19.6,-4.38)],
 [(23.9,4.33),(24.9,4.51),(26.2,4.56),(27.5,4.58),(28.9,4.56),(30.4,4.44)],
 [(40.55,-3.63),(40.59,-3.16),(40.57,-2.72),(40.56,-2.26)]]
fixtures=[([2,6],[0],2.87),([10.3,13.4,16.6,19.8],[-2.55,2.1],4.095),([24,28,32],[-2.65,2.65],6.075),([35.8,39.2],[-1.5,-4.5],3.09)]
placements=dict(deskFan=dict(room='S1',position=[1.79,-2.26,.92],yawDegrees=156),ceilingFans=[dict(room='S2',position=[x,1.05,5.059],yawDegrees=0) for x in [15,18.3]],mouseRuns={},lightFixtures={})
for i,(path,(xs,ys,z)) in enumerate(zip(paths,fixtures),1):
 key='S'+str(i)
 placements['lightFixtures'][key]=[[x,y,z] for x in xs for y in ys]
 placements['mouseRuns'][key]=dict(yawDegrees=degrees(atan2(path[1][0]-path[0][0],path[0][1]-path[1][1])),points=[[x,y,0] for x,y in path])
json.dump(dict(units='Blender meters Z up. Yaw about +Z. Sign bounds in world space, prop bounds and hubs local to each asset. Fan blades mount with zero rotation at corresponding hub. Mouse yaw is initial heading.',assets=assets,placements=placements),open('export/manifest.json','w'),indent=2)

