const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = name => fs.readFileSync(path.join(__dirname, '..', 'src', name), 'utf8');
const script = source('calibration_page.h').match(/<script>([\s\S]*?)<\/script>/)[1];
const sequence = source('arm_sequence.h').match(/R"JS\(([\s\S]*?)\)JS"/)[1];

function setup(handler) {
  const elements = new Map(), calls = [], storage = new Map();
  let now = 1000, count = 0;
  function element(id = '') {
    let elementId = id;
    let value = id === 'travel' ? '30' : id === 'test-target' ? 'pickup' :
      id === 'test-pattern' ? 'right' : id === 'test-count' ? '4' : '';
    return {
      get id() { return elementId; }, set id(v) { elementId = v; elements.set(v, this); },
      get value() { return value; }, set value(v) { value = String(v); },
      checked: false, disabled: false, textContent: '', children: [],
      appendChild(child) {
        this.children.push(child);
        if (id === 'test-pattern-cell' && !value) value = child.value;
      },
    };
  }
  const document = {
    hidden: false,
    getElementById(id) {
      if (!elements.has(id)) elements.set(id, element(id));
      return elements.get(id);
    },
    createElement() { return element(); },
    querySelectorAll() { return []; },
    addEventListener() {},
  };
  const context = vm.createContext({
    document, URLSearchParams, Uint32Array,
    crypto: {getRandomValues: a => { a.fill(123); return a; }},
    Date: {now: () => now},
    setTimeout: (callback, ms) => { now += ms; queueMicrotask(callback); },
    confirm: () => true,
    localStorage: {
      getItem: key => storage.get(key) ?? null,
      setItem: (key, value) => storage.set(key, value),
      removeItem: key => storage.delete(key),
    },
    fetch: async (url, options) => {
      const params = Object.fromEntries(new URLSearchParams(options?.body));
      calls.push({url, params});
      if (handler) {
        const override = await handler(url, params, context);
        if (override) return {ok: override.ok !== false, status: 400, json: async () => override.data};
      }
      if (url === '/api/board-test' && params.action === 'start') count = Number(params.count);
      const data = url === '/api/xyz-current'
        ? {estimate: [90, 90, 10]}
        : url === '/api/board-test' && params.action === 'renew'
        ? {running: false, completed: count, debug: {}}
        : {ok: true};
      return {ok: true, status: 200, json: async () => data};
    },
  });
  vm.runInContext(sequence, context);
  vm.runInContext(script, context);
  ['test-suction','test-pattern','test-count'].forEach(id => document.getElementById(id));
  const run = text => vm.runInContext(text, context);
  run(`writeCalibration({points:[[100,100,10],[160,100,10],[100,150,10],[160,150,10],[110,80,10]],travel:30,rowACorrection:false})`);
  return {run, elements, calls, storage};
}

test('saving previews the full pickup stack, all cells and their travel heights', async () => {
  const {elements, calls, storage} = setup();
  await elements.get('preview-save').onclick();
  const previews = calls.filter(c => c.url === '/api/xyz-preview');
  assert.equal(previews.length, 86 + 42 * 2);
  assert.deepEqual(previews[0].params, {x:'110', y:'80', z:'-51.5'});
  assert.deepEqual(previews[1].params, {x:'110', y:'80', z:'-21.5'});
  const saved = JSON.parse(storage.get('maxarm-connect4-calibration-v1'));
  assert.equal(saved.travel, 30);
  assert.deepEqual(saved.points[4], [110, 80, 10]);
  assert.equal(saved.stackCount, 42);
});

test('legacy and new named calibration files preserve physical corner order', () => {
  const {run} = setup();
  for (const points of [
    {A1:[1,2,3],G1:[4,5,6],A6:[7,8,9],G6:[10,11,12],Pickup:[13,14,15]},
    {a1:[1,2,3],a7:[4,5,6],f1:[7,8,9],f7:[10,11,12],Pickup:[13,14,15]},
  ]) {
    run(`writeCalibration({points:${JSON.stringify(points)},travel:30})`);
    assert.deepEqual(JSON.parse(run('JSON.stringify(readCalibration().points)')),
      [[1,2,3],[4,5,6],[7,8,9],[10,11,12],[13,14,15]]);
  }
});

