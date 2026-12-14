const {spawn}=require('child_process'),{pathToFileURL}=require('url')
const edge=spawn('C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',['--headless=new','--no-first-run','--disable-background-networking','--user-data-dir='+process.env.TEMP+'/smbench'+process.pid,'--remote-debugging-port=19476','--window-size=1920,1080','about:blank'],{stdio:'ignore',windowsHide:true})
const wait=ms=>new Promise(r=>setTimeout(r,ms))
;(async()=>{
await wait(2500)
let list=await (await fetch('http://127.0.0.1:19476/json')).json()
let ws=new WebSocket(list.find(p=>p.type==='page').webSocketDebuggerUrl)
await new Promise(r=>ws.onopen=r)
let id=0,queue={}
ws.onmessage=e=>{let p=JSON.parse(e.data);if(queue[p.id]) queue[p.id](p.result)}
function call(method,params={}){return new Promise(r=>{queue[++id]=r;ws.send(JSON.stringify({id,method,params}))})}
await call('Emulation.setDeviceMetricsOverride',{width:1920,height:1080,deviceScaleFactor:1,mobile:false})
const fs=require('fs')
fs.mkdirSync('Saved/JamIntro',{recursive:true})
await call('Page.navigate',{url:pathToFileURL('Content/Cinematics/Intro/index.html').href})
await wait(2500)
for(let n=Number(process.argv[2] || 315);n<1310;n++){
 if(n>=585&&n<900) continue
 let result=await call('Runtime.evaluate',{expression:'frame('+n+'/30)'})
 if(result.exceptionDetails) throw Error(result.exceptionDetails.exception.description)
 let shot=await call('Page.captureScreenshot',{format:'jpeg',quality:97})
 fs.writeFileSync('Saved/JamIntro/'+n+'.jpg',Buffer.from(shot.data,'base64'))
}
ws.send(JSON.stringify({id:++id,method:'Browser.close'}))
})().catch(e=>{console.error(e);edge.kill()})

