import json,struct,glob,math,ast
doc=json.load(open('export/manifest.json'))
for item in doc['assets']:
 raw=open('export/'+item['file'],'rb').read()
 n=struct.unpack_from('<I',raw,12)[0]
 g=json.loads(raw[20:20+n])
 assert all('translation' not in o and 'rotation' not in o and 'scale' not in o and 'matrix' not in o for o in g['nodes'])
 total=sum(g['accessors'][p['indices']]['count']//3 for m in g['meshes'] for p in m['primitives'])
 assert total==item['triangles']
 assert all(not any(m.get('emissiveFactor',[])) for m in g['materials'])
 print(item['file'],total)
circles=ast.literal_eval(open(glob.glob('../Stage9_*/scripts/build.py')[0]).read().split('paths=')[1].splitlines()[0])
for i,run in enumerate(doc['placements']['mouseRuns'].values(),1):
 pts=run['points']
 distances=[]
 for (x,y,_),(u,v,_) in zip(pts,pts[1:]):
  a,b=u-x,v-y
  for h,k in circles[i]:
   t=min(1,max(0,((h-x)*a+(k-y)*b)/(a*a+b*b)))
   distances.append(math.hypot(x+t*a-h,y+t*b-k))
 print(i,min(distances))
 assert min(distances)>.9