test('position test previews then lowers and lifts at the selected cell', async () => {
  const {elements, calls} = setup();
  elements.get('test-target').value = 'b2';
  await elements.get('test-position').onclick();
  const previews = calls.filter(c => c.url === '/api/xyz-preview');
  assert.deepEqual(previews[0].params, {x:'90', y:'90', z:'25'});
  const start = calls.find(c => c.url === '/api/board-test' && c.params.action === 'start');
  assert.equal(start.params.count, '5');
  assert.deepEqual([start.params.x0, start.params.y0, start.params.z0], ['90', '90', '25']);
  [25, 40, 40, 10, 40].forEach((z, i) => assert.ok(Math.abs(Number(start.params['z'+i]) - z) < 1e-9));
  assert.equal(calls.some(c => c.url === '/api/suction'), false);
});

test('pickup and place runs dry or engages and releases suction in order', async () => {
  for (const suction of [false, true]) {
    const {elements, calls} = setup();
    elements.get('test-target').value = 'b2';
    elements.get('test-suction').checked = suction;
    await elements.get('test-transfer').onclick();
    const moves = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start');
    assert.deepEqual(moves.map(c => c.params.count), ['4', '3', '1']);
    assert.deepEqual(calls.filter(c => c.url === '/api/suction').map(c => c.params.action),
      suction ? ['hold', 'release'] : []);
    assert.match(elements.get('status').textContent, /finished/i);
  }
});

test('invalid target and failed preview never start motion', async () => {
  const invalid = setup();
  await invalid.elements.get('test-transfer').onclick();
  assert.equal(invalid.calls.length, 0);
  assert.match(invalid.elements.get('status').textContent, /select a board cell/i);

  const failed = setup(url => url === '/api/xyz-preview' ? {ok:false, data:{error:'unreachable'}} : null);
  failed.elements.get('test-target').value = 'b2';
  await failed.elements.get('test-transfer').onclick();
  assert.equal(failed.calls.some(c => c.url === '/api/board-test'), false);
  assert.match(failed.elements.get('status').textContent, /unreachable/);
});

test('failed transfer after suction leaves it on and warns the operator', async () => {
  const {elements, calls} = setup((url, params) =>
    url === '/api/board-test' && params.action === 'start' && params.count === '3'
      ? {ok:false, data:{error:'motion rejected'}} : null);
  elements.get('test-target').value = 'b2';
  elements.get('test-suction').checked = true;
  await elements.get('test-transfer').onclick();
  assert.deepEqual(calls.filter(c => c.url === '/api/suction').map(c => c.params.action), ['hold']);
  assert.match(elements.get('status').textContent, /suction may still be holding/i);
});

test('cancellation during preview prevents motion', async () => {
  const {elements, calls} = setup((url, params, context) => {
    if (url === '/api/xyz-preview') vm.runInContext('motionTask.cancelled=true', context);
  });
  await elements.get('test-position').onclick();
  assert.equal(calls.some(c => c.url === '/api/board-test'), false);
  assert.match(elements.get('status').textContent, /cancelled/i);
});

test('cancellation during transfer stops the sequence and warns about suction', async () => {
  let starts = 0;
  const {elements, calls} = setup((url, params, context) => {
    if (url === '/api/board-test' && params.action === 'start') starts++;
    if (url === '/api/board-test' && params.action === 'renew' && starts === 2)
      vm.runInContext('motionTask.cancelled=true', context);
  });
  elements.get('test-target').value = 'b2';
  elements.get('test-suction').checked = true;
  await elements.get('test-transfer').onclick();
  assert.equal(starts, 2);
  assert.equal(calls.filter(c => c.url === '/api/board-test' && c.params.action === 'stop').length, 2);
  assert.deepEqual(calls.filter(c => c.url === '/api/suction').map(c => c.params.action), ['hold']);
  assert.match(elements.get('status').textContent, /cancelled.*suction may still be holding/i);
});

