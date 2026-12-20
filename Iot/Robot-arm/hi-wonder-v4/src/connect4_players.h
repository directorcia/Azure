#pragma once

const char CONNECT4_PLAYERS_JS[] PROGMEM = R"JS(
const playerSides=['human','arm'];
const playerColours={human:'Yellow',arm:'Red'};
const playerProviders={
  openai:{name:'OpenAI',model:'gpt-4.1-mini',url:'https://api.openai.com/v1/chat/completions'},
  anthropic:{name:'Anthropic',model:'claude-sonnet-4-6',url:'https://api.anthropic.com/v1/messages'},
  gemini:{name:'Google Gemini',model:'gemini-2.5-flash',url:'https://generativelanguage.googleapis.com/v1beta/models/'},
  deepseek:{name:'DeepSeek',model:'deepseek-chat',url:'https://api.deepseek.com/chat/completions'},
  groq:{name:'Groq',model:'llama-3.3-70b-versatile',url:'https://api.groq.com/openai/v1/chat/completions'},
  xai:{name:'Grok (xAI)',model:'grok-4.5',url:'https://api.x.ai/v1/chat/completions'},
  openrouter:{name:'OpenRouter',model:'openai/gpt-4.1-mini',url:'https://openrouter.ai/api/v1/chat/completions'},
  custom:{name:'Custom (OpenAI-compatible)',model:'llama3.2',url:'http://127.0.0.1:11434/v1/chat/completions'}
};
const engineLevels={beginner:{depth:1,nodes:400},casual:{depth:3,nodes:8000},club:{depth:5,nodes:28000},expert:{depth:7,nodes:70000}};
function playerDefault(side){
  return {controller:side==='human'?'human':'device-gemini',difficulty:'expert',provider:'gemini',model:playerProviders.gemini.model,apiKey:'',endpoint:playerProviders.custom.url};
}
function validatePlayer(raw){
  if(!raw||typeof raw!=='object'||Array.isArray(raw))throw new Error('Each player must be an object.');
  if(!['human','engine','llm','device-gemini'].includes(raw.controller))throw new Error('Unknown player controller.');
  if(!Object.hasOwn(engineLevels,raw.difficulty)||!Object.hasOwn(playerProviders,raw.provider))throw new Error('Unknown difficulty or LLM provider.');
  for(const field of ['model','apiKey','endpoint'])if(typeof raw[field]!=='string'||raw[field].length>(field==='apiKey'?4096:500))throw new Error('Invalid '+field+' setting.');
  if(!raw.model.trim())throw new Error('Enter a model ID.');
  if(raw.provider==='custom'){
    let url;
    try{url=new URL(raw.endpoint);}catch(e){throw new Error('Enter an absolute HTTP(S) custom endpoint.');}
    if(!['http:','https:'].includes(url.protocol)||url.username||url.password||url.hash||url.search)throw new Error('Custom endpoint must be HTTP(S), without credentials, query or fragment.');
  }
  return {controller:raw.controller,difficulty:raw.difficulty,provider:raw.provider,model:raw.model.trim(),apiKey:raw.apiKey.trim(),endpoint:raw.endpoint.trim()};
}
function readPlayers(){
  const players={};
  for(const side of playerSides){
    const raw={};
    for(const field of ['controller','difficulty','provider','model','apiKey','endpoint'])raw[field]=$(side+'-'+field).value;
    players[side]=validatePlayer(raw);
  }
  return players;
}
function playerFile(includeKeys){
  const players=readPlayers();
  if(!includeKeys)for(const side of playerSides)delete players[side].apiKey;
  return {schema:'maxarm-connect4-players-v1',first:$('first').value,players:{yellow:players.human,red:players.arm}};
}
function importPlayers(data){
  if(!data||data.schema!=='maxarm-connect4-players-v1'||!['human','arm'].includes(data.first)||!data.players)throw new Error('Invalid player-settings JSON format.');
  const players={human:validatePlayer({...data.players.yellow,apiKey:data.players.yellow?.apiKey??''}),arm:validatePlayer({...data.players.red,apiKey:data.players.red?.apiKey??''})};
  for(const side of playerSides)for(const [field,value] of Object.entries(players[side]))$(side+'-'+field).value=value;
  $('first').value=data.first;
  for(const side of playerSides)updatePlayerFields(side);
}
function updatePlayerFields(side){
  const controller=$(side+'-controller').value,provider=$(side+'-provider').value;
  $(side+'-engine-fields').hidden=controller!=='engine';
  $(side+'-llm-fields').hidden=controller!=='llm';
  $(side+'-custom-field').hidden=provider!=='custom';
}
function makePlayerInputs(){
  function field(parent,side,name,title,choices){
    const label=document.createElement('label');label.textContent=title+' ';
    const input=document.createElement(choices?'select':'input');input.id=side+'-'+name;
    if(choices)for(const [value,text] of choices){const option=document.createElement('option');option.value=value;option.textContent=text;input.appendChild(option);}
    else{input.type=name==='apiKey'?'password':'text';input.autocomplete='off';input.spellcheck=false;}
    label.appendChild(input);parent.appendChild(label);return input;
  }
  for(const side of playerSides){
    const box=document.createElement('fieldset'),legend=document.createElement('legend');legend.textContent=playerColours[side]+' player';box.appendChild(legend);
    field(box,side,'controller','Player',[['human','Human'],['engine','Built-in AI'],['llm','LLM (API key)'],['device-gemini','Gemini (firmware key)']]).onchange=()=>updatePlayerFields(side);
    const engine=document.createElement('div');engine.id=side+'-engine-fields';engine.className='row';
    field(engine,side,'difficulty','Difficulty',Object.keys(engineLevels).map(level=>[level,level]));box.appendChild(engine);
    const llm=document.createElement('div');llm.id=side+'-llm-fields';llm.className='row';
    field(llm,side,'provider','Provider',Object.entries(playerProviders).map(([id,p])=>[id,p.name])).onchange=()=>{
      $(side+'-model').value=playerProviders[$(side+'-provider').value].model;
      $(side+'-apiKey').value='';updatePlayerFields(side);
    };
    field(llm,side,'model','Model ID');field(llm,side,'apiKey','API key');
    const custom=document.createElement('div');custom.id=side+'-custom-field';
    field(custom,side,'endpoint','Chat completions URL');llm.appendChild(custom);box.appendChild(llm);
    $('players').appendChild(box);
    for(const [name,value] of Object.entries(playerDefault(side)))$(side+'-'+name).value=value;
    updatePlayerFields(side);
  }
}
function parseMoveText(text){
  if(typeof text!=='string')throw new Error('LLM returned no text.');
  let result;
  try{result=JSON.parse(text.trim().replace(/^```(?:json)?\s*/i,'').replace(/\s*```$/,''));}
  catch(e){throw new Error('LLM returned invalid JSON.');}
  const value=result?.column;
  if(!(typeof value==='number'&&Number.isInteger(value)&&value>=1&&value<=7)&&!(typeof value==='string'&&/^[1-7]$/.test(value.trim())))throw new Error('LLM did not return a column 1-7.');
  const column=Number(value)-1;
  if(!legalColumns(board).includes(column))throw new Error('LLM selected a full column.');
  return {column,row:board.findIndex(row=>!row[column]),reason:typeof result.reason==='string'?result.reason.slice(0,300):''};
}
function providerText(provider,data){
  if(provider==='gemini'){
    const candidate=data?.candidates?.[0];
    if(candidate?.finishReason&&candidate.finishReason!=='STOP')throw new Error('Gemini reply stopped: '+candidate.finishReason);
    if(!Array.isArray(candidate?.content?.parts))throw new Error('Gemini returned no candidate text.');
    return candidate.content.parts.filter(part=>!part.thought&&typeof part.text==='string').map(part=>part.text).join('');
  }
  if(provider==='anthropic'){
    if(data?.stop_reason!=='end_turn')throw new Error('Anthropic reply incomplete or blocked.');
    if(!Array.isArray(data.content))throw new Error('Anthropic returned no candidate text.');
    return data.content.filter(part=>part?.type==='text'&&typeof part.text==='string').map(part=>part.text).join('');
  }
  const choice=data?.choices?.[0];
  if(choice?.finish_reason!=='stop')throw new Error('LLM reply incomplete or blocked.');
  return choice.message?.content;
}
function llmRequest(config,prompt){
  const provider=playerProviders[config.provider];
  if(config.provider!=='custom'&&!config.apiKey)throw new Error('Enter an API key for '+provider.name+'.');
  if(config.provider==='groq'&&/^grok-/i.test(config.model))throw new Error('Use Grok (xAI), not Groq, for Grok models.');
  const headers={'Content-Type':'application/json'};
  let url=provider.url,body;
  const schema={type:'object',properties:{column:{type:'integer',enum:legalColumns(board).map(c=>c+1)},reason:{type:'string'}},required:['column','reason'],additionalProperties:false};
  if(config.provider==='gemini'){
    url+=encodeURIComponent(config.model)+':generateContent';headers['x-goog-api-key']=config.apiKey;
    body={contents:[{parts:[{text:prompt}]}],generationConfig:{maxOutputTokens:8192,responseMimeType:'application/json',responseJsonSchema:schema}};
  }else if(config.provider==='anthropic'){
    headers['x-api-key']=config.apiKey;headers['anthropic-version']='2023-06-01';headers['anthropic-dangerous-direct-browser-access']='true';
    body={model:config.model,max_tokens:8192,messages:[{role:'user',content:prompt}],output_config:{format:{type:'json_schema',schema}}};
  }else{
    if(config.provider==='custom')url=config.endpoint;
    if(config.apiKey)headers.Authorization='Bearer '+config.apiKey;
    body={model:config.model,messages:[{role:'user',content:prompt}]};
    body[config.provider==='openai'?'max_completion_tokens':'max_tokens']=4096;
  }
  return {url,options:{method:'POST',headers,body:JSON.stringify(body),credentials:'omit',referrerPolicy:'no-referrer',redirect:'error'}};
}
async function askPlayer(config,prompt,task){
  const {url,options}=llmRequest(config,prompt);
  const controller=new AbortController();task.abort=()=>controller.abort();
  let timedOut=false;
  const timer=setTimeout(()=>{timedOut=true;controller.abort();},60000);
  try{
    checkTask(task);
    const response=await fetch(url,{...options,signal:controller.signal});
    checkTask(task);
    if(!response.ok)throw new Error('Provider HTTP '+response.status+'. Check key, model, quota and endpoint.');
    let data;
    try{data=await response.json();}catch(e){throw new Error('Provider returned invalid JSON.');}
    checkTask(task);
    return parseMoveText(providerText(config.provider,data));
  }catch(e){
    checkTask(task);
    if(timedOut)throw new Error('Provider timed out after 60 seconds.');
    if(e instanceof TypeError)throw new Error('Provider connection failed. Check internet, endpoint and browser CORS/private-network permissions.');
    throw e;
  }finally{clearTimeout(timer);delete task.abort;}
}
async function engineMove(side,level,task){
  const limits=engineLevels[level],b=board.map(row=>row.slice()),order=[3,2,4,1,5,0,6],budget=Symbol('budget');
  let nodes=0,best=order.find(c=>!b[5][c]);
  if(best===undefined)throw new Error('No legal moves.');
  function evaluate(player){
    const other=player==='arm'?'human':'arm',weights=[0,1,8,60];
    let score=b.reduce((sum,row)=>sum+(row[3]===player?4:row[3]===other?-4:0),0);
    for(let r=0;r<6;r++)for(let c=0;c<7;c++)for(const [dr,dc] of [[1,0],[0,1],[1,1],[1,-1]]){
      if(r+3*dr>=6||c+3*dc<0||c+3*dc>=7)continue;
      let mine=0,theirs=0;
      for(let i=0;i<4;i++){const value=b[r+i*dr][c+i*dc];if(value===player)mine++;else if(value===other)theirs++;}
      if(!theirs)score+=weights[mine]||0;
      if(!mine)score-=weights[theirs]||0;
    }
    return score;
  }
  async function search(player,depth,alpha,beta){
    if(++nodes>limits.nodes)throw budget;
    if(nodes%512===0){await new Promise(resolve=>setTimeout(resolve,0));checkTask(task);}
    const moves=order.filter(c=>!b[5][c]);
    if(!moves.length)return 0;
    if(depth===0)return evaluate(player);
    let score=-Infinity;
    for(const c of moves){
      const r=dropDisc(b,c,player);
      let value;
      try{value=won(b,r,c,player)?100000+depth:-await search(player==='arm'?'human':'arm',depth-1,-beta,-alpha);}
      finally{b[r][c]='';}
      score=Math.max(score,value);alpha=Math.max(alpha,value);
      if(alpha>=beta)break;
    }
    return score;
  }
  for(let depth=1;depth<=limits.depth;depth++){
    await new Promise(resolve=>setTimeout(resolve,0));checkTask(task);
    let candidate=best,score=-Infinity;
    try{
      for(const c of order.filter(c=>!b[5][c])){
        const r=dropDisc(b,c,side);
        let value;
        try{value=won(b,r,c,side)?100000+depth:-await search(side==='arm'?'human':'arm',depth-1,-Infinity,-score);}
        finally{b[r][c]='';}
        if(value>score){score=value;candidate=c;}
      }
    }catch(e){if(e!==budget)throw e;break;}
    best=candidate;
    if(score>=100000)break;
  }
  checkTask(task);
  return {column:best,row:board.findIndex(row=>!row[best]),reason:'Built-in '+level+' search ('+nodes+' nodes).'};
}
)JS";
