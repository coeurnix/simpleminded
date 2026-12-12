from PIL import Image
import numpy as np
rng=np.random.default_rng(19)
g=np.asarray(Image.open('textures/wear.png').convert('L').resize((1024,1024)),float)
y,x=np.indices(g.shape)
for i,(name,color) in enumerate(dict(Steel='a6a7a2',Copper='c67042',Iron='323638',Red='ca253d',Blue='2068ac',Yellow='efb52a',Ivory='fff4dc',Mint='72af99',Berry='a32a50',Chocolate='492014',Syrup='a7571d',Quarry='934337',Ceramic='eee7dc',Block='91baa8').items()):
 v=(g-g.mean())/135+1
 r=85+(160-g)*.85
 if i>=11:
  h,w=[(128,128),(128,128),(128,256)][i-11]
  u=x+(y//h%2)*(w//2 if i==13 else 0)
  dist=np.minimum(np.minimum(u%w,w-u%w),np.minimum(y%h,h-y%h))
  v*=rng.uniform(.88,1.07,(8,8))[y//h,u//w%(1024//w)]
  if i==12:v[(y//128==0)|(y//128==7)]*=.96
  v*=np.where(dist<2,.46,np.where(dist==2,1.16,1))
  r+=np.where(dist<3,85,0)+(55 if i==13 else 0)
  dy,dx=np.gradient(np.minimum(dist,4)*.45)
  n=np.stack((-dx,-dy,np.ones_like(dx)),2)
  Image.fromarray((128+127*n/np.linalg.norm(n,axis=2,keepdims=True)).astype('uint8')).save('textures/'+name+'N.png')
 Image.fromarray(np.clip(v[:,:,None]*list(bytes.fromhex(color)),0,255).astype('uint8')).save('textures/'+name+'.jpg',quality=91)
 Image.fromarray(np.clip(r,30,230).astype('uint8')).save('textures/'+name+'R.jpg')
