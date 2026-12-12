from PIL import Image,ImageDraw,ImageFont
import numpy as np,json,math
A=Image.open('scripts/art.png').convert('RGB')
def tile(i):
 x,y=i%3,i//3
 return A.crop(tuple(round(k*A.width/3) for k in (x,y,x+1,y+1)))
navy='#102040';pink='#c52053';gold='#ffca36';cream='#fff0cb';mint='#167566'
brand='SUGARBELLE CANDY CO.'
k='KITCHEN|AUTHORIZED STAFF ONLY'
rooms=[[
('E',7.726,0,2.51,1.85,.36,'PACKING FLOOR >'),
('N',3,2.674,1.92,1.18,1.45,0),
('W',.234,-1.4,1.762,.566,.14,'STAFF PHONE'),
('W',.268,.59,1.77,1.15,.73,'SAFETY FIRST|127|DAYS WITHOUT AN ACCIDENT'),
*[('S',4.37-.55*i,-2.686,2+.095*math.sin(i*4),.49,.69,t) for i,t in enumerate(['FACTORY|TOURS|10AM-4PM','WASH|YOUR|HANDS','SUGARBELLE|TAFFY|50 YEARS SWEET'])],
('S',6.62,-1.943,1.795,1.14,.34,brand),
('N',1.58,2.792,2.17,.85,.85,4),('N',4.42,2.792,1.96,1,1,3),('W',.208,-2.21,1.94,.78,.78,2),('E',7.792,1.88,1.76,.76,.76,5)],
[('F',21.31,3,.009,1.81,.95,'KEEP CLEAR'),('N',15,4.789,3.08,8.51,2.46,brand),('W',8.264,0,2.63,1.92,.43,'BREAK ROOM'),('N',21.05,2.353,2.62,1.45,.46,k),
('S',16.7,-4.685,3.22,5.26,1.25,'QUALITY IS SWEET'),
('S',9.76,-4.792,3.31,1.55,1.55,1),('S',12,-4.792,3.29,1.74,1.74,3),('E',21.792,.35,2,1.5,1.5,2),('N',20.45,4.792,2.51,1.55,1.55,5),('S',20.55,-4.792,2.55,1.42,1.42,7)],
[('E',33.287,-3,3.29,2.85,.57,'CONTROL ROOM >'),
('N',28,4.784,2.97,5.55,.74,brand),('E',33.783,1.6,3.14,3.91,1.32,brand),
*[('S',31.42-i*.42,-4.652,1.052,.405,.202,t) for i,t in enumerate(['STEAM|VENT','SHUTTER','TAFFY|MIXER'])],
('N',25.5,-3.537,1.96,.87,.39,'KETTLE 01|SUGARBELLE'),('N',31,.463,1.96,.87,.39,'KETTLE 02|SUGARBELLE'),
('S',31,-4.792,3.39,1.2,1.2,7),('S',27.5,-4.792,2.42,1.85,1.85,6),('N',24,4.792,2.6,1.8,1.8,1),('E',33.792,-.55,2.14,.82,.82,2),('N',32,4.792,2.64,1.65,1.65,5)],
[('N',37.55,-.264,1.93,.78,1.05,'SAFETY|FIRST|SUGARBELLE CANDY CO.'),('N',39.6,-.302,2.77,2.27,.32,brand),('S',38.95,-5.667,1.28,1.16,.15,'OUR FOUNDER - MR. GRUBB'),
('E',40.539,-4.5,1.728,.495,.111,'MAIN POWER'),('N',36.5,-.359,1.69,.47,.093,'FIRE ALARM CONTROL'),('E',40.58,-1.6,2.19,.64,.30,'FIRE SPRINKLER|MAIN VALVE'),
('S',36.35,-5.76,2.09,1.25,1.39,8),('E',40.792,-3,2.57,.84,.84,1),('N',35.47,-.208,2,.93,.93,4),('W',34.208,-5.02,2.12,.95,.95,0),
 *[('N',38.804+i*.536,-.665,1.202+j*.426,.425,.295,'crt'+str(4*j+i)) for i in range(4) for j in range(3)]],
 # In the shutter's local space. Merge this plate in the POT export so it travels with the door.
 [('N',0,-.045,1.48,2,.39,'KEEP CLEAR')]]
