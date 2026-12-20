#pragma once

const char CALIBRATION_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Connect Four board calibration</title>
<style>
body{font-family:system-ui,sans-serif;max-width:60rem;margin:1rem auto;padding:0 1rem;color:#172033}
.card{border:1px solid #ccc;border-radius:.5rem;padding:1rem;margin:.75rem 0}
.row{display:flex;gap:.5rem;align-items:center;flex-wrap:wrap}
.warn{color:#8a1c1c;font-weight:700}
input[type=number]{width:7rem}
.point-row{display:grid;grid-template-columns:7rem repeat(3,minmax(7rem,1fr)) auto;gap:.5rem;align-items:center;margin:.4rem 0}
button{padding:.55rem .8rem}a{margin-right:.75rem}
#status{min-height:1.5rem;font-weight:700}
@media(max-width:700px){.point-row{grid-template-columns:7rem repeat(3,1fr)}}
</style>
</head>
<body>
<div class="row">
<a href="/connect4">Connect Four</a>
<a href="/display">Mobile display</a>
<a href="/">Manual arm controls</a>
<button id="stop" style="background:#b00020;color:white">STOP ARM</button>
<button id="release">Release suction</button>
</div>
<h1>Connect Four board calibration</h1>
<div class="card">
<p class="warn">Secure the arm, clear the workspace, and keep the physical power switch within reach. Previews are mathematical checks, not collision checks.</p>
<p>Board size: <strong>215 mm wide × 190 mm tall</strong>. Grid: <strong>7 × 6</strong>, with <strong>28 mm × 28 mm</strong> cells. Pieces: <strong>26 mm diameter × 1.5 mm thick</strong>.</p>
<p>Starting position only: nearest board edge 80–120 mm from the arm base rotation centre; board surface 20–40 mm below the base mounting level. Align the 215 mm board side parallel to the base edge.</p>
</div>
<div class="card">
<h2>Calibration points</h2>
<p>Columns 1-7 run left to right; rows a-f run from the arm outward. Record each tool position at the physical placement or pickup height. a1 and a7 are near-row corners; f1 and f7 are far-row corners. Recording optional <strong>a4 (midpoint)</strong> curves row a smoothly through a1 &rarr; a4 &rarr; a7 without changing rows b-f.</p>
<div id="points"></div>
<p><label><input id="row-a-correction" type="checkbox"> Apply measured row a correction</label>: optional shift (a1-a7 5 mm left; a1/a2/a6/a7 10 mm and a3/a4/a5 20 mm toward the arm). Off by default; only enable if the shifted points pass reach preview. Moving the board slightly further from the arm is safer than pushing row a into the inner reach limit.</p>
<div class="row">
<label>Travel height above point (mm) <input id="travel" type="number" min="1" max="80" step="1" value="30"></label>
<label>Full pickup stack pieces <input id="stack-count" type="number" min="1" max="42" step="1" value="42"></label>
<label>Drop per piece (mm) <input id="piece-step" type="number" min="0.5" max="5" step="0.1" value="1.5"></label>
</div>
<p>Calibrate Pickup Z at the top of the full stack. Saving checks every pickup height down to the last piece, plus clearance. Starting Z must leave (pieces - 1) x 1.5 mm of downward reach. Raise or reposition the physical pickup support if too low, then record it again. A reach check never moves the arm or changes the recorded Z.</p>
</div>
<div class="card">
<h2>Save and load</h2>
<div class="row">
<button id="preview-save">Preview all positions and save</button>
<button id="browser-load">Load browser copy</button>
<button id="browser-delete">Delete browser copy</button>
<button id="export">Export JSON file</button>
<button id="import-button">Import JSON file</button>
<input id="import" type="file" accept=".json,application/json" hidden>
</div>
<p id="status" role="status">No calibration loaded.</p>
</div>
<div class="card">
<h2>Movement tests</h2>
<p class="warn">Watch the entire path and keep the power switch within reach. Previews do not check collisions, tool-tip position, or grip. Clear the selected cell and test without suction first. Stop if anything is unsafe.</p>
<p>Use the current calibration fields. Each test first lifts 15 mm from the estimated current position. Position test visits the selected point via its travel height, lowers, and lifts. Pickup and place starts at Pickup and places at the selected board cell; it does not change the game state.</p>
<div class="row">
<label>Test target <select id="test-target"><option value="pickup">Pickup</option></select></label>
<label><input id="test-suction" type="checkbox"> Use suction for pickup and place (unchecked = dry run)</label>
</div>
<div class="row">
<button id="test-position">Test selected position</button>
<button id="test-transfer">Test pickup and place</button>
</div>
<p>For suction, put one piece at the pickup point and check the destination is empty. Suction and placement are not sensed. Inspect the result and clear the board before starting a game.</p>
<h3>Multiple-piece pattern</h3>
<p>Set Pickup Z at the top of the full stack before the first pickup. Each following pickup is 1.5 mm lower. Select the starting cell, direction and number of pieces below. The entire pattern must fit on the board. Clear every destination first.</p>
<p class="warn">This runs continuously and cannot detect a missed pickup or release. Watch every piece and stop immediately if one fails. For a dry run, remove the stack and keep suction unchecked.</p>
<div class="row">
<label>Starting cell <select id="test-pattern-cell"></select></label>
<label>Direction <select id="test-pattern">
<option value="right">Row: right</option><option value="left">Row: left</option>
<option value="up">Column: up</option><option value="down">Column: down</option>
<option value="up-right">Diagonal: up and right</option><option value="up-left">Diagonal: up and left</option>
<option value="down-right">Diagonal: down and right</option><option value="down-left">Diagonal: down and left</option>
</select></label>
<label>Pieces <input id="test-count" type="number" min="2" max="7" step="1" value="4"></label>
<button id="test-pattern-start">Test multiple pieces</button>
</div>
<p id="test-status"></p>
</div>
<script src="/arm-sequence.js"></script>
<script>
const names=['a1','a7','f1','f7','Pickup'];
const legacyNames=['A1','G1','A6','G6','Pickup'];
const storageKey='maxarm-connect4-calibration-v1';
const $=id=>document.getElementById(id);
let busy=false;
let motionTask=null;

async function request(path,params){
  const options=params?{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-MaxArm-Request':'1'},body:new URLSearchParams(params)}:{cache:'no-store'};
  const response=await fetch(path,options);
  let data;
  try{data=await response.json();}catch(e){throw new Error('Controller returned invalid JSON (HTTP '+response.status+').');}
  if(!response.ok)throw new Error(data.error||'Controller request failed (HTTP '+response.status+').');
  return data;
}
function status(text){$('status').textContent=text;$('test-status').textContent=text;}
function makeInputs(){
  function addPointRow(idPrefix,labelText,onRecord,onClear){
    const row=document.createElement('div');row.className='point-row';
    const title=document.createElement('strong');title.textContent=labelText;row.appendChild(title);
    for(const axis of ['x','y','z']){
      const label=document.createElement('label');label.textContent=axis.toUpperCase()+' ';
      const input=document.createElement('input');input.type='number';input.step='0.01';input.id=idPrefix+'-'+axis;label.appendChild(input);row.appendChild(label);
    }
    const actions=document.createElement('div');actions.className='row';
    const record=document.createElement('button');record.textContent='Record current';
    record.onclick=onRecord;actions.appendChild(record);
    if(onClear){
      const clear=document.createElement('button');clear.textContent='Clear';clear.id=idPrefix+'-clear';
      clear.onclick=onClear;actions.appendChild(clear);
    }
    row.appendChild(actions);$('points').appendChild(row);
  }
  names.forEach((name,i)=>{
    addPointRow('cal-'+i,name,()=>recordPoint('cal-'+i,name));
    if(i===0)addPointRow('cal-a4','a4 (optional)',()=>recordPoint('cal-a4','a4'),()=>{
      for(const axis of ['x','y','z'])$('cal-a4-'+axis).value='';
      status('a4 midpoint cleared. Row a will interpolate straight between a1 and a7.');
    });
  });
}
async function recordPoint(idPrefix,name){
  if(busy)return;
  busy=true;setBusy();
  try{
    const data=await request('/api/xyz-current');
    if(!Array.isArray(data.estimate)||data.estimate.length!==3||data.estimate.some(n=>typeof n!=='number'||!Number.isFinite(n)))throw new Error('Invalid controller position.');
    data.estimate.forEach((n,j)=>{$(idPrefix+'-'+'xyz'[j]).value=n;});
    status(name+' recorded. The estimate uses servo feedback and the arm model.');
  }catch(e){status('Could not record '+name+': '+e.message);}
  finally{busy=false;setBusy();}
}
function setBusy(){
  [...document.querySelectorAll('button')].forEach(button=>{
    if(button.id==='stop')return;
    if(button.id==='release'){button.disabled=!!motionTask;return;}
    button.disabled=busy;
  });
  $('import').disabled=busy;
  $('test-target').disabled=busy;
  $('test-suction').disabled=busy;
  $('test-pattern-cell').disabled=busy;
  $('test-pattern').disabled=busy;
  $('test-count').disabled=busy;
  $('travel').disabled=busy;
  $('stack-count').disabled=busy;
  $('piece-step').disabled=busy;
  $('row-a-correction').disabled=busy;
  for(let i=0;i<names.length;i++)for(const axis of ['x','y','z'])$('cal-'+i+'-'+axis).disabled=busy;
  for(const axis of ['x','y','z'])$('cal-a4-'+axis).disabled=busy;
}
function readOptionalA4(){
  const texts=['x','y','z'].map(axis=>$('cal-a4-'+axis).value.trim());
  if(texts.every(t=>!t))return null;
  const nums=texts.map(t=>Number(t));
  if(texts.some(t=>!t)||nums.some(n=>!Number.isFinite(n)))throw new Error('Enter all three finite XYZ coordinates for a4 (or leave all three blank).');
  return nums;
}
function readCalibration(){
  const points=names.map((name,i)=>['x','y','z'].map(axis=>{
    const input=$('cal-'+i+'-'+axis),text=input.value.trim(),n=Number(text);
    if(!text||!Number.isFinite(n))throw new Error('Enter finite XYZ coordinates for '+name+'.');
    return n;
  }));
  const a4=readOptionalA4();
  const text=$('travel').value.trim(),travel=Number(text);
  if(!text||!Number.isFinite(travel)||travel<=0||travel>80)throw new Error('Travel height must be greater than 0 and at most 80 mm.');
  const stepText=$('piece-step').value.trim(),pieceStepMm=pickupStepMm(stepText?Number(stepText):1.5);
  const cal={
    version:1,
    board:{widthMm:215,heightMm:190,columns:7,rows:6,cellWidthMm:28,cellHeightMm:28},
    piece:{diameterMm:26,thicknessMm:pieceStepMm,shape:'round'},
    travelMm:travel,
    travel:travel,
    stackCount:stackPieceCount(Number($('stack-count').value)),
    pieceStepMm:pieceStepMm,
    rowACorrection:$('row-a-correction').checked,
    points:points
  };
  if(a4)cal.a4=a4;
  return cal;
}
function writeCalibration(cal){
  if(!cal||typeof cal!== 'object'||!cal.points)throw new Error('Invalid calibration JSON.');
  const stackCount=stackPieceCount(cal.stackCount===undefined?42:cal.stackCount);
  const pieceStepMm=pickupStepMm(cal.pieceStepMm);
  const rowACorrection=rowACorrectionEnabled(cal.rowACorrection);
  const a4=validateOptionalPoint(cal.a4,'a4');
  let travel;
  if(cal.travelMm!==undefined){
    if(typeof cal.travelMm!=='number'||!Number.isFinite(cal.travelMm)||cal.travelMm<=0||cal.travelMm>80)throw new Error('Invalid travelMm.');
    travel=cal.travelMm;
  }else if(cal.travel!==undefined){
    if(typeof cal.travel!=='number'||!Number.isFinite(cal.travel)||cal.travel<=0||cal.travel>80)throw new Error('Invalid travel.');
    travel=cal.travel;
  }else throw new Error('Calibration has no travel height.');
  if(Array.isArray(cal.points)&&cal.points.length!==5)throw new Error('Calibration must contain exactly 5 XYZ points.');
  const keys=!Array.isArray(cal.points)&&Object.prototype.hasOwnProperty.call(cal.points,'G1')?legacyNames:names;
  const validated=names.map((name,i)=>{
    const point=Array.isArray(cal.points)?cal.points[i]:cal.points[keys[i]];
    if(!Array.isArray(point)||point.length!==3||point.some(n=>typeof n!=='number'||!Number.isFinite(n)))throw new Error('Invalid XYZ point for '+name+'.');
    return point;
  });
  validated.forEach((point,i)=>point.forEach((n,j)=>{$('cal-'+i+'-'+'xyz'[j]).value=n;}));
  ['x','y','z'].forEach((axis,j)=>{$('cal-a4-'+axis).value=a4?a4[j]:'';});
  $('travel').value=travel;
  $('stack-count').value=stackCount;
  $('piece-step').value=pieceStepMm;
  $('row-a-correction').checked=rowACorrection;
}
function pointFor(cal,r,c){
  return calibratedCellPoint(cal,r,c);
}
function above(point,travel){return [point[0],point[1],point[2]+travel];}
function cellName(r,c){return String.fromCharCode(97+r)+(c+1);}
function parseCell(name){
  if(!/^[a-f][1-7]$/.test(name))throw new Error('Select a valid board cell.');
  return {row:name.charCodeAt(0)-97,col:Number(name[1])-1};
}
async function preview(point){
  await request('/api/xyz-preview',{x:point[0],y:point[1],z:point[2]});
}
$('preview-save').onclick=async()=>{
  if(busy)return;
  const task={cancelled:false};
  motionTask=task;
  busy=true;setBusy();
  try{
    const cal=readCalibration(),clearance=Math.max(cal.travelMm,15);
    await previewPickupStack(cal,cal.stackCount,task,status);
    const points=[cal.points[4],above(cal.points[4],clearance)];
    for(let r=0;r<6;r++)for(let c=0;c<7;c++){const p=pointFor(cal,r,c);points.push(p,above(p,clearance));}
    for(let i=0;i<points.length;i++){
      checkTask(task);
      status('Checking position '+(i+1)+' of '+points.length+'...');
      await preview(points[i]);
      checkTask(task);
    }
    localStorage.setItem(storageKey,JSON.stringify(cal));
    status('All 86 board positions and all '+cal.stackCount+' pickup stack heights passed the model check and were saved in this browser.');
  }catch(e){status('Calibration not saved: '+e.message);}
  finally{motionTask=null;busy=false;setBusy();}
};
$('browser-load').onclick=()=>{
  try{
    const saved=localStorage.getItem(storageKey);
    if(!saved)throw new Error('No browser copy found.');
    writeCalibration(JSON.parse(saved));
    status('Browser copy loaded. Verify the physical setup before use.');
  }catch(e){status('Could not load browser copy: '+e.message);}
};
$('browser-delete').onclick=()=>{
  localStorage.removeItem(storageKey);
  status('Browser copy deleted. Current fields are unchanged.');
};
$('export').onclick=()=>{
  try{
    const cal=readCalibration();
    const blob=new Blob([JSON.stringify(cal,null,2)+'\n'],{type:'application/json'});
    const url=URL.createObjectURL(blob);
    const link=document.createElement('a');
    link.href=url;link.download='maxarm-connect4-calibration.json';
    document.body.appendChild(link);link.click();link.remove();
    URL.revokeObjectURL(url);
    status('Calibration JSON exported.');
  }catch(e){status('Could not export: '+e.message);}
};
$('import-button').onclick=()=>$('import').click();
$('import').onchange=async()=>{
  const file=$('import').files[0];
  if(!file)return;
  try{
    writeCalibration(JSON.parse(await file.text()));
    status(file.name+' imported. Preview and save it before use.');
  }catch(e){status('Could not import JSON: '+e.message);}
  finally{$('import').value='';}
};
async function testMotion(transfer){
  if(busy)return;
  let cal,target,useSuction;
  try{
    cal=readCalibration();
    const value=$('test-target').value;
    if(value==='pickup'){
      if(transfer)throw new Error('Select a board cell for pickup and place.');
      target=cal.points[4];
    }else{
      const cell=parseCell(value);
      target=pointFor(cal,cell.row,cell.col);
    }
    useSuction=transfer&&$('test-suction').checked;
    if(!confirm((transfer?'Test pickup and place at '+value:'Test position '+value)+'? Clear the path and destination, supervise movement, and keep the physical power switch within reach.'+(useSuction?' A piece will be picked up using suction.':' This is a dry run without suction.')))return;
  }catch(e){status('Test not started: '+e.message);return;}
  const task={cancelled:false,holdAt:0,holdRequested:false};
  motionTask=task;busy=true;setBusy();
  try{
    const clearance=Math.max(cal.travelMm,15);
    const high=above(target,clearance),src=cal.points[4],srcHigh=above(src,clearance);
    const lift=await initialLift(task);
    const firstHigh=transfer?srcHigh:high,firstPoint=transfer?src:target;
    const approach=[lift,...clearanceTraverse(lift,firstHigh),firstPoint];
    const placement=transfer?[srcHigh,...clearanceTraverse(srcHigh,high),target]:[];
    const points=[...approach,...placement,high];
    for(let i=0;i<points.length;i++){
      checkTask(task);status('Checking test waypoint '+(i+1)+' of '+points.length+'...');
      await preview(points[i]);checkTask(task);
    }
    if(transfer){
      await placePiece(approach,placement,high,task,useSuction);
    }else{
      await sequence([...approach,high],task);
    }
    status('Movement test finished. Inspect the physical position'+(useSuction?' and piece.':' (dry run; no piece was placed).'));
  }catch(e){
    status('Movement test stopped: '+e.message+' Inspect the arm and board.'+(task.holdRequested?' Suction may still be holding; release only when safe.':''));
  }finally{motionTask=null;busy=false;setBusy();}
}
async function placePiece(approach,placement,high,task,useSuction){
  status('Moving to pickup...');
  await sequence(approach,task);
  if(useSuction){
    checkTask(task);task.holdRequested=true;task.holdAt=Date.now();
    await request('/api/suction',{action:'hold'});checkTask(task);
    await waitMs(600,task);
  }
  await sequence(placement,task);
  if(useSuction){
    checkTask(task);await request('/api/suction',{action:'release'});
    task.holdRequested=false;task.holdAt=0;checkTask(task);
    await waitMs(700,task);
  }
  await sequence([high],task);
}
function patternTargets(start,direction,count){
  const directions={right:[0,1],left:[0,-1],up:[1,0],down:[-1,0],
    'up-right':[1,1],'up-left':[1,-1],'down-right':[-1,1],'down-left':[-1,-1]};
  if(!Object.prototype.hasOwnProperty.call(directions,direction))throw new Error('Select a pattern direction.');
  if(!Number.isInteger(count)||count<2||count>7)throw new Error('Select between 2 and 7 pieces.');
  const [dr,dc]=directions[direction],{row,col}=parseCell(start);
  const result=[];
  for(let i=0;i<count;i++){
    const r=row+dr*i,c=col+dc*i;
    if(r<0||r>=6||c<0||c>=7)throw new Error('Pattern extends beyond the board; change its start, direction or piece count.');
    result.push({row:r,col:c,name:cellName(r,c)});
  }
  return result;
}
async function testPattern(){
  if(busy)return;
  let cal,cells,useSuction;
  try{
    cal=readCalibration();
    cells=patternTargets($('test-pattern-cell').value,$('test-pattern').value,Number($('test-count').value));
    useSuction=$('test-suction').checked;
    const destinations=cells.map(cell=>cell.name).join(', ');
    if(!confirm('Run continuous pattern '+destinations+'? Clear all destinations and supervise every move. Pickup Z must be the top of the full '+cells.length+'-piece stack.'+(useSuction?' Stop immediately if a piece is missed.':' Dry run: remove the stack; no pieces will be placed.')))return;
  }catch(e){status('Pattern not started: '+e.message);return;}
  const task={cancelled:false,holdAt:0,holdRequested:false};
  motionTask=task;busy=true;setBusy();
  try{
    const lift=await initialLift(task),clearance=Math.max(cal.travelMm,15),plans=[];
    let previous=lift;
    for(let i=0;i<cells.length;i++){
      const src=[cal.points[4][0],cal.points[4][1],cal.points[4][2]-cal.pieceStepMm*i];
      const dst=pointFor(cal,cells[i].row,cells[i].col);
      const srcHigh=above(src,clearance),dstHigh=above(dst,clearance);
      const approach=[...(i===0?[lift]:[]),...clearanceTraverse(previous,srcHigh),src];
      const placement=[srcHigh,...clearanceTraverse(srcHigh,dstHigh),dst];
      plans.push({approach,placement,high:dstHigh});
      previous=dstHigh;
    }
    const points=plans.flatMap(plan=>[...plan.approach,...plan.placement,plan.high]);
    for(let i=0;i<points.length;i++){
      checkTask(task);status('Checking pattern waypoint '+(i+1)+' of '+points.length+'...');
      await preview(points[i]);checkTask(task);
    }
    for(let i=0;i<plans.length;i++){
      checkTask(task);status('Pattern piece '+(i+1)+' of '+plans.length+' to '+cells[i].name+'.');
      await placePiece(plans[i].approach,plans[i].placement,plans[i].high,task,useSuction);
    }
    status('Pattern finished. Inspect every destination and the pickup stack'+(useSuction?'.':' (dry run; no pieces were placed).'));
  }catch(e){
    status('Pattern stopped: '+e.message+' Inspect the arm, board and stack.'+(task.holdRequested?' Suction may still be holding; release only when safe.':''));
  }finally{motionTask=null;busy=false;setBusy();}
}
$('test-position').onclick=()=>testMotion(false);
$('test-transfer').onclick=()=>testMotion(true);
$('test-pattern-start').onclick=testPattern;
$('stop').onclick=()=>{if(motionTask)motionTask.cancelled=true;request('/api/stop',{stop:'1'}).then(()=>status('Stop requested. Inspect the arm; suction may still be holding.')).catch(e=>status('Stop request failed: '+e.message+'. Use the physical power switch.'));};
$('release').onclick=()=>request('/api/suction',{action:'release'}).then(()=>status('Suction release requested.')).catch(e=>status('Suction release failed: '+e.message));
makeInputs();
$('row-a-correction').checked=false;
$('piece-step').value='1.5';
for(let r=0;r<6;r++)for(let c=0;c<7;c++){
  const name=cellName(r,c);
  for(const id of ['test-target','test-pattern-cell']){
    const option=document.createElement('option');
    option.value=name;option.textContent=name;$(id).appendChild(option);
  }
}
</script>
</body>
</html>)HTML";
