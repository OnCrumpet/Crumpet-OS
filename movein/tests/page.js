// The page's own script, without a browser and without a new device: both are played here. It is
// about going on when the network, the old device or the new one do not do what they should.
// Run by ctest with node, which only the build needs.
'use strict';
const assert = require('node:assert'), fs = require('node:fs'), path = require('node:path');
const here = path.join(__dirname, '..', 'page');
const wait = ms => new Promise(go => setTimeout(go, ms));
const until = async (what, is) => { for (let i = 0; i < 400; i++) { if (is()) return; await wait(10); } throw Error(`never: ${what}`); };

// A page that only remembers what it is told.
class Node {
  constructor() { this.children = []; this.on = {}; this.dataset = {}; this.style = {}; this.hidden = false; this.textContent = ''; this.classList = { toggle() {}, add() {}, remove() {} }; }
  addEventListener(what, run) { this.on[what] = run; }
  append(...more) { this.children.push(...more); }
  replaceChildren(...more) { this.children = more; }
  setAttribute() {}
  focus() {}
  querySelector(what) { return (this.parts ||= {})[what] ||= new Node(); }
  get firstElementChild() { return this.querySelector('first'); }
  get lastElementChild() { return this.querySelector('div'); }
}

/// One old device. `answer` is what the new one says to { t: ... }, or to the bytes of a file.
function open(answer) {
  const nodes = {}, inputs = [], sockets = [];
  const document = {
    getElementById: id => nodes[id] ||= new Node(),
    createElement: name => { const node = new Node(); if (name === 'input') { node.webkitdirectory = false; inputs.push(node); } return node; },
    documentElement: new Node(), body: new Node(),
  };
  document.documentElement.dataset.app = 'Move in';
  class Socket {
    static OPEN = 1;
    readyState = 0;
    constructor() { sockets.push(this); setTimeout(() => { this.readyState = 1; this.onopen(); }); }
    close(reason) { if (this.readyState === 3) return; this.readyState = 3; setTimeout(() => this.onclose && this.onclose({ reason })); }
    say(what) { if (this.readyState === 1) setTimeout(() => this.readyState === 1 && this.onmessage({ data: new TextEncoder().encode(JSON.stringify(what)).buffer })); }
    send(data) {
      if (typeof data === 'string') return void setTimeout(() => this.onmessage({ data: '{"key":""}' }));
      if (data[0] === 1) return answer(this, { t: 'bytes', size: data.length - 1 });
      const said = JSON.parse(new TextDecoder().decode(data));
      if (said.t === 'hello') return this.say({ t: 'in', part: 4, key: '', contacts: true });
      answer(this, said);
    }
  }
  const nacl = { hash: () => new Uint8Array(64), scalarMult: () => new Uint8Array(32), box: { keyPair: () => ({ publicKey: new Uint8Array(32), secretKey: new Uint8Array(32) }) }, secretbox: Object.assign(plain => plain, { open: sealed => sealed }) };
  const script = ['sort.js', 'movein.js'].map(name => fs.readFileSync(path.join(here, name), 'utf8')).join('\n');
  new Function('document', 'navigator', 'location', 'history', 'WebSocket', 'nacl', 'addEventListener', script)(
    document, { language: 'en-US', languages: ['en-US'], userAgent: 'Windows NT', maxTouchPoints: 0 }, { hash: '#K7QM3XPA', host: 'new:2469' }, { replaceState() {} }, Socket, nacl, () => {});
  return {
    sockets, state: () => `${nodes['state-text']?.textContent} / ${nodes['state-more']?.textContent}`,
    stayed: () => nodes.left ? nodes.left.lastElementChild.children.map(one => one.textContent) : [],
    async choose(...files) {
      await until('it is in', () => inputs.length > 2);
      inputs[2].files = files;
      inputs[2].on.change();
    },
  };
}
/// Reads itself after `slow` milliseconds. Without `bytes` it can't be read.
const file = (name, bytes = 'abcdefgh', slow = 0) => ({
  name, webkitRelativePath: `Documents/${name}`, size: 8, lastModified: 5,
  slice: (from, to) => ({ async arrayBuffer() { await wait(slow); if (!bytes) throw Error('unreadable'); return new TextEncoder().encode(bytes.slice(from, to)).buffer; }, text: async () => bytes }),
});

