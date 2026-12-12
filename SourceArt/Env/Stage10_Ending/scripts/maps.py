from PIL import Image,ImageOps
a=Image.open('textures/atlas.png').convert('RGB')
for i,n in enumerate(['Iron','Marble','Inferno','Glory']):
 x,y=i%2*627,i//2*627
 t=a.crop((x+3,y+3,x+624,y+624)).resize((1024,1024))
 if i==3:
  t.putalpha(Image.frombytes('L',t.size,bytes(int(255*min(1,max(0,(685-y)/180),x/122,(1023-x)/122)) for y in range(1024) for x in range(1024))))
 t.save('textures/'+n+'.png')
 if i<2: ImageOps.grayscale(t).point(lambda v: 158-v*.48).save('textures/'+n+'R.png')
