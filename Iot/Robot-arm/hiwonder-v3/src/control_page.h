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
<a href="/checkers" style="padding:.6rem .9rem;border:1px solid #1b5e20;border-radius:5px;background:#1b5e20;color:#fff;text-decoration:none;font-weight:600">Play Checkers (Gemini) &rarr;</a>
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
<p>Positions are read from the servos. A command moves 20 units over 2 seconds.</p>
<div class="row"><strong class="value">Servo 1</strong><button class="move" data-id="1" data-step="-20">-20</button><span id="p1">--</span><button class="move" data-id="1" data-step="20">+20</button></div>
<div class="row"><strong class="value">Servo 2</strong><button class="move" data-id="2" data-step="-20">-20</button><span id="p2">--</span><button class="move" data-id="2" data-step="20">+20</button></div>
<div class="row"><strong class="value">Servo 3</strong><button class="move" data-id="3" data-step="-20">-20</button><span id="p3">--</span><button class="move" data-id="3" data-step="20">+20</button></div>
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
<h2>Checkers board calibration (8 &times; 8)</h2>
<p>Fix the 180 &times; 180 mm board and arm in place. Label the near row 1 and the far row 8, with columns A to H in the same direction on both rows. Using the servo controls, position the tool above the <strong>centre</strong> of each named corner square at the same safe hover height, then record it. Do not touch the board.</p>
<p>Estimates are based on servo feedback and the arm model, not the actual tool tip. Keep the tool configuration unchanged and check the hover height and alignment physically.</p>
<p>Recording allows up to 12 units of feedback error outside a software limit and estimates those readings at the nearest permitted position. Movement command limits remain unchanged.</p>
<div class="row">
<button class="board-corner" data-corner="A1">Record A1</button>
<button class="board-corner" data-corner="H1">Record H1</button>
<button class="board-corner" data-corner="A8">Record A8</button>
<button class="board-corner" data-corner="H8">Record H8</button>
</div>
<p id="board-corners">No corners recorded.</p>
<p>Or enter each corner as X, Y, Z in millimetres in the same MaxArm frame as the displayed coordinates. Save checks reachability without moving. Editing alone does not change a saved corner.</p>
<div id="board-manual"></div>
<div class="row">
<button id="board-store">Save corners in this browser</button>
<button id="board-load">Load saved corners</button>
<button id="board-forget">Delete saved corners</button>
<button id="board-export">Export corners file</button>
<label>Import corners file <input id="board-import" type="file" accept=".json,application/json"></label>
</div>
<p id="board-storage" role="status">Saved corners stay in this browser for this controller address, not on the arm. Apply each manual entry with its Save button first. Loading does not move the arm; verify the board, arm and tool have not moved.</p>
<p>Double-check any recorded corner before checking all 64 centres. Each button moves to that corner's recorded hover position; inspect the entire path first.</p>
<div class="row">
<button class="board-corner-move" data-corner="A1" disabled>Move to A1</button>
<button class="board-corner-move" data-corner="H1" disabled>Move to H1</button>
<button class="board-corner-move" data-corner="A8" disabled>Move to A8</button>
<button class="board-corner-move" data-corner="H8" disabled>Move to H8</button>
</div>
<div class="row">
<label>Hover Z offset (mm) <input id="board-z-offset" type="number" min="0" max="80" step="1" value="0" style="width:5rem"></label>
<span>Added to Z for square checks, stepping, and path tests without changing saved corners. Use +25 to +30 mm if near-row squares stall servo 3 near ~925.</span>
</div>
<button id="board-check">Check all 64 square centres</button>
<button id="board-next" disabled>Move to next square</button>
<button id="board-reset">Clear calibration</button>
<h3>Optional board path tests</h3>
<label>Test path <select id="board-test-path">
<option value="near">Near edge: A1 to H1</option>
<option value="far">Far edge: A8 to H8</option>
<option value="left">A edge: A1 to A8</option>
<option value="right">H edge: H1 to H8</option>
<option value="diagonal">Diagonal: A1 to H8</option>
<option value="other-diagonal">Diagonal: H1 to A8</option>
<option value="perimeter">Outside square: full perimeter loop</option>
<option value="inward">Closed square rings: outside to exact centre</option>
<option value="outward">Closed square rings: exact centre to outside</option>
</select></label>
<button id="board-test-start" disabled>Start selected test</button>
<button id="board-test-stop">Stop board test</button>
<p>After all four corners are defined, the selected test runs once automatically. Edges and diagonals have eight targets; the outside loop has 29. Inward rings close each square, step one square inward, then finish at the exact centre between D4/E4/D5/E5 (69 targets). Outward follows the reverse route. All targets are checked before starting. Tests use short joint-space segments at 50 position units/second and do not change square progress. These are targets, not guaranteed straight tool paths. Watch the entire path, including the move to the starting point.</p>
<h3>Pick and place piece</h3>
<div class="row">
<label>From square <select id="board-pick-from"></select></label>
<label>To square <select id="board-pick-to"></select></label>
<label>Pick/place Z offset (mm) <input id="board-pick-z" type="number" min="-30" max="60" step="1" value="0" style="width:5rem"></label>
<label>Travel Z offset (mm) <input id="board-travel-z" type="number" min="0" max="80" step="1" value="30" style="width:5rem"></label>
<label><input id="board-pick-suction" type="checkbox" checked> Use suction cup</label>
</div>
<div class="row">
<button id="board-pick-start" disabled>Pick and place</button>
<button id="board-pick-stop">Stop pick and place</button>
</div>
<p>Moves above the source square at Travel Z, lowers to Pick/place Z, engages suction, lifts and moves above the destination square, lowers to place, vents suction, then lifts clear. Travel Z must be greater than Pick/place Z. Uncheck Use suction cup for a dry run first.</p>
<p id="board-state" role="status">Record all four corners, then check reachability.</p>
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
<p class="warn">The check only tests the mathematical model and servo limits. Movement is not a straight line or a guaranteed hover: inspect every entire path for collisions and keep the physical power switch within reach. Stop and recalibrate if the board, arm, or tool moves.</p>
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
let boardCorners={},boardPoints=null,boardIndex=0,boardTask=null;
let boardDebugContext=null,boardDebugLastKey='',boardDebugLog=[];
const message=document.getElementById('message');
function controls(){
  const blocked=busy||!!holding||!!patternRun||!!boardTask;
  document.querySelectorAll('.move,.board-corner,#board-manual button,#board-manual input').forEach(b=>b.disabled=blocked);
  document.querySelectorAll('.pwm').forEach(b=>b.disabled=blocked||!pwmEnabled);
  document.querySelectorAll('.jog').forEach(b=>b.disabled=(blocked&&(!holding||holding.button!==b))||(b.dataset.id==='4'&&!pwmEnabled));
  document.getElementById('enable').disabled=blocked||pwmEnabled;
  ['xyz','pattern-start','home','read-limits','board-z-offset','board-check','board-test-path','board-pick-from','board-pick-to','board-pick-z','board-travel-z','board-pick-suction','board-store','board-load','board-forget','board-export','board-import'].forEach(id=>document.getElementById(id).disabled=blocked);
  document.querySelectorAll('.board-corner-move').forEach(b=>b.disabled=blocked||!boardCorners[b.dataset.corner]);
  document.getElementById('board-next').disabled=blocked||!boardPoints||boardIndex>=64;
  const cornersMissing=['A1','H1','A8','H8'].some(name=>!boardCorners[name]);
  document.getElementById('board-test-start').disabled=blocked||cornersMissing;
  document.getElementById('board-pick-start').disabled=blocked||cornersMissing;
  document.getElementById('board-reset').disabled=!!boardTask;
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
document.getElementById('pattern-stop').onclick=()=>{if(patternRun)patternRun.active=false;if(boardTask)boardTask.cancelled=true;action('/api/stop',{stop:'1'});};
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
window.addEventListener('blur',()=>{if(holding)holding.down=false;if(boardTask&&boardTask.automatic)boardTask.cancelled=true;});
document.addEventListener('visibilitychange',()=>{if(document.hidden){if(holding)holding.down=false;if(patternRun)patternRun.active=false;if(boardTask&&boardTask.automatic)boardTask.cancelled=true;}});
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
document.getElementById('stop').onclick=()=>{if(holding)holding.down=false;if(patternRun)patternRun.active=false;if(boardTask)boardTask.cancelled=true;action('/api/stop',{stop:'1'});};
document.getElementById('suction-hold').onclick=()=>action('/api/suction',{action:'hold'});
document.getElementById('suction-release').onclick=()=>action('/api/suction',{action:'release'});
document.getElementById('refresh').onclick=refresh;
const boardState=document.getElementById('board-state');
function renderBoardDebug(debug){
  if(!debug){
    document.getElementById('board-debug-progress').textContent='Board diagnostics unavailable; check controller firmware.';
    return;
  }
  const context=boardDebugContext&&boardDebugContext.run===debug.run?boardDebugContext:null;
  const square=context&&context.points[debug.point-1];
  const label=square?square.name:'point '+debug.point;
  const value=v=>v===null?'--':String(v);
  const xyz=debug.xyz.map(value).join(', ');
  const progress=debug.total?'Run '+debug.run+(context?' | '+context.path:'')+' | '+debug.state+' | '+label+' ('+debug.point+'/'+debug.total+'), '+debug.completed+' confirmed | '+debug.segments+' segments confirmed | Target XYZ: '+xyz+' mm.':debug.state+'.';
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
const cornerNames=['A1','H1','A8','H8'];
cornerNames.forEach(name=>{
  const row=document.createElement('div');row.className='row';
  const heading=document.createElement('strong');heading.textContent=name;row.appendChild(heading);
  ['x','y','z'].forEach(axis=>{
    const label=document.createElement('label');label.textContent=axis.toUpperCase()+' ';
    const input=document.createElement('input');input.id='corner-'+name+'-'+axis;input.type='number';input.step='0.01';input.min='-400';input.max='400';input.style.width='6rem';input.setAttribute('aria-label',name+' '+axis.toUpperCase()+' (mm)');
    label.appendChild(input);row.appendChild(label);
  });
  const save=document.createElement('button');save.textContent='Save '+name;save.onclick=()=>saveManualCorner(name);row.appendChild(save);
  document.getElementById('board-manual').appendChild(row);
});
function fillCornerInputs(name){
  ['x','y','z'].forEach((axis,i)=>document.getElementById('corner-'+name+'-'+axis).value=boardCorners[name]?boardCorners[name][i]:'');
}
const boardStorageKey='maxarm-board-corners-v1';
const boardStorage=document.getElementById('board-storage');
function currentCornerData(){
  if(cornerNames.some(name=>!boardCorners[name])){
    throw new Error('Define all four corners first.');
  }
  if(cornerNames.some(name=>['x','y','z'].some((axis,i)=>{
    const value=document.getElementById('corner-'+name+'-'+axis).value;
    return value.trim()===''||Number(value)!==boardCorners[name][i];
  }))){
    throw new Error('Manual fields have unapplied changes. Use each changed row\'s Save button first.');
  }
  return {version:1,corners:boardCorners};
}
document.getElementById('board-store').onclick=()=>{
  if(boardTask||busy||holding||patternRun)return;
  try{
    localStorage.setItem(boardStorageKey,JSON.stringify(currentCornerData()));
    boardStorage.textContent='All four corners saved in this browser for this controller address. Use Load saved corners after reopening the page.';
  }catch(e){boardStorage.textContent='Cannot save corners in this browser: '+e.message;}
};
async function loadCornerData(readData){
  if(boardTask||busy||holding||patternRun)return;
  const task={cancelled:false};boardTask=task;controls();
  try{
    const raw=await readData();
    const saved=JSON.parse(raw);
    if(!saved||saved.version!==1||!saved.corners||cornerNames.some(name=>{
      const point=saved.corners[name];
      return !Array.isArray(point)||point.length!==3||point.some(v=>typeof v!=='number'||!Number.isFinite(v)||v<-400||v>400);
    }))throw new Error('Saved corner data is invalid.');
    const corners={};
    for(const name of cornerNames){
      if(task.cancelled)throw new Error('Load cancelled.');
      boardStorage.textContent='Checking saved corner '+name+' without movement...';
      await request('/api/xyz-preview',pointArgs(saved.corners[name]));
      corners[name]=saved.corners[name].slice();
    }
    if(task.cancelled)throw new Error('Load cancelled.');
    boardCorners=corners;boardPoints=null;boardIndex=0;
    showCorners();cornerNames.forEach(fillCornerInputs);
    boardStorage.textContent='Corners loaded. No movement commanded. Use Save corners in this browser to keep this set here. Verify alignment; recalibrate if the board, arm or tool has moved.';
    boardState.textContent='Corners loaded. Check corner alignment and run the 64-square check again before stepping through squares.';
  }catch(e){boardStorage.textContent='Corners not loaded: '+e.message;}
  finally{if(boardTask===task)boardTask=null;controls();}
}
document.getElementById('board-load').onclick=()=>loadCornerData(()=>{
  const raw=localStorage.getItem(boardStorageKey);
  if(raw===null)throw new Error('No corners saved in this browser for this controller address. Import a corners file or enter the coordinates.');
  return raw;
});
document.getElementById('board-import').onchange=async event=>{
  const input=event.target,file=input.files[0];
  if(!file)return;
  await loadCornerData(()=>{
    if(file.size>4096)throw new Error('Corners file is too large (maximum 4096 bytes).');
    return file.text();
  });
  input.value='';
};
document.getElementById('board-export').onclick=()=>{
  if(boardTask||busy||holding||patternRun)return;
  try{
    const data=JSON.stringify(currentCornerData(),null,2);
    const url=URL.createObjectURL(new Blob([data],{type:'application/json'}));
    const link=document.createElement('a');link.href=url;link.download='maxarm-board-corners.json';
    document.body.appendChild(link);link.click();link.remove();
    setTimeout(()=>URL.revokeObjectURL(url),1000);
    boardStorage.textContent='Corners file download requested. Keep it as a backup to import in another browser or at a different controller address.';
  }catch(e){boardStorage.textContent='Cannot export corners: '+e.message;}
};
document.getElementById('board-forget').onclick=()=>{
  if(boardTask||busy||holding||patternRun)return;
  try{
    localStorage.removeItem(boardStorageKey);
    boardStorage.textContent='Saved browser corners deleted. Current page corners are unchanged.';
  }catch(e){boardStorage.textContent='Cannot delete saved browser corners: '+e.message;}
};
async function saveManualCorner(name){
  if(boardTask||busy||holding||patternRun)return;
  const inputs=['x','y','z'].map(axis=>document.getElementById('corner-'+name+'-'+axis));
  if(inputs.some(input=>input.value.trim()===''||!Number.isFinite(Number(input.value))||Number(input.value)<-400||Number(input.value)>400)){
    boardState.textContent='Enter three finite coordinates from -400 to 400 mm for '+name+'. Corner not saved.';return;
  }
  const point=inputs.map(input=>Number(input.value));
  const task={cancelled:false};boardTask=task;controls();
  boardState.textContent='Checking manual coordinates for '+name+'...';
  try{
    await request('/api/xyz-preview',pointArgs(point));
    if(task.cancelled){boardState.textContent='Save cancelled; '+name+' was not changed.';return;}
    boardCorners[name]=point;boardPoints=null;boardIndex=0;showCorners();fillCornerInputs(name);
    boardState.textContent='Saved '+name+' manually. No movement commanded. Double-check the corner or check all 64 centres again.';
  }catch(e){boardState.textContent='Corner '+name+' not saved: '+e.message;}
  finally{if(boardTask===task)boardTask=null;controls();}
}
function showCorners(){
  document.getElementById('board-corners').textContent=cornerNames.map(name=>name+': '+(boardCorners[name]?boardCorners[name].map(v=>v.toFixed(1)).join(', ')+' mm':'not recorded')).join(' | ');
}
function boardZOffset(){
  const raw=document.getElementById('board-z-offset').value.trim();
  const value=Number(raw);
  if(raw===''||!Number.isFinite(value)||value<0||value>80)throw new Error('Hover Z offset must be between 0 and 80 mm.');
  return value;
}
document.getElementById('board-z-offset').oninput=()=>{boardPoints=null;boardIndex=0;controls();};
function squarePointAt(row,col,zOffset){
  const u=col/7,v=row/7;
  return boardCorners.A1.map((_,i)=>Number(((1-u)*(1-v)*boardCorners.A1[i]+u*(1-v)*boardCorners.H1[i]+(1-u)*v*boardCorners.A8[i]+u*v*boardCorners.H8[i]+(i===2?zOffset:0)).toFixed(2)));
}
function squarePoint(row,col){return squarePointAt(row,col,boardZOffset());}
function squareName(row,col){return String.fromCharCode(65+col)+(row+1);}
function parseSquare(name){return {col:name.charCodeAt(0)-65,row:Number(name.slice(1))-1};}
function pointArgs(point){return {x:point[0],y:point[1],z:point[2]};}
['board-pick-from','board-pick-to'].forEach((id,idx)=>{
  const select=document.getElementById(id);
  for(let row=0;row<8;row++)for(let col=0;col<8;col++){
    const name=squareName(row,col),opt=document.createElement('option');
    opt.value=name;opt.textContent=name;select.appendChild(opt);
  }
  select.value=idx===0?'C3':'D4';
});
function boardTestPoints(kind){
  if(['perimeter','inward','outward'].includes(kind)){
    const points=[];
    const add=(row,col)=>points.push({name:squareName(row,col),point:squarePoint(row,col)});
    for(let low=0;low<(kind==='perimeter'?1:4);low++){
      const high=7-low;
      for(let col=low;col<=high;col++)add(low,col);
      for(let row=low+1;row<=high;row++)add(row,high);
      for(let col=high-1;col>=low;col--)add(high,col);
      for(let row=high-1;row>low;row--)add(row,low);
      add(low,low);
    }
    if(kind!=='perimeter')points.push({name:'exact centre',point:squarePoint(3.5,3.5)});
    return kind==='outward'?points.reverse():points;
  }
  return Array.from({length:8},(_,i)=>{
    const row=kind==='near'?0:kind==='far'?7:i;
    const col=kind==='left'?0:kind==='right'?7:kind==='other-diagonal'?7-i:i;
    return {name:squareName(row,col),point:squarePoint(row,col)};
  });
}
async function runBoardSequence(pathLabel,points,task){
  const token=Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16).padStart(8,'0')).join('');
  try{
    const params={action:'start',token,count:points.length};
    points.forEach((square,i)=>['x','y','z'].forEach((axis,n)=>params[axis+i]=square.point[n]));
    const started=await request('/api/board-test',params);
    boardDebugContext={run:started.debug.run,points,path:pathLabel};
    renderBoardDebug(started.debug);
    while(!task.cancelled&&!document.hidden){
      await new Promise(r=>setTimeout(r,350));
      if(task.cancelled||document.hidden)break;
      const state=await request('/api/board-test',{action:'renew',token});
      renderBoardDebug(state.debug);
      if(task.cancelled)break;
      if(state.error)throw new Error(state.error);
      if(!state.running){
        if(state.completed!==points.length)throw new Error('Stopped before all targets were confirmed.');
        return;
      }
      boardState.textContent=pathLabel+': '+state.completed+'/'+points.length+' confirmed; moving to '+points[state.completed].name+'. Watch the entire path.';
    }
    throw new Error('Cancelled.');
  }finally{
    try{await request('/api/board-test',{action:'stop',token});}
    catch(e){boardState.textContent+=' Stop request failed; the heartbeat will expire. '+e.message;}
  }
}
async function waitTaskMs(ms,task){
  const end=Date.now()+ms;
  while(Date.now()<end){
    if(task.cancelled||document.hidden)throw new Error('Cancelled.');
    await new Promise(r=>setTimeout(r,Math.min(100,end-Date.now())));
  }
}
document.getElementById('board-test-start').onclick=async()=>{
  if(boardTask||busy||holding||patternRun||cornerNames.some(name=>!boardCorners[name]))return;
  const kind=document.getElementById('board-test-path').value;
  let points;
  try{points=boardTestPoints(kind);}
  catch(e){boardState.textContent='Board test not started: '+e.message;return;}
  const task={cancelled:false,automatic:true};boardTask=task;controls();
  try{
    for(const square of points){
      if(task.cancelled||document.hidden)throw new Error('Test cancelled.');
      boardState.textContent='Checking test target '+square.name+' without movement...';
      await request('/api/xyz-preview',pointArgs(square.point));
    }
    if(task.cancelled||document.hidden)throw new Error('Test cancelled.');
    await runBoardSequence(document.getElementById('board-test-path').selectedOptions[0].textContent,points,task);
    boardState.textContent='Test complete: '+points[0].name+' to '+points[points.length-1].name+', '+points.length+'/'+points.length+' targets confirmed. Square progress unchanged.';
  }catch(e){
    boardState.textContent=e.message==='Cancelled.'?'Board test cancelled. Square progress unchanged.':'Board test stopped: '+e.message+' Inspect the arm before retrying.';
  }finally{if(boardTask===task)boardTask=null;await refresh();}
};
document.getElementById('board-test-stop').onclick=()=>{
  if(boardTask)boardTask.cancelled=true;
  action('/api/stop',{stop:'1'});
};
document.getElementById('board-pick-start').onclick=async()=>{
  if(boardTask||busy||holding||patternRun||cornerNames.some(name=>!boardCorners[name]))return;
  const fromName=document.getElementById('board-pick-from').value,toName=document.getElementById('board-pick-to').value;
  if(fromName===toName){boardState.textContent='Pick and place not started: select different source and destination squares.';return;}
  const pickRaw=document.getElementById('board-pick-z').value.trim(),travelRaw=document.getElementById('board-travel-z').value.trim();
  const pickZ=Number(pickRaw),travelZ=Number(travelRaw);
  if(pickRaw===''||!Number.isFinite(pickZ)||pickZ<-30||pickZ>60){boardState.textContent='Pick and place not started: Pick/place Z offset must be between -30 and 60 mm.';return;}
  if(travelRaw===''||!Number.isFinite(travelZ)||travelZ<0||travelZ>80){boardState.textContent='Pick and place not started: Travel Z offset must be between 0 and 80 mm.';return;}
  if(travelZ<=pickZ){boardState.textContent='Pick and place not started: Travel Z offset must be greater than Pick/place Z offset.';return;}
  const useSuction=document.getElementById('board-pick-suction').checked;
  const src=parseSquare(fromName),dst=parseSquare(toName);
  const srcHover={name:'above '+fromName,point:squarePointAt(src.row,src.col,travelZ)};
  const srcPick={name:'pick '+fromName,point:squarePointAt(src.row,src.col,pickZ)};
  const dstHover={name:'above '+toName,point:squarePointAt(dst.row,dst.col,travelZ)};
  const dstPick={name:'place '+toName,point:squarePointAt(dst.row,dst.col,pickZ)};
  const label='Pick & place '+fromName+' -> '+toName;
  const task={cancelled:false,automatic:true};boardTask=task;controls();
  let holdingPiece=false;
  try{
    for(const wp of [srcHover,srcPick,dstHover,dstPick]){
      if(task.cancelled||document.hidden)throw new Error('Cancelled.');
      boardState.textContent='Checking waypoint '+wp.name+' without movement...';
      await request('/api/xyz-preview',pointArgs(wp.point));
    }
    if(task.cancelled||document.hidden)throw new Error('Cancelled.');
    await runBoardSequence(label+' (approach)',[srcHover,srcPick],task);
    if(useSuction){
      boardState.textContent=label+': engaging suction at '+fromName+'...';
      await request('/api/suction',{action:'hold'});
      holdingPiece=true;
      await waitTaskMs(600,task);
    }
    await runBoardSequence(label+' (transfer)',[srcHover,dstHover,dstPick],task);
    if(useSuction){
      boardState.textContent=label+': releasing piece on '+toName+'...';
      await request('/api/suction',{action:'release'});
      holdingPiece=false;
      await waitTaskMs(700,task);
    }
    await runBoardSequence(label+' (clear)',[dstHover],task);
    boardState.textContent='Pick and place complete: '+fromName+' to '+toName+(useSuction?' (with suction).':' (dry run, no suction).');
  }catch(e){
    const suctionNote=holdingPiece?' Suction is still holding; use Release object when safe.':'';
    boardState.textContent=(e.message==='Cancelled.'?'Pick and place cancelled.':'Pick and place stopped: '+e.message+' Inspect the arm before retrying.')+suctionNote;
  }finally{if(boardTask===task)boardTask=null;await refresh();}
};
document.getElementById('board-pick-stop').onclick=()=>{
  if(boardTask)boardTask.cancelled=true;
  action('/api/stop',{stop:'1'});
};
document.querySelectorAll('.board-corner').forEach(button=>button.onclick=async()=>{
  if(boardTask)return;
  delete boardCorners[button.dataset.corner];boardPoints=null;boardIndex=0;showCorners();
  const task={cancelled:false};boardTask=task;controls();
  try{
    const data=await request('/api/xyz-current');
    if(task.cancelled)return;
    boardCorners[button.dataset.corner]=data.estimate;
    fillCornerInputs(button.dataset.corner);
    showCorners();boardState.textContent='Corner recorded. Use its Move button to double-check, or check all 64 centres.';
  }catch(e){boardState.textContent='Corner not recorded: '+e.message;}
  finally{if(boardTask===task)boardTask=null;controls();}
});
document.getElementById('board-check').onclick=async()=>{
  if(boardTask)return;
  boardPoints=null;boardIndex=0;
  if(cornerNames.some(name=>!boardCorners[name])){boardState.textContent='Record all four corners first.';controls();return;}
  const distance=(a,b)=>Math.hypot(...a.map((v,i)=>v-b[i]));
  const vector=(a,b)=>b.map((v,i)=>v-a[i]);
  const dot=(a,b)=>a.reduce((sum,v,i)=>sum+v*b[i],0);
  const edges=[distance(boardCorners.A1,boardCorners.H1),distance(boardCorners.A8,boardCorners.H8),distance(boardCorners.A1,boardCorners.A8),distance(boardCorners.H1,boardCorners.H8)];
  if(edges.some(d=>d<10)){boardState.textContent='Corner estimates are too close together. Record the four distinct corner square centres.';controls();return;}
  const across=vector(boardCorners.A1,boardCorners.H1),up=vector(boardCorners.A1,boardCorners.A8);
  if(dot(across,vector(boardCorners.A8,boardCorners.H8))<=0||
     dot(up,vector(boardCorners.H1,boardCorners.H8))<=0||
     Math.abs(dot(across,up))/(edges[0]*edges[2])>0.95){
    boardState.textContent='Corner positions have inconsistent labels or geometry. Re-record the four corners.';controls();return;
  }
  const task={cancelled:false};boardTask=task;controls();
  const points=[],unreachable=[];
  let maxS3=-1,maxS3Name='';
  try{
    boardZOffset();
    for(let row=0;row<8;row++)for(let n=0;n<8;n++){
      if(task.cancelled)throw new Error('Check cancelled.');
      const col=row%2?7-n:n,name=squareName(row,col),point=squarePoint(row,col);
      boardState.textContent='Checking '+name+' ('+(points.length+unreachable.length+1)+'/64)...';
      try{
        const preview=await request('/api/xyz-preview',pointArgs(point));
        if(preview.targets[2]>maxS3){maxS3=preview.targets[2];maxS3Name=name;}
        points.push({name,point,targets:preview.targets});
      }catch(e){
        if(e.message!=='Invalid, unreachable, or out-of-limit XYZ target.'&&e.message!=='Target is outside the supported kinematics model.')throw e;
        unreachable.push(name);
      }
    }
    if(task.cancelled)throw new Error('Check cancelled.');
    const lengths=edges.map(d=>d.toFixed(1)).join(', ');
    const s3Note=maxS3>920?' Note: '+maxS3Name+' requires S3='+maxS3+' (arm may stop near ~925; try +25 to +30 mm Hover Z offset).':'';
    if(unreachable.length)boardState.textContent='Cannot start: model rejected '+unreachable.join(', ')+'. Reposition the board and recalibrate. Estimated corner-centre edge lengths: '+lengths+' mm (nominal 157.5 mm).';
    else{boardPoints=points;boardState.textContent='64 centres passed the model check (max S3='+maxS3+' at '+maxS3Name+').'+s3Note+' Corner-centre edges: '+lengths+' mm (nominal 157.5 mm). Verify alignment and clearance physically. Next: '+points[0].name+'.';}
  }catch(e){boardState.textContent='Board check failed: '+e.message;}
  finally{if(boardTask===task)boardTask=null;controls();}
};
async function moveBoardPoint(square,advance){
  if(boardTask||busy||holding||patternRun)return;
  const task={cancelled:false};boardTask=task;controls();
  boardState.textContent='Checking '+square.name+' before movement...';
  try{
    const preview=await request('/api/xyz-preview',pointArgs(square.point));
    if(task.cancelled)throw new Error('Move cancelled.');
    boardState.textContent='Moving to '+square.name+(advance?' ('+(boardIndex+1)+'/64)':' recorded corner')+'. Watch the entire path.';
    await request('/api/xyz',pointArgs(square.point));
    if(task.cancelled)await request('/api/stop',{stop:'1'});
    while(!task.cancelled){
      await new Promise(r=>setTimeout(r,500));
      if(task.cancelled)break;
      const state=await request('/api/status');
      if(task.cancelled)break;
      if(state.error)throw new Error(state.error);
      if(state.busy)continue;
      if(state.positions.some((p,i)=>p===null||Math.abs(p-preview.targets[i])>12))throw new Error('Target feedback not confirmed.');
      if(advance){
        boardIndex++;
        boardState.textContent='Confirmed '+square.name+' ('+boardIndex+'/64). '+(boardIndex<64?'Next: '+boardPoints[boardIndex].name+'.':'All squares visited.');
      }else boardState.textContent='Confirmed recorded corner '+square.name+'. Check alignment and hover height physically. Square progress is unchanged.';
      return;
    }
    boardState.textContent='Move cancelled; '+square.name+' was not confirmed. Inspect the arm before retrying.';
  }catch(e){boardState.textContent='Move to '+square.name+' not confirmed: '+e.message+' Inspect the arm before retrying.';}
  finally{if(boardTask===task)boardTask=null;await refresh();}
}
document.getElementById('board-next').onclick=()=>{
  if(!boardPoints||boardIndex>=64)return;
  return moveBoardPoint(boardPoints[boardIndex],true);
};
document.querySelectorAll('.board-corner-move').forEach(button=>button.onclick=()=>{
  const name=button.dataset.corner;
  if(!boardCorners[name])return;
  return moveBoardPoint({name,point:boardCorners[name]},false);
});
document.getElementById('board-reset').onclick=()=>{
  if(boardTask)return;
  boardCorners={};boardPoints=null;boardIndex=0;showCorners();boardState.textContent='Calibration cleared. Record all four corners.';controls();
  cornerNames.forEach(fillCornerInputs);
};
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