test('horizontal travel uses the higher clearance height before descending', async () => {
  const {run, elements, calls} = setup(url =>
    url === '/api/xyz-current' ? {data:{estimate:[90,90,70]}} : null);
  run(`writeCalibration({points:[[100,100,10],[160,100,10],[100,150,20],[160,150,20],[110,80,10]],travel:30})`);
  elements.get('test-target').value = 'b2';
  await elements.get('test-transfer').onclick();
  const starts = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start');
  const approach = starts[0].params, transfer = starts[1].params;
  assert.deepEqual([approach.x0, approach.y0, approach.z0], ['90','90','85']);
  assert.deepEqual([approach.x1, approach.y1, approach.z1], ['110','80','85']);
  assert.equal(Number(approach.z2), 40);
  assert.equal(Number(transfer.z0), 40);
  assert.deepEqual([Number(transfer.x1),Number(transfer.y1),Number(transfer.z1)], [110,80,42]);
  assert.deepEqual([Number(transfer.x2),Number(transfer.y2),Number(transfer.z2)], [110,110,42]);
  assert.ok(Math.abs(Number(transfer.z3)-12)<1e-9);
});

test('missing current position or unreachable lift prevents motion', async () => {
  for (const fail of ['current', 'lift']) {
    const {elements, calls} = setup((url, params) => {
      if (fail === 'current' && url === '/api/xyz-current') return {data:{estimate:null}};
      if (fail === 'lift' && url === '/api/xyz-preview' && Number(params.z) === 25)
        return {ok:false, data:{error:'unreachable lift'}};
    });
    await elements.get('test-position').onclick();
    assert.equal(calls.some(c => c.url === '/api/board-test'), false);
    assert.match(elements.get('status').textContent, fail === 'current' ? /position estimate/i : /unreachable lift/i);
  }
});

test('patterns cover rows, columns and both diagonal directions within the board', () => {
  const {run} = setup();
  for (const [direction, expected] of [
    ['right', ['c4','c5','c6']], ['left', ['c4','c3','c2']],
    ['up', ['c4','d4','e4']], ['down', ['c4','b4','a4']],
    ['up-right', ['c4','d5','e6']], ['up-left', ['c4','d3','e2']],
    ['down-right', ['c4','b5','a6']], ['down-left', ['c4','b3','a2']],
  ]) {
    assert.deepEqual(JSON.parse(run(`JSON.stringify(patternTargets('c4','${direction}',3).map(p=>p.name))`)), expected);
  }
  assert.throws(() => run("patternTargets('f7','up-right',2)"), /beyond the board/);
  assert.throws(() => run("patternTargets('pickup','right',4)"), /board cell/);
});

test('default pattern starts at a1 independently of the single-position target', async () => {
  const {elements, calls} = setup();
  assert.equal(elements.get('test-target').value, 'pickup');
  assert.equal(elements.get('test-pattern-cell').value, 'a1');
  await elements.get('test-pattern-start').onclick();
  const starts = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start');
  assert.equal(starts.length, 12);
  const placement = starts[1].params, last = Number(placement.count)-1;
  assert.equal(Number(placement['x'+last]), 100);
  assert.equal(Number(placement['y'+last]), 100);
  assert.match(elements.get('status').textContent, /pattern finished/i);
});

test('pattern uses its selected starting cell rather than the single-position target', async () => {
  const {elements, calls} = setup();
  elements.get('test-target').value = 'f7';
  elements.get('test-pattern-cell').value = 'b2';
  elements.get('test-count').value = '2';
  await elements.get('test-pattern-start').onclick();
  const placement = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start')[1].params;
  const last = Number(placement.count)-1;
  assert.ok(Math.abs(Number(placement['x'+last])-110)<1e-9);
  assert.ok(Math.abs(Number(placement['y'+last])-110)<1e-9);
});

