#pragma once

#include <pgmspace.h>

const char CONNECT4_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>MaxArm Connect Four</title>
<style>
body{font:16px system-ui,sans-serif;max-width:900px;margin:1rem auto;padding:0 1rem;color:#172135}
[hidden]{display:none!important}
.card{border:1px solid #ccd5e1;border-radius:10px;padding:1rem;margin:1rem 0}
.row{display:flex;flex-wrap:wrap;gap:.5rem;align-items:center;margin:.5rem 0}
button,input,select{font:inherit;padding:.45rem}button{cursor:pointer}button:disabled{opacity:.5}
.stop{background:#a51b1b;color:white;border:0;border-radius:5px}.warn{color:#8b2e09;font-weight:600}
.board{display:grid;grid-template-columns:2rem repeat(7,1fr);gap:4px;background:#1f51a4;padding:8px;max-width:490px}
.cell{min-width:0;aspect-ratio:1;padding:0;border-radius:50%;background:#eef1f4;border:2px solid #163e80}
.cell.human{background:#f2ca30}.cell.arm{background:#d32f2f}
.cell.pending-human{background:rgba(242,202,48,.55);border:3px dashed #b45309}
.cell.pending-arm{background:rgba(211,47,47,.55);border:3px dashed #991b1b}
#choice{font-weight:600;color:#1b4332;min-height:1.2em}
.cell:disabled{opacity:1;cursor:default}.cell:focus-visible{outline:3px solid #ffdc61;outline-offset:1px}
.row-label{display:flex;align-items:center;justify-content:center;color:white;font-weight:600}
.columns{display:grid;grid-template-columns:2rem repeat(7,1fr);gap:4px;max-width:506px;padding:0 8px;box-sizing:border-box}
.cal-row{display:flex;flex-wrap:wrap;align-items:center;gap:.3rem;margin:.5rem 0}
.cal-row strong{min-width:5rem}.cal-row input{width:5.5rem}
</style>
</head>
<body>
<h1>MaxArm Connect Four</h1>
<div class="row"><a href="/">Manual arm controls</a><a href="/calibrate">Board calibration</a><a href="/display">Mobile display</a><button id="stop" class="stop">STOP ARM</button><button id="release">Release suction</button></div>
<p class="warn">Watch the whole arm path and keep the power switch within reach. The web stop is not an emergency stop. Suction can release automatically after 60 seconds.</p>
<div class="card">
<h2>Game</h2>
<p>Horizontal board: columns 1-7 from left to right; rows a-f from bottom to top, with row a nearest the arm. The board is 215 mm wide and 190 mm tall. The 7 by 6 grid has 28 mm square cells. Place discs in the lowest empty cell of the chosen column. Yellow and red can each be human, built-in AI or an LLM.</p>
<details><summary>Player settings and API keys</summary>
<p>Choose each colour independently: human vs human, human vs computer, or computer vs computer. Settings apply on New game. Built-in AI is a local game-tree search with alpha-beta pruning, not an LLM.</p>
<div id="players"></div>
<div class="row"><button id="players-export">Export player JSON</button><label><input id="include-keys" type="checkbox"> Include API keys</label><button id="players-import-button">Import player JSON</button><input id="players-import" type="file" accept=".json,application/json" hidden></div>
<p id="players-status" role="status"></p>
<p class="warn">LLM games authorize potentially billable requests. Browser API keys stay in page memory unless you export them. JSON with keys is plain text: keep it private. Requests send only game state to the selected provider. Providers must allow browser requests (CORS); custom local services may require private-network permission. Firmware Gemini uses the existing controller key instead. Changing provider clears that side's entered key.</p>
</details>
<div class="row"><label>First turn <select id="first"><option value="human">Yellow</option><option value="arm">Red</option></select></label><button id="new">New game</button></div>
<div class="row"><label><input id="pickup-stack" type="checkbox" checked> Stacked pickup (top of full stack calibrated)</label><label>Full stack pieces <input id="stack-count" type="number" min="1" max="42" step="1" value="42"></label><label>Drop per piece (mm) <input id="piece-step" type="number" min="0.5" max="5" step="0.1" value="1.5"></label><label>Pieces removed <input id="pickup-used" type="number" min="0" max="42" step="1" value="0"></label></div>
<p>For computer vs computer, stack alternating colours with the first computer's colour on top. Pickup lowers 1.5 mm per removed piece. For human vs computer, stack only the computer's colour. The full stack, including the lowest pickup and all clearance heights, must pass a reach check before saving or starting. Refill the full stack before New game; after a failed pickup, reconcile Pieces removed before retrying. Uncheck stacked pickup to replenish one disc at a fixed height.</p>
<div id="board" class="board" aria-label="Connect Four board, row f at top"></div>
<div id="columns" class="columns" aria-label="Select a column"></div>
<p id="status" role="status"></p>
<p id="choice" aria-live="polite"></p>
<div class="row"><button id="consult">Resume computer turn</button><button id="move">Retry arm move</button><button id="retry">Prepare another arm attempt</button><button id="done">Record manually placed disc</button></div>
<p>For a human turn, place the correct colour on the physical board, then select its cell or column. Computer turns choose and execute moves automatically for either colour, without confirmation. Suction unchecked simulates placement without picking up a disc. Recovery buttons are only needed if a turn pauses.</p>
<ol id="history"></ol>
</div>
<div class="card">
<h2>Horizontal board and pickup calibration</h2>
<p>Fix the board and arm in place. Enter or record the tool positions at the centres of cells a1, a7, f1 and f7 at disc placement height, plus the pickup point at disc pickup height. Each recording is a model estimate, not a tool-tip measurement.</p>
<p><strong>Piece size:</strong> round, 26 mm diameter, 1.5 mm thick.</p>
<p><strong>Starting placement:</strong> Put the nearest board edge about 80-120 mm in front of the arm base rotation centre, with the board surface 20-40 mm below the base mounting level. Keep the 215 mm board side parallel to the base edge. This is only an initial setup; record and preview all corners before moving.</p>
<div id="calibration"></div>
<p><label><input id="row-a-correction" type="checkbox"> Apply measured row a correction</label>: optional shift (a1-a7 5 mm left; a1/a2/a6/a7 10 mm and a3/a4/a5 20 mm toward the arm). Off by default; only enable if the shifted points pass reach preview. Moving the board slightly further from the arm is safer than pushing row a into the inner reach limit.</p>
<div class="row"><label>Travel height above each point (mm) <input id="travel" type="number" min="1" max="80" step="1" value="30"></label><label><input id="suction" type="checkbox"> Use suction (unchecked = dry run)</label></div>
<div class="row"><button id="save">Check all positions and save</button><button id="load">Load saved calibration</button><button id="clear">Delete saved calibration</button></div>
<p id="cal-status" role="status">No calibration loaded. Nothing moves when saving or loading.</p>
<p class="warn">Previews check kinematics, not collisions, gripping, board alignment, or the path between points. Run without suction first and check every path physically. Stop if anything is unsafe.</p>
</div>
<script src="/arm-sequence.js"></script>
<script src="/connect4-players.js"></script>
<script>
const names=['a1','a7','f1','f7','Pickup'];
const storageKey='maxarm-connect4-calibration-v1';
const $=id=>document.getElementById(id);
let board,turn,over,pending,busy,history,physicalAttempted,activePlayers,validatedPickupKey,lastMove,lastPublished,thinking;
function humanTurn(){return activePlayers[turn].controller==='human';}
function turnMessage(){return playerColours[turn]+(humanTurn()?' human turn: place a disc and select its cell or column.':' computer turn.');}
function playerSummary(cfg){
  if(!cfg)return '--';
  if(cfg.controller==='human')return 'Human';
  if(cfg.controller==='engine')return 'Built-in AI ('+cfg.difficulty+')';
  if(cfg.controller==='device-gemini')return 'Gemini (firmware)';
  const p=playerProviders[cfg.provider];
  return (p?p.name:cfg.provider)+' ('+cfg.model+')';
}
function publishState(){
  if(!board||!activePlayers)return Promise.resolve();
  let calCorners=null;
  try{const c=readCalibration();calCorners={a1:[c.points[0][0],c.points[0][1]],a7:[c.points[1][0],c.points[1][1]],f1:[c.points[2][0],c.points[2][1]]};}catch(e){}
  const payload=JSON.stringify({
    board,turn,over,lastMove,history,thinking:thinking||null,
    pending:pending?{row:pending.row,col:pending.column,side:pending.side||turn}:null,
    cal:calCorners,
    status:$('status').textContent,
    choice:$('choice').textContent,
    players:{yellow:playerSummary(activePlayers.human),red:playerSummary(activePlayers.arm)}
  });
  if(payload===lastPublished)return Promise.resolve();
  lastPublished=payload;
  return fetch('/api/game-state',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-MaxArm-Request':'1'},body:new URLSearchParams({state:payload})}).catch(()=>{});
}

function emptyBoard(){return Array.from({length:6},()=>Array(7).fill(''));}
function legalColumns(b){return Array.from({length:7},(_,c)=>c).filter(c=>!b[5][c]);}
function dropDisc(b,c,side){
  if(!Number.isInteger(c)||c<0||c>6||!['human','arm'].includes(side))throw new Error('Invalid move.');
  const row=b.findIndex(r=>!r[c]);
  if(row<0)throw new Error('Column is full.');
  b[row][c]=side;
  return row;
}
function won(b,r,c,side){
  return [[1,0],[0,1],[1,1],[1,-1]].some(([dr,dc])=>{
    let count=1;
    for(const sign of [-1,1]){
      let y=r+dr*sign,x=c+dc*sign;
      while(y>=0&&y<6&&x>=0&&x<7&&b[y][x]===side){count++;y+=dr*sign;x+=dc*sign;}
    }
    return count>=4;
  });
}
function label(c){return String(c+1);}
function rowLabel(r){return String.fromCharCode(97+r);}
function cellLabel(r,c){return rowLabel(r)+label(c);}
function status(text){$('status').textContent=text;publishState();}
function calibrationStatus(text){$('cal-status').textContent=text;}
function render(){
  const grid=$('board');grid.textContent='';
  for(let r=5;r>=0;r--){
    const row=document.createElement('span');row.className='row-label';row.textContent=rowLabel(r);grid.appendChild(row);
    for(let c=0;c<7;c++){
      const cell=document.createElement('button');cell.type='button';
      const isPending=!board[r][c]&&pending&&pending.row===r&&pending.column===c;
      cell.className='cell '+(board[r][c]||(isPending?'pending-'+(pending.side||turn):''));
      cell.title=cellLabel(r,c)+(board[r][c]?' '+playerColours[board[r][c]].toLowerCase():' empty');
      cell.setAttribute('aria-label',cell.title);
      cell.disabled=!!busy||over||!humanTurn()||!!board[r][c];
      cell.onclick=()=>humanCellMove(r,c);
      grid.appendChild(cell);
    }
  }
  const columns=$('columns');columns.textContent='';
  columns.appendChild(document.createElement('span'));
  for(let c=0;c<7;c++){
    const button=document.createElement('button');button.textContent=label(c);
    button.disabled=!!busy||over||!humanTurn()||!legalColumns(board).includes(c);
    button.onclick=()=>humanMove(c);columns.appendChild(button);
  }
  $('consult').disabled=!!busy||over||humanTurn()||!!pending;
  $('move').disabled=!!busy||over||!pending||physicalAttempted;
  $('retry').disabled=!!busy||over||!pending||!physicalAttempted;
  $('done').disabled=!!busy||over||!pending||!physicalAttempted;
  $('new').disabled=!!busy;
  for(const id of ['pickup-stack','stack-count','piece-step','pickup-used','suction','travel','row-a-correction','players-import','players-import-button'])$(id).disabled=!!busy;
  for(let i=0;i<names.length;i++)for(const axis of ['x','y','z'])$('cal-'+i+'-'+axis).disabled=!!busy;
  for(const axis of ['x','y','z'])$('cal-a4-'+axis).disabled=!!busy;
  for(const id of ['save','load','clear','cal-a4-clear'])$(id).disabled=!!busy;
  $('choice').textContent=pending?playerColours[pending.side||turn]+' selected column '+label(pending.column)+' (cell '+cellLabel(pending.row,pending.column)+'). '+pending.reason:'';
  const list=$('history');list.textContent='';
  for(const entry of history){const li=document.createElement('li');li.textContent=entry;list.appendChild(li);}
  publishState();
}
function commit(c,side){
  const row=dropDisc(board,c,side);
  lastMove={row,col:c,side};
  history.push(playerColours[side]+': '+cellLabel(row,c));
  if(won(board,row,c,side)){over=true;status(playerColours[side]+' wins!');}
  else if(!legalColumns(board).length){over=true;status('Draw: the board is full.');}
  else{turn=side==='human'?'arm':'human';status(turnMessage());}
  render();
}
async function humanMove(c){
  if(busy||over||!humanTurn())return;
  commit(c,turn);
  if(!over)await consult();
}
function humanCellMove(r,c){
  if(busy||over||!humanTurn()||board[r][c])return;
  const lowest=board.findIndex(row=>!row[c]);
  if(r!==lowest){status('That is not the lowest empty cell in column '+label(c)+'. Check the physical board; the next cell is '+cellLabel(lowest,c)+'.');return;}
  return humanMove(c);
}
async function newGame(checkSetup=true){
  if(busy)return;
  if(board&&(history.length||pending)&&!confirm('Start a new game? Clear the physical board and refill the full pickup stack first.'))return;
  let players;
  try{
    players=readPlayers();
    if(!$('pickup-stack').checked&&playerSides.every(side=>players[side].controller!=='human'))throw new Error('Computer vs computer requires stacked pickup for continuous play.');
  }catch(e){status('Cannot start game: '+e.message);return;}
  if(checkSetup!==false&&playerSides.some(side=>players[side].controller!=='human')){
    const task={cancelled:false};busy=task;render();
    try{await checkGamePickup(task);}
    catch(e){status('Cannot start game: '+e.message);return;}
    finally{busy=null;render();}
  }
  activePlayers=players;
  board=emptyBoard();turn=$('first').value;over=false;pending=null;history=[];physicalAttempted=false;lastMove=null;thinking=null;
  $('pickup-used').value='0';
  status(turnMessage());
  render();
  if(checkSetup!==false&&!humanTurn())return consult();
}
async function request(path,params){
  const options=params?{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-MaxArm-Request':'1'},body:new URLSearchParams(params)}:{cache:'no-store'};
  const response=await fetch(path,options);
  let data;
  try{data=await response.json();}catch(e){throw new Error('Controller returned invalid JSON (HTTP '+response.status+').');}
  if(!response.ok)throw new Error(data.error||'Controller request failed (HTTP '+response.status+').');
  return data;
}
function promptForMove(){
  const rows=board.slice().reverse().map((row,i)=>rowLabel(5-i)+' '+row.map(v=>v==='arm'?'R':v==='human'?'Y':'.').join(' ')).join('\n');
  return 'Play Connect Four as '+(turn==='arm'?'red (R)':'yellow (Y)')+' on a 7-column, 6-row board. Rows a-f run bottom to top; columns 1-7 run left to right. Discs occupy the lowest empty row in a column; four in a row horizontally, vertically, or diagonally wins.\nColumns: 1 2 3 4 5 6 7\n'+rows+'\nHistory: '+history.join('; ')+'\nLegal columns: '+legalColumns(board).map(label).join(', ')+'\nChoose exactly one legal column. Respond only as JSON: {"column":1,"reason":"brief reason"}.';
}
function parseReply(data){
  return parseMoveText(providerText('gemini',data));
}
async function consult(){
  if(busy||over||humanTurn()||pending)return;
  while(!over&&!humanTurn()){
    const config=activePlayers[turn],task={cancelled:false};busy=task;
    thinking={side:turn,label:playerColours[turn]+' ('+playerSummary(config)+') is thinking...'};
    render();status(thinking.label);
    await publishState();
    try{
      checkTask(task);
      await checkGamePickup(task);
      let move;
      if(config.controller==='engine')move=await engineMove(turn,config.difficulty,task);
      else if(config.controller==='llm')move=await askPlayer(config,promptForMove(),task);
      else move=parseReply(await request('/api/connect4-move',{prompt:promptForMove()}));
      checkTask(task);
      thinking=null;
      pending={...move,side:turn};physicalAttempted=false;
      $('choice').textContent=playerColours[turn]+' selected column '+label(move.column)+' (cell '+cellLabel(move.row,move.column)+'). '+move.reason;
      status(playerColours[turn]+' chose column '+label(move.column)+' (cell '+cellLabel(move.row,move.column)+') — preparing arm...');
    }catch(e){thinking=null;status((config.controller==='device-gemini'?'Gemini':playerColours[turn])+' turn paused: '+e.message);return;}
    finally{thinking=null;busy=null;render();}
    if(!await moveArm())return;
  }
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
  const cal={points,travel,stackCount:stackPieceCount(Number($('stack-count').value)),pieceStepMm,rowACorrection:$('row-a-correction').checked};
  if(a4)cal.a4=a4;
  return cal;
}
function writeCalibration(cal){
  const travel=cal&&(cal.travel!==undefined?cal.travel:cal.travelMm);
  if(!cal||!Array.isArray(cal.points)||cal.points.length!==5||cal.points.some(p=>!Array.isArray(p)||p.length!==3||p.some(n=>typeof n!=='number'||!Number.isFinite(n)))||typeof travel!=='number'||!Number.isFinite(travel)||travel<=0||travel>80)throw new Error('Invalid saved calibration.');
  const stackCount=stackPieceCount(cal.stackCount===undefined?42:cal.stackCount);
  const pieceStepMm=pickupStepMm(cal.pieceStepMm);
  const rowACorrection=rowACorrectionEnabled(cal.rowACorrection);
  const a4=validateOptionalPoint(cal.a4,'a4');
  cal.points.forEach((point,i)=>point.forEach((n,j)=>{$('cal-'+i+'-'+'xyz'[j]).value=n;}));
  ['x','y','z'].forEach((axis,j)=>{$('cal-a4-'+axis).value=a4?a4[j]:'';});
  $('travel').value=travel;
  $('stack-count').value=stackCount;
  $('piece-step').value=pieceStepMm;
  $('row-a-correction').checked=rowACorrection;
}
function cellPoint(cal,r,c){
  return calibratedCellPoint(cal,r,c);
}
function above(point,travel){return [point[0],point[1],point[2]+travel];}
async function preview(point){await request('/api/xyz-preview',{x:point[0],y:point[1],z:point[2]});}
async function checkGamePickup(task){
  const cal=readCalibration(),count=$('pickup-stack').checked?cal.stackCount:1;
  const key=JSON.stringify([cal.points[4],cal.travel,count,cal.pieceStepMm]);
  if(key!==validatedPickupKey){
    await previewPickupStack(cal,count,task,status);
    validatedPickupKey=key;
  }
  checkTask(task);
  return cal;
}
async function saveCalibration(){
  if(busy)return;
  const task={cancelled:false};busy=task;render();
  try{
    const cal=readCalibration(),clearance=Math.max(cal.travel,15),points=[cal.points[4],above(cal.points[4],clearance)];
    await previewPickupStack(cal,$('pickup-stack').checked?cal.stackCount:1,task,calibrationStatus);
    for(let r=0;r<6;r++)for(let c=0;c<7;c++){const p=cellPoint(cal,r,c);points.push(p,above(p,clearance));}
    for(let i=0;i<points.length;i++){
      checkTask(task);calibrationStatus('Checking position '+(i+1)+' of '+points.length+'...');
      await preview(points[i]);checkTask(task);
    }
    localStorage.setItem(storageKey,JSON.stringify(cal));
    calibrationStatus('All 86 board positions and the pickup stack passed the model check and were saved in this browser. Check actual paths and heights.');
  }catch(e){calibrationStatus('Calibration not saved: '+e.message);}
  finally{busy=null;render();}
}
async function moveArm(){
  if(busy||over||!pending||physicalAttempted)return false;
  const task={cancelled:false,holdAt:0};busy=task;render();
  try{
    const cal=await checkGamePickup(task),src=cal.points[4].slice(),dst=cellPoint(cal,pending.row,pending.column),useSuction=$('suction').checked;
    let used;
    if($('pickup-stack').checked){
      used=Number($('pickup-used').value);const total=Number($('stack-count').value);
      if(!$('pickup-used').value.trim()||!Number.isInteger(used)||used<0||!Number.isInteger(total)||total<1||total>42||used>=total)throw new Error('Pickup stack empty or invalid. Refill and reconcile Pieces removed and Full stack pieces.');
      src[2]-=used*cal.pieceStepMm;
    }
    const clearance=Math.max(cal.travel,15);
    const srcHigh=above(src,clearance),dstHigh=above(dst,clearance),parkHigh=above(cal.points[4],clearance);
    const lift=await initialLift(task);
    const approach=[lift,...clearanceTraverse(lift,srcHigh),src];
    const transfer=[srcHigh,...clearanceTraverse(srcHigh,dstHigh),dst];
    const returnPath=[dstHigh,...clearanceTraverse(dstHigh,parkHigh)];
    for(const point of [...approach,...transfer,...returnPath]){checkTask(task);await preview(point);checkTask(task);}
    physicalAttempted=true;
    status('Moving to pickup point...');
    await sequence(approach,task);
    if(useSuction){
      checkTask(task);await request('/api/suction',{action:'hold'});task.holdAt=Date.now();checkTask(task);
      await waitMs(600,task);
    }
    if(used!==undefined)$('pickup-used').value=used+1;
    await sequence(transfer,task);
    if(task.holdAt){
      checkTask(task);await request('/api/suction',{action:'release'});task.holdAt=0;checkTask(task);
      await waitMs(700,task);
    }
    const column=pending.column,side=pending.side||turn;
    pending=null;physicalAttempted=false;
    commit(column,side);
    if(!useSuction)status($('status').textContent+' Dry run: arm placement simulated; no disc was picked up.');
    const doneStatus=$('status').textContent;
    await sequence(returnPath,task);
    checkTask(task);
    status(doneStatus);
    return true;
  }catch(e){
    status('Arm turn paused: '+e.message+' Inspect and reconcile the board, pickup stack and Pieces removed; suction may still be holding until its timeout.');
    return false;
  }finally{busy=null;render();}
}
function makeCalibrationInputs(){
  function addRow(idPrefix,labelText,withClear){
    const row=document.createElement('div');row.className='cal-row';
    const title=document.createElement('strong');title.textContent=labelText;row.appendChild(title);
    for(const axis of ['x','y','z']){
      const lab=document.createElement('label');lab.textContent=axis.toUpperCase()+' ';
      const input=document.createElement('input');input.type='number';input.step='0.01';input.id=idPrefix+'-'+axis;lab.appendChild(input);row.appendChild(lab);
    }
    const record=document.createElement('button');record.textContent='Record current';
    record.onclick=async()=>{
      if(busy)return;
      const task={cancelled:false};busy=task;render();
      try{
        const data=await request('/api/xyz-current');checkTask(task);
        if(!Array.isArray(data.estimate)||data.estimate.length!==3||data.estimate.some(n=>typeof n!=='number'||!Number.isFinite(n)))throw new Error('Invalid position returned by controller.');
        data.estimate.forEach((n,j)=>{$(idPrefix+'-'+'xyz'[j]).value=n;});
        calibrationStatus(labelText+' recorded. Check tool-tip alignment and save after completing all positions.');
      }catch(e){calibrationStatus('Could not record '+labelText+': '+e.message);}
      finally{busy=null;render();}
    };
    row.appendChild(record);
    if(withClear){
      const clear=document.createElement('button');clear.textContent='Clear';clear.id=idPrefix+'-clear';
      clear.onclick=()=>{if(busy)return;for(const axis of ['x','y','z'])$(idPrefix+'-'+axis).value='';calibrationStatus('a4 midpoint cleared.');};
      row.appendChild(clear);
    }
    $('calibration').appendChild(row);
  }
  names.forEach((name,i)=>{
    addRow('cal-'+i,name,false);
    if(i===0)addRow('cal-a4','a4 (optional)',true);
  });
}
$('consult').onclick=consult;
$('move').onclick=async()=>{if(await moveArm())await consult();};
$('retry').onclick=()=>{if(!busy&&pending&&physicalAttempted&&confirm('Inspect the arm and board, release any held disc safely, and refill the pickup point before another attempt. Continue?')){physicalAttempted=false;status('Ready for another attempt. Verify the setup before moving.');render();}};
$('done').onclick=async()=>{if(!busy&&pending&&physicalAttempted){const c=pending.column,side=pending.side||turn;pending=null;physicalAttempted=false;commit(c,side);await consult();}};
$('new').onclick=newGame;
$('save').onclick=saveCalibration;
$('load').onclick=()=>{try{const saved=localStorage.getItem(storageKey);if(!saved)throw new Error('No saved calibration in this browser.');writeCalibration(JSON.parse(saved));calibrationStatus('Calibration loaded; verify the physical setup before use.');}catch(e){calibrationStatus('Could not load calibration: '+e.message);}};
$('clear').onclick=()=>{try{localStorage.removeItem(storageKey);calibrationStatus('Saved calibration deleted; current fields are unchanged.');}catch(e){calibrationStatus('Could not delete calibration: '+e.message);}};
$('stop').onclick=()=>{if(busy){busy.cancelled=true;if(busy.abort)busy.abort();}request('/api/stop',{stop:'1'}).then(()=>status('Stop requested. Inspect the arm; suction may still be holding.')).catch(e=>status('Stop request failed: '+e.message+'. Use the physical power switch.'));};
$('release').onclick=()=>{request('/api/suction',{action:'release'}).then(()=>status('Suction release requested.')).catch(e=>status('Suction release failed: '+e.message));};
$('players-export').onclick=()=>{
  try{
    const blob=new Blob([JSON.stringify(playerFile($('include-keys').checked),null,2)+'\n'],{type:'application/json'});
    const url=URL.createObjectURL(blob),link=document.createElement('a');
    link.href=url;link.download='maxarm-connect4-players.json';
    document.body.appendChild(link);link.click();link.remove();URL.revokeObjectURL(url);
    $('players-status').textContent='Player JSON exported.'+($('include-keys').checked?' Contains plain-text API keys: keep private.':' API keys omitted.');
  }catch(e){$('players-status').textContent='Could not export players: '+e.message;}
};
$('players-import-button').onclick=()=>$('players-import').click();
$('players-import').onchange=async()=>{
  if(busy)return;
  const file=$('players-import').files[0];if(!file)return;
  try{
    if(file.size>32768)throw new Error('Player JSON must be at most 32 KB.');
    const data=JSON.parse(await file.text());
    if(busy)throw new Error('A turn started while reading the file; wait and import again.');
    importPlayers(data);$('players-status').textContent='Players imported. Apply with New game; no movement was started.';
  }catch(e){$('players-status').textContent='Could not import players: '+e.message;}
  finally{$('players-import').value='';}
};
makeCalibrationInputs();
makePlayerInputs();
$('pickup-stack').checked=true;
$('row-a-correction').checked=false;
$('stack-count').value='42';
$('piece-step').value='1.5';
newGame(false);
</script>
</body>
</html>)HTML";