/// A new device that does all it should. `odd` may answer in its place, and says so with true.
function device(odd = () => false) {
  const here = { kept: [], lists: 0, sum: null, left: null, rests: 0, now: null, room: 1e9, has: [], most: 0 };
  here.answer = (socket, said) => {
    if (odd(socket, said, here)) return;
    if (said.t === 'list') {
      here.lists++;
      here.most = Math.max(here.most, here.open = (here.open || 0) + 1);
      setTimeout(() => { here.open--; socket.say({ t: 'want', want: said.files.filter(one => !here.has.includes(one.path)).map(one => one.i), have: said.files.filter(one => here.has.includes(one.path)).map(one => one.i), room: here.room }); }, 5);
    } else if (said.t === 'file') here.now = { ...said, got: 0 };
    else if (said.t === 'stop') here.now = null;
    else if (said.t === 'bytes') {
      socket.say({ t: 'got', size: said.size });
      if (!here.now) return;
      here.now.got += said.size;
      if (here.now.got === here.now.size) { here.kept.push(here.now.path); here.has.push(here.now.path); socket.say({ t: 'kept', ids: [here.now.i], same: 0 }); here.now = null; }
    } else if (said.t === 'sum') here.sum = said;
    else if (said.t === 'left') here.left = said;
    else if (said.t === 'rest') here.rests++;
  };
  return here;
}

const tests = {
  async 'all of it comes, and it says so'() {
    const it = device(), page = open(it.answer);
    it.has.push('b.txt');
    await page.choose(file('a.txt'), file('b.txt'), file('c/d.txt'), file('list.csv', 'url,username,password\n'), file('gone.doc', ''));
    await until('the end', () => /All done/.test(page.state()) && it.left);
    assert.deepEqual(it.kept, ['a.txt', 'c/d.txt']);
    assert.match(page.state(), /2 came over · 1 were there already/);
    assert.deepEqual(it.left, { t: 'left', count: 2, first: [{ name: 'list.csv', why: 'passwords' }, { name: 'gone.doc', why: 'unread' }] });
    assert.ok(it.rests);
    // Closed in its program meanwhile, it comes, and is not on the list any more.
    await page.choose(file('gone.doc'));
    await until('it is off the list', () => it.left.count === 1 && it.kept.length === 3);
  },
  async 'it goes on after the network was gone, also while a file was being read'() {
    const it = device(), page = open(it.answer);
    await page.choose(file('a', 'abcdefgh', 900), file('b'), file('c'));
    await until('the first', () => it.now);
    page.sockets[0].close();
    await until('all three', () => it.kept.length === 3);
    await until('the end', () => /All done/.test(page.state()));
    assert.match(page.state(), /3 came over/);
    assert.equal(page.sockets.length, 2);
  },
  async 'what was in the air when the network went is asked about again'() {
    let cut = false;
    const it = device((socket, said, here) => {
      if (cut || said.t !== 'bytes' || here.now.got !== 4) return false;
      cut = true; // The last part arrived and is kept, but nobody hears of it.
      here.kept.push(here.now.path); here.has.push(here.now.path); here.now = null;
      socket.close();
      return true;
    }), page = open(it.answer);
    await page.choose(file('a'), file('b'));
    await until('the end', () => /All done/.test(page.state()));
    assert.deepEqual(it.kept, ['a', 'b']); // Not one of them twice.
    assert.match(page.state(), /2 came over/);
  },
  async 'what does not fit is not begun'() {
    const it = device(), page = open(it.answer);
    it.room = 10;
    await page.choose(file('a'), file('b'));
    await until('it says so', () => /does not fit/.test(page.state()));
    assert.deepEqual([it.kept, it.now], [[], null]);
    await page.choose(file('a'));
    await until('the smaller choice', () => it.kept.length === 1);
  },
  async 'one that is refused does not stop the others'() {
    const it = device((socket, said) => said.t === 'file' && said.path === 'a' && (socket.say({ t: 'refused', i: said.i, why: 'disk' }), false)), page = open(it.answer);
    await page.choose(file('a', 'abcdefgh', 30), file('b'));
    await until('the end', () => /All done/.test(page.state()));
    assert.deepEqual(it.kept, ['b']);
    assert.match(page.stayed()[0], /^a: Could not be written/);
  },
  async 'a very large folder is asked about bit by bit'() {
    const it = device(), page = open(it.answer), names = Array.from({ length: 6000 }, (_, i) => `f${i}`);
    it.has = [...names];
    await page.choose(...names.map(name => file(name)));
    await until('the end', () => /All done/.test(page.state()));
    assert.equal(it.lists, 12);
    assert.ok(it.most <= 8, `${it.most} lists at once`);
    assert.match(page.state(), /6,000 were there already/);
  },
};
(async () => {
  let bad = 0;
  await Promise.all(Object.entries(tests).map(([name, run]) => run().then(() => console.log(`ok: ${name}`), error => { bad++; console.log(`FAILED: ${name}\n${error.stack}`); })));
  process.exit(bad ? 1 : 0);
})();
