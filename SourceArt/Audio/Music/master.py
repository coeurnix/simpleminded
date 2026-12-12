import numpy as np, subprocess as sp, json,re,wave
from pathlib import Path
doc="""# Simpleminded | Music

Stereo PCM, 48 kHz, 24 bit. All cues use 3/4. Durations include releases. Levels are integrated LUFS and sample peak dBFS.

The first four notes of the vibraphone on pickup come back in the menu and the rescue. Listen for the clarinet in the spaces between calls. The demon leans from A to B-flat, slips back through G-sharp and drops to E. Fud skips F-A-G-A up to C. The call chime borrows his opening and the wrong answer sends it sliding downhill.

Loop each marked WAV from frame zero to the exclusive end below without extra fades or silence. Each dominant leads back into D minor. Both level tracks share a 24-bar (60-second) harmonic cycle. Start them together or seek the incoming cue to elapsed music time modulo its duration. Try a linear crossfade over one bar (2.5 seconds) to limit buildup from shared parts.

| Score | Master | Seconds | Loop end | Key | BPM | LUFS | Peak | Use |
|---|---|---:|---|---|---:|---:|---:|---|
"""
def level(f):
 log=sp.run(['ffmpeg','-hide_banner','-i',f,'-af','ebur128=peak=sample','-f','null','-'],stderr=sp.PIPE).stderr.decode(errors='ignore').split('Summary:')[-1]
 return [float(re.search(k+r':\s+(-?[\d.]+)',log)[1]) for k in ['I','Peak']]
for i,(name,use) in enumerate(zip('Menu Level_Calm Level_Urgent Intro Win Lose StageClear Wrong TimeWarning CallConnected'.split(),['Contract waltz, Fud at 1:00','Night watch under speech','Final five minutes, double subdivision','Iron line, visitor, bargain, sleeping Fud, question','Sprinklers, rescue, stairs and whiteout','Fire, sentence and a last laugh','Fud fanfare for a completed stage','Deflated bassoon for a mistake','Low bell and minor-major seventh for countdown','Hopeful call pickup'])):
 b=('MUS_' if i<6 else 'STG_')+name
 f=b+'.wav';s=json.load(open(b+'.jsonc'))
 import sys
 if sys.argv[1:] and name not in sys.argv:
  doc+=next(line for line in Path('MUSIC.md').read_text().splitlines() if line.startswith('| ['+b+'.'))+'\n'
  continue
 n=[120,180,120]+[0]*7
 n=n[i]*48000
 target=[-24,-32,-30,-20,-20,-20,-21,-22,-22,-25][i]
 with wave.open(f) as w:
  assert w.getparams()[:3]==(2,3,48000)
  count=w.getnframes()
 if n and count>n:
  x=np.frombuffer(sp.check_output(['ffmpeg','-v','error','-i',f,'-f','f32le','-']),np.float32).reshape(-1,2).copy()
  x[:480]*=np.linspace(0,1,480)[:,None]
  x[-24000:]*=np.linspace(1,0,24000)[:,None]
  x[:len(x)-n]+=x[n:]
  x=x[:n]
  assert max(abs(x[0]-x[-1]))<.01
  with wave.open(f,'wb') as w:
   w.setparams((2,3,48000,0,'NONE','NONE'))
   w.writeframes(np.rint(x*8388608).astype('<i4').view('u1').reshape(-1,4)[:,:3].tobytes())
  del x
 l,p=level(f)
 gain=min(target-l,-2-p)
 fade='' if n else ',afade=t=out:st='+str(count/48000-(5 if i==4 else .25))+':d='+('5' if i==4 else '0.25')
 tmp=b+'.master.wav'
 sp.check_call(['ffmpeg','-v','error','-y','-i',f,'-af',f'volume={gain}dB'+fade,'-c:a','pcm_s24le',tmp])
 l,p=level(tmp)
 with wave.open(tmp) as w:
  assert w.getnframes()==(n or count) and p<=-1.8
  if n:
   a=w.readframes(1);w.setpos(n-1);z=w.readframes(1)
   print('seam',max(abs(int.from_bytes(q[j:j+3],'little',signed=True)-int.from_bytes(z[j:j+3],'little',signed=True)) for q in [a] for j in [0,3])/8388608)
 Path(tmp).replace(f)
 row=f"| [{b}.jsonc]({b}.jsonc) | [{f}]({f}) | {(n or count)/48000:.3f} | {n or 'Once'} | {s['key']} | {s['tempo']} | {l} | {p} | {use} |"
 print(row);doc+=row+'\n'
Path('MUSIC.md').write_text(doc+"""
## Rebuilding

Run python compose.py followed by python master.py in this directory. The composer writes JSONC scores and runs Symphonizer. Each short-name .log contains sketch analysis, checks and render reports in order. The final report describes the last raw mix. Mastering uses NumPy and FFmpeg for level matching, folds reverb tails across loop boundaries and fades the victory release. A direct CLI render includes extra tail and different gain.
""")
