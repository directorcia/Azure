#pragma once

#include <pgmspace.h>

const char CHECKERS_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>MaxArm Checkers (Gemini)</title>
<style>
body{font-family:sans-serif;max-width:56rem;margin:1rem auto;padding:0 1rem;background:#f7f7f5;color:#1b1b1b}
.topbar{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:.75rem;margin-bottom:.75rem}
.navlink{display:inline-block;padding:.55rem .9rem;background:#fff;border:1px solid #c9c9c4;border-radius:8px;text-decoration:none;color:#1b1b1b;font-weight:600}
.navlink:hover{background:#efefe9}
.card{background:#fff;border:1px solid #d4d4d0;border-radius:8px;padding:1rem;margin:.75rem 0}
.row{display:flex;flex-wrap:wrap;gap:.5rem;align-items:center;margin:.5rem 0}
button,input,select{font:inherit;padding:.5rem .75rem}
.stop{background:#b00020;color:#fff;border:0;border-radius:6px;font-weight:700;padding:.65rem 1.2rem;cursor:pointer}
.primary{background:#1b5e20;color:#fff;border:0;border-radius:6px;font-weight:600;cursor:pointer}
.primary:disabled,button:disabled{opacity:.5;cursor:not-allowed}
.warn{color:#8a2c00;font-weight:600}
.ok{color:#1b5e20;font-weight:600}
.layout{display:grid;grid-template-columns:minmax(280px,420px) 1fr;gap:1rem;align-items:start}
@media(max-width:760px){.layout{grid-template-columns:1fr}}
.board-wrap{display:flex;flex-direction:column;align-items:center}
.board-label{font-size:.85rem;font-weight:600;color:#555;margin:.25rem 0}
.board{display:grid;grid-template-columns:1.4rem repeat(8,1fr);border:2px solid #333;background:#333;gap:1px;width:100%;max-width:410px;user-select:none}
.coord{background:#ecece6;color:#444;font-size:.75rem;font-weight:700;display:flex;align-items:center;justify-content:center;padding:.2rem 0}
.sq{aspect-ratio:1/1;display:flex;align-items:center;justify-content:center;position:relative;cursor:default}
.sq.light{background:#f0d9b5}
.sq.dark{background:#7d5a3b}
.sq.clickable{cursor:pointer}
.sq.sel{outline:3px solid #ffd54f;outline-offset:-3px}
.sq.dest{box-shadow:inset 0 0 0 4px #4caf50;cursor:pointer}
.sq.last{box-shadow:inset 0 0 0 3px #2196f3}
.piece{width:76%;height:76%;border-radius:50%;display:flex;align-items:center;justify-content:center;font-weight:700;font-size:.95rem;box-shadow:0 2px 4px rgba(0,0,0,.4);border:2px solid rgba(255,255,255,.55)}
.piece.arm{background:#c62828;color:#fff}
.piece.human{background:#263238;color:#fff}
.moves-list{max-height:20rem;overflow-y:auto;padding-left:1.3rem;margin:.5rem 0}
.moves-list li{margin:.3rem 0;line-height:1.35}
.gemini-box{background:#f3f7ff;border:1px solid #c5d8ff;border-radius:6px;padding:.65rem .8rem;margin:.5rem 0}
</style>
</head>
<body>
<div class="topbar">
<h1 style="margin:0">MaxArm Checkers (Gemini)</h1>
<div class="row" style="margin:0">
<a class="navlink" href="/">&larr; Calibration &amp; Manual Control</a>
<button id="release-suction">Release suction</button>
<button id="stop" class="stop">STOP ARM</button>
</div>
</div>

<div class="card">
<h2 style="margin-top:0">Board Calibration &amp; Arm Settings</h2>
<p id="cal-status" role="status">Checking saved board corners...</p>
<div class="row">
<label>Import corners file <input id="cal-import" type="file" accept=".json,application/json"></label>
<label>Pick/place Z offset (mm) <input id="pick-z" type="number" min="-30" max="60" step="1" value="0" style="width:4.5rem"></label>
<label>Travel Z offset (mm) <input id="travel-z" type="number" min="0" max="80" step="1" value="30" style="width:4.5rem"></label>
<label><input id="use-suction" type="checkbox" checked> Use suction cup</label>
<label><input id="move-arm" type="checkbox" checked> Move arm physically</label>
</div>
</div>

<div class="layout">
<div class="card board-wrap">
<div class="board-label">Arm side (Row 1 &mdash; Red pieces)</div>
<div id="board" class="board" aria-label="Checkers board"></div>
<div class="board-label">Human side (Row 8 &mdash; Dark pieces)</div>
<p style="font-size:.85rem;color:#555;text-align:center;margin:.4rem 0 0">Click a dark piece on your turn to highlight legal moves, or choose from the move list.</p>
</div>

<div class="card">
<h2 style="margin-top:0">Game &amp; Turn Control</h2>
<div class="row">
<label>First turn <select id="first-turn">
<option value="human" selected>Human goes first</option>
<option value="arm">Arm (Gemini) goes first</option>
</select></label>
<button id="new-game">New game</button>
</div>
<p id="turn-banner" style="font-size:1.05rem;font-weight:700;margin:.5rem 0"></p>
<p id="game-status" role="status">Ready to play.</p>
<div id="gemini-box" class="gemini-box" style="display:none"></div>

<div id="human-controls">
<div class="row">
<label>Your legal move <select id="human-move" style="min-width:11rem"></select></label>
<button id="submit-human" class="primary">Submit my move</button>
</div>
</div>

<div class="row">
<button id="ask-gemini" disabled>Consult Gemini &amp; move arm</button>
<button id="retry-arm" style="display:none">Retry arm move</button>
<button id="complete-arm" style="display:none">Mark move done on board</button>
</div>

<details open>
<summary>Arm &amp; Gemini diagnostics</summary>
<p id="diag-text" style="font-size:.9rem;margin:.4rem 0">Idle.</p>
<textarea id="diag-log" rows="7" readonly style="width:100%;box-sizing:border-box;font-family:monospace;font-size:.82rem"></textarea>
</details>

<h3>Move History</h3>
<ol id="move-history" class="moves-list"></ol>
</div>
</div>

<script>
const boardStorageKey='maxarm-board-corners-v1';
const cornerNames=['A1','H1','A8','H8'];
let boardCorners=null;
let board=[];
let turn='human';
let gameOver=false;
let selectedSq=null;
let lastMove=null;
let moveHistory=[];
let pendingArmMove=null;
let busyTask=null;

const calStatus=document.getElementById('cal-status');
const turnBanner=document.getElementById('turn-banner');
const gameStatus=document.getElementById('game-status');
const geminiBox=document.getElementById('gemini-box');
const diagText=document.getElementById('diag-text');
const diagLogEl=document.getElementById('diag-log');
let diagLines=[];
function logDiag(msg){
  diagText.textContent=msg;
  diagLines.push(new Date().toLocaleTimeString()+' | '+msg);
  diagLines=diagLines.slice(-80);
  diagLogEl.value=diagLines.join('\n');
  diagLogEl.scrollTop=diagLogEl.scrollHeight;
}
const humanMoveSelect=document.getElementById('human-move');
const moveHistoryEl=document.getElementById('move-history');

async function request(path,params){
  const options=params?{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-MaxArm-Request':'1'},body:new URLSearchParams(params)}:{cache:'no-store'};
  const response=await fetch(path,options);
  const data=await response.json();
  if(!response.ok)throw new Error(data.error||'Request failed');
  return data;
}

function sqName(r,c){return String.fromCharCode(65+c)+(r+1);}
function owner(p){return p==='a'||p==='A'?'arm':p==='h'||p==='H'?'human':null;}
function isKing(p){return p==='A'||p==='H';}
function cloneBoard(b){return b.map(r=>r.slice());}

function initBoard(){
  board=Array.from({length:8},()=>Array(8).fill(''));
  for(let r=0;r<3;r++)for(let c=0;c<8;c++)if((r+c)%2===0)board[r][c]='a';
  for(let r=5;r<8;r++)for(let c=0;c<8;c++)if((r+c)%2===0)board[r][c]='h';
}

function dirsFor(p){
  if(isKing(p))return [[-1,-1],[-1,1],[1,-1],[1,1]];
  return p==='a'?[[1,-1],[1,1]]:[[-1,-1],[-1,1]];
}

function findJumps(b,r,c,p,path,captured){
  const opp=owner(p)==='arm'?'human':'arm';
  const results=[];
  for(const [dr,dc] of dirsFor(p)){
    const mr=r+dr,mc=c+dc,lr=r+2*dr,lc=c+2*dc;
    if(lr<0||lr>7||lc<0||lc>7)continue;
    if(owner(b[mr][mc])!==opp||b[lr][lc]!=='')continue;
    if(captured.some(([cr,cc])=>cr===mr&&cc===mc))continue;
    const nb=cloneBoard(b);
    nb[r][c]='';nb[mr][mc]='';
    const kinged=(p==='a'&&lr===7)||(p==='h'&&lr===0);
    const np=kinged?p.toUpperCase():p;
    nb[lr][lc]=np;
    const nextPath=[...path,[lr,lc]];
    const nextCap=[...captured,[mr,mc]];
    if(kinged){
      results.push({path:nextPath,captured:nextCap,kinged:true});
    }else{
      const further=findJumps(nb,lr,lc,np,nextPath,nextCap);
      if(further.length)results.push(...further);
      else results.push({path:nextPath,captured:nextCap,kinged:false});
    }
  }
  return results;
}

function legalMoves(side){
  const jumps=[],slides=[];
  for(let r=0;r<8;r++)for(let c=0;c<8;c++){
    const p=board[r][c];
    if(owner(p)!==side)continue;
    const j=findJumps(board,r,c,p,[[r,c]],[]);
    if(j.length){jumps.push(...j);continue;}
    if(!jumps.length){
      for(const [dr,dc] of dirsFor(p)){
        const nr=r+dr,nc=c+dc;
        if(nr<0||nr>7||nc<0||nc>7||board[nr][nc]!=='')continue;
        const kinged=(p==='a'&&nr===7)||(p==='h'&&nr===0);
        slides.push({path:[[r,c],[nr,nc]],captured:[],kinged});
      }
    }
  }
  const list=jumps.length?jumps:slides;
  return list.map(m=>{
    const sep=m.captured.length?'x':'-';
    const key=m.path.map(([r,c])=>sqName(r,c)).join(sep);
    const label=m.path.map(([r,c])=>sqName(r,c)).join(m.captured.length?' \u00d7 ':' \u2192 ')+(m.kinged?' (King)':'');
    return {...m,key,label};
  });
}

function applyMove(move){
  const [sr,sc]=move.path[0];
  const [er,ec]=move.path[move.path.length-1];
  const p=board[sr][sc];
  board[sr][sc]='';
  for(const [cr,cc] of move.captured)board[cr][cc]='';
  board[er][ec]=move.kinged?p.toUpperCase():p;
  lastMove={from:[sr,sc],to:[er,ec]};
}

function boardAscii(){
  let lines=['   A B C D E F G H'];
  for(let r=0;r<8;r++){
    let row=(r+1)+'  ';
    for(let c=0;c<8;c++){
      const p=board[r][c];
      row+=(p||( (r+c)%2===0?'.':' ' ))+' ';
    }
    lines.push(row.trimEnd());
  }
  return lines.join('\n');
}

function squarePointAt(row,col,zOffset){
  const u=col/7,v=row/7;
  return boardCorners.A1.map((_,i)=>Number(((1-u)*(1-v)*boardCorners.A1[i]+u*(1-v)*boardCorners.H1[i]+(1-u)*v*boardCorners.A8[i]+u*v*boardCorners.H8[i]+(i===2?zOffset:0)).toFixed(2)));
}

function loadSavedCorners(){
  try{
    const raw=localStorage.getItem(boardStorageKey);
    if(!raw){
      calStatus.innerHTML='<span class="warn">No saved corners in this browser.</span> Save corners on <a href="/">Calibration &amp; Manual Control</a> or import a corners JSON file below.';
      boardCorners=null;return;
    }
    const saved=JSON.parse(raw);
    if(!saved||saved.version!==1||!saved.corners||cornerNames.some(n=>!Array.isArray(saved.corners[n])||saved.corners[n].length!==3)){
      throw new Error('Invalid saved corner data.');
    }
    boardCorners=saved.corners;
    calStatus.innerHTML='<span class="ok">Calibrated corners loaded:</span> '+cornerNames.map(n=>n+' ['+boardCorners[n].map(v=>v.toFixed(1)).join(', ')+']').join(' | ');
  }catch(e){
    boardCorners=null;
    calStatus.innerHTML='<span class="warn">Could not read saved corners:</span> '+e.message;
  }
}

document.getElementById('cal-import').onchange=async ev=>{
  const file=ev.target.files[0];
  if(!file)return;
  try{
    if(file.size>4096)throw new Error('File too large (max 4096 bytes).');
    const saved=JSON.parse(await file.text());
    if(!saved||saved.version!==1||!saved.corners||cornerNames.some(n=>!Array.isArray(saved.corners[n])||saved.corners[n].length!==3||saved.corners[n].some(v=>typeof v!=='number'||!Number.isFinite(v)))){
      throw new Error('Invalid corners JSON.');
    }
    boardCorners=saved.corners;
    localStorage.setItem(boardStorageKey,JSON.stringify({version:1,corners:boardCorners}));
    loadSavedCorners();
  }catch(e){calStatus.innerHTML='<span class="warn">Import failed:</span> '+e.message;}
  ev.target.value='';
};

function updateControls(){
  const blocked=!!busyTask;
  const moves=turn==='human'&&!gameOver?legalMoves('human'):[];
  document.getElementById('new-game').disabled=blocked;
  document.getElementById('first-turn').disabled=blocked;
  document.getElementById('cal-import').disabled=blocked;
  ['pick-z','travel-z','use-suction','move-arm'].forEach(id=>document.getElementById(id).disabled=blocked);
  humanMoveSelect.disabled=blocked||gameOver||turn!=='human'||!moves.length;
  document.getElementById('submit-human').disabled=humanMoveSelect.disabled;
  document.getElementById('ask-gemini').disabled=blocked||gameOver||turn!=='arm'||!!pendingArmMove;
  const retryBtn=document.getElementById('retry-arm');
  retryBtn.style.display=pendingArmMove?'inline-block':'none';
  retryBtn.disabled=blocked;
  const completeBtn=document.getElementById('complete-arm');
  completeBtn.style.display=pendingArmMove?'inline-block':'none';
  completeBtn.disabled=blocked;
}

function renderBoard(){
  const el=document.getElementById('board');
  el.innerHTML='';
  const humanMoves=turn==='human'&&!gameOver&&!busyTask?legalMoves('human'):[];
  const destMap=new Map();
  if(selectedSq){
    for(const m of humanMoves){
      if(m.path[0][0]===selectedSq[0]&&m.path[0][1]===selectedSq[1]){
        const [er,ec]=m.path[m.path.length-1];
        destMap.set(er+','+ec,m);
      }
    }
  }
  const planned=pendingArmMove?pendingArmMove.move:null;
  const corner=document.createElement('div');corner.className='coord';el.appendChild(corner);
  for(let c=7;c>=0;c--){
    const h=document.createElement('div');h.className='coord';h.textContent=String.fromCharCode(65+c);el.appendChild(h);
  }
  for(let r=0;r<8;r++){
    const rl=document.createElement('div');rl.className='coord';rl.textContent=String(r+1);el.appendChild(rl);
    for(let c=7;c>=0;c--){
      const sq=document.createElement('div');
      const dark=(r+c)%2===0;
      sq.className='sq '+(dark?'dark':'light');
      sq.title=sqName(r,c);
      if(lastMove&&((lastMove.from[0]===r&&lastMove.from[1]===c)||(lastMove.to[0]===r&&lastMove.to[1]===c)))sq.classList.add('last');
      if(planned&&((planned.path[0][0]===r&&planned.path[0][1]===c)||(planned.path[planned.path.length-1][0]===r&&planned.path[planned.path.length-1][1]===c)))sq.classList.add('sel');
      if(selectedSq&&selectedSq[0]===r&&selectedSq[1]===c)sq.classList.add('sel');
      const destMove=destMap.get(r+','+c);
      if(destMove){
        sq.classList.add('dest');
        sq.onclick=()=>{
          humanMoveSelect.value=destMove.key;
          selectedSq=null;
          gameStatus.textContent='Selected '+destMove.label+'. Click "Submit my move" to play it.';
          renderBoard();
        };
      }else if(turn==='human'&&!gameOver&&!busyTask&&owner(board[r][c])==='human'&&humanMoves.some(m=>m.path[0][0]===r&&m.path[0][1]===c)){
        sq.classList.add('clickable');
        sq.onclick=()=>{selectedSq=[r,c];renderBoard();};
      }
      const p=board[r][c];
      if(p){
        const disc=document.createElement('div');
        disc.className='piece '+owner(p);
        disc.textContent=isKing(p)?'\u265b':'';
        sq.appendChild(disc);
      }
      el.appendChild(sq);
    }
  }
}

function renderMoveSelect(){
  humanMoveSelect.innerHTML='';
  if(gameOver||turn!=='human')return;
  const moves=legalMoves('human');
  for(const m of moves){
    const opt=document.createElement('option');
    opt.value=m.key;opt.textContent=m.label;
    humanMoveSelect.appendChild(opt);
  }
}

function renderHistory(){
  moveHistoryEl.innerHTML='';
  moveHistory.forEach(item=>{
    const li=document.createElement('li');
    li.innerHTML='<strong>'+item.who+':</strong> '+item.label+(item.captured.length?' <em>(captured '+item.captured.join(', ')+')</em>':'')+(item.reason?' &mdash; '+item.reason:'');
    moveHistoryEl.appendChild(li);
  });
  moveHistoryEl.scrollTop=moveHistoryEl.scrollHeight;
}

function checkGameOver(){
  const nextMoves=legalMoves(turn);
  if(!nextMoves.length){
    gameOver=true;
    const winner=turn==='human'?'Arm (Gemini)':'Human';
    turnBanner.textContent='Game over — '+winner+' wins!';
    gameStatus.textContent=(turn==='human'?'Human':'Arm')+' has no legal moves remaining.';
    return true;
  }
  turnBanner.textContent=turn==='human'?'Your turn (Human — dark pieces)':'Arm\'s turn (Gemini — red pieces)';
  return false;
}

async function waitTaskMs(ms,task){
  const end=Date.now()+ms;
  while(Date.now()<end){
    if(task.cancelled||document.hidden)throw new Error('Cancelled.');
    await new Promise(r=>setTimeout(r,Math.min(100,end-Date.now())));
  }
}

async function runBoardSequence(label,points,task){
  const token=Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16).padStart(8,'0')).join('');
  try{
    const params={action:'start',token,count:points.length};
    points.forEach((sq,i)=>['x','y','z'].forEach((a,n)=>params[a+i]=sq.point[n]));
    const started=await request('/api/board-test',params);
    diagText.textContent=label+': '+started.debug.state;
    while(!task.cancelled&&!document.hidden){
      await new Promise(r=>setTimeout(r,350));
      if(task.cancelled||document.hidden)break;
      const state=await request('/api/board-test',{action:'renew',token});
      const d=state.debug;
      diagText.textContent=label+' | '+d.state+' | pt '+d.point+'/'+d.total+' | seg '+d.segment.join(',')+' | fb '+d.feedback.map(v=>v===null?'--':v).join(',')+(d.reason?' | '+d.reason:'');
      if(task.cancelled)break;
      if(state.error)throw new Error(state.error);
      if(!state.running){
        if(state.completed!==points.length)throw new Error('Arm stopped before confirming all waypoints.');
        return;
      }
    }
    throw new Error('Cancelled.');
  }finally{
    try{await request('/api/board-test',{action:'stop',token});}catch(e){}
  }
}

async function executePhysicalMove(move,task){
  if(!document.getElementById('move-arm').checked){
    diagText.textContent='Physical arm movement disabled (move-arm unchecked).';
    return;
  }
  if(!boardCorners)throw new Error('No calibrated board corners loaded. Save corners on the main page or import a JSON file.');
  const pickZ=Number(document.getElementById('pick-z').value.trim());
  const travelZ=Number(document.getElementById('travel-z').value.trim());
  if(!Number.isFinite(pickZ)||pickZ<-30||pickZ>60)throw new Error('Pick/place Z offset must be between -30 and 60 mm.');
  if(!Number.isFinite(travelZ)||travelZ<0||travelZ>80)throw new Error('Travel Z offset must be between 0 and 80 mm.');
  if(travelZ<=pickZ)throw new Error('Travel Z offset must be greater than Pick/place Z offset.');
  const useSuction=document.getElementById('use-suction').checked;
  const [sr,sc]=move.path[0];
  const [er,ec]=move.path[move.path.length-1];
  const fromName=sqName(sr,sc),toName=sqName(er,ec);
  const srcHover={name:'above '+fromName,point:squarePointAt(sr,sc,travelZ)};
  const srcPick={name:'pick '+fromName,point:squarePointAt(sr,sc,pickZ)};
  const dstHover={name:'above '+toName,point:squarePointAt(er,ec,travelZ)};
  const dstPick={name:'place '+toName,point:squarePointAt(er,ec,pickZ)};
  logDiag('Preflighting 4 waypoints for '+fromName+' -> '+toName+' (pickZ='+pickZ+', travelZ='+travelZ+', suction='+useSuction+')...');
  for(const wp of [srcHover,srcPick,dstHover,dstPick]){
    if(task.cancelled||document.hidden)throw new Error('Cancelled.');
    gameStatus.textContent='Checking arm reach for '+wp.name+'...';
    await request('/api/xyz-preview',{x:wp.point[0],y:wp.point[1],z:wp.point[2]});
  }
  logDiag('All 4 waypoints passed reachability check.');
  let holdingPiece=false;
  try{
    gameStatus.textContent='Arm moving to pick '+fromName+'...';
    await runBoardSequence('Pick '+fromName,[srcHover,srcPick],task);
    if(useSuction){
      gameStatus.textContent='Engaging suction at '+fromName+'...';
      await request('/api/suction',{action:'hold'});
      holdingPiece=true;
      await waitTaskMs(600,task);
    }
    gameStatus.textContent='Arm carrying piece '+fromName+' to '+toName+'...';
    await runBoardSequence('Carry '+fromName+' -> '+toName,[srcHover,dstHover,dstPick],task);
    if(useSuction){
      gameStatus.textContent='Releasing piece on '+toName+'...';
      await request('/api/suction',{action:'release'});
      holdingPiece=false;
      await waitTaskMs(700,task);
    }
    gameStatus.textContent='Arm lifting clear above '+toName+'...';
    await runBoardSequence('Clear '+toName,[dstHover],task);
  }catch(e){
    if(holdingPiece)throw new Error(e.message+' Suction is still holding; click "Release suction" when safe.');
    throw e;
  }
}

function buildGeminiPrompt(moves){
  const recent=moveHistory.slice(-10).map((m,i)=>(i+1)+'. '+m.who+': '+m.key).join('\n')||'None yet';
  return [
    'You are playing 8x8 American Checkers as the Arm (pieces "a" and kings "A"), starting on rows 1-3 and moving toward row 8.',
    'The Human plays pieces "h" and kings "H", starting on rows 6-8 and moving toward row 1.',
    'Current board (rows 1-8, columns A-H, "." is an empty dark square):',
    boardAscii(),
    'Recent moves:\n'+recent,
    'Your legal moves right now (you MUST choose EXACTLY ONE from this list):',
    moves.map(m=>m.key).join(', '),
    'Respond ONLY with JSON: {"move":"<exact move from list>","reason":"<brief 1-sentence reason>"}'
  ].join('\n\n');
}

function parseGeminiReply(data,moves){
  const cand=data&&data.candidates&&data.candidates[0];
  const finish=cand&&cand.finishReason?cand.finishReason:'unknown';
  const usage=data&&data.usageMetadata?data.usageMetadata:{};
  const model=data&&data.modelVersion?data.modelVersion:'unknown';
  logDiag('Gemini meta: model='+model+', finishReason='+finish+', promptTokens='+(usage.promptTokenCount??'?')+', thoughtTokens='+(usage.thoughtsTokenCount??0)+', outputTokens='+(usage.candidatesTokenCount??'?'));
  const parts=cand&&cand.content&&cand.content.parts;
  if(!Array.isArray(parts))throw new Error('Unexpected Gemini response format (finishReason='+finish+').');
  let text='';
  for(const part of parts){if(!part.thought&&part.text)text+=part.text;}
  logDiag('Gemini raw text: '+text.replace(/\s+/g,' ').slice(0,220));
  text=text.trim().replace(/^```json\s*/i,'').replace(/```$/,'').trim();
  let parsed;
  try{parsed=JSON.parse(text);}
  catch(e){throw new Error('Could not parse Gemini JSON (finishReason='+finish+'): '+text.slice(0,120));}
  const rawMove=String(parsed.move||'').trim().toUpperCase().replace(/\s+/g,'');
  const norm=s=>s.toUpperCase().replace(/[^A-H1-8]/g,'-');
  const chosen=moves.find(m=>m.key.toUpperCase()===rawMove||norm(m.key)===norm(rawMove));
  if(!chosen)throw new Error('Gemini returned illegal move "'+rawMove+'".');
  return {move:chosen,reason:String(parsed.reason||'').trim()};
}

async function runArmTurn(existingChoice){
  if(busyTask||gameOver||turn!=='arm')return;
  const moves=legalMoves('arm');
  if(!moves.length){checkGameOver();updateControls();return;}
  const task={cancelled:false,moving:false};busyTask=task;updateControls();
  try{
    let choice=existingChoice;
    if(!choice){
      gameStatus.textContent='Consulting Gemini for the arm\'s move...';
      geminiBox.style.display='block';
      geminiBox.textContent='Waiting for Gemini...';
      const prompt=buildGeminiPrompt(moves);
      const t0=Date.now();
      logDiag('Sending '+moves.length+' legal moves to /api/checkers-move ('+prompt.length+' chars)...');
      const data=await request('/api/checkers-move',{prompt});
      logDiag('Received Gemini response in '+(Date.now()-t0)+' ms.');
      if(task.cancelled)throw new Error('Cancelled.');
      choice=parseGeminiReply(data,moves);
      pendingArmMove=choice;
      geminiBox.innerHTML='<strong>Gemini chose:</strong> '+choice.move.label+(choice.reason?'<br><em>'+choice.reason+'</em>':'');
      logDiag('Selected legal move: '+choice.move.key+(choice.reason?' — '+choice.reason:''));
      renderBoard();
    }
    task.moving=true;
    await executePhysicalMove(choice.move,task);
    task.moving=false;
    finishArmMove(choice);
  }catch(e){
    logDiag('ERROR: '+e.message);
    if(!pendingArmMove){
      geminiBox.style.display='block';
      geminiBox.innerHTML='<span class="warn">Gemini / turn error:</span> '+e.message;
    }
    gameStatus.textContent='Arm turn paused: '+e.message+(pendingArmMove?' Click "Retry arm move" after checking the arm, or "Mark move done on board".':' Click "Consult Gemini & move arm" to try again.');
  }finally{
    if(busyTask===task)busyTask=null;
    updateControls();renderBoard();
  }
}

function finishArmMove(choice){
  pendingArmMove=null;
  applyMove(choice.move);
  const caps=choice.move.captured.map(([r,c])=>sqName(r,c));
  moveHistory.push({who:'Arm (Gemini)',key:choice.move.key,label:choice.move.label,captured:caps,reason:choice.reason});
  renderHistory();
  turn='human';
  selectedSq=null;
  const notes=[];
  if(caps.length)notes.push('Remove captured human piece(s) from '+caps.join(', ')+'.');
  if(choice.move.kinged)notes.push('Crown the arm piece on '+sqName(...choice.move.path[choice.move.path.length-1])+'.');
  if(!checkGameOver()){
    gameStatus.textContent='Arm moved '+choice.move.label+'. '+(notes.length?notes.join(' ')+' ':'')+'Make your move on the board, then enter it below.';
  }
  logDiag('Board updated: arm moved '+choice.move.key+'.');
  renderMoveSelect();renderBoard();updateControls();
}

document.getElementById('submit-human').onclick=()=>{
  if(busyTask||gameOver||turn!=='human')return;
  const moves=legalMoves('human');
  const chosen=moves.find(m=>m.key===humanMoveSelect.value);
  if(!chosen){gameStatus.textContent='Select a legal move first.';return;}
  applyMove(chosen);
  const caps=chosen.captured.map(([r,c])=>sqName(r,c));
  moveHistory.push({who:'Human',key:chosen.key,label:chosen.label,captured:caps,reason:''});
  logDiag('Human submitted: '+chosen.key);
  renderHistory();
  turn='arm';
  selectedSq=null;
  renderMoveSelect();renderBoard();
  if(!checkGameOver())runArmTurn(null);
  else updateControls();
};

document.getElementById('ask-gemini').onclick=()=>runArmTurn(null);
document.getElementById('retry-arm').onclick=()=>{if(pendingArmMove)runArmTurn(pendingArmMove);};
document.getElementById('complete-arm').onclick=()=>{if(!busyTask&&pendingArmMove)finishArmMove(pendingArmMove);};
document.getElementById('stop').onclick=()=>{
  if(busyTask)busyTask.cancelled=true;
  logDiag('Stop button pressed.');
  request('/api/stop',{stop:'1'}).catch(()=>{});
};
document.getElementById('release-suction').onclick=()=>{
  logDiag('Manual suction release requested.');
  request('/api/suction',{action:'release'}).then(()=>logDiag('Suction released (pump off).')).catch(e=>logDiag('Release failed: '+e.message));
};
document.addEventListener('visibilitychange',()=>{if(document.hidden&&busyTask&&busyTask.moving){busyTask.cancelled=true;logDiag('Tab hidden during arm movement; stopping.');}});

function startNewGame(){
  if(busyTask)return;
  initBoard();
  turn=document.getElementById('first-turn').value;
  gameOver=false;selectedSq=null;lastMove=null;moveHistory=[];pendingArmMove=null;
  geminiBox.style.display='none';geminiBox.textContent='';
  renderHistory();checkGameOver();renderMoveSelect();renderBoard();updateControls();
  gameStatus.textContent=turn==='human'?'New game started. Make your move on the physical board, then select and submit it here.':'New game started. Click "Consult Gemini & move arm" for the arm\'s opening move.';
}

document.getElementById('new-game').onclick=startNewGame;
loadSavedCorners();
startNewGame();
</script>
</body>
</html>
)HTML";
