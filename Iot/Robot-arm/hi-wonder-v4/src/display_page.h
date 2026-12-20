#pragma once

#include <pgmspace.h>

const char DISPLAY_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>MaxArm Connect Four — Live Display</title>
<style>
:root{color-scheme:dark;--bg:#0e1422;--card:#172033;--border:#293652;--text:#f1f5f9;--muted:#94a3b8;--board:#1d4ed8;--board-edge:#1e3a8a;--empty:#0f172a;--yellow:#facc15;--red:#ef4444;--ok:#22c55e;--warn:#f59e0b;--err:#f87171}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.4 system-ui,-apple-system,sans-serif;padding:max(.75rem,env(safe-area-inset-top)) .75rem max(1rem,env(safe-area-inset-bottom))}
.wrap{max-width:480px;margin:0 auto;display:flex;flex-direction:column;gap:.75rem}
.top{display:flex;justify-content:space-between;align-items:center;gap:.5rem}
h1{margin:0;font-size:1.15rem;letter-spacing:-.01em}
.badge{display:inline-flex;align-items:center;gap:.4rem;padding:.25rem .65rem;border-radius:999px;font-size:.8rem;font-weight:700;background:var(--card);border:1px solid var(--border)}
.dot{width:.55rem;height:.55rem;border-radius:50%;background:var(--warn)}
.badge.live .dot{background:var(--ok)}.badge.err .dot{background:var(--err)}
.status-card{background:var(--card);border:1px solid var(--border);border-radius:14px;padding:.85rem 1rem}
.status-main{font-size:1.05rem;font-weight:700;margin:0}
.status-sub{font-size:.88rem;color:var(--muted);margin:.35rem 0 0}
.status-err{font-size:.88rem;color:var(--err);font-weight:600;margin:.4rem 0 0}
.thinking{display:inline-flex;align-items:center;gap:.5rem;margin-top:.45rem;padding:.3rem .65rem;border-radius:999px;background:rgba(59,130,246,.18);border:1px solid #60a5fa;color:#bfdbfe;font-size:.85rem;font-weight:700}
.thinking[hidden]{display:none}
@keyframes spin{to{transform:rotate(360deg)}}
.spinner{width:.85rem;height:.85rem;border-radius:50%;border:2px solid rgba(191,219,254,.35);border-top-color:#60a5fa;animation:spin .8s linear infinite}
.players{display:grid;grid-template-columns:1fr 1fr;gap:.5rem}
.player{background:var(--card);border:2px solid var(--border);border-radius:12px;padding:.55rem .7rem;display:flex;align-items:center;gap:.55rem;min-width:0}
.player.active{border-color:#60a5fa;box-shadow:0 0 0 1px #60a5fa inset}
.disc-icon{width:1.15rem;height:1.15rem;border-radius:50%;flex:none}
.disc-icon.yellow{background:var(--yellow)}.disc-icon.red{background:var(--red)}
.player-info{min-width:0}
.player-name{font-size:.8rem;font-weight:700;text-transform:uppercase;letter-spacing:.04em}
.player-role{font-size:.78rem;color:var(--muted);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.board-card{background:var(--card);border:1px solid var(--border);border-radius:14px;padding:.65rem}
.board-wrap{position:relative}
.board{display:grid;grid-template-columns:1.35rem repeat(7,1fr);gap:5px;background:var(--board);border:2px solid var(--board-edge);border-radius:10px;padding:7px}
.row-label,.col-label{display:flex;align-items:center;justify-content:center;font-weight:700;font-size:.8rem;color:#dbeafe}
.cell{aspect-ratio:1;border-radius:50%;background:var(--empty);border:2px solid var(--board-edge);position:relative}
.cell.human{background:var(--yellow);border-color:#ca8a04}
.cell.arm{background:var(--red);border-color:#b91c1c}
@keyframes pulse{0%,100%{transform:scale(.96);opacity:.85}50%{transform:scale(1.04);opacity:1}}
.cell.pending-human{background:rgba(250,204,21,.45);border:2px dashed var(--yellow);box-shadow:0 0 0 2px rgba(250,204,21,.7);animation:pulse 1.1s ease-in-out infinite}
.cell.pending-arm{background:rgba(239,68,68,.45);border:2px dashed var(--red);box-shadow:0 0 0 2px rgba(239,68,68,.7);animation:pulse 1.1s ease-in-out infinite}
.cell.last{box-shadow:0 0 0 3px #fff}
.cell.win{box-shadow:0 0 0 3px var(--ok),0 0 12px var(--ok)}
.arm-cursor{position:absolute;width:11.5%;aspect-ratio:1;border-radius:50%;pointer-events:none;transform:translate(-50%,-50%);transition:left .42s linear,top .42s linear;z-index:5;border:3px solid #fff;box-shadow:0 4px 14px rgba(0,0,0,.65)}
.arm-cursor.human{background:var(--yellow)}.arm-cursor.arm{background:var(--red)}
.arm-cursor.empty{background:rgba(255,255,255,.22);border-style:dashed}
.cols{display:grid;grid-template-columns:1.35rem repeat(7,1fr);gap:5px;padding:5px 7px 0}
.arm-grid{display:grid;grid-template-columns:repeat(2,1fr);gap:.5rem}
.metric{background:var(--card);border:1px solid var(--border);border-radius:12px;padding:.6rem .75rem}
.metric-label{font-size:.72rem;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);font-weight:700}
.metric-val{font-size:.95rem;font-weight:700;margin-top:.15rem}
.history-card{background:var(--card);border:1px solid var(--border);border-radius:14px;padding:.75rem .9rem}
.history-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:.45rem}
.history-head h2{margin:0;font-size:.9rem;text-transform:uppercase;letter-spacing:.05em;color:var(--muted)}
.history-list{list-style:none;margin:0;padding:0;max-height:11rem;overflow:auto;display:flex;flex-direction:column;gap:.25rem;font-size:.88rem}
.history-list li{display:flex;justify-content:space-between;padding:.3rem .5rem;border-radius:8px;background:rgba(15,23,42,.55)}
.footer{display:flex;justify-content:center;gap:1rem;font-size:.82rem;color:var(--muted);padding-top:.25rem}
.footer a{color:#93c5fd;text-decoration:none}
</style>
</head>
<body>
<div class="wrap">
  <div class="top">
    <h1>MaxArm Connect Four</h1>
    <span id="conn" class="badge"><span class="dot"></span><span id="conn-text">Connecting...</span></span>
  </div>
  <div class="status-card" aria-live="polite">
    <p id="status" class="status-main">Waiting for game updates...</p>
    <div id="thinking" class="thinking" hidden><span class="spinner"></span><span id="thinking-text">Thinking...</span></div>
    <p id="choice" class="status-sub" hidden></p>
    <p id="arm-error" class="status-err" hidden></p>
  </div>
  <div class="players">
    <div id="p-yellow" class="player"><span class="disc-icon yellow"></span><div class="player-info"><div class="player-name">Yellow</div><div id="role-yellow" class="player-role">--</div></div></div>
    <div id="p-red" class="player"><span class="disc-icon red"></span><div class="player-info"><div class="player-name">Red</div><div id="role-red" class="player-role">--</div></div></div>
  </div>
  <div class="board-card">
    <div class="board-wrap">
      <div id="board" class="board" aria-label="Live Connect Four board"></div>
      <div id="arm-cursor" class="arm-cursor empty" hidden aria-hidden="true"></div>
    </div>
    <div id="cols" class="cols" aria-hidden="true"></div>
  </div>
  <div class="arm-grid">
    <div class="metric"><div class="metric-label">Arm</div><div id="arm-state" class="metric-val">--</div></div>
    <div class="metric"><div class="metric-label">Suction</div><div id="suction-state" class="metric-val">--</div></div>
  </div>
  <div class="history-card">
    <div class="history-head"><h2>Moves</h2><span id="move-count" style="font-size:.8rem;color:var(--muted)">0</span></div>
    <ol id="history" class="history-list"></ol>
  </div>
  <div class="footer"><a href="/connect4">Game controls</a><a href="/calibrate">Calibration</a><a href="/">Manual arm</a></div>
</div>
<script>
const $=id=>document.getElementById(id);
const emptyBoard=()=>Array.from({length:6},()=>Array(7).fill(''));
const rowLabel=r=>String.fromCharCode(97+r);

function findWinCells(b){
  const dirs=[[1,0],[0,1],[1,1],[1,-1]];
  for(let r=0;r<6;r++)for(let c=0;c<7;c++){
    const side=b[r][c];if(!side)continue;
    for(const [dr,dc] of dirs){
      const cells=[[r,c]];
      for(let i=1;i<4;i++){
        const y=r+dr*i,x=c+dc*i;
        if(y>=0&&y<6&&x>=0&&x<7&&b[y][x]===side)cells.push([y,x]);else break;
      }
      if(cells.length===4)return new Set(cells.map(([y,x])=>y+','+x));
    }
  }
  return new Set();
}

function renderBoard(board,lastMove,pending){
  const b=Array.isArray(board)&&board.length===6?board:emptyBoard();
  const wins=findWinCells(b);
  const grid=$('board');grid.textContent='';
  for(let r=5;r>=0;r--){
    const lbl=document.createElement('span');lbl.className='row-label';lbl.textContent=rowLabel(r);grid.appendChild(lbl);
    for(let c=0;c<7;c++){
      const cell=document.createElement('div');
      const v=b[r]&&b[r][c]?b[r][c]:'';
      const isPending=!v&&pending&&pending.row===r&&pending.col===c;
      let cls='cell'+(v?' '+v:isPending?' pending-'+pending.side:'');
      if(lastMove&&lastMove.row===r&&lastMove.col===c)cls+=' last';
      if(wins.has(r+','+c))cls+=' win';
      cell.className=cls;
      grid.appendChild(cell);
    }
  }
  const cols=$('cols');
  if(!cols.children.length){
    cols.appendChild(document.createElement('span'));
    for(let c=1;c<=7;c++){const s=document.createElement('span');s.className='col-label';s.textContent=String(c);cols.appendChild(s);}
  }
}

function projectToBoard(xyz,cal){
  if(!Array.isArray(xyz)||xyz.length<2||!cal||!cal.a1||!cal.a7||!cal.f1)return null;
  const rx=cal.a7[0]-cal.a1[0],ry=cal.a7[1]-cal.a1[1];
  const ax=cal.f1[0]-cal.a1[0],ay=cal.f1[1]-cal.a1[1];
  const det=rx*ay-ry*ax;
  if(Math.abs(det)<1e-3)return null;
  const dx=xyz[0]-cal.a1[0],dy=xyz[1]-cal.a1[1];
  const u=(dx*ay-dy*ax)/det,v=(rx*dy-ry*dx)/det;
  const clamp=(n,lo,hi)=>Math.max(lo,Math.min(hi,n));
  const fx=clamp((u*6+0.5)/7,-0.03,1.03);
  const fy=clamp((5.5-v*5)/6,-0.03,1.03);
  return {leftPct:7+fx*91,topPct:3+fy*94};
}

function renderArmCursor(arm,game){
  const el=$('arm-cursor');
  const pos=arm&&arm.moving&&arm.xyz&&game&&game.cal?projectToBoard(arm.xyz,game.cal):null;
  if(!pos){el.hidden=true;return;}
  const carrying=arm.suction==='Holding'||(game&&game.pending&&arm.boardTest);
  const side=carrying&&game&&game.pending?game.pending.side:(carrying&&game?game.turn:'');
  el.className='arm-cursor '+(side||'empty');
  el.style.left=pos.leftPct.toFixed(1)+'%';
  el.style.top=pos.topPct.toFixed(1)+'%';
  el.hidden=false;
}

function renderState(data){
  const game=data&&data.game,arm=data&&data.arm;
  renderBoard(game&&game.board,game&&game.lastMove,game&&game.pending);
  renderArmCursor(arm,game);
  $('role-yellow').textContent=game&&game.players&&game.players.yellow?game.players.yellow:'--';
  $('role-red').textContent=game&&game.players&&game.players.red?game.players.red:'--';
  $('p-yellow').className='player'+(game&&!game.over&&game.turn==='human'?' active':'');
  $('p-red').className='player'+(game&&!game.over&&game.turn==='arm'?' active':'');

  const armText=arm?(arm.boardTest?'Moving ('+arm.point+'/'+arm.total+')':arm.moving?'Moving':'Idle'):'--';
  $('arm-state').textContent=armText;
  $('suction-state').textContent=arm&&arm.suction?arm.suction:'--';

  const errEl=$('arm-error');
  if(arm&&arm.error){errEl.textContent='Controller: '+arm.error;errEl.hidden=false;}
  else{errEl.textContent='';errEl.hidden=true;}

  $('status').textContent=game&&game.status?game.status:(arm&&arm.moving?'Arm is moving...':'Ready — open Game controls to start.');
  const thinkEl=$('thinking');
  if(game&&game.thinking){$('thinking-text').textContent=game.thinking.label||'Thinking...';thinkEl.hidden=false;}
  else{thinkEl.hidden=true;}
  const choiceEl=$('choice');
  if(game&&game.choice){choiceEl.textContent=game.choice;choiceEl.hidden=false;}
  else{choiceEl.textContent='';choiceEl.hidden=true;}

  const history=game&&Array.isArray(game.history)?game.history:[];
  $('move-count').textContent=history.length+' move'+(history.length===1?'':'s');
  const list=$('history');list.textContent='';
  if(!history.length){
    const li=document.createElement('li');li.textContent='No moves yet.';li.style.color='var(--muted)';list.appendChild(li);
  }else{
    for(let i=history.length-1;i>=0;i--){
      const li=document.createElement('li');
      const num=document.createElement('span');num.textContent='#'+(i+1);num.style.color='var(--muted)';
      const move=document.createElement('span');move.textContent=history[i];
      li.appendChild(move);li.appendChild(num);list.appendChild(li);
    }
  }
}

function setConn(state,text){
  $('conn').className='badge'+(state?' '+state:'');
  $('conn-text').textContent=text;
}

let timer=null,inFlight=false,pollMs=1000;
async function poll(){
  if(document.hidden||inFlight)return;
  inFlight=true;
  try{
    const res=await fetch('/api/game-state',{cache:'no-store'});
    if(!res.ok)throw new Error('HTTP '+res.status);
    const data=await res.json();
    renderState(data);
    pollMs=(data&&((data.arm&&data.arm.moving)||(data.game&&data.game.thinking)))?450:1000;
    setConn('live','Live');
  }catch(e){
    pollMs=1000;
    setConn('err','Reconnecting...');
  }finally{
    inFlight=false;
    if(!document.hidden)timer=setTimeout(poll,pollMs);
  }
}
document.addEventListener('visibilitychange',()=>{
  if(document.hidden){if(timer){clearTimeout(timer);timer=null;}}
  else poll();
});
renderBoard(emptyBoard(),null);
poll();
</script>
</body>
</html>)HTML";
