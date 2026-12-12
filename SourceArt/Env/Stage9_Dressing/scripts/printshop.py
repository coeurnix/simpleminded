from PIL import Image,ImageDraw,ImageFont,ImageChops
import os,calendar
os.chdir(os.path.dirname(__file__))
wear=Image.open('wear.png').convert('L').resize((512,512))
wear.point(lambda v:min(255,v*1.25+20)).save('grain.png')
wear.point(lambda v:220-v*.43).save('rough.png')
ink='#332731'; red='#98153d'; paper='#fff1cf'
def page(name,h,bg=paper):
 global im,d,file
 file=name;im=Image.new('RGB',(512,h),bg);d=ImageDraw.Draw(im)
def line(t,y,w,h,c=ink,font='arialbd'):
 f=ImageFont.truetype('C:/Windows/Fonts/'+font+'.ttf',100)
 a,b,x,z=f.getbbox(t);m=Image.new('L',(x-a,z-b));ImageDraw.Draw(m).text((-a,-b),t,font=f,fill=255)
 im.paste(c,((512-w)//2,y,(512-w)//2+w,y+h),m.resize((w,h)))
def save():
 g=wear.resize(im.size).point(lambda v:min(255,50+v*1.1));ImageChops.multiply(im,g.convert('RGB')).save(file+'.png')
for name,h in [('candy',256),('banner',128)]:
 page(name,h)
 for x in range(0,512,32):
  for y in [0,h-h//6]:d.rectangle((x,y,x+16,y+h//6),'#e46588')
 if h==256:
  line('Sugarbelle',53,435,112,red,'timesbi');line('CANDY CO.    /    TAFFY TWISTS',179,368,22)
 else:line('QUALITY IS SWEET!',32,465,64,red,'timesbi')
 save()
page('wet',512,'#ffcd13');line('CAUTION',22,452,75);d.polygon([(256,104),(128,327),(384,327)],ink);line('!',170,25,115,paper);line('WET FLOOR',370,449,103);save()
page('days',256,'#134d47');line('DAYS WITHOUT',18,460,53,paper);line('ACCIDENT',90,340,43,paper);d.rectangle((209,150,303,248),paper);line('0',158,62,80,red);save()
page('date',512);d.rectangle((0,0,512,122),red);line('OCTOBER  1994',30,460,66,paper)
for i,t in enumerate(calendar.month(1994,10).splitlines()[1:]):line(t.ljust(20),140+i*51,457,32,red if not i else ink,'courbd')
d.ellipse((19,432,78,492),outline=red,width=6);save()
page('policy',512);line('FIRE POLICY',36,450,61,red);line('SUGARBELLE CANDY CO.',118,430,27)
for i in range(18):d.line((40,175+i*14,465-i%5*13,175+i*14),ink,3)
line('M. Grubb',440,249,45,ink,'timesbi');save()
for n,t in [('gas','GASOLINE'),('archive','RECORDS   1993'),('sugar','CANE SUGAR'),('match','MATCHES'),('dye','FOOD DYE'),('hot','CAUTION   •   LIVE STEAM')]:
 page(n,128, '#ffca33' if n in ['hot','match'] else paper);line(t,26,458,76,red if n!='hot' else ink);save()

palette=dict(iron='889495',chrome='dbe0d9',coal='262429',cream='fff0cd',kraft='be8a54',wood='99643f',pink='dc5880',red='ed1925',gold='ffbe0d',orange='ff540b',blue='165aba',mint='37998c',wine='822436')

for k,c in palette.items():
 g=Image.open('grain.png').convert('RGB')
 ImageChops.multiply(g,Image.new('RGB',g.size,'#'+c)).save(k+'.png')