test('multi-piece pattern preflights every waypoint and lowers stack pickup by 1.5 mm', async () => {
  for (const suction of [false, true]) {
    const {elements, calls} = setup();
    elements.get('test-pattern-cell').value = 'a1';
    elements.get('test-suction').checked = suction;
    elements.get('test-pattern').value = 'up-right';
    elements.get('test-count').value = '4';
    await elements.get('test-pattern-start').onclick();
    const firstMove = calls.findIndex(c => c.url === '/api/board-test');
    assert.ok(firstMove > 0);
    assert.ok(calls.slice(1, firstMove).every(c => c.url === '/api/xyz-preview'));
    const starts = calls.filter(c => c.url === '/api/board-test' && c.params.action === 'start');
    assert.equal(starts.length, 12);
    for (let i=0;i<4;i++) {
      const approach = starts[i*3].params, placement = starts[i*3+1].params;
      assert.equal(Number(approach['z'+(Number(approach.count)-1)]), 10-i*1.5);
      assert.ok(Math.abs(Number(placement['x'+(Number(placement.count)-1)])-(100+i*10))<1e-9);
      assert.ok(Math.abs(Number(placement['y'+(Number(placement.count)-1)])-(100+i*10))<1e-9);
    }
    assert.deepEqual(calls.filter(c => c.url === '/api/suction').map(c => c.params.action),
      suction ? ['hold','release','hold','release','hold','release','hold','release'] : []);
    assert.match(elements.get('status').textContent, /pattern finished/i);
  }
});

test('invalid or unreachable pattern fails before any motion', async () => {
  const invalid = setup();
  invalid.elements.get('test-pattern-cell').value = 'f7';
  invalid.elements.get('test-pattern').value = 'up-right';
  invalid.elements.get('test-count').value = '2';
  await invalid.elements.get('test-pattern-start').onclick();
  assert.equal(invalid.calls.length, 0);
  assert.match(invalid.elements.get('status').textContent, /beyond the board/);

  const failed = setup((url, params) =>
    url === '/api/xyz-preview' && Number(params.z) === 7
      ? {ok:false, data:{error:'third pickup unreachable'}} : null);
  failed.elements.get('test-pattern-cell').value = 'a1';
  failed.elements.get('test-pattern').value = 'right';
  failed.elements.get('test-count').value = '4';
  await failed.elements.get('test-pattern-start').onclick();
  assert.equal(failed.calls.some(c => c.url === '/api/board-test'), false);
  assert.match(failed.elements.get('status').textContent, /third pickup unreachable/);
});

test('automatic position test uses at least 15 mm clearance', async () => {
  const {run, elements, calls} = setup();
  run(`$('travel').value=5`);
  elements.get('test-target').value = 'a1';
  await elements.get('test-position').onclick();
  const start = calls.find(c => c.url === '/api/board-test' && c.params.action === 'start').params;
  assert.ok(Math.abs(Number(start['z'+(Number(start.count)-1)])-25)<1e-9);
});

test('calibration refuses to save a low stack start even when the top alone is reachable', async () => {
  const {run, elements, calls, storage} = setup((url, params) =>
    url === '/api/xyz-preview' && Number(params.z) < 19
      ? {ok:false, data:{error:'Invalid, unreachable, or out-of-limit XYZ target.'}} : undefined);
  run(`writeCalibration({points:[[-71.26,-97.23,37.08],[94.82,-81.85,28.67],[-74.42,-225.83,33.56],[92.06,-219,32.67],[-130.28,-197.88,31.39]],travel:30,stackCount:10})`);
  await elements.get('preview-save').onclick();
  assert.equal(storage.size, 0);
  assert.match(elements.get('status').textContent, /Pickup stack rejected: piece 10 of 10 pickup.*17\.89/);
  assert.equal(calls.some(c => c.url === '/api/board-test'), false);
  assert.equal(elements.get('cal-4-z').value, '31.39');
  elements.get('stack-count').value = '9';
  await elements.get('preview-save').onclick();
  assert.equal(JSON.parse(storage.get('maxarm-connect4-calibration-v1')).stackCount, 9);
});

