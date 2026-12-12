import json,struct,pathlib
root=pathlib.Path(__file__).resolve().parents[1]/'export'
for k,m in json.loads((root/'manifest.json').read_text()).items():
 raw=(root/m['file']).read_bytes()
 magic,ver,size,n=struct.unpack_from('<4sIII',raw)
 assert magic==b'glTF' and size==len(raw) and ver==2
 g=json.loads(raw[20:20+n])
 assert set(m['objects'])=={x['name'] for x in g['nodes']}
 assert all('bufferView' in i for i in g['images'])
 ps=[p for mesh in g['meshes'] for p in mesh['primitives']]
 assert all('TEXCOORD_0' in p['attributes'] for p in ps)
 tris=sum(g['accessors'][p['indices']]['count'] for p in ps)//3
 print(k,tris,len(g['images']))
 assert tris==m['triangles']
 a=[g['accessors'][p['attributes']['POSITION']] for p in ps]
 for f,op in [('min',min),('max',max)]:
  x,y,z=m[f]
  assert all(abs(v-op(t[f][j] for t in a))<.00001 for j,v in enumerate([x,z,-m['max' if f=='min' else 'min'][1]]))
 if k=='Keypad':
  led=next(o for o in g['nodes'] if o['name']=='KeypadLED')
  assert g['materials'][g['meshes'][led['mesh']]['primitives'][0]['material']]['emissiveFactor'][0]>0
