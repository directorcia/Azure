#pragma once

const char ARM_SEQUENCE_JS[] PROGMEM = R"JS(
function checkTask(task){if(task.cancelled)throw new Error('Cancelled; inspect the arm and physical board.');}
function rowACorrectionEnabled(value){
  if(value!==undefined&&typeof value!=='boolean')throw new Error('Invalid row a correction setting.');
  return value===true;
}
function validateOptionalPoint(value,name){
  if(value===undefined||value===null)return null;
  if(!Array.isArray(value)||value.length!==3||value.some(n=>typeof n!=='number'||!Number.isFinite(n)))throw new Error('Invalid XYZ point for '+name+'.');
  return value.slice();
}
function calibratedCellPoint(cal,r,c){
  const u=c/6,v=r/5,p=cal.points;
  const point=[0,1,2].map(i=>p[0][i]*(1-u)*(1-v)+p[1][i]*u*(1-v)+p[2][i]*(1-u)*v+p[3][i]*u*v);
  const a4=validateOptionalPoint(cal.a4,'a4');
  if(a4&&r===0){
    const w=4*u*(1-u);
    for(let i=0;i<3;i++)point[i]+=w*(a4[i]-0.5*(p[0][i]+p[1][i]));
  }
  if(!rowACorrectionEnabled(cal.rowACorrection)||r!==0)return point;
  // Corrections follow the calibrated board's XY axes, not world X/Y or tool Z.
  const right=[0,1].map(i=>p[1][i]-p[0][i]);
  const away=[0,1].map(i=>(p[2][i]-p[0][i])*(1-u)+(p[3][i]-p[1][i])*u);
  const width=Math.hypot(...right),depth=Math.hypot(...away);
  if(width<0.001||depth<0.001)throw new Error('Board corners must define row and column directions for row a correction.');
  const towardArm=[10,10,20,20,20,10,10][c];
  for(let i=0;i<2;i++)point[i]-=5*right[i]/width+towardArm*away[i]/depth;
  return point;
}
function stackPieceCount(value){
  if(typeof value!=='number'||!Number.isInteger(value)||value<1||value>42)throw new Error('Full stack pieces must be an integer from 1 to 42.');
  return value;
}
function pickupStepMm(value){
  if(value===undefined)return 1.5;
  if(typeof value!=='number'||!Number.isFinite(value)||value<0.5||value>5)throw new Error('Pickup drop per piece must be between 0.5 and 5 mm.');
  return value;
}
async function previewPickupStack(cal,count,task,report){
  stackPieceCount(count);
  const step=pickupStepMm(cal.pieceStepMm);
  const top=cal.points[4],clearance=Math.max(cal.travel,15),drop=(count-1)*step;
  for(let removed=count-1;removed>=0;removed--){
    const pickup=[top[0],top[1],top[2]-removed*step];
    for(const raised of [false,true]){
      checkTask(task);
      const point=raised?[pickup[0],pickup[1],pickup[2]+clearance]:pickup;
      report('Checking pickup stack piece '+(removed+1)+' of '+count+(raised?' clearance':' pickup')+'...');
      try{
        await request('/api/xyz-preview',{x:point[0],y:point[1],z:point[2]});
      }catch(e){
        checkTask(task);
        throw new Error('Pickup stack rejected: piece '+(removed+1)+' of '+count+' '+(raised?'clearance':'pickup')+
          ' at XYZ ('+point.map(n=>n.toFixed(2)).join(', ')+'). Starting pickup Z '+top[2].toFixed(2)+
          ' mm must allow '+drop.toFixed(2)+' mm of downward pickup travel. Reposition or raise the pickup support and physically recalibrate; do not just edit Z. '+e.message);
      }
      checkTask(task);
    }
  }
}
async function initialLift(task){
  checkTask(task);
  const data=await request('/api/xyz-current');
  checkTask(task);
  if(!Array.isArray(data.estimate)||data.estimate.length!==3||data.estimate.some(n=>typeof n!=='number'||!Number.isFinite(n)))throw new Error('Current position estimate is unavailable.');
  return [data.estimate[0],data.estimate[1],data.estimate[2]+15];
}
function clearanceTraverse(from,to){
  const height=Math.max(from[2],to[2]),points=[];
  if(from[2]<height)points.push([from[0],from[1],height]);
  points.push([to[0],to[1],height]);
  if(to[2]<height)points.push(to);
  return points;
}
async function waitMs(ms,task){
  const end=Date.now()+ms;
  while(Date.now()<end){checkTask(task);await new Promise(resolve=>setTimeout(resolve,Math.min(100,end-Date.now())));}
  checkTask(task);
}
async function sequence(points,task){
  checkTask(task);
  const token=Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16).padStart(8,'0')).join('');
  const params={action:'start',token,count:points.length};
  points.forEach((point,i)=>'xyz'.split('').forEach((axis,j)=>{params[axis+i]=point[j];}));
  let started=false;
  try{
    await request('/api/board-test',params);started=true;checkTask(task);
    while(true){
      await waitMs(350,task);
      if(task.holdAt&&Date.now()-task.holdAt>=50000)throw new Error('Suction hold approaching its 60-second timeout.');
      const state=await request('/api/board-test',{action:'renew',token});
      checkTask(task);
      if(state.error)throw new Error(state.error);
      if(!state.running){
        if(state.completed!==points.length)throw new Error('Arm stopped before confirming all waypoints.');
        return;
      }
      status('Arm '+state.debug.state+': waypoint '+state.debug.point+'/'+state.debug.total+'.');
    }
  }finally{
    if(started){
      try{await request('/api/board-test',{action:'stop',token});}
      catch(e){throw new Error('Could not send sequence stop: '+e.message+'. Use the physical power switch.');}
    }
  }
}
)JS";
