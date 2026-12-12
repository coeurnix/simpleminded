import struct,json,pathlib
folder=pathlib.Path(__file__).resolve().parents[1]/'export'
manifest=json.loads((folder/'manifest.json').read_text())
assert len(manifest)==5
for name,item in manifest.items():
 data=(folder/name).read_bytes()
 assert data[:4]==b'glTF' and struct.unpack_from('<I',data,8)[0]==len(data)
 doc=json.loads(data[20:20+struct.unpack_from('<I',data,12)[0]])
 assert set(item['objects'])=={n['name'] for n in doc['nodes']}
 assert all('bufferView' in im for im in doc.get('images',[]))
 tris=sum(doc['accessors'][p['indices']]['count']//3 for mesh in doc['meshes'] for p in mesh['primitives'])
 assert tris<(300000 if 'Room' in name else 30000)
 print(name,tris,doc['asset']['generator'])
 for m in doc['materials']:
  p=m['pbrMetallicRoughness']
  if m['name'] in ['Seafoam','Rose','Blush']:
   assert all(k in p for k in ('baseColorFactor','baseColorTexture','metallicRoughnessTexture'))
  if m['name']=='Ringer':assert m['emissiveFactor'][0]>0