test('stack size is validated, survives calibration files, and defaults for legacy files', () => {
  const {run, elements} = setup();
  run('var cal=readCalibration(); cal.stackCount=21; writeCalibration(cal)');
  assert.equal(run('readCalibration().stackCount'), 21);
  for (const value of [0,43,2.5,'21']) {
    assert.throws(() => run(`writeCalibration({...cal,stackCount:${JSON.stringify(value)}})`), /integer from 1 to 42/);
  }
  assert.equal(elements.get('stack-count').value, '21');
  run('delete cal.stackCount; writeCalibration(cal)');
  assert.equal(run('readCalibration().stackCount'), 42);
});

test('calibration patterns and saved previews use the same measured row a corrections as game play', async () => {
  const {run,elements,calls,storage} = setup();
  elements.get('row-a-correction').checked=true;
  elements.get('test-pattern-cell').value='a1';
  elements.get('test-pattern').value='right';
  elements.get('test-count').value='4';
  await elements.get('test-pattern-start').onclick();
  const starts=calls.filter(c=>c.url==='/api/board-test'&&c.params.action==='start');
  for(const [i,expected] of [[0,[95,90,10]],[1,[105,90,10]],[2,[115,80,10]],[3,[125,80,10]]]){
    const placement=starts[i*3+1].params,last=Number(placement.count)-1;
    assert.deepEqual([Number(placement['x'+last]),Number(placement['y'+last]),Number(placement['z'+last])],expected);
  }
  await elements.get('preview-save').onclick();
  const saved=JSON.parse(storage.get('maxarm-connect4-calibration-v1'));
  assert.equal(saved.rowACorrection,true);
  assert.deepEqual(saved.points[0],[100,100,10]);
  saved.rowACorrection=false;
  run(`writeCalibration(${JSON.stringify(saved)})`);
  assert.equal(run('readCalibration().rowACorrection'),false);
  assert.equal(run('JSON.stringify(pointFor(readCalibration(),0,0))'),'[100,100,10]');
  delete saved.rowACorrection;
  run(`writeCalibration(${JSON.stringify(saved)})`);
  assert.equal(run('readCalibration().rowACorrection'),false);
});

test('save preview uses at least 15 mm clearance and writeCalibration is atomic', async () => {
  const {run, elements, calls} = setup();
  elements.get('travel').value = '5';
  elements.get('stack-count').value = '1';
  await elements.get('preview-save').onclick();
  const cellHighs = calls.filter(c => c.url === '/api/xyz-preview' && Number(c.params.x) === 100 && Number(c.params.y) === 100).map(c => Number(c.params.z));
  assert.deepEqual(cellHighs, [10, 25]);
  assert.throws(() => run('writeCalibration({travel:30,points:[[1,2,3],[4,5,6],[7,8,9],[10,11,12],["bad",0,0]]})'), /Invalid XYZ point for Pickup/);
  assert.equal(elements.get('cal-0-x').value, '100');
  assert.throws(() => run('writeCalibration({travel:30,points:[[1,2,3],[4,5,6],[7,8,9],[10,11,12],[13,14,15],[16,17,18]]})'), /exactly 5/);
});

test('calibration page saves, previews, and clears optional a4 midpoint', async () => {
  const {run, elements, calls, storage} = setup();
  elements.get('cal-a4-x').value = '130';
  elements.get('cal-a4-y').value = '85';
  elements.get('cal-a4-z').value = '12';
  elements.get('stack-count').value = '1';
  await elements.get('preview-save').onclick();
  assert.ok(calls.some(c => c.url === '/api/xyz-preview' && Number(c.params.x) === 130 && Number(c.params.y) === 85 && Number(c.params.z) === 12));
  const saved = JSON.parse(storage.get('maxarm-connect4-calibration-v1'));
  assert.deepEqual(saved.a4, [130, 85, 12]);
  elements.get('cal-a4-clear').onclick();
  assert.equal(run('readCalibration().a4'), undefined);
  run(`writeCalibration(${JSON.stringify(saved)})`);
  assert.equal(elements.get('cal-a4-y').value, '85');
});
