#pragma once

#include <Arduino.h>

namespace firmware_update_page
{
static const char HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Firmware update</title><link rel="stylesheet" href="/assets/config.css?v=)HTML" BUILD_TIMESTAMP R"HTML("><link rel="stylesheet" href="/assets/app.css?v=)HTML" BUILD_TIMESTAMP R"HTML(">
</head><body><main class="shell">
<header class="subheader">
<nav class="breadcrumb" aria-label="Breadcrumb"><a href="/"><span aria-hidden="true">&#8592;</span><span>Pop-up Controller</span></a><span aria-hidden="true">&#8250;</span><span aria-current="page">Firmware update</span></nav>
<div class="title-row"><h1>Firmware update</h1></div>
<div id="device" class="subtitle">Reading controller status&hellip;</div>
</header>
<section class="panel">
<div class="section-title"><div><h2>Release bundle</h2><small>Select the release ZIP downloaded from GitHub.</small></div></div>
<label class="file-picker">
<input id="bundle" type="file" accept=".zip,application/zip" aria-label="Select release ZIP" disabled>
<svg width="22" height="26" viewBox="0 0 24 28" fill="none" stroke="currentColor" stroke-width="1.6" aria-hidden="true"><path d="M3 2h12l6 6v18H3z M15 2v7h6 M10 2v13" stroke-linejoin="round"/><path d="M8 5h4M8 8h4M8 11h4M9 15h2l1 5H8z"/></svg>
<span id="filename">No file selected</span><span class="button" id="choose">Choose file</span>
</label>
<p id="message" role="status" hidden></p>
</section>
<section class="panel" id="details" hidden>
<div class="section-title wrap"><div><h2 id="release"></h2><small id="comparison"></small></div>
<span class="badge good">&#10003;&nbsp; Bundle verified</span></div>
<div class="data-list">
<div class="data-row"><span>Target</span><output id="target"></output></div>
<div class="data-row"><span>Image size</span><output id="size"></output></div>
<div class="data-row"><span>SHA-256</span><output id="hash"></output></div>
</div>
<p class="notice"><strong>&#9888;&#xfe0e;&nbsp; Keep the controller powered on throughout the update.</strong></p>
<progress id="progress" aria-label="Upload progress" max="100" value="0" hidden></progress>
<div class="action-row end"><button class="button primary" id="install" disabled>Install firmware</button></div>
</section>
</main><script>
let device,firmware,firmwareMeta;const $=s=>document.querySelector(s);
function notice(text,kind=''){const n=$('#message');if($('#details').hidden) $('.file-picker').after(n);else $('#progress').before(n);n.textContent=text;n.className=kind?'notice '+kind:'subtitle';n.hidden=false}
function check(r){if(!r.ok)return r.text().then(t=>{throw Error(t||r.statusText)});return r}
function u16(v,o){return v.getUint16(o,true)}function u32(v,o){return v.getUint32(o,true)}
async function inflate(data){if(typeof DecompressionStream==='undefined')throw Error('This browser cannot open compressed release ZIPs');const stream=new Blob([data]).stream().pipeThrough(new DecompressionStream('deflate-raw'));return new Uint8Array(await new Response(stream).arrayBuffer())}
async function readZip(buffer){const v=new DataView(buffer),bytes=new Uint8Array(buffer),out=new Map(),dec=new TextDecoder();let p=0;while(p+30<=v.byteLength&&u32(v,p)===0x04034b50){const flags=u16(v,p+6),method=u16(v,p+8),packed=u32(v,p+18),plain=u32(v,p+22),nameLen=u16(v,p+26),extraLen=u16(v,p+28);if(flags&8)throw Error('Unsupported ZIP data-descriptor format');const start=p+30+nameLen+extraLen,name=dec.decode(bytes.slice(p+30,p+30+nameLen));if(start+packed>bytes.length)throw Error('Truncated ZIP entry');let data=bytes.slice(start,start+packed);if(method===8)data=await inflate(data);else if(method!==0)throw Error('Unsupported ZIP compression method');if(data.length!==plain)throw Error('ZIP entry length mismatch: '+name);out.set(name,data);p=start+packed}return out}
function digest(data){const k=[1116352408,1899447441,3049323471,3921009573,961987163,1508970993,2453635748,2870763221,3624381080,310598401,607225278,1426881987,1925078388,2162078206,2614888103,3248222580,3835390401,4022224774,264347078,604807628,770255983,1249150122,1555081692,1996064986,2554220882,2821834349,2952996808,3210313671,3336571891,3584528711,113926993,338241895,666307205,773529912,1294757372,1396182291,1695183700,1986661051,2177026350,2456956037,2730485921,2820302411,3259730800,3345764771,3516065817,3600352804,4094571909,275423344,430227734,506948616,659060556,883997877,958139571,1322822218,1537002063,1747873779,1955562222,2024104815,2227730452,2361852424,2428436474,2756734187,3204031479,3329325298];let h=[1779033703,3144134277,1013904242,2773480762,1359893119,2600822924,528734635,1541459225];const n=data.length,p=new Uint8Array(((n+9+63)>>6)<<6);p.set(data);p[n]=128;const dv=new DataView(p.buffer),bits=n*8;dv.setUint32(p.length-8,Math.floor(bits/4294967296));dv.setUint32(p.length-4,bits>>>0);const w=new Uint32Array(64),r=(x,n)=>(x>>>n)|(x<<(32-n));for(let o=0;o<p.length;o+=64){for(let i=0;i<16;i++)w[i]=dv.getUint32(o+i*4);for(let i=16;i<64;i++){const a=w[i-15],b=w[i-2],s0=r(a,7)^r(a,18)^(a>>>3),s1=r(b,17)^r(b,19)^(b>>>10);w[i]=(w[i-16]+s0+w[i-7]+s1)>>>0}let[a,b,c,d,e,f,g,z]=h;for(let i=0;i<64;i++){const s1=r(e,6)^r(e,11)^r(e,25),ch=(e&f)^(~e&g),t1=(z+s1+ch+k[i]+w[i])>>>0,s0=r(a,2)^r(a,13)^r(a,22),maj=(a&b)^(a&c)^(b&c),t2=(s0+maj)>>>0;z=g;g=f;f=e;e=(d+t1)>>>0;d=c;c=b;b=a;a=(t1+t2)>>>0}h=[(h[0]+a)>>>0,(h[1]+b)>>>0,(h[2]+c)>>>0,(h[3]+d)>>>0,(h[4]+e)>>>0,(h[5]+f)>>>0,(h[6]+g)>>>0,(h[7]+z)>>>0]}return h.map(x=>x.toString(16).padStart(8,'0')).join('')}
$('#bundle').onchange=async e=>{
  const file=e.target.files[0];
  $('#details').hidden=true;
  $('#install').disabled=true;
  $('#progress').hidden=true;
  $('#filename').textContent=file?file.name:'No file selected';
  $('#choose').textContent=file?'Change file':'Choose file';
  $('#message').hidden=true;
  if(!file)return;
  $('#bundle').disabled=true;
  try{
    notice('Opening and verifying release bundle...');
    const entries=await readZip(await file.arrayBuffer()),raw=entries.get('flash_manifest.json');if(!raw)throw Error('flash_manifest.json is missing');const manifest=JSON.parse(new TextDecoder().decode(raw));if(manifest.manifest_format!==2||manifest.project!=='pop-up-controller-v10')throw Error('Unsupported release bundle');const board=manifest.boards.find(b=>b.board_id===device.board_id);if(!board)throw Error(`Bundle has no firmware for ${device.board_id}`);if(!device.chip||board.chip!==device.chip)throw Error('Firmware chip does not match controller');const app=board.application||{path:(board.path||('boards/'+board.board_id))+'/firmware.bin'};firmware=entries.get(app.path);if(!firmware)throw Error(`Bundle is missing ${app.path}`);const sha=digest(firmware);if(app.size!==undefined&&app.size!==firmware.length)throw Error('Firmware length differs from manifest');if(app.sha256&&app.sha256.toLowerCase()!==sha)throw Error('Firmware SHA-256 differs from manifest');firmwareMeta={board:board.board_id,size:firmware.length,sha256:sha};
    const same=manifest.build_version===device.firmware;
    $('#release').textContent='Release '+manifest.build_version;
    $('#comparison').textContent=same?'This version is already installed.':board.display_name;
    $('#target').textContent=board.board_id;
    $('#size').textContent=firmware.length.toLocaleString()+' bytes';
    $('#hash').textContent=sha.slice(0,16)+'...';
    $('#hash').title=sha;
    $('#install').textContent=same?'Reinstall firmware':'Install firmware';
    $('#install').disabled=!device.bench_mode;
    $('#message').hidden=true;
    $('#details').hidden=false;
  }catch(err){firmware=null;notice(err.message,'error')}
  finally{$('#bundle').disabled=false}
};
$('#install').onclick=()=>{if(!confirm('Install this firmware and restart the controller?'))return;const x=new XMLHttpRequest(),form=new FormData();form.append('image',new Blob([firmware]),'firmware.bin');x.open('POST',`/api/update/application?board=${encodeURIComponent(firmwareMeta.board)}&size=${firmwareMeta.size}&sha256=${firmwareMeta.sha256}`);x.upload.onprogress=e=>{if(e.lengthComputable){$('#progress').hidden=false;$('#progress').value=e.loaded/e.total*100}};x.onload=async()=>{if(x.status<200||x.status>=300){notice(x.responseText||'Upload failed','error');$('#progress').hidden=true;$('#bundle').disabled=false;$('#install').disabled=false;return}notice('Firmware verified. Restarting controller...','success');try{await fetch('/api/update/reboot',{method:'POST'}).then(check)}catch(_){}setTimeout(()=>location.href='/',7000)};x.onerror=()=>{notice('Connection lost during upload','error');$('#progress').hidden=true;$('#bundle').disabled=false;$('#install').disabled=false};$('#install').disabled=true;$('#bundle').disabled=true;notice('Uploading firmware...');x.send(form)};
(async()=>{try{device=await fetch('/api/status').then(check).then(r=>r.json());device.board_id=device.board_id;device.bench_mode=true;$('#device').textContent=`${device.board_name} · Installed version ${device.firmware}`;$('#bundle').disabled=false}catch(e){notice(e.message,'error');$('#bundle').disabled=true}})();
</script></body></html>)HTML";
}
