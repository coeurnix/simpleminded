import json,struct,pathlib
manifest=json.load(open('export/manifest.json'))
assert len(manifest)==6
for name,m in manifest.items():
 data=pathlib.Path('export',m['file']).read_bytes()
 magic,v,size,length,kind=struct.unpack_from('<4s4I',data)
 assert magic==b'glTF' and size==len(data)
 g=json.loads(data[20:20+length])
 assert all('bufferView' in i for i in g['images'])
 assert all(not set(n).intersection(['rotation','translation','scale','matrix']) for n in g['nodes'])
 prim=[p for mesh in g['meshes'] for p in mesh['primitives']]
 count=sum(g['accessors'][p['indices']]['count']//3 for p in prim)
 assert count<(300000 if name.endswith('Room') else 30000)
 assert all('TEXCOORD_0' in p['attributes'] for p in prim)
 print(name,count,m['min'],m['max'])
