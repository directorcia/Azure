const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const page = fs.readFileSync(path.join(__dirname, '..', 'src', 'connect4_page.h'), 'utf8');
const script = page.match(/<script>([\s\S]*?)<\/script>/)[1];
const sequence = fs.readFileSync(path.join(__dirname, '..', 'src', 'arm_sequence.h'), 'utf8').match(/R"JS\(([\s\S]*?)\)JS"/)[1];
const players = fs.readFileSync(path.join(__dirname, '..', 'src', 'connect4_players.h'), 'utf8').match(/R"JS\(([\s\S]*?)\)JS"/)[1];
const validCalibration = {points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30,rowACorrection:false};

function setup(handler) {
  const elements = new Map(), calls = [], published = [], storage = new Map();
  let now = 0, count = 0;
  function element(id = '') {
    let elementId = id;
    let value = id === 'first' ? 'human' : id === 'travel' ? '30' : '';
    let textContent = '';
    return {
      get id() { return elementId; }, set id(v) { elementId = v; elements.set(v, this); },
      get value() { return value; }, set value(v) { value = String(v); },
      get textContent() { return textContent; },
      set textContent(v) { textContent = v; if (v === '') this.children.length = 0; },
      checked: false, disabled: false, children: [],
      appendChild(child) { this.children.push(child); },
      setAttribute(name, value) { this[name] = value; },
    };
  }
  const document = {
    hidden: false,
    getElementById(id) {
      if (!elements.has(id)) elements.set(id, element(id));
      return elements.get(id);
    },
    createElement() { return element(); },
    addEventListener() {},
  };
  const context = vm.createContext({
    document, console, URLSearchParams, Uint32Array, URL, Blob, AbortController, TypeError,
    crypto: {getRandomValues: a => { a.fill(123); return a; }},
    Date: {now: () => now},
    setTimeout: (callback, ms) => { if (ms < 60000) { now += ms; queueMicrotask(callback); } return 1; },
    clearTimeout() {},
    confirm: () => true,
    localStorage: {
      getItem: key => storage.get(key) ?? null,
      setItem: (key, value) => storage.set(key, value),
      removeItem: key => storage.delete(key),
    },
    fetch: async (url, options) => {
      const params = Object.fromEntries(new URLSearchParams(options?.body));
      if (url === '/api/game-state') {
        published.push(JSON.parse(params.state));
        return {ok: true, status: 200, json: async () => ({ok: true})};
      }
      calls.push({url, params, options});
      if (handler) {
        const override = await handler(url, params, context);
        if (override) return {ok: override.ok !== false, status: 400, json: async () => override.data};
      }
      if (url === '/api/board-test' && params.action === 'start') count = Number(params.count);
      const data = url === '/api/xyz-current'
        ? {estimate: [90, 90, 10]}
        : url === '/api/board-test' && params.action === 'renew'
        ? {running: false, completed: count, debug: {}}
        : url === '/api/connect4-move'
          ? {candidates: [{content: {parts: [{text: '{"column":4,"reason":"centre"}'}]}}]}
          : {ok: true};
      return {ok: true, status: 200, json: async () => data};
    },
  });
  vm.runInContext(sequence, context);
  vm.runInContext(players, context);
  vm.runInContext(script, context);
  document.getElementById('suction');
  return {context, calls, published, elements, run: source => vm.runInContext(source, context)};
}

test('gravity, full columns, and win directions', () => {
  const {run} = setup();
  assert.equal(run("dropDisc(board, 2, 'human')"), 0);
  assert.equal(run("dropDisc(board, 2, 'arm')"), 1);
  run("for(let i=0;i<4;i++)dropDisc(board,2,'human')");
  assert.equal(run('legalColumns(board).includes(2)'), false);
  assert.throws(() => run("dropDisc(board,2,'arm')"), /full/);
  assert.throws(() => run("dropDisc(board,-1,'arm')"), /Invalid/);
  for (const cells of [
    [[0,0],[0,1],[0,2],[0,3]],
    [[0,0],[1,0],[2,0],[3,0]],
    [[0,0],[1,1],[2,2],[3,3]],
    [[0,3],[1,2],[2,1],[3,0]],
  ]) {
    const encoded = JSON.stringify(cells);
    assert.equal(run(`(()=>{const b=emptyBoard(),cells=${encoded}; for(const [r,c] of cells)b[r][c]='arm';return won(b,cells[1][0],cells[1][1],'arm');})()`), true);
  }
  assert.equal(run("won(emptyBoard(),0,0,'arm')"), false);
});

test('full board with no winning final move ends as draw', () => {
  const {run, elements} = setup();
  run(`board = [
    ['human','human','arm','arm','human','human','arm'],
    ['arm','arm','human','human','arm','arm','human'],
    ['human','human','arm','arm','human','human','arm'],
    ['arm','arm','human','human','arm','arm','human'],
    ['human','human','arm','arm','human','human','arm'],
    ['arm','arm','human','human','arm','arm','']
  ]; commit(6,'human')`);
  assert.equal(run('over'), true);
  assert.match(elements.get('status').textContent, /Draw/);
});

