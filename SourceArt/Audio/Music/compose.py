import json,subprocess as sp,sys
D=['A3:q. Bb3:e A3:q','G#3:h E3:q','F3:q A3:e C4 Bb3:q','A3:h.','D4:q. C#4:e C4:q','Bb3:q A3 G3','F3:q E3 D3','C#3:h r:q']
F=['F4:q A4:e G4 A4:q','C5:q. A4:e F4:q','G4:q G4:e A4 Bb4:q','A4:h r:q','D5:q C5:e A4 F4:q','Bb4:q. A4:e G4:q','E4:e F4 G4:q C4','F4:h r:q']
dark='d a b d g g d a'
light='f f c f b g c f'
bridge='b c d e g b a a'
H=dict(zip('dabgfcem','D2,F3,A3,D4 A2,E3,G3,C#4 Bb2,F3,Bb3,D4 G2,G3,Bb3,D4 F2,F3,A3,C4 C2,E3,Bb3,C4 E2,G3,Bb3,D4 D2,F#3,A3,D4'.split()))
def make(name,bpm,seq,marks):
 global t,k
 k=name;t={}
 s=dict(title=name,meter='3/4',tempo=bpm,key='F major' if name in ('Win','StageClear','CallConnected') else 'D minor',mix=dict(tail=4 if seq else 2,normalize_db=-3,dynamic_range=.55,reverb='chamber' if name in ('Menu','Level_Calm','Level_Urgent','CallConnected') else 'hall'),sections=[dict(name=x,at=str(i+1)+':1') for i,x in marks.items()])
 def p(n,i,z,v=60,tr=0,art='',db=0,gate=.94):
  a=t.setdefault(n,dict(name=n,instrument=n,events=[],volume_db=db))
  ev=dict(at=i*3,notes=z,shape=[v-7,v+10,v-9],transpose=tr,gate=gate)
  if art:ev['art']=art
  a['events'].append(ev)
 def tune(n,i,L,v,tr=0,db=0):
  for j,z in enumerate(L):p(n,i+j,z,v+[0,4,8,-3,9,5,1,-5][j%8],tr,db=db,gate=.79 if j==3 and n=='solo_english_horn' else .94)
 def ring(i,v=48,answer=True):
  # The little ascending station ident is Fud's waltz in miniature.
  p('vibraphone',i,'F5:q A5:e G5 A5:q',v,db=10 if name=='Menu' else 14 if name=='Win' else -3,gate=.76)
  if answer:p('vibraphone',i+1,'C6:q. r:e F5:q',v-5,db=10 if name=='Menu' else 14 if name=='Win' else -3,gate=.64)
 def shadow(i,bars,v):
  # Chalumeau register. Resolve to the fifth on the dominant (C#3 is below range).
  for j,z in enumerate(D[:bars]):
   end=j==bars-1 or j==3
   if j==3:z='A3:2.5 r:e'
   base=v+[0,-2,3,-5,4,1,-2,-6][j]
   p('solo_clarinet',i+j,z.replace('C#3','E3'),base,
     art='sustains_leg',db=4 if name in ('Menu','Intro') else 0,gate=1)
   t['solo_clarinet']['events'][-1]['shape']=[base-3,base+3,base-(12 if end else 3)]
 if name=='StageClear':
  p('solo_trumpet',0,'F4:q A4:e G4 A4:q C5:e F5:q',78)
  p('violins_a8',0,'[A4,C5]:q r:q [C5,F5]:q [A4,E5]:e [A4,F5]:q',85,0,'spiccato')
  p('timpani',0,'F2:q r:h C3:e F2:q',74)
 elif name=='Wrong':
  p('solo_bassoon',0,'F3:q A3:e Ab3 G3:q Gb3:e F3 E3:h',80)
  p('celli_a5',0,'F2:q r:h C2:q E2:q',87,0,'pizzicato',7)
 elif name=='TimeWarning':
  p('tubular_bells',0,'F3:h.',78)
  p('organ',0,'[D2,A2,F3,C#4]:h.',48,0,'full_sustains',-12)
 elif name=='CallConnected':
  ring(0,54,False)
  p('harp',0,'F3:e C4 A4:q [F5,C5]:q',58,db=2)
 elif name=='Menu':
  # The contract: one clarinet in the dark, answered by a distant telephone.
  shadow(0,8,64)
  ring(6,43,False)
  tune('solo_english_horn',8,D[:4],60,12,1)
  tune('solo_bassoon',12,D[4:],58,0,-6)
  ring(14,49)
  # The machine jams; the two themes first meet at the end of this phrase.
  shadow(16,8,69)
  tune('solo_flute',20,['r:q A5:h','G5:q F5 E5','D5:h r:q','E5:q. r:e r:q'],50,0,-3)
  tune('solo_clarinet',24,F,62)
  tune('marimba',28,F[4:],58,-12,-2)
  ring(30,46,False)
  # Reprise: answer in the clarinet's upper register before the dominant.
  shadow(32,8,62)
  tune('solo_flute',36,['r:q F5:q A5','G5:h r:q','A5:q G5 F5','E5:h r:q'],52,0,-3)
  tune('solo_clarinet',40,['D5:h C5:q','Bb4:h A4:q','A4:q F4 D4','E4:h r:q','Bb4:q A4 G4','F4:h D4:q','E4:q F4 E4','C#4:h r:q'],57)
  ring(42,43,False)
 elif name.startswith('Level'):
  u=name.endswith('Urgent')
  # Thin the return of each 24-bar pass. Reserve the bell for a real pickup.
  for i in ([8,32] if u else [8,32,56]):
   tune('solo_bassoon',i,F[4:6] if i==32 else F[:2 if u or i==56 else 4],40,-12,-12)
   if i!=32:tune('marimba',i+4,F[:1],43,0,-3)
  for i in ([0,24,40] if u else [0,24,48,64]):shadow(i,3 if u else 2,45)
  if not u:
   p('vibraphone',18,'F5:q r:q A5:q',35,db=2)
   p('vibraphone',42,'r:q G5:e A5 C6:q',33,db=2)
   p('vibraphone',70,'E5:h r:q',31,db=2)
  else:
   for i in (12,28,44):p('marimba',i,'F4:e A4 G4 A4 C5:q',48+i//3,db=-3)
 elif name=='Intro':
  shadow(8,8,68);tune('solo_violin',16,D,73,12,8)
  tune('solo_clarinet',24,F,65,0,3);tune('glockenspiel',24,F[:2],48,12,-5)
  tune('solo_english_horn',32,D[:4],64,12)
  p('harp',39,'A3:e E4 Bb4 C#5 E5:q',70)
 elif name=='Win':
  ring(0,54);ring(8,61);ring(24,68,False)
  tune('solo_clarinet',0,F,75,0,4);tune('solo_trumpet',8,F,85,0,-3)
  tune('violins_a8',8,F,87,12,4)
  tune('solo_flute',16,F,78,12)
  for j,x in enumerate('F4 G4 A4 Bb4 C5 D5 E5 F5'.split()):
   p('female_choir',24+j,x+':3',58+j*5,0,'sustains_ah',-3)
   p('violins_a8',24+j,x+':3',62+j*5,12)
  for n,z in [('female_choir','[A4,C5,F5]'),('violins_a8','[C6,F6]'),('violas_a5','[A3,F4]'),('celli_a5','[F2,C3]'),('male_choir','[F3,C4]')]:
   p(n,32,z+':11',76,gate=1);t[n]['events'][-1]['shape']=[82,88,18]
 elif name=='Lose':
  tune('trombones_a3',0,D,87,0,-3)
  tune('solo_violin',8,D,94,24,18)
  p('solo_clarinet',19,'r:e A5:s G#5 A5:e r:e F5:s E5 F5:e',87,db=8,gate=.46)
 path=('STG_' if not seq else 'MUS_')+name+'.jsonc'
 def run(args):
  s['tracks']=list(t.values());json.dump(s,open(path,'w'),indent=2)
  with open(name+'.log','a') as f:
   if sp.call(['symphonizer.cmd',path]+args.split(),stdout=f,stderr=f):raise Exception(name)
 if name not in sys.argv and len(sys.argv)>1:return
 run('--check --analyze')
 for i,h in enumerate(seq.split()):
  r,x,y,z=H[h].split(',');r='A2' if r=='A1' else r;ch=f'[{x},{y}]';j=i%8
  if name=='Menu':
   # Voice-led afterbeats. The clock skips a beat at the cadences.
   v=[57,60,66,61,62,52][i//8]
   sweet=24<=i<32
   if j!=7:
    p('celli_a5',i,r+':q r:h' if j%2==0 else r+':q r:q '+x+':q',v,art='pizzicato')
    p('violas_a5',i,'r:q '+ch+':q '+(ch+':q' if j%3 else 'r:q'),v-6,art='pizzicato',db=1,gate=.67)
   else:
    p('celli_a5',i,r+':h r:q',v-7,art='pizzicato')
   if j in (3,7) or sweet:
    p('harp',i,f'r:q {x}:e {y} {z}:q',61 if sweet else 47,12,db=4)
   if i in (8,12,16,20,32,36):
    p('female_choir',i,z+':5.5',38,art='sustains_ooh',db=-4)
   if i in (0,16,32,46):
    p('piano',i,r+':2.6',53,db=-8)
   if 16<=i<23 or 32<=i<39:
    p('violins_a8',i,f'r:h {z}:e {y}',48,12,'spiccato',1,gate=.6)
   continue
  if name.startswith('Level'):
   v=39+(i//8)*3 if u else [38,41,36,40,37,35,41,39,36][i//8]
   p('celli_a5',i,r+':q r:q '+(x+':q' if u or i%3!=1 else 'r:q'),v,0,'pizzicato')
   if u or (j!=7 and not 40<=i<48):p('violas_a5',i,'r:q '+y+':q',v-2,0,'pizzicato',3)
   if u:
    p('violins_a8',i,f'r:e {z} {y} {z} r {y}' if i<32 else f'{y}:e {z} {y} {z} {x} {y}',v,12,'spiccato',-7)
   if (u and (j in (0,4) or i>=32)) or (not u and j==0 and i%24==0):p('basses_a4',i,r+':2.7',v,-12,db=-10)
   if j in (5,6,7) and (i//8)%2==0:p('female_choir',i,z+':2.8',35,0,'sustains_ooh',-4)
   if j==3 and i!=35:p('harp',i,f'r:q {x}:e {y} {z}:q',48,24,db=2)
   continue
  if name=='Win' and i>=32:continue
  if name=='Lose':
   if i>=17:continue
   v=80+i%8*4
   p('organ',i,f'[{r},{x},{y}]:3',v,db=-10)
   p('timpani',i,'D2:q r:e A2:e D2:q' if i%2==0 and i<16 else 'A2:q A2:e A2 A2:q' if i<16 else 'D2:h.',v-13 if i<16 else v)
   p('male_choir',i,ch+':2.8',v,db=3)
   p('celli_a5',i,r+':3',v,0,'tremolo')
   if i>=12:p('french_horns_a4',i,z+':2.6',v,db=-13)
   continue
  if name=='Intro' and i<8:
   p('celli_a5',i,f'{r}:q> r:e {r} {x}:q',89+i*2,0,'spiccato')
   p('trombones_a3',i,x+':2.4',58+i*3,db=-8)
   p('timpani',i,'D2:q r:e D2 A2:q',59)
   if i%2:p('tubular_bells',i,'r:h A3:q',65)
   continue
  sweet=24<=i<32 or name=='Win'
  p('celli_a5',i,r+(':2.9' if name=='Win' and i>=16 else ':q'),108 if name=='Win' and i==12 else 88 if name=='Win' and i<16 else 89 if i in (10,12,13) else 66 if sweet else 62,0,'sustains' if name=='Win' and i>=16 else 'pizzicato')
  p('violas_a5',i,f'r:q {ch}:q {ch}:q' if j!=7 else ch+':2',105 if name=='Win' and i==31 else 80 if name=='Win' else 58 if sweet else 46,0,'pizzicato' if sweet or i<8 else 'sustains',2, .68)
  if sweet or j in (3,7):
   p('harp',i,f'{r}:e {x} {y} {z} {y} {x}' if name=='Win' else f'r:q {x}:e {y} {z}:q',78,12,db=6)
  if not sweet and i>=8 and j<7:
   p('female_choir',i,z+':2.85',44,0,'sustains_ooh',-2)
   if i//8 in (2,4):p('organ',i,ch+':2.8',39,12,'light_sustains',-16)
  if name=='Win' and 8<=i<16:p('french_horns_a4',i,z+':2',64,db=-10)
  if name=='Win' and 16<=i<32:p('male_choir',i,x+':2.9',53+i-16,db=-4)
 run('--check --review')
 print(name,flush=True);run('--report --review --no-midi')
for a,b,c,d in [
 ('Menu',72,[dark]*3+[light,dark,bridge],{0:'The contract',24:'Sugar',32:'Fine print'}),
 ('Level_Calm',72,[dark,light,bridge]*3,{0:'Night watch'}),
 ('Level_Urgent',72,[dark,light,bridge]*2,{0:'Five minutes',32:'Smoke'}),
 ('Intro',72,[dark,dark,dark,light,dark],{0:'Iron',8:'Visitor',16:'Bargain',24:'Sleeping',32:'Well?'}),
 ('Win',75,[light]*3+['f c f b f g c f','f f f f'],{0:'Rain',8:'Rescue',24:'Stairs',32:'White'}),
 ('Lose',64,[dark,dark,'d d d d'],{0:'Fire',8:'Mockery',16:'Sentence'}),
 ('StageClear',125,[],{}),('Wrong',105,[],{}),('TimeWarning',76,[],{}),('CallConnected',144,[],{})]:make(a,b,' '.join(c),d)
