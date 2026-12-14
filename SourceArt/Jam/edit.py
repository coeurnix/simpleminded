"""Rebuild the 1080p jam cut from the December 13 viewport capture.
Run from the project root after intro.js. Requires ffmpeg, numpy, scipy.
"""
from pathlib import Path
import bisect, subprocess as sp, sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import correlate

screens = Path("Saved/Reels/20261213_154622")
run = Path("Saved/Reels/20261213_155246")
output = Path("Itch/Simpleminded-Gameplay.mp4")
work = Path("Saved/JamEdit")
work.mkdir(exist_ok=True)
frames = sorted(int(p.stem) for p in run.glob("*.jpg") if p.stem.isdigit())
fps, sr = 30, 48000
ff = ["ffmpeg","-hide_banner","-loglevel","error","-y"]
def load(path, filters="anull"):
    data = sp.check_output(ff+["-i",str(path),"-af",filters,"-ar",str(sr),"-ac","2","-f","f32le","-"])
    return np.frombuffer(data,np.float32).reshape((-1,2))
def db(value):
    return 10**(value/20)
def peak(x):
    return np.max(np.abs(x))
def edge(x, fadein=.035, fadeout=.06):
    a,b = int(fadein*sr),int(fadeout*sr)
    if a: x[:a] *= np.linspace(0,1,a)[:,None]
    if b: x[-b:] *= np.linspace(1,0,b)[:,None]
    return x
def stamp(t):
    c = round(t*100)
    return f"0:{c//6000:02}:{c//100%60:02}.{c%100:02}"
subs = ["""[Script Info]
ScriptType: v4.00+
PlayResX: 1920
PlayResY: 1080
ScaledBorderAndShadow: yes
[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Main,Barlow,48,&H00E9F6FF,&H00FFFFFF,&H600D0909,&H60000000,-1,0,0,0,100,100,0,0,1,0,0,5,0,0,0,1
[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text"""]
def label(t,end,x,y,msg,attrs="",layer=1):
    subs.append(f"Dialogue: {layer},{stamp(t)},{stamp(end)},Main,,0,0,0,,{{\\pos({x},{y}){attrs}}}{msg}")
def box(t,end,x,y,w,h,color,alpha='00'):
    label(t,end,x,y,f"m 0 0 l {w} 0 {w} {h} 0 {h}",rf"\an7\p1\c&H{color}&\alpha&H{alpha}&",0)
def path_at(t):
    i=bisect.bisect_left(frames,t*1000)
    k=min(frames[max(i-1,0):i+1],key=lambda f:abs(f-t*1000))
    return run/f"{k:08}.jpg"
def effect(name):
    return load("SourceArt/Audio/SFX/SFX_"+name+".wav")
def mix(t,sound,level=0):
    i=round(sr*t)
    sound=sound*db(level)
    track[i:i+len(sound)] += sound
def caller(t,name):
    v=load("SourceArt/Jam/Voice/"+name+".wav", "atempo=1.26" if name=="code" else "anull")
    v=v[max(0,np.argmax(abs(v[:,0])>.008)-2200):]
    v=v*db(-8)/peak(v)
    mix(t,v)
    mix(t-.11,effect("MicOn"),-15)
    # A real level meter from the caller stem, above the game's own dialogue.
    until=t+len(v)/sr
    box(t-.12,until+.12,820,128,280,58,'130E0C','18')
    box(t-.12,until+.12,820,128,5,58,'FCE491')
    label(t-.12,until+.12,899,157,"CALLER",r"\fnVT323\fs44\c&HFCE491&")
    for j in range(int(len(v)/1600)):
        lt=t+j/30
        bars=np.max(abs(v[1600*j:1600*(j+1),0].reshape(16,100)),axis=1)
        for k,amp in enumerate(bars):
            h=2+int(20*np.sqrt(amp))
            box(lt,lt+1/30,972+7*k,157-h,4,h*2,"FCE491")