test('Gemini reply must choose a legal column', () => {
  const {run} = setup();
  assert.equal(run(`parseReply({candidates:[{content:{parts:[{text:'{"column":4}'}]}}]}).column`), 3);
  assert.equal(run(`parseReply({candidates:[{content:{parts:[{text:'{"column":"7"}'}]}}]}).column`), 6);
  run("for(let i=0;i<6;i++)dropDisc(board,3,'human')");
  assert.throws(() => run(`parseReply({candidates:[{content:{parts:[{text:'{"column":4}'}]}}]})`), /full/);
  for (const value of ['0','8','"A"','4.5','true']) {
    assert.throws(() => run(`parseReply({candidates:[{content:{parts:[{text:'{"column":${value}}'}]}}]})`), /1-7/);
  }
});

test('board shows row letters and numbered columns in physical order', async () => {
  const {elements, run} = setup();
  const cells = elements.get('board').children;
  assert.equal(cells.length, 48);
  assert.equal(cells[0].textContent, 'f');
  assert.equal(cells[1].title, 'f1 empty');
  assert.equal(cells[7].title, 'f7 empty');
  assert.equal(cells[40].textContent, 'a');
  assert.equal(cells[41].title, 'a1 empty');
  assert.equal(cells[47].title, 'a7 empty');
  assert.deepEqual(elements.get('columns').children.slice(1).map(button => button.textContent), ['1','2','3','4','5','6','7']);
  assert.ok(page.indexOf('id="board"') < page.indexOf('id="columns"'));
  const prompt = run('promptForMove()');
  assert.match(prompt, /Columns: 1 2 3 4 5 6 7/);
  assert.match(prompt, /f \. \. \. \. \. \. \.[\s\S]*a \. \. \. \. \. \. \./);
  await run("humanMove(6)");
  assert.match(elements.get('history').children[0].textContent, /a7/);
});

test('selecting a physical cell records a legal human move', async () => {
  const {elements, run} = setup();
  const cell = elements.get('board').children.find(item => item.title === 'a4 empty');
  assert.equal(cell.disabled, false);
  assert.equal(cell['aria-label'], 'a4 empty');
  await cell.onclick();
  assert.equal(run('board[0][3]'), 'human');
  assert.equal(run('turn'), 'arm');
  assert.match(elements.get('history').children[0].textContent, /a4/);
  assert.equal(elements.get('board').children.find(item => item.title === 'b4 empty').disabled, true);
});

test('selecting a non-lowest cell warns without recording a move', async () => {
  const {elements, run} = setup();
  await elements.get('board').children.find(item => item.title === 'b4 empty').onclick();
  assert.equal(run('board[1][3]'), '');
  assert.equal(run('board[0][3]'), '');
  assert.equal(run('turn'), 'human');
  assert.match(elements.get('status').textContent, /lowest empty cell.*a4/i);
  run("board[0][3]='arm'; render()");
  const occupied = elements.get('board').children.find(item => item.title === 'a4 red');
  assert.equal(occupied.disabled, true);
  await elements.get('board').children.find(item => item.title === 'b4 empty').onclick();
  assert.equal(run('board[1][3]'), 'human');
});

test('calibration interpolates 7 by 6 corner centres', () => {
  const {run} = setup();
  run('var cal={points:[[0,0,1],[60,0,2],[0,50,3],[60,50,4],[20,20,0]],travel:30,rowACorrection:false}');
  assert.equal(run('JSON.stringify(cellPoint(cal,0,0))'), '[0,0,1]');
  assert.equal(run('JSON.stringify(cellPoint(cal,5,6))'), '[60,50,4]');
  assert.equal(run('JSON.stringify(cellPoint(cal,2,3))'), '[30,20,2.3]');
});

test('recording a human move consults Gemini, runs pickup and placement, and advances automatically', async () => {
  const {run, calls, elements} = setup();
  run('writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30})');
  elements.get('suction').checked = true;
  await elements.get('board').children.find(item => item.title === 'a1 empty').onclick();
  assert.equal(run('board[0][0]'), 'human');
  assert.equal(run('board[0][3]'), 'arm');
  assert.equal(run('turn'), 'human');
  assert.equal(run('pending'), null);
  assert.equal(elements.get('done').disabled, true);
  assert.equal(elements.get('move').disabled, true);
  assert.equal(calls.filter(c => c.url === '/api/connect4-move').length, 1);
  const previews = calls.slice(calls.findIndex(c => c.url === '/api/xyz-current') + 1).filter(c => c.url === '/api/xyz-preview');
  assert.deepEqual(previews[0].params, {x:'90', y:'90', z:'25'});
  const starts = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start');
  assert.deepEqual(starts.map(c => Number(c.params.count)), [4,3,2]);
  assert.deepEqual([starts[0].params.x0, starts[0].params.y0, starts[0].params.z0], ['90','90','25']);
  assert.deepEqual([starts[2].params.x1, starts[2].params.y1, starts[2].params.z1], ['110','80','40']);
  assert.deepEqual(calls.filter(c => c.url === '/api/suction').map(c => c.params.action), ['hold', 'release']);
});

test('arm-first game automatically completes a simulated move with suction off', async () => {
  const {run, calls, elements} = setup();
  run('writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30})');
  elements.get('first').value = 'arm';
  await elements.get('new').onclick();
  assert.equal(run('board[0][3]'), 'arm');
  assert.equal(run('turn'), 'human');
  assert.match(elements.get('status').textContent, /Dry run/);
  assert.equal(calls.some(c => c.url === '/api/suction'), false);
});

