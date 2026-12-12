import json,struct,glob
for path in glob.glob('export/*.glb'):
 d=open(path,'rb').read()
 n=struct.unpack_from('<I',d,12)[0];j=json.loads(d[20:20+n]);base=n+28
 tris=0;screens=[]
 for m in j['meshes']:
  for p in m['primitives']:
   tris+=j['accessors'][p['indices']]['count']//3
   name=j['materials'][p['material']]['name']
   if name.startswith('Screen_'):
    a=j['accessors'][p['attributes']['TEXCOORD_0']];v=j['bufferViews'][a['bufferView']]
    uv=list(zip(*(struct.unpack_from('<ff',d,base+v.get('byteOffset',0)+a.get('byteOffset',0)+i*v.get('byteStride',8)) for i in range(a['count']))))
    assert all(min(t)==0 and max(t)==1 for t in uv)
    screens.append(name)
 print(path,tris,screens)
 assert tris<150000
 if path.endswith('Booth.glb'):assert sorted(screens)==['Screen_'+str(i) for i in range(7)]
 for im in j.get('images',[]):
  v=j['bufferViews'][im['bufferView']];size=struct.unpack_from('>II',d,base+v['byteOffset']+16)
  print(im['name'],size);assert all(x<=2048 and x & (x-1)==0 for x in size)
