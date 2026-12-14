// Render the game's own SVG cinematic pages frame by frame with headless Edge.
// node SourceArt/Jam/Reel/cine.js Intro 30 10.5 19.5 Saved/ReelEdit/cine/Intro
// Frames are named by their index at the given rate (round(t*fps)).
const {spawn}=require('child_process'),{pathToFileURL}=require('url'),fs=require('fs'),path=require('path')
const [page,fps,from,to,out]=[process.argv[2],+process.argv[3],+process.argv[4],+process.argv[5],process.argv[6]]
const port=19476+(process.pid%500)
const edge=spawn('C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',['--headless=new','--no-first-run','--disable-background-networking','--user-data-dir='+process.env.TEMP+'/smcine'+process.pid,'--remote-debugging-port='+port,'--window-size=1920,1080','about:blank'],{stdio:'ignore',windowsHide:true})
const wait=ms=>new Promise(r=>setTimeout(r,ms))
;(async()=>{
 await wait(2500)
 let list=await (await fetch(`http://127.0.0.1:${port}/json`)).json()
 let ws=new WebSocket(list.find(p=>p.type==='page').webSocketDebuggerUrl)
 await new Promise(r=>ws.onopen=r)
 let id=0,queue={}
 ws.onmessage=e=>{let p=JSON.parse(e.data);if(queue[p.id]) queue[p.id](p.result)}
 const call=(method,params={})=>new Promise(r=>{queue[++id]=r;ws.send(JSON.stringify({id,method,params}))})
 await call('Emulation.setDeviceMetricsOverride',{width:1920,height:1080,deviceScaleFactor:1,mobile:false})
 fs.mkdirSync(out,{recursive:true})
 await call('Page.navigate',{url:pathToFileURL(path.resolve('Content/Cinematics',page,'index.html')).href})
 await wait(3000)
 for(let n=Math.round(from*fps);n<Math.round(to*fps);n++){
  const file=path.join(out,n+'.jpg')
  if(fs.existsSync(file)) continue
  let result=await call('Runtime.evaluate',{expression:'frame('+n/fps+')'})
  if(result.exceptionDetails) throw Error(result.exceptionDetails.exception.description)
  let shot=await call('Page.captureScreenshot',{format:'jpeg',quality:96})
  fs.writeFileSync(file,Buffer.from(shot.data,'base64'))
 }
 ws.send(JSON.stringify({id:++id,method:'Browser.close'}))
})().catch(e=>{console.error(e);edge.kill();process.exit(1)})