test('winning human move does not consult Gemini or move the arm', async () => {
  const {run, calls} = setup();
  run("board[0][0]='human'; board[0][1]='human'; board[0][2]='human'");
  await run('humanMove(3)');
  assert.equal(run('over'), true);
  assert.equal(calls.length, 0);
});

test('failed Gemini consultation pauses and can be retried without repeating the human move', async () => {
  let fail = true;
  const {run, calls, elements} = setup(async url => {
    if (url === '/api/connect4-move' && fail) return {ok: false, data: {error: 'Gemini unavailable'}};
  });
  run('writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30})');
  await run('humanMove(0)');
  assert.match(elements.get('status').textContent, /Gemini turn paused.*unavailable/);
  assert.equal(run('turn'), 'arm');
  assert.equal(elements.get('consult').disabled, false);
  assert.equal(calls.some(c => c.url === '/api/board-test'), false);
  fail = false;
  await elements.get('consult').onclick();
  assert.equal(run('history.length'), 2);
  assert.equal(run('turn'), 'human');
});

test('stopping while Gemini responds prevents automatic movement', async () => {
  const {run, calls, elements} = setup(async (url, params, context) => {
    if (url === '/api/connect4-move') vm.runInContext('busy.cancelled=true', context);
  });
  run(`writeCalibration(${JSON.stringify(validCalibration)})`);
  await run('humanMove(0)');
  assert.equal(run('pending'), null);
  assert.equal(run('turn'), 'arm');
  assert.match(elements.get('status').textContent, /Cancelled/);
  assert.equal(calls.some(c => c.url === '/api/board-test'), false);
});

  test('human vs human records either colour without consulting a provider or moving the arm', async () => {
    const {run, calls, elements} = setup();
    elements.get('arm-controller').value = 'human';
    await run('newGame()');
    await run('humanMove(2)');
    assert.equal(run('turn'), 'arm');
    assert.equal(elements.get('board').children.find(cell => cell.title === 'a4 empty').disabled, false);
    await run('humanCellMove(0,3)');
    assert.equal(run('board[0][3]'), 'arm');
    assert.equal(run('turn'), 'human');
    assert.equal(calls.length, 0);
  });

  test('either colour can use local AI to win or block without changing the board during search', async () => {
    for (const side of ['human', 'arm']) {
      for (const block of [false, true]) {
        const {run, calls} = setup();
        const pieces = block ? side === 'human' ? 'arm' : 'human' : side;
        run(`board[0][0]='${pieces}';board[0][1]='${pieces}';board[0][2]='${pieces}'`);
        const before = run('JSON.stringify(board)');
        const move = await run(`engineMove('${side}','casual',{cancelled:false})`);
        assert.equal(move.column, 3);
        assert.equal(run('JSON.stringify(board)'), before);
        assert.equal(calls.length, 0);
      }
    }
  });

  test('local AI avoids full columns and yields for cancellation', async () => {
    const {run} = setup();
    run("for(let r=0;r<6;r++)board[r][3]=r%2?'human':'arm'");
    const move = await run("engineMove('arm','expert',{cancelled:false})");
    assert.notEqual(move.column, 3);
    await assert.rejects(run("engineMove('human','expert',{cancelled:true})"), /Cancelled/);
  });

  test('computer vs computer plays both colours to completion with descending stack pickups', async () => {
    const {run, calls, elements} = setup();
    run('writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30})');
    for (const side of ['human', 'arm']) {
      elements.get(side + '-controller').value = 'engine';
      elements.get(side + '-difficulty').value = 'beginner';
    }
    await elements.get('new').onclick();
    assert.equal(run('over'), true);
    assert.ok(run('history.length') >= 7);
    assert.equal(run('board.flat().filter(cell=>cell==="human").length'), Math.ceil(run('history.length') / 2));
    assert.equal(run('board.flat().filter(cell=>cell==="arm").length'), Math.floor(run('history.length') / 2));
    const starts = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start');
    const pickups = starts.filter((_, i) => i % 3 === 0).map(call => {
      const last = Number(call.params.count) - 1;
      return Number(call.params['z' + last]);
    });
    assert.equal(pickups.length, run('history.length'));
    assert.deepEqual(pickups, pickups.map((_, i) => 10 - 1.5 * i));
    assert.equal(Number(elements.get('pickup-used').value), pickups.length);
    assert.equal(calls.some(c => c.url === '/api/connect4-move'), false);
  });

  test('empty stack pauses continuous play without consuming or committing another disc', async () => {
    const {run, calls, elements} = setup();
    run('writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30})');
    for (const side of ['human', 'arm']) {
      elements.get(side + '-controller').value = 'engine';
      elements.get(side + '-difficulty').value = 'beginner';
    }
    elements.get('stack-count').value = '1';
    await run('newGame()');
    assert.equal(run('history.length'), 1);
    assert.equal(run('turn'), 'arm');
    assert.equal(run('over'), false);
    assert.equal(calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start').length, 3);
    assert.match(elements.get('status').textContent, /stack empty/i);
    assert.equal(elements.get('move').disabled, false);
  });

  test('player JSON round trips both colours, optionally excludes keys, and imports atomically without motion', () => {
    const {run, elements, calls} = setup();
    elements.get('human-controller').value = 'engine';
    elements.get('arm-controller').value = 'llm';
    elements.get('arm-apiKey').value = 'test-key-not-real';
    elements.get('first').value = 'arm';
    const config = run('JSON.stringify(playerFile(true))');
    elements.get('arm-apiKey').value = '';
    run(`importPlayers(JSON.parse(${JSON.stringify(config)}))`);
    assert.equal(elements.get('arm-apiKey').value, 'test-key-not-real');
    assert.equal(elements.get('human-controller').value, 'engine');
    assert.equal(elements.get('first').value, 'arm');
    assert.equal(run('playerFile(false).players.red.apiKey'), undefined);
    assert.equal(run('localStorage.getItem("test-key-not-real")'), null);
    const invalid = JSON.parse(config);
    invalid.players.yellow.model = 'changed';
    invalid.players.red.provider = 'unknown';
    assert.throws(() => run(`importPlayers(${JSON.stringify(invalid)})`), /Unknown/);
    assert.notEqual(elements.get('human-model').value, 'changed');
    assert.equal(calls.length, 0);
    run('importPlayers(playerFile(false))');
    assert.equal(elements.get('arm-apiKey').value, '');
  });

  test('changing provider resets the model and clears its old key', () => {
    const {elements} = setup();
    elements.get('arm-apiKey').value = 'test-key-not-real';
    elements.get('arm-provider').value = 'openai';
    elements.get('arm-provider').onchange();
    assert.equal(elements.get('arm-apiKey').value, '');
    assert.equal(elements.get('arm-model').value, 'gpt-4.1-mini');
  });

  test('provider request formats and responses support every advertised LLM', async () => {
    const providers = ['openai', 'anthropic', 'gemini', 'deepseek', 'groq', 'xai', 'openrouter', 'custom'];
    for (const provider of providers) {
      const {run, calls} = setup(async url => {
        if (!url.startsWith('http')) return;
        const data = provider === 'gemini'
          ? {candidates: [{finishReason: 'STOP', content: {parts: [{text: '{"column":2,"reason":"test"}'}]}}]}
          : provider === 'anthropic'
          ? {stop_reason: 'end_turn', content: [{type: 'text', text: '{"column":2,"reason":"test"}'}]}
          : {choices: [{finish_reason: 'stop', message: {content: '{"column":2,"reason":"test"}'}}]};
        return {data};
      });
      const move = await run(`askPlayer({...playerDefault('arm'),provider:'${provider}',model:'test-model',apiKey:'test-key-not-real'},promptForMove(),{cancelled:false})`);
      assert.equal(move.column, 1);
      assert.equal(calls.length, 1);
      const {url, options} = calls[0], body = JSON.parse(options.body);
      assert.equal(url.includes('test-key-not-real'), false);
      assert.equal(options.credentials, 'omit');
      assert.equal(options.redirect, 'error');
      if (provider === 'gemini') {
        assert.match(url, /test-model:generateContent$/);
        assert.equal(options.headers['x-goog-api-key'], 'test-key-not-real');
        assert.deepEqual(body.generationConfig.responseJsonSchema.properties.column.enum, [1,2,3,4,5,6,7]);
      } else if (provider === 'anthropic') {
        assert.equal(options.headers['anthropic-dangerous-direct-browser-access'], 'true');
        assert.equal(body.max_tokens, 8192);
      } else {
        assert.equal(options.headers.Authorization, 'Bearer test-key-not-real');
        assert.equal(body.model, 'test-model');
        assert.equal(body[provider === 'openai' ? 'max_completion_tokens' : 'max_tokens'], 4096);
      }
    }
  });

  test('provider errors, blocked or truncated replies and illegal choices never move or expose a key', async () => {
    for (const response of [
      {ok: false, data: {error: {message: 'test-key-not-real'}}},
      {data: {choices: [{finish_reason: 'length', message: {content: '{"column":2}'}}]}},
      {data: {choices: [{finish_reason: 'stop', message: {content: '{"column":9}'}}]}},
      {data: {choices: [{finish_reason: 'stop', message: {content: 'not JSON'}}]}},
    ]) {
      const {run, calls, elements} = setup(async url => url.startsWith('http') ? response : undefined);
      elements.get('arm-controller').value = 'llm';
      elements.get('arm-provider').value = 'openai';
      elements.get('arm-apiKey').value = 'test-key-not-real';
      run(`writeCalibration(${JSON.stringify(validCalibration)})`);
      await run('newGame()');
      await run('humanMove(0)');
      assert.equal(run('history.length'), 1);
      assert.equal(run('turn'), 'arm');
      assert.equal(run('pending'), null);
      assert.match(elements.get('status').textContent, /paused/);
      assert.doesNotMatch(elements.get('status').textContent, /test-key-not-real/);
      assert.equal(calls.some(c => c.url === '/api/board-test'), false);
    }
  });

  test('custom endpoints reject embedded credentials and non-HTTP URLs; only custom permits a missing key', () => {
    const {run} = setup();
    for (const endpoint of ['file:///private', 'https://key@host/path', 'https://host/path?key=secret']) {
      assert.throws(() => run(`validatePlayer({...playerDefault('arm'),provider:'custom',endpoint:${JSON.stringify(endpoint)}})`), /endpoint/i);
    }
    assert.throws(() => run("llmRequest(playerDefault('arm'),'test')"), /API key/);
    assert.equal(run("llmRequest({...playerDefault('arm'),provider:'custom'},'test').options.headers.Authorization"), undefined);
    assert.throws(() => run("llmRequest({...playerDefault('arm'),provider:'groq',model:'grok-test',apiKey:'test'},'test')"), /Grok/);
  });

  test('stopping an external request aborts it and prevents movement', async () => {
    let aborted = false;
    const {run, calls, elements, context} = setup(async url => {
      if (url.startsWith('http')) {
        const signal = calls.at(-1).options.signal;
        signal.addEventListener('abort', () => { aborted = true; });
        vm.runInContext("$('stop').onclick()", context);
        return {data: {choices: [{finish_reason: 'stop', message: {content: '{"column":2}'}}]}};
      }
    });
    elements.get('arm-controller').value = 'llm';
    elements.get('arm-provider').value = 'openai';
    elements.get('arm-apiKey').value = 'test-key-not-real';
    run(`writeCalibration(${JSON.stringify(validCalibration)})`);
    await run('newGame()');
    await run('humanMove(0)');
    assert.equal(aborted, true);
    assert.equal(run('pending'), null);
    assert.equal(calls.some(c => c.url === '/api/board-test'), false);
  });
test('failed preview or cancellation does not start movement or advance game', async () => {
  for (const cancel of [false, true]) {
    const {run, calls} = setup(async (url, params, context) => {
      if (url === '/api/xyz-preview') {
        if (cancel) vm.runInContext('busy.cancelled=true', context);
        else return {ok: false, data: {error: 'unreachable'}};
      }
    });
    run(`writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30});
         turn='arm'; pending={column:0,row:0,reason:''}`);
    await run('moveArm()');
    assert.equal(calls.some(c => c.url === '/api/board-test'), false);
    assert.equal(run('board[0][0]'), '');
  }
});

test('suction failure pauses without placing or advancing the disc', async () => {
  const {run, calls, elements} = setup(async (url, params) => {
    if (url === '/api/board-test' && params.action === 'start' && params.count === '3')
      return {ok: false, data: {error: 'motion rejected'}};
  });
  run(`writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30});
       turn='arm'; pending={column:0,row:0,reason:''}`);
  elements.get('suction').checked = true;
  await run('moveArm()');
  assert.deepEqual(calls.filter(c => c.url === '/api/suction').map(c => c.params.action), ['hold']);
  assert.equal(run('board[0][0]'), '');
  assert.match(elements.get('status').textContent, /suction may still be holding/i);
  assert.equal(elements.get('move').disabled, true);
  assert.equal(elements.get('retry').disabled, false);
});

test('continuous play rejects fixed-height pickup rather than running without replenishment', async () => {
  const {run, calls, elements} = setup();
  elements.get('human-controller').value = 'engine';
  elements.get('arm-controller').value = 'engine';
  elements.get('pickup-stack').checked = false;
  await run('newGame()');
  assert.match(elements.get('status').textContent, /requires stacked pickup/);
  assert.equal(calls.length, 0);
});

test('provider timeout and blocked structured responses pause without selecting a move', async () => {
  for (const [provider, data] of [
    ['gemini', {candidates: [{finishReason: 'MAX_TOKENS', content: {parts: [{text: '{"column":2}'}]}}]}],
    ['anthropic', {stop_reason: 'max_tokens', content: [{type: 'text', text: '{"column":2}'}]}],
  ]) {
    const {run} = setup(async () => ({data}));
    await assert.rejects(run(`askPlayer({...playerDefault('arm'),provider:'${provider}',apiKey:'test'},'test',{cancelled:false})`), /stopped|incomplete/);
  }
  const {run, calls, context} = setup(async () => new Promise((resolve, reject) => {
    calls.at(-1).options.signal.addEventListener('abort', () => reject(new Error('aborted')));
  }));
  context.setTimeout = callback => { queueMicrotask(callback); return 1; };
  await assert.rejects(run("askPlayer({...playerDefault('arm'),apiKey:'test'},'test',{cancelled:false})"), /timed out after 60 seconds/);
});

test('a reachable starting pickup is rejected before a game when the last piece would be too low', async () => {
  const {run, calls, elements} = setup((url, params) =>
    url === '/api/xyz-preview' && Number(params.z) < 19
      ? {ok:false, data:{error:'Invalid, unreachable, or out-of-limit XYZ target.'}} : undefined);
  const cal = {...validCalibration, points:validCalibration.points.slice(), stackCount:10};
  cal.points[4] = [-130.28,-197.88,31.39];
  run(`writeCalibration(${JSON.stringify(cal)})`);
  await run('newGame()');
  assert.match(elements.get('status').textContent, /Cannot start game: Pickup stack rejected: piece 10 of 10 pickup/);
  assert.match(elements.get('status').textContent, /17\.89.*13\.50 mm of downward pickup travel/);
  assert.equal(calls.some(c => c.url === '/api/connect4-move' || c.url === '/api/board-test'), false);
  assert.equal(run('history.length'), 0);
  assert.equal(elements.get('cal-4-z').value, '31.39');
});

test('all stack pickup and clearance heights are checked, and changed settings invalidate the result', async () => {
  const {run, calls, elements} = setup();
  run(`writeCalibration(${JSON.stringify({...validCalibration, stackCount:3})})`);
  await run('newGame()');
  const previews = () => calls.filter(c => c.url === '/api/xyz-preview');
  assert.deepEqual(previews().map(c => Number(c.params.z)), [7,37,8.5,38.5,10,40]);
  await run('checkGamePickup({cancelled:false})');
  assert.equal(previews().length, 6);
  elements.get('cal-4-z').value = '20';
  await run('checkGamePickup({cancelled:false})');
  assert.equal(previews().length, 12);
  assert.equal(Number(previews()[6].params.z), 17);
  elements.get('stack-count').value = '4';
  await run('checkGamePickup({cancelled:false})');
  assert.equal(previews().length, 20);
  elements.get('travel').value = '5';
  await run('checkGamePickup({cancelled:false})');
  assert.equal(Number(previews()[21].params.z), 30.5);
});

test('unsafe pickup stack cannot be saved or bypassed by retrying an imported calibration', async () => {
  const {run, calls, elements} = setup((url, params) =>
    url === '/api/xyz-preview' && Number(params.z) === 7
      ? {ok:false, data:{error:'lowest pickup unreachable'}} : undefined);
  run(`writeCalibration(${JSON.stringify({...validCalibration, stackCount:3})})`);
  await elements.get('save').onclick();
  assert.equal(run('localStorage.getItem(storageKey)'), null);
  assert.match(elements.get('cal-status').textContent, /Pickup stack rejected.*lowest pickup unreachable/);
  run("pending={column:0,row:0,side:'arm',reason:''}; turn='arm'");
  await elements.get('move').onclick();
  assert.equal(calls.some(c => c.url === '/api/board-test'), false);
  assert.equal(run('board[0][0]'), '');
});

test('cancelling stack validation prevents game start and fixed-height pickup checks only one height', async () => {
  const cancelled = setup((url, params, context) => {
    if(url === '/api/xyz-preview') vm.runInContext('busy.cancelled=true', context);
  });
  cancelled.run(`writeCalibration(${JSON.stringify(validCalibration)})`);
  await cancelled.run('newGame()');
  assert.match(cancelled.elements.get('status').textContent, /Cannot start game: Cancelled/);
  assert.equal(cancelled.calls.length, 1);
  const fixed = setup();
  fixed.run(`writeCalibration(${JSON.stringify(validCalibration)})`);
  fixed.elements.get('pickup-stack').checked = false;
  await fixed.run('newGame()');
  assert.deepEqual(fixed.calls.map(c => Number(c.params.z)), [10,40]);
});

test('measured corrections shift only row a in XY and leave every other row and height unchanged', () => {
  const {run} = setup();
  run('var cal={points:[[100,100,10],[160,100,16],[100,150,20],[160,150,26],[110,80,10]],travel:30,rowACorrection:true}');
  for (let r=0;r<6;r++)for(let c=0;c<7;c++){
    const point=JSON.parse(run(`JSON.stringify(cellPoint(cal,${r},${c}))`));
    const toward=[10,10,20,20,20,10,10][c];
    const expected=[100+10*c-(r===0?5:0),100+10*r-(r===0?toward:0),10+c+2*r];
    point.forEach((value,i)=>assert.ok(Math.abs(value-expected[i])<1e-9,`cell ${r},${c} axis ${i}`));
  }
});

test('row a corrections follow a rotated board rather than world axes', () => {
  const {run} = setup();
  run('var cal={points:[[100,100,10],[100,160,10],[50,100,10],[50,160,10],[110,80,10]],travel:30,rowACorrection:true}');
  assert.equal(run('JSON.stringify(cellPoint(cal,0,0))'), '[110,95,10]');
  assert.equal(run('JSON.stringify(cellPoint(cal,0,3))'), '[120,125,10]');
  assert.equal(run('JSON.stringify(cellPoint(cal,1,3))'), '[90,130,10]');
  run('cal.points[1]=cal.points[0]');
  assert.throws(()=>run('cellPoint(cal,0,0)'),/corners must define/);
});

test('game arm placement and its previews use the corrected row a target', async () => {
  const {run,calls} = setup();
  run(`writeCalibration(${JSON.stringify({...validCalibration,rowACorrection:true})}); turn='arm'; pending={column:2,row:0,side:'arm',reason:''}`);
  await run('moveArm()');
  const starts=calls.filter(c=>c.url==='/api/board-test'&&c.params.action==='start');
  const placement=starts[1].params,last=Number(placement.count)-1;
  assert.deepEqual([placement['x'+last],placement['y'+last],placement['z'+last]],['115','80','10']);
  assert.deepEqual([starts[2].params.x0,starts[2].params.y0,starts[2].params.z0],['115','80','40']);
  assert.ok(calls.some(c=>c.url==='/api/xyz-preview'&&c.params.x==='115'&&c.params.y==='80'&&c.params.z==='10'));
  assert.equal(run('board[0][2]'),'arm');
});

test('row a correction setting survives saved calibration and defaults to off for old files', () => {
  const {run,elements} = setup();
  run(`writeCalibration(${JSON.stringify({...validCalibration,rowACorrection:true})})`);
  assert.equal(run('readCalibration().rowACorrection'),true);
  run('writeCalibration(JSON.parse(JSON.stringify(readCalibration())))');
  assert.equal(elements.get('row-a-correction').checked,true);
  run('var saved=readCalibration(); delete saved.rowACorrection; writeCalibration(saved)');
  assert.equal(run('readCalibration().rowACorrection'),false);
  assert.throws(()=>run("writeCalibration({...saved,rowACorrection:'true'})"),/Invalid row a/);
});

test('game save previews at least 15 mm clearance and loads travelMm-only calibrations', async () => {
  const {run, elements, calls} = setup();
  run(`writeCalibration({points:${JSON.stringify(validCalibration.points)},travelMm:5,stackCount:1,rowACorrection:false})`);
  assert.equal(elements.get('travel').value, '5');
  await elements.get('save').onclick();
  const cellHighs = calls.filter(c => c.url === '/api/xyz-preview' && Number(c.params.x) === 100 && Number(c.params.y) === 100).map(c => Number(c.params.z));
  assert.deepEqual(cellHighs, [10, 25]);
});

test('optional a4 midpoint curves row a through a1, a4, a7 without changing rows b-f', () => {
  const {run, elements} = setup();
  const cal = {...validCalibration, a4: [130, 85, 12]};
  run(`writeCalibration(${JSON.stringify(cal)})`);
  assert.deepEqual(JSON.parse(run('JSON.stringify(readCalibration().a4)')), [130, 85, 12]);
  assert.deepEqual(JSON.parse(run('JSON.stringify(cellPoint(readCalibration(),0,0))')), [100, 100, 10]);
  assert.deepEqual(JSON.parse(run('JSON.stringify(cellPoint(readCalibration(),0,3))')), [130, 85, 12]);
  assert.deepEqual(JSON.parse(run('JSON.stringify(cellPoint(readCalibration(),0,6))')), [160, 100, 10]);
  const a3 = JSON.parse(run('JSON.stringify(cellPoint(readCalibration(),0,2))'));
  assert.ok(Math.abs(a3[0] - 120) < 1e-9);
  assert.ok(Math.abs(a3[1] - (100 - 15 * 8 / 9)) < 1e-9);
  assert.ok(Math.abs(a3[2] - (10 + 2 * 8 / 9)) < 1e-9);
  // Row b (r=1) must remain strictly unchanged.
  assert.deepEqual(JSON.parse(run('JSON.stringify(cellPoint(readCalibration(),1,3))')), [130, 110, 10]);
  // Partial a4 entry is rejected; clearing removes a4 cleanly.
  elements.get('cal-a4-z').value = '';
  assert.throws(() => run('readCalibration()'), /all three finite XYZ/);
  elements.get('cal-a4-clear').onclick();
  assert.equal(run('readCalibration().a4'), undefined);
  assert.deepEqual(JSON.parse(run('JSON.stringify(cellPoint(readCalibration(),0,3))')), [130, 100, 10]);
});

test('game page publishes live state snapshots without exposing API keys', async () => {
  const {run, published, elements} = setup();
  elements.get('arm-controller').value = 'llm';
  elements.get('arm-provider').value = 'openai';
  elements.get('arm-apiKey').value = 'secret-test-key';
  elements.get('human-controller').value = 'human';
  run(`writeCalibration(${JSON.stringify(validCalibration)})`);
  await run('newGame()');
  run("commit(2, 'human')");
  const latest = published.at(-1);
  assert.equal(latest.board[0][2], 'human');
  assert.deepEqual(latest.lastMove, {row: 0, col: 2, side: 'human'});
  assert.equal(latest.players.yellow, 'Human');
  assert.match(latest.players.red, /OpenAI/);
  assert.equal(JSON.stringify(published).includes('secret-test-key'), false);
});

test('mobile display page renders live board, highlights wins, and shows arm state', async () => {
  const displayHtml = fs.readFileSync(path.join(__dirname, '..', 'src', 'display_page.h'), 'utf8');
  const displayScript = displayHtml.match(/<script>([\s\S]*?)<\/script>/)[1];
  const elements = new Map();
  function element(id = '') {
    let textContent = '';
    return {
      id, className: '', hidden: false, style: {}, children: [],
      get textContent() { return textContent; },
      set textContent(v) { textContent = v; if (v === '') this.children.length = 0; },
      appendChild(child) { this.children.push(child); },
    };
  }
  const board = Array.from({length: 6}, () => Array(7).fill(''));
  for (let c = 0; c < 4; c++) board[0][c] = 'arm';
  const payload = {
    game: {
      board, turn: 'arm', over: true,
      lastMove: {row: 0, col: 3, side: 'arm'},
      pending: {row: 1, col: 3, side: 'arm'},
      cal: {a1: [100, 100], a7: [160, 100], f1: [100, 150]},
      status: 'Red wins!',
      choice: 'Red selected column 4 (cell a4).',
      players: {yellow: 'Human', red: 'Built-in AI (expert)'},
      history: ['Yellow: a1', 'Red: a4'],
    },
    arm: {moving: true, suction: 'Holding', boardTest: true, point: 2, total: 3, state: 'Moving', xyz: [130, 125, 40], error: ''},
  };
  const ctx = vm.createContext({
    document: {
      hidden: false,
      getElementById(id) { if (!elements.has(id)) elements.set(id, element(id)); return elements.get(id); },
      createElement() { return element(); },
      addEventListener() {},
    },
    setTimeout: () => 1,
    clearTimeout() {},
    fetch: async () => ({ok: true, status: 200, json: async () => payload}),
  });
  vm.runInContext(displayScript, ctx);
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(elements.get('status').textContent, 'Red wins!');
  assert.equal(elements.get('arm-state').textContent, 'Moving (2/3)');
  assert.equal(elements.get('suction-state').textContent, 'Holding');
  assert.equal(elements.get('role-red').textContent, 'Built-in AI (expert)');
  assert.equal(elements.get('move-count').textContent, '2 moves');
  assert.equal(elements.get('history').children[0].children[0].textContent, 'Red: a4');
  const winCells = elements.get('board').children.filter(el => el.className.includes('win'));
  assert.equal(winCells.length, 4);
  const lastCells = elements.get('board').children.filter(el => el.className.includes('last'));
  assert.equal(lastCells.length, 1);
  const pendingCells = elements.get('board').children.filter(el => el.className.includes('pending-arm'));
  assert.equal(pendingCells.length, 1);
  const cursor = elements.get('arm-cursor');
  assert.equal(cursor.hidden, false);
  assert.equal(cursor.className, 'arm-cursor arm');
  assert.match(cursor.style.left, /%$/);
  assert.match(cursor.style.top, /%$/);
});

test('hiding the browser tab during a move does not abort mid-transfer or leave suction holding', async () => {
  const {run, calls, elements, context} = setup(async url => {
    if (url === '/api/suction') context.document.hidden = true;
  });
  run(`writeCalibration(${JSON.stringify(validCalibration)}); turn='arm'; pending={column:3,row:0,side:'arm',reason:''}`);
  elements.get('suction').checked = true;
  await run('moveArm()');
  assert.deepEqual(calls.filter(c => c.url === '/api/suction').map(c => c.params.action), ['hold', 'release']);
  assert.equal(run('board[0][3]'), 'arm');
  assert.equal(run('pending'), null);
});

test('LLM choice is shown on the board and published to /display before arm movement starts', async () => {
  let seenChoiceBeforeMotion = '';
  let seenPendingCellBeforeMotion = false;
  let seenPublishedPending = null;
  const {run, published, elements} = setup(async url => {
    if (url === '/api/board-test' && !seenChoiceBeforeMotion) {
      seenChoiceBeforeMotion = elements.get('choice').textContent;
      const a4 = elements.get('board').children.find(el => el.title === 'a4 empty');
      seenPendingCellBeforeMotion = !!a4 && a4.className.includes('pending-arm');
      seenPublishedPending = published.at(-1)?.pending || null;
    }
  });
  run(`writeCalibration(${JSON.stringify(validCalibration)})`);
  await run('humanMove(0)');
  assert.match(seenChoiceBeforeMotion, /Red selected column 4 \(cell a4\)\. centre/);
  assert.equal(seenPendingCellBeforeMotion, true);
  assert.deepEqual(seenPublishedPending, {row: 0, col: 3, side: 'arm'});
});

test('board and /display update immediately after drop, before the arm returns to pickup', async () => {
  let startCalls = 0;
  let boardAtReturnStart = '';
  let publishedAtReturnStart = null;
  const {run, published, elements} = setup(async (url, params) => {
    if (url === '/api/board-test' && params.action === 'start') {
      startCalls++;
      if (startCalls === 3) {
        boardAtReturnStart = run('board[0][3]');
        publishedAtReturnStart = published.at(-1);
      }
    }
  });
  run(`writeCalibration(${JSON.stringify(validCalibration)}); turn='arm'; pending={column:3,row:0,side:'arm',reason:'centre'}`);
  elements.get('suction').checked = true;
  await run('moveArm()');
  assert.equal(boardAtReturnStart, 'arm');
  assert.equal(publishedAtReturnStart.board[0][3], 'arm');
  assert.equal(publishedAtReturnStart.pending, null);
});

test('human move and thinking indicator are published before LLM consultation begins', async () => {
  let publishedBeforeLlm = null;
  const {run, published} = setup(async url => {
    if (url === '/api/connect4-move') publishedBeforeLlm = published.at(-1);
  });
  run(`writeCalibration(${JSON.stringify(validCalibration)})`);
  await run('humanMove(0)');
  assert.equal(publishedBeforeLlm.board[0][0], 'human');
  assert.deepEqual(publishedBeforeLlm.lastMove, {row: 0, col: 0, side: 'human'});
  assert.equal(publishedBeforeLlm.thinking.side, 'arm');
  assert.match(publishedBeforeLlm.thinking.label, /thinking/i);
  assert.equal(published.at(-1).thinking, null);
});

test('custom drop per piece adjusts stack pickup height and revalidates reach', async () => {
  const {run, calls, elements} = setup();
  run(`writeCalibration(${JSON.stringify({...validCalibration, stackCount: 6, pieceStepMm: 2.0})})`);
  assert.equal(elements.get('piece-step').value, '2');
  elements.get('pickup-used').value = '4';
  run("turn='arm'; pending={column:3,row:0,side:'arm',reason:'centre'}");
  await run('moveArm()');
  const approach = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start')[0].params;
  const last = Number(approach.count) - 1;
  assert.equal(Number(approach['z' + last]), 2);
});