def sync():
    # Use the real hint audio as sync marks even if UE stalls during loading.
    for name,t in [("1",4.38),("2",44.45),("3",95),("Patrol",148),("Dark",205),("4",240)]:
        ref=load("SourceArt/Audio/VO/VO_Hint_"+name+".wav")[::8,0]
        start=max(0,t-24)
        source=game[round(start*sr):round((t+24)*sr):8,0]
        c=correlate(source,ref,mode='valid',method='fft')
        print(name,round(start+np.argmax(c)*8/sr,3),round(max(c)/sum(ref*ref),3))
    print("audio",len(game)/sr,"video",frames[-1]/1000)
if __name__=="__main__":
    if "--screens" in sys.argv:
        from shutil import copyfile
        run=screens
        frames=sorted(int(p.stem) for p in run.glob("*.jpg"))
        for name,t in [("01-Pick-up",22.27),("02-The-pink-door",40.17),("03-The-kitchen",89.8),
                       ("04-The-levers",117.13),("05-Blackout",213.25),("06-Trust",244.7),("07-Lights-on",261.17)]:
            copyfile(path_at(t),Path("Itch/Screenshots")/(name+".jpg"))
        copyfile("Saved/JamIntro/1062.jpg","Itch/Screenshots/08-The-owner.jpg")
        sys.exit()
    game=load(run/"Game.wav") if not ({"--proof","--picture"} & set(sys.argv)) else np.zeros((sr*360,2),np.float32)
    if "--sync" in sys.argv:
        sync()
        sys.exit()
    intro=load("SourceArt/Audio/Cinematics/Intro_Mix.wav")
    track=np.zeros((sr*180,2),np.float32)
    pics=[]
    def cut(start,end,source='game',volume=0):
        # Edit decisions use the first capture as the assembly clock.
        # Match the corresponding actions from the take with background audio.
        shift = shot_offset(start) if source=='game' else 0
        base=len(pics)/fps
        start += shift
        end += shift
        count=round((end-start)*fps)
        print(f"{base:6.2f}",source,start,end)
        for i in range(count):
            t=start+i/fps
            pics.append(path_at(t) if source=='game' else Path("Saved/JamIntro")/f"{round(t*fps)}.jpg")
        offset=0 if source=='intro' else lag(start)
        a=round((start+offset)*sr)
        data=(intro if source=='intro' else game)[a:a+count*1600].copy()
        mix(base,edge(data),volume)
        return base-start+shift
    def shot_offset(t):
        if t < 60: return -3.56
        if t < 75: return -4.15
        return -4.58
    def lag(t):
        return -1.72 if t < 220 else -1.65
    # The deal. Keep the original soundtrack attached to its cinematic frames.
    cut(10.9,17.1,'intro')
    cut(32.0,38.7,'intro')
    for t,e,words in [(0.35,2.75,"Four hundred and twelve years in Hell."),
                      (2.85,5.9,"Want out? Save Fud, and you're free."),
                      (6.23,10.5,"In thirty minutes, the owner will burn the factory for insurance money."),
                      (10.65,12.5,"Fud has no idea.")]:
        label(t,e,960,925,words,r"\fad(80,80)\bord10\3a&H40&\fs51")
    cut(39.99,43.29,'intro')
    label(13.12,16.1,960,925,"Watch the cameras. Call each room.",r"\fad(70,70)\bord10\3a&H40&\fs51")
    # First call, recall and instruction.
    a=cut(12.72,34.55)
    caller(a+22.01,'work')
    caller(a+26.88,'recall')
    caller(a+30.97,'pink')
    cut(37.6,44.0)
    # See it, read it aloud, let him key it in and listen for a result.
    a=cut(44.26,62.22)
    caller(a+54.08,'code')
    cut(66.05,71.4)
    a=cut(76.5,85.8)
    caller(a+80.92,'kitchen')
    cut(90.2,95.4)
    a=cut(100.75,107.25)
    caller(a+100.98,'lever')
    cut(114.53,120.7)
    a=cut(132.95,151.8)
    caller(a+141.88,'hide')
    cut(182.95,185.55)
    a=cut(199.6,219.6)
    caller(a+213.78,'shutter')
    cut(226.9,228.35)
    a=cut(237.14,250.3)
    caller(a+236.96,'power')
    caller(a+244.35,'trust')
    cut(250.3,258.0)
    # Bridge the editorial jumps using the same effects as the game.
    mix(16.12,effect('PhoneRing'),-7)
    for t in [38.0,50.1,62.7,88.8,108.0,136.38]:
        mix(t,effect("CamSwitch"),-12)
    mix(155.71,effect("Latch"),-3)
    end=len(pics)/fps
    card=work/"end.jpg"
    sp.run(ff+["-i","Itch/Simpleminded-Cover.png","-vf","format=yuvj420p,scale=1190:-2,pad=1920:1080:55:(oh-ih)/2:color=0x0e1010","-q:v","1","-frames:v","1",card],check=True)
    pics.extend([card]*165)
    label(end+.05,end+5.45,1582,270,"30 MINUTES",r"\fnVT323\fs96\c&H5283FF&\fad(100,350)")
    label(end+.37,end+5.45,1582,430,"GET FUD OUT.",r"\fnCreepster\fs108\fad(120,350)")
    label(end+.72,end+5.45,1582,552,"GET OUT OF HELL.",r"\fnCreepster\fs91\fad(120,350)")
    label(end+1,end+5.45,1582,721,"Made with Tryll Engine",r"\fs51\c&H8BDBFF&\fad(200,350)")
    label(end+1,end+5.45,1582,787,"A GAME BY COEURNIX",r"\fnVT323\fs44\fsp2\fad(200,350)")
    sting=load("SourceArt/Audio/Music/STG_TimeWarning.wav")
    mix(end,edge(sting.copy(),.01,.45),-1)
    mix(end+4.38,effect('PhoneHangup'),-5)
    secs=len(pics)/fps
    print("Total",secs)
    wavfile.write(work/"mix.wav",sr,track[:len(pics)*1600])
    (work/"text.ass").write_text("\n".join(subs)+"\n",encoding="utf-8-sig")
    timeline=work/"cuts.ffconcat"
    timeline.write_text("ffconcat version 1.0\n"+"".join("file '"+p.resolve().as_posix()+"'\noption framerate 30\n" for p in pics))
    if "--audio" in sys.argv: sys.exit()
    if "--proof" in sys.argv:
        for n,t in enumerate([2,8,25,secs-3]):
            sp.run(ff+["-i",pics[round(t*fps)],"-vf",f"setpts=PTS+{t}/TB,ass=Saved/JamEdit/text.ass:fontsdir=Content/Fonts,scale=640:360","-frames:v","1",work/f"test{n}.png"],check=True)
        sys.exit()
    # Punch in on the whiteboard, keypad, lever and hiding place.
    # Preserve full framing whenever the native subtitles are active.
    punches=[(52.7,54.98,2.15,.5,.54),(65.32,69.4,1.48,.45,.47),
             (91.42,95.48,1.53,.45,.50),(110.6,115.53,1.55,.65,.57),
             (155.12,159.32,1.42,.46,.43)]
    def curve(index,default):
        terms = default
        for a,b,z,x,y in punches:
            a-=2.55
            b-=2.55
            terms=f"if(between(on,{round(a*fps)},{round(b*fps)}),{[z,x,y][index]},{terms})"
        return terms
    zoom = f"zoompan=z='{curve(0,1)}':x='iw*{curve(1,.5)}-iw/zoom/2':y='ih*{curve(2,.5)}-ih/zoom/2':d=1:s=1920x1080:fps=30,"
    picture=work/"master.mp4"
    if "--mux" not in sys.argv:
        if not all(p.exists() for p in pics): raise RuntimeError("Missing frame")
        sp.run(ff+["-f","concat","-safe","0","-i",timeline,"-vf",
        "format=yuv420p,"+zoom+"ass=Saved/JamEdit/text.ass:fontsdir=Content/Fonts,fade=in:d=0.18,fade=out:st="+str(secs-.45)+":d=0.45",
        "-c:v","h264_nvenc","-preset","p6","-rc","vbr","-cq","17","-b:v","12M","-maxrate","19M","-bufsize","24M","-profile:v","high","-g","60",picture],check=True)
    if "--picture" in sys.argv: sys.exit()
    sp.run(ff+["-i",picture,"-i",work/"mix.wav","-c:v","copy",
        "-af","loudnorm=I=-16:TP=-1.5:LRA=10","-c:a","aac","-b:a","256k","-ar","48000",
        "-movflags","+faststart",output],check=True)
