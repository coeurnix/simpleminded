from PIL import Image,ImageDraw,ImageFont
from math import *
def label(s,rect,color,font='comicbd',edge=0):
 f=ImageFont.truetype('C:/Windows/Fonts/'+font+'.ttf',240)
 t=Image.new('L',(10000,500))
 ImageDraw.Draw(t).text((15,0),s,font=f,fill=255,stroke_width=edge)
 x,y,w,h=rect
 a.paste(color,(x,y,x+w,y+h),t.crop(t.getbbox()).resize((w,h),1))
def pop(x,y,r,c,b):
 d=ImageDraw.Draw(a)
 d.line((x,y,x-r*.43,y+r*1.85),c,int(r*.1))
 d.ellipse((x-r,y-r,x+r,y+r),b,c,int(r*.08))
 d.line([(x+cos(i*.04)*i*r/455,y+sin(i*.04)*i*r/455) for i in range(414)],c,int(r*.15),joint="curve")
def save(n):
 if n=='brand':
  import numpy as np
  rng=np.random.default_rng(14)
  y,x=np.indices((620,2048))
  c=np.asarray(a).astype(float)
  v=rng.normal(0,7,x.shape)
  v[(y%50<2)|((x+75*(y//50%2))%150<2)]-=28
  c+=v[:,:,None]
  chips=np.array(Image.fromarray(rng.normal(size=(260,840)).astype('f')).resize(a.size,3))>2.05
  c[chips]=[143,161,167]
  Image.fromarray(c.clip(0,255).astype('uint8')).save('textures/brand.png')
 else:a.save('textures/'+n+'.png')
blue='#184486';red='#be1831';cream='#fff0d6';berry='#992044'
a=Image.new('RGB',(1800,1100),'#f8f8ef')
label('NIGHT SHIFT NOTES',(146,95,1250,158),blue,'comicz')
ImageDraw.Draw(a).line((129,293,1400,273),blue,10)
pop(1590,206,119,blue,'#fafaf4')
label('KITCHEN DOOR CODE:',(54,494,828,145),red)
label('4 7 1 9',(930,413,813,263),red,'comicbd',3)
label('Do NOT eat the product!! - Mgmt',(129,831,1535,132),blue,'comici',3)
save('notes')
a=Image.new('RGB',(2048,620),cream)
d=ImageDraw.Draw(a)
for i in [12,27]:d.rounded_rectangle((i,i,2047-i,619-i),90,outline=berry,width=6)
label('SUGARBELLE',(86,83,1450,284),berry,'georgiaz')
label('C A N D Y   C O.',(395,424,824,110),berry,'arialbd')
pop(1780,233,177,berry,cream)
save('brand')
a=Image.new('RGB',(1024,560),'#ffcad6')
d=ImageDraw.Draw(a)
for i in range(-600,1100,202):d.polygon([(i,560),(i+90,560),(i+650,0),(i+560,0)],'#ee93a9')
d.ellipse((42,45,982,514),'#ffdae0',berry,6)
label('SUGARBELLE',(118,155,777,139),berry,'georgiaz')
label('TAFFY TWISTS',(235,341,555,81),'#542135','arialbd')
save('taffy')
a=Image.new('RGB',(1536,450),'#322d32')
ImageDraw.Draw(a).rectangle((9,9,1526,440),outline=cream,width=7)
label('KITCHEN -',(360,47,816,178),'#ffc23d','arialbd')
label('AUTHORIZED STAFF ONLY',(88,275,1360,111),cream,'arialbd')
save('kitchen')
a=Image.new('RGB',(1024,512),'#272323')
for i in range(-512,1024,256):ImageDraw.Draw(a).polygon([(i,512),(i+128,512),(i+640,0),(i+512,0)],'#f9bb27')
save('hazard')
for i,s in enumerate('123456789*0#'):
 a=Image.new('RGB',(128,96),'#222731')
 label(s,(42,17,44,62),'white','arialbd')
 save('key'+str(i))
import numpy as np
rng=np.random.default_rng(91)
def noise(n,w,h):
 return np.array(Image.fromarray(rng.standard_normal((max(1,round(n*h/w)),n)).astype('f')).resize((w,h),3))
def wear(n,w,h):
 a=sum(noise(i,w,h)*k for i,k in [(11,.48),(47,.48),(182,.56),(w,.37)])
 return a
for name,col in [('rose',[215,120,148]),('mint',[123,172,155]),('gold',[219,175,74]),('alloy',[196,201,200]),('iron',[94,110,118])]:
 a=wear(name,1024,1024)
 c=np.array(col)+a[:,:,None]*13
 if name=='alloy':c+=rng.normal(0,6,(1024,1,1))
 else:c[a<(-1.05 if name=='gold' else -1.95)]=[107,99,88]
 Image.fromarray(c.clip(0,255).astype('uint8')).save('textures/'+name+'.jpg',quality=92)
a=wear('concrete',1024,1024)
Image.fromarray((105+37*a).clip(50,196).astype('uint8')).save('textures/rough.png')
y,x=np.gradient(a)
Image.fromarray(np.stack([127-x*14,127+y*14,np.full_like(x,253)],-1).clip(0,255).astype('uint8')).save('textures/grain.png')
