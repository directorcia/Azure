#pragma once

const char CONTROL_PAGE[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>MaxArm control</title>
<style>
body{font:16px system-ui,sans-serif;max-width:760px;margin:2rem auto;padding:0 1rem;color:#172135}
h1{margin-bottom:.3rem}.card{border:1px solid #ccd5e1;border-radius:10px;padding:1rem;margin:1rem 0}
button,input{font:inherit;padding:.6rem;margin:.2rem}button{cursor:pointer}button:disabled{opacity:.5}
.stop{background:#a51b1b;color:white;border:0;border-radius:5px}.warn{color:#8b2e09}
.row{display:flex;align-items:center;gap:.5rem;flex-wrap:wrap}.value{min-width:5rem}
.jog{touch-action:none;user-select:none}
table{width:100%;border-collapse:collapse;font-size:.9rem}th,td{text-align:left;padding:.4rem;border-bottom:1px solid #ccd5e1}.table-scroll{overflow-x:auto}tr[data-state="Moving"]{background:#e6f1ff}tr[data-state="Failed"]{background:#ffe5e5}
</style>
</head>
<body>
<h1>MaxArm control</h1>
<p>Keep the arm secured and its workspace clear.</p>
<p class="warn">Watch the arm continuously. The web stop is not an emergency stop; switch off actuator power if needed.</p>
<div class="row">
<button class="stop" id="stop">Stop current movement</button>
<a href="/connect4" style="padding:.6rem .9rem;border:1px solid #1b5e20;border-radius:5px;background:#1b5e20;color:#fff;text-decoration:none;font-weight:600">Play Connect Four (Human, AI or LLM) &rarr;</a>
<a href="/display" style="padding:.6rem .9rem;border:1px solid #5b21b6;border-radius:5px;background:#5b21b6;color:#fff;text-decoration:none;font-weight:600">Mobile live display &rarr;</a>
<a href="/calibrate" style="padding:.6rem .9rem;border:1px solid #315f91;border-radius:5px;background:#315f91;color:#fff;text-decoration:none;font-weight:600">Board calibration &rarr;</a>
</div>
<div class="card">
<h2>Servo debug</h2>
<p id="debug-live">Waiting for servo feedback...</p>
<p id="debug-pattern">Pattern: stopped.</p>
<p id="debug-failure">No pattern failure recorded since reset.</p>
<p>Readings update about every 2 seconds. A failure snapshot remains until another pattern failure or controller reset; unavailable readings are shown as --.</p>
</div>
<div class="card">
<h2>Arm servos</h2>
<p>Positions and steps are servo units, not millimetres. Each step takes 2 seconds. Small commands may not produce a measurable movement; check alignment physically.</p>
<div class="row"><strong class="value">Servo 1</strong><button class="move" data-id="1" data-step="-20">-20</button><button class="move" data-id="1" data-step="-5">-5</button><button class="move" data-id="1" data-step="-1">-1</button><span id="p1">--</span><button class="move" data-id="1" data-step="1">+1</button><button class="move" data-id="1" data-step="5">+5</button><button class="move" data-id="1" data-step="20">+20</button></div>
<div class="row"><strong class="value">Servo 2</strong><button class="move" data-id="2" data-step="-20">-20</button><button class="move" data-id="2" data-step="-5">-5</button><button class="move" data-id="2" data-step="-1">-1</button><span id="p2">--</span><button class="move" data-id="2" data-step="1">+1</button><button class="move" data-id="2" data-step="5">+5</button><button class="move" data-id="2" data-step="20">+20</button></div>
<div class="row"><strong class="value">Servo 3</strong><button class="move" data-id="3" data-step="-20">-20</button><button class="move" data-id="3" data-step="-5">-5</button><button class="move" data-id="3" data-step="-1">-1</button><span id="p3">--</span><button class="move" data-id="3" data-step="1">+1</button><button class="move" data-id="3" data-step="5">+5</button><button class="move" data-id="3" data-step="20">+20</button></div>
<p>Press and hold to jog at approximately 200 position units/second; release to stop.</p>
<div class="row"><strong class="value">Servo 1</strong><button class="jog" data-id="1" data-direction="-1">Hold -</button><button class="jog" data-id="1" data-direction="1">Hold +</button><span>Command range: 0 to 1000</span></div>
<div class="row"><strong class="value">Servo 2</strong><button class="jog" data-id="2" data-direction="-1">Hold -</button><button class="jog" data-id="2" data-direction="1">Hold +</button><span>Software range: 200 to 700</span></div>
<div class="row"><strong class="value">Servo 3</strong><button class="jog" data-id="3" data-direction="-1">Hold -</button><button class="jog" data-id="3" data-direction="1">Hold +</button><span>Software range: 490 to 1000</span></div>
<button id="refresh">Refresh positions</button>
<p>Hiwonder specifies a 0 to 1000 command range for the bus servos. Its MaxArm example additionally limits servo 2 to at most 700 and servo 3 to at least 470; it specifies no additional servo 1 limit. Servo 2's minimum of 200 and servo 3's minimum of 490 are user-selected software limits, not verified manufacturer limits. None of these limits prevents collisions.</p>
<button id="read-limits">Read stored servo limits</button><span id="stored-limits">Not read</span>
<p>Stored electronic limits may differ from software limits and do not establish safe mechanical clearance. Unavailable means the servo did not return a valid response.</p>
<p class="warn">Home moves each bus servo toward the midpoint in order, even from outside the software range. Check the entire path and keep the power switch within reach. The PWM tool servo and suction are not changed.</p>
<button id="home">Home (500, 450, 745)</button>
</div>
<div class="card">
<h2>Automatic test patterns</h2>
<label>Pattern <select id="pattern">
<option value="small">Small joint sweep (+/- 20 units)</option>
<option value="extremes">Extreme joint grid (27 combinations)</option>
</select></label>
<p>The small sweep moves each joint +/- 20 units and back. The extreme grid visits 27 reachable low/mid/high combinations coupled to the parallel linkage (S2=200: S3 490/610/730; S2=450: S3 490/655/820; S2=700: S3 490/530/570), then reverses through them, repeating until stopped. It moves one joint at a time in short segments.</p>
<p id="pattern-speed">Automatic pattern and Home speed: 50 position units/second. Target tolerance: 12 units.</p>
<details id="grid-details"><summary>Show the 27 servo target combinations</summary><p id="grid-points">Loading...</p></details>
<p class="warn">The extreme pattern can hit the arm, table, or objects. Check every path and keep the physical power switch within reach. Stop before any collision; these are command limits, not safe mechanical limits.</p>
<div class="row"><button id="pattern-start">Start pattern</button><button id="pattern-stop">Stop pattern</button><span id="pattern-state">Stopped</span></div>
<p id="grid-progress">Grid progress: waiting for controller.</p>
<p id="grid-failure" class="warn"></p>
<div class="table-scroll"><table>
<thead><tr><th>Point</th><th>Target S1, S2, S3</th><th>Status</th><th>Attempts / reached</th><th>Last feedback S1, S2, S3</th></tr></thead>
<tbody id="grid-report"></tbody>
</table></div>
<p>Moving means the point is being approached; Reached means all three readings were confirmed. Reports remain after stopping or Home and reset on a new extreme run or controller reset.</p>
<p id="pattern-bounds">No XYZ samples yet.</p>
<p>XYZ bounds are estimates from sampled servo feedback, not measurements. The 27-point grid samples only three positions per joint, not the complete reachable space; some poses may be outside the model or physically unsafe.</p>
</div>
<div class="card">
<h2>Move to XYZ</h2>
<p>Coordinates are millimetres in the MaxArm reference frame. Joint movement is not a straight line. Check the entire path before moving.</p>
<div class="row"><label>X <input id="x" type="number" step="0.1"></label><label>Y <input id="y" type="number" step="0.1"></label><label>Z <input id="z" type="number" step="0.1"></label></div>
<button id="xyz-preview">Preview servo targets</button><span id="xyz-result"></span><br>
<button id="xyz">Move to XYZ</button>
<p>Model reach is at most 291.34 mm radially and Z &le; 255 mm; joint limits and starting pose reduce the usable range. These are not collision-safe limits.</p>
</div>
<div class="card">
<h2>Board movement diagnostics</h2>
<details open>
<summary>Board test diagnostics</summary>
<p id="board-debug-progress">No test diagnostics received yet.</p>
<p id="board-debug-time"></p>
<p id="board-debug-reason" class="warn"></p>
<div class="table-scroll"><table>
<thead><tr><th>Servo</th><th>Point target</th><th>Segment target</th><th>Feedback</th><th>Segment error</th></tr></thead>
<tbody id="board-debug-servos"></tbody>
</table></div>
<p>Servo values are position units, not mm. Error = target minus feedback; allowed arrival error is +/-12. Highlighted errors can be normal while moving. Feedback age is shown above; -- means unavailable. A stopped snapshot remains until the next test or controller reset, even after other movement.</p>
<label>Recent test transitions (latest 100; select and copy to share)<br>
<textarea id="board-debug-log" rows="8" readonly style="width:100%;box-sizing:border-box"></textarea></label>
</details>
<p class="warn">Previews only check the mathematical model and servo limits. Movement is not a straight line or a guaranteed hover: inspect every entire path for collisions and keep the physical power switch within reach. Stop and recalibrate if the board, arm, or tool moves.</p>
</div>
<div class="card">
<h2>PWM tool servo (port 1)</h2>
<p class="warn">No position feedback: enabling PWM can cause an immediate jump to the selected pulse. Check clearance first.</p>
<label>Initial pulse (&micro;s) <input id="pulse" type="number" min="500" max="2500" step="1" value="1500"></label>
<button id="enable">Enable PWM</button>
<div class="row"><button class="pwm" data-step="-50" disabled>-50 &micro;s</button><span id="pwmpos">Not enabled</span><button class="pwm" data-step="50" disabled>+50 &micro;s</button></div>
<div class="row"><button class="jog" data-id="4" data-direction="-1" disabled>Hold -</button><button class="jog" data-id="4" data-direction="1" disabled>Hold +</button><span>Limits: 500 to 2500 &micro;s</span></div>
<p>Displayed pulse is commanded, not measured. PWM range: 500 to 2500 &micro;s.</p>
</div>
<div class="card">
<h2>Suction cup</h2>
<p>Place the cup on an object, then start suction. Release turns off the pump and vents the cup; objects may fall.</p>
<div class="row"><button id="suction-hold">Start suction</button><button id="suction-release">Release object</button><span id="suction-state">Unknown</span></div>
<p class="warn">State is commanded, not measured. Keep objects low and clear of people. Suction continues if Wi-Fi disconnects; reset or power loss can drop the object.</p>
</div>
<div class="card">
<h2>Reach measurement</h2>
<p>Measure the reach manually from your chosen reference. The arm is not automatically driven to a limit.</p>
<label>Measured reach (mm) <input id="reach" type="number" min="0" step="0.1"></label>
<button id="record">Save if larger</button>
<p id="recorded">No measurement saved on this browser.</p>
</div>
<p id="message" role="status">Connecting...</p>
<script>
let busy=false,pwmEnabled=false,positions=[null,null,null],holding=null,patternRun=null;
let boardDebugLastKey='',boardDebugLog=[];
const message=document.getElementById('message');
function controls(){
  const blocked=busy||!!holding||!!patternRun;
  document.querySelectorAll('.move').forEach(b=>b.disabled=blocked);
  document.querySelectorAll('.pwm').forEach(b=>b.disabled=blocked||!pwmEnabled);
  document.querySelectorAll('.jog').forEach(b=>b.disabled=(blocked&&(!holding||holding.button!==b))||(b.dataset.id==='4'&&!pwmEnabled));
  document.getElementById('enable').disabled=blocked||pwmEnabled;
  ['xyz','pattern-start','home','read-limits'].forEach(id=>document.getElementById(id).disabled=blocked);
}
async function request(path,params){
  const options=params?{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-MaxArm-Request':'1'},body:new URLSearchParams(params)}:{cache:'no-store'};
  const response=await fetch(path,options);
  const data=await response.json();
  if(!response.ok)throw new Error(data.error||'Request failed');
  return data;
}
async function refresh(){
  try{
    const data=await request('/api/status');
    busy=data.busy;pwmEnabled=data.pwmEnabled;positions=data.positions;
    renderBoardDebug(data.boardTestDebug);
    positions.forEach((p,i)=>document.getElementById('p'+(i+1)).textContent=p===null?'unavailable':p);
    const readings=p=>p.map((v,i)=>'S'+(i+1)+'='+ (v===null?'--':v)).join(', ');
    document.getElementById('debug-live').textContent='Live: '+readings(positions);
    document.getElementById('debug-pattern').textContent=data.patternExtreme?(data.patternRunning?'Grid running':'Grid stopped')+' at point '+data.patternPoint+'/27, target '+data.patternTarget.join(', ')+'; '+data.patternPointsCompleted+' points and '+data.patternSegmentsCompleted+' segments completed'+(data.patternRunning&&data.patternServo?' | Servo '+data.patternServo+' segment target '+data.patternSegmentTarget:'')+'.':data.patternRunning?(data.patternHome?'Home running':'Small sweep running')+'; '+data.patternSegmentsCompleted+' segments completed'+(data.patternServo?' | Servo '+data.patternServo+' segment target '+data.patternSegmentTarget:'')+'.':'Pattern: stopped.';
    const f=data.patternFailure;
    document.getElementById('debug-failure').textContent=f?'Last failure: '+f.reason+(f.point?' Grid point '+f.point+'/27; '+f.pointsCompleted+' points completed.':'')+' '+f.segmentsCompleted+' segments completed.'+(f.servo?' Servo '+f.servo+'.':'')+(f.target!==null?' Segment/point target '+f.target+'.':'')+' Readings at failure: '+readings(f.positions)+'.':'No pattern failure recorded since reset.';
    const reports=data.gridReports;
    document.getElementById('pattern-speed').textContent='Automatic pattern and Home speed: '+data.patternSpeed+' position units/second. Target tolerance: 12 units.'+(data.patternSegmentDurationMs!==null?' Current segment: '+data.patternSegmentDurationMs+' ms.':'');
    const reached=reports.filter(r=>r.reached>0).length;
    const moving=reports.find(r=>r.state==='Moving');
    document.getElementById('grid-progress').textContent='Grid: '+reached+'/27 distinct points reached.'+(moving?' Moving to point '+moving.point+'/27: '+moving.target.join(', ')+'.':'');
    document.getElementById('grid-failure').textContent=f&&f.point?'Stopped at point '+f.point+'/27: '+f.reason+' Servo '+f.servo+', target '+(f.target===null?'--':f.target)+'; '+readings(f.positions)+'.':'';
    const body=document.getElementById('grid-report');
    body.replaceChildren(...reports.map(r=>{
      const row=document.createElement('tr');row.dataset.state=r.state;
      [r.point+'/27',r.target.join(', '),r.state,r.attempts+' / '+r.reached,r.positions.map(v=>v===null?'--':v).join(', ')].forEach(value=>{
        const cell=document.createElement('td');cell.textContent=value;row.appendChild(cell);
      });
      return row;
    }));
    document.getElementById('pwmpos').textContent=pwmEnabled?data.pwm+' µs (commanded)':'Not enabled';
    document.getElementById('suction-state').textContent='Commanded: '+data.suction;
    document.getElementById('suction-hold').disabled=data.suction==='releasing';
    document.getElementById('pattern-state').textContent=data.patternRunning?(data.patternHome?'Homing servo '+(Math.floor(data.patternLeg/3)+1):data.patternExtreme?'Grid point '+data.patternPoint+'/27: '+data.patternTarget.join(', ')+'; '+data.patternPointsCompleted+' reached'+(data.patternServo?', moving servo '+data.patternServo:''):'Running: servo '+(Math.floor(data.patternLeg/3)+1)+', '+['low','high','return'][data.patternLeg%3]):'Stopped';
    document.getElementById('pattern-bounds').textContent=data.bounds?'Estimated sampled bounds (mm): '+data.bounds.map((v,i)=>['X','Y','Z'][i]+': '+v[0]+' to '+v[1]).join('; ')+'; '+data.samples+' valid, '+data.invalidSamples+' outside model.':'No valid XYZ samples; '+data.invalidSamples+' outside model.';
    if(data.error)message.textContent=data.error;
    else if(busy)message.textContent='Moving...';
    else message.textContent='Ready. Readings do not guarantee a clear path.';
    controls();
  }catch(e){message.textContent='Connection error: '+e.message;document.getElementById('debug-live').textContent='Live readings unavailable: connection error.';busy=true;controls();}
}
async function action(path,params){
  try{await request(path,params);await refresh();}
  catch(e){message.textContent=e.message;await new Promise(r=>setTimeout(r,1500));await refresh();}
}
document.querySelectorAll('.move').forEach(b=>b.onclick=()=>action('/api/move',{id:b.dataset.id,step:b.dataset.step}));
document.querySelectorAll('.pwm').forEach(b=>b.onclick=()=>action('/api/pwm-step',{step:b.dataset.step}));
async function runPattern(kind){
  if(patternRun||busy||holding)return;
  const token=Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16).padStart(8,'0')).join('');
  const run={token,active:true};patternRun=run;controls();
  try{
    await request('/api/pattern',{action:'start',token,kind});
    while(run.active){
      await new Promise(r=>setTimeout(r,350));
      if(run.active&&!document.hidden){const state=await request('/api/pattern',{action:'renew',token});if(state.running===false)run.active=false;}
      else run.active=false;
    }
  }catch(e){message.textContent=e.message;}
  finally{
    try{await request('/api/pattern',{action:'stop',token});}
    catch(e){message.textContent='Stop request failed; pattern lease will expire. '+e.message;}
    if(patternRun===run)patternRun=null;
    await refresh();
  }
}
document.getElementById('pattern-start').onclick=()=>runPattern(document.getElementById('pattern').value);
document.getElementById('home').onclick=()=>runPattern('home');
document.getElementById('grid-details').ontoggle=async e=>{
  if(!e.target.open)return;
  try{
    const data=await request('/api/extreme-points');
    document.getElementById('grid-points').textContent=data.points.map((p,i)=>(i+1)+': '+p.join(', ')).join(' | ');
  }catch(e){document.getElementById('grid-points').textContent='Could not load targets: '+e.message;}
};
document.getElementById('read-limits').onclick=async()=>{
  try{
    const data=await request('/api/limits');
    document.getElementById('stored-limits').textContent=data.limits.map((limits,i)=>'Servo '+(i+1)+': '+(limits?limits.join(' to '):'unavailable')).join('; ');
  }catch(e){message.textContent=e.message;}
};
document.getElementById('pattern-stop').onclick=()=>{if(patternRun)patternRun.active=false;action('/api/stop',{stop:'1'});};
async function hold(button,event){
  if(holding || busy || (button.dataset.id==='4'&&!pwmEnabled))return;
  event.preventDefault();
  const token=Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16).padStart(8,'0')).join('');
  const h={button,token,down:true};holding=h;button.setPointerCapture(event.pointerId);controls();
  try{
    await request('/api/jog',{action:'start',token,id:button.dataset.id,direction:button.dataset.direction});
    while(h.down){
      await new Promise(r=>setTimeout(r,150));
      if(h.down)await request('/api/jog',{action:'renew',token});
    }
  }catch(e){message.textContent=e.message;}
  finally{
    try{await request('/api/jog',{action:'stop',token});}
    catch(e){message.textContent='Stop request failed; hold lease will expire. '+e.message;}
    if(holding===h)holding=null;
    await refresh();
  }
}
document.querySelectorAll('.jog').forEach(b=>{
  b.onpointerdown=e=>hold(b,e);
  b.onpointerup=b.onpointercancel=b.onlostpointercapture=()=>{if(holding&&holding.button===b)holding.down=false;};
  b.oncontextmenu=e=>e.preventDefault();
});
window.addEventListener('blur',()=>{if(holding)holding.down=false;});
document.addEventListener('visibilitychange',()=>{if(document.hidden){if(holding)holding.down=false;if(patternRun)patternRun.active=false;}});
function xyzValues(){
  const values=['x','y','z'].map(id=>document.getElementById(id).value);
  if(values.some(v=>!v||!Number.isFinite(Number(v)))){message.textContent='Enter X, Y and Z in millimetres.';return null;}
  return {x:values[0],y:values[1],z:values[2]};
}
document.getElementById('xyz-preview').onclick=async()=>{
  const values=xyzValues();if(!values)return;
  try{const data=await request('/api/xyz-preview',values);document.getElementById('xyz-result').textContent='Servo targets: '+data.targets.join(', ')+'; estimated XYZ: '+data.estimate.join(', ')+' mm';}
  catch(e){document.getElementById('xyz-result').textContent='';message.textContent=e.message;}
};
document.getElementById('xyz').onclick=()=>{
  const values=xyzValues();if(!values)return;
  action('/api/xyz',values);
};
document.getElementById('enable').onclick=()=>{
  action('/api/pwm-enable',{pulse:document.getElementById('pulse').value});
};
document.getElementById('stop').onclick=()=>{if(holding)holding.down=false;if(patternRun)patternRun.active=false;action('/api/stop',{stop:'1'});};
document.getElementById('suction-hold').onclick=()=>action('/api/suction',{action:'hold'});
document.getElementById('suction-release').onclick=()=>action('/api/suction',{action:'release'});
document.getElementById('refresh').onclick=refresh;
function renderBoardDebug(debug){
  if(!debug){
    document.getElementById('board-debug-progress').textContent='Board diagnostics unavailable; check controller firmware.';
    return;
  }
  const value=v=>v===null?'--':String(v);
  const xyz=debug.xyz.map(value).join(', ');
  const progress=debug.total?'Run '+debug.run+' | '+debug.state+' | point '+debug.point+' ('+debug.point+'/'+debug.total+'), '+debug.completed+' confirmed | '+debug.segments+' segments confirmed | Target XYZ: '+xyz+' mm.':debug.state+'.';
  document.getElementById('board-debug-progress').textContent=progress;
  document.getElementById('board-debug-time').textContent='Segment elapsed '+debug.elapsedMs+' ms / commanded '+debug.durationMs+' ms; settling allowance '+debug.settleMs+' ms. Heartbeat age at report/stop '+debug.heartbeatAgeMs+' ms (timeout 1500 ms). Feedback age '+(debug.feedbackAgeMs===null?'unavailable':debug.feedbackAgeMs+' ms')+'.';
  document.getElementById('board-debug-reason').textContent=debug.reason?'Retained stop reason: '+debug.reason:'';
  const errors=debug.segment.map((target,i)=>target===null||debug.feedback[i]===null?null:target-debug.feedback[i]);
  document.getElementById('board-debug-servos').replaceChildren(...debug.target.map((target,i)=>{
    const row=document.createElement('tr');
    if(errors[i]!==null&&Math.abs(errors[i])>12)row.dataset.state='Failed';
    ['S'+(i+1),target,debug.segment[i],debug.feedback[i],errors[i]].forEach(v=>{
      const cell=document.createElement('td');cell.textContent=value(v);row.appendChild(cell);
    });
    return row;
  }));
  const key=[debug.run,debug.state,debug.point,debug.segments,debug.reason].join('|');
  if(debug.total&&key!==boardDebugLastKey){
    boardDebugLastKey=key;
    boardDebugLog.push(new Date().toLocaleTimeString()+' | '+progress+' Segment: '+debug.segment.map(value).join(', ')+'; feedback: '+debug.feedback.map(value).join(', ')+'; errors: '+errors.map(value).join(', ')+'; elapsed '+debug.elapsedMs+'/'+debug.durationMs+' ms; feedback age '+value(debug.feedbackAgeMs)+' ms.'+(debug.reason?' '+debug.reason:''));
    boardDebugLog=boardDebugLog.slice(-100);
    document.getElementById('board-debug-log').value=boardDebugLog.join('\n');
  }
}
function showRecord(){
  try{const r=JSON.parse(localStorage.getItem('maxarm-reach')||'null');if(r)document.getElementById('recorded').textContent='Largest recorded: '+r.mm+' mm; servo positions: '+r.positions.join(', ');}
  catch(e){message.textContent='Cannot read saved measurement: '+e.message;}
}
document.getElementById('record').onclick=()=>{
  const input=document.getElementById('reach');const mm=Number(input.value);
  if(busy||!input.value||!Number.isFinite(mm)||mm<=0||positions.some(p=>p===null)){message.textContent='Wait for movement to stop, enter a positive measurement, and refresh all servo positions first.';return;}
  try{const previous=JSON.parse(localStorage.getItem('maxarm-reach')||'null');if(!previous||mm>previous.mm)localStorage.setItem('maxarm-reach',JSON.stringify({mm,positions}));showRecord();}
  catch(e){message.textContent='Cannot save measurement: '+e.message;}
};
showRecord();refresh();setInterval(refresh,2000);
</script>
</body>
</html>
)HTML";