def graphic(t,w,h):
 if type(t)==int:return tile(t).resize((w,h))
 warn=t in ('KEEP CLEAR','MAIN POWER') or 'KETTLE' in t
 bg,fg=(gold,navy) if warn else (mint,cream) if t in ('SHUTTER','STAFF PHONE','QUALITY IS SWEET','CONTROL ROOM >','WASH|YOUR|HANDS') else (pink,cream)
 if t in ('STEAM|VENT','SHUTTER','TAFFY|MIXER','BREAK ROOM'):bg,fg=cream,navy
 if t in ('PACKING FLOOR >',k):bg,fg='#650b27',cream
 if t.startswith('FIRE SPRINKLER'):bg,fg=cream,'#21141d'
 if t.startswith('crt'):
  y,x=np.mgrid[-1:1:complex(h),-1:1:complex(w)]
  gleam=np.exp(-((x*.19+y+.65+.14*x*x)/.10)**2)*np.exp(-((x+.2)/.65)**4)
  scan=np.cos(np.arange(h)[:,None]*1.53+int(t[3:]))*.06
  glass=np.maximum(0,1-.49*x**2-.51*y**2)*(1+scan+.48*y)+gleam*.69
  return Image.fromarray(np.uint8(np.array([6,12,17])+glass[:,:,None]*[28,52,66]))
 im=Image.new('RGB',(w,h),navy);d=ImageDraw.Draw(im);m=min(w,h)
 if warn:
  for x in range(-h,w,h//3):d.polygon([(x,0),(x+h//6,0),(x+h+h//6,h),(x+h,h)],fill=gold)
 b=int(m*(.09 if warn else .036))
 d.rounded_rectangle((b,b,w-b,h-b),m//8,bg,fg,max(2,m//50))
 l,r=int(.08*m+b),w-int(.08*m+b)
 if t in (brand,'QUALITY IS SWEET') or '127' in t:
  i=0 if t==brand else 5 if t.startswith('Q') else 1
  a=tile(i);a=a.crop((0,int(a.height*.44),a.width,a.height)) if i==0 else a
  n=int(.76*h);im.paste(a.resize((n,n)),(l,(h-n)//2));l+=n+h//15
 if t.startswith('FIRE SPRINKLER'):d.rectangle((1,1,w-2,h-2),outline='#9e1422',width=max(3,m//14))
 if t.endswith('>'):
  t=t[:-2];r-=int(.84*h)
  d.polygon([(r+x*h,y*h) for x,y in [(0,.39),(.38,.39),(.38,.14),(.81,.5),(.38,.86),(.38,.61),(0,.61)]],gold)
 lines=['SUGARBELLE','CANDY CO.'] if t==brand and w/h<4 else t.split('|')
 for j,u in enumerate(lines):
  f=ImageFont.truetype('../../../Content/Fonts/Barlow-Bold.ttf',130)
  mask=Image.new('L',(3000,200));ImageDraw.Draw(mask).text((0,0),u,font=f,fill=255);mask=mask.crop(mask.getbbox())
  ht=int(h*(.59 if warn else .65)/len(lines));wd=min(r-l,int(ht*mask.width/mask.height*1.28))
  x=(l+r-wd)//2;y=int(h*(.5+.8*((j+.5)/len(lines)-.5))-ht/2)
  mask=mask.resize((wd,ht));im.paste(navy if fg==cream else bg,(x+2,y+3,x+wd+2,y+ht+3),mask);im.paste(gold if u in ('127','KITCHEN') else fg,(x,y,x+wd,y+ht),mask)
 return im
data=[]
for s,room in enumerate(rooms,1):
 scale=1
 while True:
  a=Image.new('RGB',(2048,2048) if s!=5 else (1024,256));x=y=row=0;items=[]
  for side,p,q,z,w,h,t in sorted(room,key=lambda v:-min(418,v[5]*480)):
   H=int(scale*min(418,max(145,h*480),1900*h/w));W=int(H*w/h)
   if x+W+8>a.width:x=0;y+=row+8;row=0
   if y+H+8>a.height:break
   a.paste(graphic(t,W,H),(x+4,y+4));items.append([side,p,q,z,w,h,x+6,y+6,W-4,H-4,t]);x+=W+8;row=max(row,H)
  else:break
  scale*=.94
 print(s,scale);data.append(items)
 Image.fromarray(np.clip(np.asarray(a)+np.random.default_rng(94).normal(-2,6,(a.height,a.width,1)),0,255).astype('uint8')).save(f'scripts/S{s}.png')
json.dump(data,open('scripts/layout.json','w'))



