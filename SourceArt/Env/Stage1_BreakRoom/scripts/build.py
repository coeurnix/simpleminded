import os,sys,json,random
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import bpy as b,bmesh,numpy as np
from mathutils import Vector,Matrix
from math import *
random.seed(8)
R=random.uniform
b.ops.wm.read_factory_settings(use_empty=True)
D=b.data
S=b.context.scene
print(b.app.version,flush=True)
a=D.images.load(os.path.abspath('textures/atlas.png'))
p=np.array(a.pixels[:]).reshape(a.size[1],a.size[0],4)
imgs=[];rough=[]
for i,name in enumerate(['Steel','Vinyl','Honey','Crochet']):
 y,x=(1-i//2)*len(p)//2,i%2*len(p)//2
 n=len(p)//2-12
 im=D.images.new(name,n,n)
 im.pixels=p[y+6:y+6+n,x+6:x+6+n].flatten()
 im.filepath_raw=os.path.abspath('textures/'+name+'.png')
 im.file_format='PNG';im.save();imgs.append(im)
 ri=D.images.new(name+'Rough',n,n)
 ri.colorspace_settings.name='Non-Color'
 arr=p[y+6:y+6+n,x+6:x+6+n].copy()
 value=np.clip([.48,.34,.87,.9][i]+(.74-arr[:,:,1])*.5,.21,.99)
 arr[:,:,:3]=value[:,:,None]
 ri.pixels=arr.flatten()
 ri.filepath_raw=os.path.abspath('textures/'+name+'Rough.png');ri.file_format='PNG';ri.save();rough.append(ri)
mats=[]
def mat(name,c,t=None,r=.55,metal=0,e=0):
 m=D.materials.new(name);m.use_nodes=True
 nt=m.node_tree;bs=nt.nodes.get('Principled BSDF').inputs
 bs['Base Color'].default_value=(*c,1);bs['Roughness'].default_value=r;bs['Metallic'].default_value=metal
 if t!=None:
  tex=nt.nodes.new('ShaderNodeTexImage');tex.image=imgs[t];nt.links.new(tex.outputs[0],bs['Base Color'])
  rt=nt.nodes.new('ShaderNodeTexImage');rt.image=rough[t];nt.links.new(rt.outputs[0],bs['Roughness'])
 if e:bs['Emission Color'].default_value=(*c,1);bs['Emission Strength'].default_value=e
 mats.append(m);return len(mats)-1
# GLTF multiplies via explicit multiply node
tints={}
def paint(name,c,t=0,r=.5):
 tints[name]=[*c,1]
 i=mat(name,c,t,r);nt=mats[i].node_tree
 mix=nt.nodes.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=1;mix.inputs[2].default_value=(*c,1)
 nt.links.new(next(v for v in nt.nodes if v.type=='TEX_IMAGE').outputs[0],mix.inputs[1]);nt.links.new(mix.outputs[0],nt.nodes['Principled BSDF'].inputs[0]);return i
M=paint('Seafoam',(.27,.79,.76));P=paint('Rose',(.99,.4,.52));W=paint('Porcelain',(1,1,1));F=paint('Blush',(1,.47,.69),1,.29);I=paint('Ivory',(1,1,1),1,.31)
U=mat('Butter',(.84,.72,.49));K=mat('Charcoal',(.025,.029,.033));H=mat('Chrome',(.48,.51,.52),None,.26,.78);A=mat('Berry',(.62,.029,.084));B=mat('Teal',(.043,.21,.21));G=mat('Smoke',(.065,.15,.16),None,.13,.43);L=mat('Tube',(.84,1,1),None,.3,0,6);E=mat('Ringer',(1,.01,.01),None,.3,0,3)
O=mat('Corduroy',(1,1,1),2);T=mat('Throw',(1,1,1),3);C=paint('Cork',(.49,.25,.105),1)
bm=bmesh.new();root=Matrix.Identity(4)
def group(x=0,y=0,z=0,q=0):
 global root
 root=Matrix.Translation((x,y,z))@Matrix.Rotation(q,4,'Z')
def box(m,x,y,z,w,d,h,v=.003,q=0,N=0,rot=None):
 g=bmesh.new()
 if N:bmesh.ops.create_cone(g,cap_ends=True,segments=N,radius1=w/2,radius2=w/2,depth=h)
 else:bmesh.ops.create_cube(g,size=1)
 for a in g.verts:
  if not N:a.co=Vector((a.co.x*w,a.co.y*d,a.co.z*h))
 g.normal_update()
 if v:bmesh.ops.bevel(g,geom=list(g.edges)+list(g.verts),profile=.5,offset=min(v,min(w,d,h)*.47),segments=5 if v>.025 else (3 if v>.009 else 1),affect='EDGES')
 tr=root@Matrix.Translation((x,y,z))@(rot or Matrix.Rotation(q,4,'Z'))
 vs={a:bm.verts.new(tr@a.co) for a in g.verts}
 for f in g.faces:
  face=bm.faces.new([vs[a] for a in f.verts]);face.material_index=m
 g.free()
 return list(vs.values())
def cyl(m,x,y,z,r,h,n=32,side=False):
 return box(m,x,y,z,r*2,r*2,h,.001,0,n,Matrix.Rotation(pi/2,4,'X') if side else None)
def rod(m,a,c,r,n=10):
 d=Vector(c)-Vector(a)
 box(m,*((Vector(a)+Vector(c))/2),2*r,2*r,d.length,0,0,n,d.to_track_quat('Z','Y').to_matrix().to_4x4())
font=D.fonts.load('C:/Windows/Fonts/arialbd.ttf')
def label(s,x,y,z,w,m=K):
 f=D.curves.new('type','FONT');f.body=s;f.font=font;f.align_x='CENTER';f.align_y='CENTER'
 o=D.objects.new('temp',f);S.collection.objects.link(o);b.context.view_layer.update()
 scale=w/o.dimensions.x
 me=D.meshes.new_from_object(o.evaluated_get(b.context.evaluated_depsgraph_get()))
 me.transform(root@Matrix.Translation((x,y,z))@Matrix.Rotation(pi/2,4,'X')@Matrix.Scale(scale,4))
 for poly in me.polygons:poly.material_index=m
 bm.from_mesh(me);D.objects.remove(o,do_unlink=True)
assets={};manifest={}
def finish(name,pts={},extra=None):
 global bm
 group();me=D.meshes.new(name);bm.to_mesh(me);bm.free();bm=bmesh.new()
 for m in mats:me.materials.append(m)
 uv=me.uv_layers.new()
 for f in me.polygons:
  k=max(range(3),key=lambda j:abs(f.normal[j]))
  for l in f.loop_indices:
   a=me.vertices[me.loops[l].vertex_index].co
   uv.data[l].uv=((a.y if k==0 else a.x),(a.y if k==2 else a.z))
 o=D.objects.new(name,me);S.collection.objects.link(o)
 if name=='RingLight':return o
 objs=[o]+([extra] if extra else [])
 assets[name]=objs
 b.ops.object.select_all(action='DESELECT')
 for obj in objs:obj.select_set(True)
 b.context.view_layer.objects.active=o;b.context.view_layer.update()
 coords=np.array([tuple(v.co) for ob in objs for v in ob.data.vertices])
 fn=name+'.glb';manifest[fn]=dict(file=fn,coordinates="Blender Z-up meters",origin=[0,0,0],objects=[ob.name for ob in objs],min=coords.min(0).round(6).tolist(),max=coords.max(0).round(6).tolist(),points=pts,triangles=sum(len(ob.data.loop_triangles) for ob in objs))
 print(manifest[fn],flush=True)
 b.ops.export_scene.gltf(filepath=os.path.abspath('export/'+fn),export_format='GLB',use_selection=True,export_apply=True)
 import struct
 path='export/'+fn
 data=open(path,'rb').read()
 end=20+struct.unpack_from('<I',data,12)[0]
 doc=json.loads(data[20:end])
 for m in doc['materials']:
  if m['name'] in tints:m['pbrMetallicRoughness']['baseColorFactor']=tints[m['name']]
 js=json.dumps(doc,separators=(',',':')).encode()
 js+=b' '*(-len(js)%4)
 open(path,'wb').write(data[:8]+struct.pack('<II',20+len(js)+len(data)-end,len(js))+b'JSON'+js+data[end:])
 for obj in objs:obj.hide_render=True
couch='SM_Couch';base='SM_WallPhone_Base';rec='SM_WallPhone_Receiver';door='SM_Door_Industrial';room='SM_BreakRoom'
for s in [-1,1]:
 for j in [-1,1]:cyl(K,s*.84,j*.34,.05,.042,.1)
 box(O,s*.891,0,.36,.218,.9,.56,.094)
box(O,0,0,.195,1.86,.865,.23,.065)
box(O,0,.34,.49,1.83,.22,.69,.09)
for x in [-.52,0,.52]:
 for a in box(O,x,-.096,.365,.525,.703,.184,.079,R(-.016,.016)):
  if a.co.z>.37:a.co.z-=.023*max(0,1-((a.co.x-x)/.26)**2)
 box(O,x,.205,.609,.53,.268,.484,.102,rot=Matrix.Rotation(-.15,4,'X'))
 for j in [-1,1]:cyl(C,x+j*.111,.067,.61,.013,.014,12,True)
for i in range(32):
 x=-.716+i*.024
 path=[(.456,.645),(.45,.8),(.402,.854),(.22,.872),(.14,.858),(.095,.814),(.059,.68+.025*sin(i*.32))]
 for (y,z),(u,v) in zip(path,path[1:]):
  box(T,x,(y+u)/2,(z+v)/2+.005*sin(i),.025,.014,hypot(u-y,v-z)+.008,0,rot=Matrix.Rotation(atan2(y-u,v-z),4,'X'))
 rod(U,(x,u,v),(x+.005,u-.003,v-.036),.002)
for i in range(9):
 box(K,.85+i*.01,-.451,.425+.01*sin(i),.013,.003,.022,.001)
 rod(U,(.85+i*.01,-.454,.43+.01*sin(i)),(.86+i*.01,-.454,.45),.001)
finish(couch,{'seat':[0,0,.45]})
rest=(-.034,-.086,0)
cyl(E,.036,-.064,.089,.007,.008,16,True);ring=finish('RingLight')
box(U,0,-.03,0,.12,.06,.22,.013)
box(K,.024,-.06,0,.06,.005,.092)
for i,s in enumerate('123456789*0#'):
 x=.006+i%3*.018;z=.031-i//3*.021
 box(W,x,-.066,z,.016,.009,.018,.002);label(s,x,-.071,z,.007)
for s in [-1,1]:box(U,-.033,-.068,s*.05,.045,.031,.014)
label('BELL',.024,-.061,.064,.034)
def coil(i):return (-.031+.005*cos(i*.65),-.036+.005*sin(i*.65),-.105-i*.00037)
for i in range(175):rod(U,coil(i),coil(i+1),.0014,6)
finish(base,{'receiver_rest':rest,'stand':[0,-.65,0]},ring)
box(U,0,-.01,0,.033,.028,.185,.013)
for s in [-1,1]:
 cyl(U,0,.001,s*.078,.027,.048,32,True)
 cyl(U,0,.026,s*.078,.024,.004,32,True)
 for i in range(10):cyl(K,.014*cos(i*.628),.028,s*.078+.014*sin(i*.628),.0016,.001,8,True)
finish(rec,{'grab':[0,0,0]})
for x,z,w,h in [(.575,.61,1.15,1.22),(.575,1.99,1.15,.32),(.173,1.525,.346,.61),(.977,1.525,.346,.61)]:
 box(P,x,0,z,w,.05,h,.001)
box(G,.575,0,1.525,.46,.009,.61)
for i in range(13):box(H,.35+.0375*i,-.006,1.525,.002,.002,.61,0)
for i in range(17):box(H,.575,-.006,1.225+i*.0375,.46,.002,.002,0)
for s in [-1,1]:
 box(H,.575+s*.24,0,1.525,.035,.069,.66)
 box(H,.575,0,1.525+s*.315,.48,.069,.035)
 box(K,.575+s*.43,-.055,.99,.106,.086,.175,.014)
box(H,.575,-.1,.99,.91,.048,.079,.017)
box(K,.575,-.126,.99,.36,.005,.05);label('P U S H',.575,-.13,.99,.19,U)
box(H,.575,-.027,.14,1.08,.006,.22)
finish(door,{'hinge':[0,0,0],'push':[.575,-.125,.99]})

# Shell
for i in range(20):
 for j in range(14):
  floor=bm.faces.new([bm.verts.new((.4*(i+u),-2.8+.4*(j+v),0)) for u,v in [(0,0),(1,0),(1,1),(0,1)]])
  floor.material_index=[F,I][(i+j)%2]
for i in range(13):
 for j in range(9):box(W, .4+.6*i,-2.48+.62*j,2.98,.596,.616,.04,0)
box(H,4,0,2.999,8,6,.002,0)
for x,y,q,length in [(4,2.9,0,8),(4,-2.9,pi,8),(.1,0,pi/2,5.6),(7.9,0,-pi/2,5.6)]:
 group(x,y,0,q)
 for j in range(15):
  for i in range(-11,11):
   l=max(-length/2,.4*i+.2*(j%2));r=min(length/2,.4*(i+1)+.2*(j%2))
   if x>7 and j<11:
    if l>=0:l=max(.6,l)
    else:r=min(-.6,r)
   if r-l>.01:box(M if j<7 else W,(l+r)/2,0,.1+.2*j,r-l,.2,.2,.005)
 for l,r in ([(-2.8,-.6),(.6,2.8)] if x>7 else [(-length/2,length/2)]):
  box(K,(l+r)/2,-.105,.05,r-l,.012,.1)
  box(B,(l+r)/2,-.105,1.4,r-l,.013,.025)
group()
for x in [2,6]:
 box(H,x,0,2.928,1.42,.42,.062)
 for y in [-.13,0,.13]:rod(L,(x-.65,y,2.87),(x+.65,y,2.87),.024,20)
group(7.8,0,0,-pi/2)
for s in [-1,1]:box(P,.64*s,0,1.1,.08,.072,2.2)
box(P,0,0,2.24,1.36,.072,.08)
box(K,0,-.02,2.51,1.64,.045,.285);box(U,0,-.045,2.51,1.6,.01,.252)
label('PACKING FLOOR ->',0,-.052,2.51,1.48)
cyl(K,-1.25,-.04,2.13,.242,.09,48,True);cyl(U,-1.25,-.09,2.13,.22,.015,48,True)
for i in range(12):label(str(i or 12),-1.25+.18*sin(i*pi/6),-.1,2.13+.18*cos(i*pi/6),.031 if 0<i<10 else .056)
for x,z in [(-1.36,2.19),(-1.21,2.29)]:rod(K,(-1.25,-.105,2.13),(x,-.105,z),.009)
group()
for i in range(4):
 x=5.5+i*.58
 box(M,x,2.51,.99,.578,.56,1.98,.015);box(K,x,2.222,1,.53,.02,1.89)
 box(M,x,2.204,1,.518,.03,1.88,.01)
 for j in range(5):
  for z in [.17,1.64]:
   box(K,x,2.187,z+.046*j,.31,.01,.018)
   box(M,x,2.181,z+.046*j+.01,.32,.018,.017)
 box(H,x-.186,2.17,.96,.054,.057,.19,.012);cyl(K,x-.186,2.138,.92,.014,.012,12,True)
 box(U,x,2.183,1.49,.145,.012,.074);label('0'+str(i+6),x,2.175,1.49,.068)
def logo(x,y,z,w):
 box(A,x,y,z,w,.024,w*1.23)
 box(U,x,y-.015,z,w*.95,.01,w*1.18)
 label('SUGARBELLE',x,y-.023,z+w*.424,w*.84,A);label('CANDY CO.',x,y-.023,z+w*.295,w*.51,A)
 rod(C,(x,y-.03,z-.15*w),(x,y-.03,z-.53*w),.014)
 cyl(A,x,y-.046,z-.09*w,.298*w,.03,48,True)
 for i in range(89):
  def pt(j):return (x+.003*w*j*cos(.16*j),y-.065,z-.09*w+.003*w*j*sin(.16*j))
  rod(W,pt(i),pt(i+1),.026*w)
logo(3,2.777,1.92,1.17)
group(.2,0,0,pi/2)

box(B,-1.4,-.012,1.762,.56,.024,.136)
label('STAFF PHONE',-1.4,-.027,1.762,.492,U)
for z in [2.55,2.61]:
 rod(H,(-2.78,-.028,z),(2.78,-.028,z),.016)
for x in [-2,-1,0,1,2]:box(H,x,-.034,2.58,.032,.058,.134)
box(B,.59,-.025,1.77,1.14,.05,.72)
box(U,.59,-.053,1.77,1.09,.01,.67)
label('SAFETY FIRST',.59,-.061,1.945,.94,A)
label('127',.59,-.061,1.75,.32,K)
label('DAYS WITHOUT AN ACCIDENT',.59,-.061,1.543,.935,B)
group(0,0,0,pi)
box(C,-3.82,2.76,1.94,1.79,.068,1.12)
for s in [-1,1]:
 box(H,-3.82+s*.89,2.72,1.94,.036,.04,1.15);box(H,-3.82,2.72,1.94+s*.56,1.79,.04,.038)
for i,lines in enumerate([['FACTORY','TOURS','10AM-4PM'],['WASH','YOUR','HANDS'],['SUGARBELLE','TAFFY','50 YEARS SWEET']]):
 x=-4.37+.55*i;z=2+.095*sin(i*4)
 box([W,F,U][i],x,2.71,z,.485,.012,.68)
 for j,s in enumerate(lines):label(s,x,2.701,z+.18-.142*j,.403,A if j==0 else K)
 for j in range(4):box(K,x,2.7,z-.203-j*.016,.31,.002,.005,0)
 cyl(A,x,2.695,z+.308,.015,.012,12,True)
# vending
x=-6.62
box(P,x,2.39,1.01,1.22,.8,2.02,.046)
box(U,x,1.98,1.795,1.13,.04,.33);label('SUGARBELLE',x,1.95,1.825,1,A);label('CANDY CO.',x,1.95,1.69,.45,A)
box(K,x-.119,1.98,1.049,.891,.06,1.1)
for j in range(5):
 z=.54+j*.21
 box(H,x-.119,1.927,z,.858,.096,.023)
 for i in range(7):
  u=x-.48+.12*i
  box([A,F,B,U][(i+j)%4],u,1.925,z+.095,.095,.05,.154,.014,R(-.14,.14))
  box(W,u,1.894,z+.095,.075,.005,.04)
box(K,x+.45,1.97,1.21,.172,.06,.653)
box(B,x+.45,1.934,1.435,.14,.018,.095);label('1.25',x+.45,1.923,1.435,.097,L)
for i in range(12):box(H,x+.4+.05*(i%3),1.93,1.29-i//3*.067,.038,.018,.046)
box(K,x,1.97,.29,.73,.07,.21);box(H,x,1.93,.333,.66,.02,.094)
# kitchen
box(M,-1.55,2.46,.43,2.5,.65,.86);box(I,-1.55,2.444,.89,2.54,.69,.06,.014)
for i in range(4):
 x=-.62-.62*i
 box(M,x,2.6,2.074,.61,.394,.75,.014)
 box(H,x+.21,2.38,1.89,.032,.04,.19)
 box(W if i==0 else M,x,2.114,.45,.61,.06,.788,.019)
 box(H,x+.18,2.067,.681,.034,.04,.209)
box(W,-2.3,2.45,1.11,.719,.51,.38,.024);box(K,-2.38,2.186,1.11,.509,.022,.31)
box(G,-2.38,2.17,1.11,.45,.018,.236)
for z in [1.04,1.19]:cyl(H,-2.027,2.17,z,.043,.057,20,True)
box(K,-.69,2.56,1.143,.29,.176,.446,.03)
for z in [.95,1.317]:box(K,-.69,2.43,z,.31,.35,.06,.02)
cyl(G,-.69,2.347,1.093,.113,.21);box(K,-.552,2.342,1.09,.052,.068,.158)
for x in [-1.24,-1.43]:cyl(U,x,2.34,.985,.055,.13)
group()
for x in [5.65,6.43]:
 box(C,x,2.51,2.141,.68,.49,.322,.009)
 box(U,x,2.26,2.14,.38,.012,.154)
 label('SUGARBELLE',x,2.251,2.16,.34,A)
 label('TAFFY  /  24 CT',x,2.251,2.096,.235,K)
 box(U,x,2.5,2.306,.065,.48,.009)
for x,y in [(5.12,-1.91),(4.82,-2.05)]:
 cyl(U,x,y,.824,.043,.112);cyl(K,x,y,.881,.039,.002)
cyl(H,5,-1.9,.372,.059,.74);cyl(H,5,-1.9,.024,.31,.048);cyl(H,5,-1.9,.732,.484,.047,64);cyl(I,5,-1.9,.761,.48,.014,64)
for s in [-1,1]:
 x=5+s*.635
 box(U,x,-1.9,.46,.412,.437,.069,.031)
 box(U,x+s*.215,-1.9,.757,.056,.43,.274,.026)
 for j in [-1,1]:
  for k in [-1,1]:rod(H,(x+k*.191,-1.9+j*.2,.006),(x+k*.152,-1.9+j*.162,.438),.017)
  rod(H,(x+s*.161,-1.9+j*.179,.434),(x+s*.215,-1.9+j*.179,.846),.016)
cyl(B,1.69,2.36,.311,.23,.622);cyl(K,1.69,2.36,.62,.247,.056)
for i in range(66):
 x,y,z=(1.69+R(-.153,.153),2.36+R(-.145,.145),R(.65,.723)) if i<58 else (R(3.59,3.98),R(1.52,1.95),.003)
 group(x,y,z,R(0,6));box(random.choice([A,P,B,U]),0,0,0,.107,.058,.005,0);box(W,0,0,.003,.042,.047,.002,0)
finish(room,{'couch_origin':[3,2.5,0],'phone_requested':[0,-1.4,1.45],'receiver_center':[.286,-1.434,1.45],'stand_vending':[6.62,-1.25,0],'stand_counter':[1.55,-1.45,0],'phone_mount':[.2,-1.4,1.45],'door_hinge':[7.9,.575,0],'stand_phone':[.85,-1.4,0],'stand_door':[7.1,0,0]})
json.dump(manifest,open('export/manifest.json','w'),indent=2)
S.world=D.worlds.new('Ambient');S.world.color=(.105,.12,.14)
S.render.engine='BLENDER_EEVEE' if '--cycles' not in sys.argv else 'CYCLES';S.cycles.samples=10;S.cycles.use_denoising=True;S.cycles.max_bounces=3
S.render.resolution_percentage=100
if hasattr(S,"eevee"):S.eevee.taa_render_samples=16
cam=D.objects.new('Camera',D.cameras.new('Lens'));S.collection.objects.link(cam);S.camera=cam;cam.data.clip_start=.005
def light(loc,p,size,col):
 d=D.lights.new('Soft','AREA');d.energy=p;d.shape='DISK';d.size=size;d.color=col
 o=D.objects.new('Soft',d);S.collection.objects.link(o);o.location=loc;return o
def snap(name,pos,target,lens=18):
 cam.location=pos;cam.rotation_euler=(Vector(target)-Vector(pos)).to_track_quat('-Z','Y').to_euler();cam.data.lens=lens
 S.render.resolution_x,S.render.resolution_y=(1280,720) if lens==18 else (800,800)
 S.render.filepath=os.path.abspath('preview/'+name+'.png');b.ops.render.render(write_still=True)
def place(n,x=0,y=0,z=0,q=0):
 for o in assets[n]:o.hide_render=False;o.location=(x,y,z);o.rotation_euler.z=q
for n in assets:place(n)
place(couch,3,2.5);place(base,.2,-1.4,1.45,pi/2);place(rec,.286,-1.434,1.45,pi/2);place(door,7.9,.575,0,-pi/2)
lights=[light((x,0,2.81),150,1.53,c) for x,c in [(2,(1,.86,.68)),(6,(.8,1,.97))]]
for x in (2,6):
 o=light((x,0,1.37),48,3,(1,.92,.84));o.rotation_euler.x=pi;lights.append(o)
snap('CAM1',(7.7,-2.7,2.8),(2,1.5,.8));snap('CAM2',(.3,2.7,2.8),(7,-.5,1))
for o in lights:o.hide_render=True
for n,x,z,size in [(couch,0,.43,2.55),(door,.575,1.07,2.77),(base,0,-.03,.36),(rec,0,0,.273)]:
 for obs in assets.values():
  for ob in obs:ob.hide_render=True
 place(n,0,0,0,pi if n==rec else 0)
 t=Vector((x,0,z))
 lights=[]
 for offset,powr in [((-.6,-1,1.2),63),((1,.4,.7),42)]:
  o=light(t+Vector(offset)*size,powr*size**2,size,(1,.93,.84));o.rotation_euler=(t-o.location).to_track_quat('-Z','Y').to_euler();lights.append(o)
 snap(n,t+Vector((.86,-1.52,.57) if n==rec else (.68,-1.61,.69))*size,t,63)
 for o in lights:o.hide_render=True



