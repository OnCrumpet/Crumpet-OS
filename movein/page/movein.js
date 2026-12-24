// The old device's side. How the two talk is described in remote/src/seal.h, and what they say in
// src/guest.cpp. Browsers give their own cryptography only to pages that came over https, and a
// device at home has no certificate that another would trust: so nacl.js does it.
//
// A browser lets this page read what someone chose, and nothing else. It cannot change anything.
'use strict';
(async () => {
  const $ = id => document.getElementById(id);
  const utf8 = new TextEncoder(), text = new TextDecoder();
  const to64 = bytes => btoa(String.fromCharCode(...bytes));
  const from64 = words => Uint8Array.from(atob(words), c => c.charCodeAt(0));
  const join = (...parts) => {
    const all = new Uint8Array(parts.reduce((sum, part) => sum + part.length, 0));
    let at = 0;
    for (const part of parts) { all.set(part, at); at += part.length; }
    return all;
  };

  // ---- Words. English is written here and in the page. For others there is a file, for the first
  // language in this device's own order that is one of these.
  const app = document.documentElement.dataset.app; // what the new device calls it, in its language
  let words = {};
  const w = (text, ...rest) => rest.reduce((all, one, i) => all.replace(`%${i + 1}`, () => one), words[text] || text);
  const mine = (navigator.languages || [navigator.language]).map(one => one.slice(0, 2).toLowerCase())
    .find(one => ['en', 'ar', 'de', 'es', 'fr', 'hi', 'it', 'ja', 'ko', 'pt', 'ru', 'zh'].includes(one)) || 'en';
  if (mine !== 'en') {
    try {
      words = await (await fetch(`/words/${mine}.json`)).json();
      document.documentElement.lang = mine;
      if (mine === 'ar') document.documentElement.dir = 'rtl';
    } catch { /* then in English */ }
    document.title = w('Move in');
    const all = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
    while (all.nextNode()) {
      const text = all.currentNode.data.trim();
      if (words[text]) all.currentNode.data = all.currentNode.data.replace(text, () => words[text]);
    }
  }
  const number = n => n.toLocaleString(mine);
  const size = bytes => {
    const [unit, by] = bytes >= 1e9 ? ['gigabyte', 1e9] : bytes >= 1e6 ? ['megabyte', 1e6] : ['kilobyte', 1e3];
    return new Intl.NumberFormat(mine, { style: 'unit', unit, unitDisplay: 'short', maximumFractionDigits: by === 1e9 ? 1 : 0 }).format(Math.max(bytes / by, bytes ? 1 : 0));
  };

  const kind = Sort.kindOf(navigator.userAgent, navigator.maxTouchPoints || 0);
  const hand = ['iPhone', 'iPad', 'Android phone'].includes(kind);
  const folders = 'webkitdirectory' in document.createElement('input');

  // The code came with the address. It works once, so it need not stay in the browser's history.
  let code = '';
  const readCode = () => {
    if (!location.hash) return;
    code = location.hash.slice(1);
    history.replaceState(null, '', '/');
  };
  readCode();

  // ---- Talking to the new device

  let socket = null, seal = null, isIn = false, waits = 500, retry = 0;
  let key = null; // to come back with. Only this open page has it.

  class Seal {
    constructor(secret, mine, theirs) {
      const keys = nacl.hash(join(utf8.encode('crumpet-remote keys '), secret, nacl.scalarMult(mine.secretKey, theirs), mine.publicKey, theirs));
      this.out = keys.slice(0, 32);
      this.in = keys.slice(32);
      this.sent = this.got = 0;
    }
    static count(n) {
      const nonce = new Uint8Array(24), view = new DataView(nonce.buffer);
      view.setUint32(0, n, true);
      view.setUint32(4, Math.floor(n / 2 ** 32), true);
      return nonce;
    }
    close(plain) { return nacl.secretbox(plain, Seal.count(this.sent++), this.out); }
    open(sealed) { return nacl.secretbox.open(sealed, Seal.count(this.got++), this.in); }
  }

  const say = what => { if (isIn && socket.readyState === WebSocket.OPEN) socket.send(seal.close(utf8.encode(JSON.stringify(what)))); };
  const tidy = typed => typed.toUpperCase().replace(/[-\s]/g, '').replace(/O/g, '0').replace(/[IL]/g, '1');

  function connect() {
    clearTimeout(retry);
    if (socket) { socket.onclose = null; socket.close(); if (isIn) { isIn = false; mover.lost(); } }
    const byCode = !!code;
    if (!byCode && !key) return door(w('Connect to the new device'), w('On the new device, open “%1” and type the code it shows.', app), 'code');
    const secret = byCode ? nacl.hash(utf8.encode('crumpet-remote code ' + tidy(code))).slice(0, 32) : key;
    const pair = nacl.box.keyPair();
    const here = socket = new WebSocket(`ws://${location.host}/talk`);
    here.binaryType = 'arraybuffer';
    let slow = setTimeout(() => here.close(), 8000);
    here.onopen = () => here.send(JSON.stringify({ who: byCode ? 'code' : 'again', key: to64(pair.publicKey) }));
    here.onmessage = ({ data }) => {
      if (typeof data === 'string') {
        if (seal && seal.of === here) return here.close();
        // It is there. Before it lets this one in, it may have to put away what came before.
        clearTimeout(slow);
        slow = setTimeout(() => here.close(), 60000);
        seal = new Seal(secret, pair, from64(JSON.parse(data).key));
        seal.of = here;
        here.send(seal.close(utf8.encode(JSON.stringify({ t: 'hello', name: kind }))));
        return;
      }
      const plain = seal && seal.of === here && seal.open(new Uint8Array(data));
      // Someone else answered in its place.
      if (!plain) return here.close();
      const said = JSON.parse(text.decode(plain));
      if (said.t !== 'in') return mover.hear(said);
      clearTimeout(slow);
      isIn = true;
      waits = 500;
      code = '';
      key = from64(said.key);
      room(said);
    };
    here.onclose = ({ reason }) => {
      clearTimeout(slow);
      if (socket !== here) return;
      const was = isIn;
      isIn = false;
      if (was) mover.lost();
      if (byCode && !was && reason === 'code') {
        code = '';
        return door(w('That code does not work'), w('Each code works once, and only while it is on the screen. Scan the one that is there now, or type it.'), 'code');
      }
      if (reason === 'unknown' || reason === 'another') {
        key = null;
        return door(w('The new device let this one go'), w('What came over is safe. To bring more, open “%1” there and type the code it shows.', app), 'code');
      }
      if (byCode && !was) return door(w('The new device does not answer'), w('Is “%1” still open there, and are both on the same network?', app), 'again');
      mover.show();
      waits = Math.min(waits * 1.6, 15000);
      retry = setTimeout(connect, waits);
    };
  }

  function door(title, words, shows) {
    $('room').hidden = true;
    $('door').hidden = false;
    $('door-title').textContent = title;
    $('door-text').textContent = words;
    $('code-form').hidden = shows !== 'code';
    $('again').hidden = shows !== 'again';
  }
  let drawn = false;
  function room(said) {
    $('door').hidden = true;
    $('room').hidden = false;
    if (!drawn) draw(said.contacts);
    drawn = true;
    mover.part = said.part;
    mover.start();
  }
  $('code-form').addEventListener('submit', event => {
    event.preventDefault();
    if (tidy($('code').value).length !== 8) return $('code').focus();
    code = $('code').value;
    $('code').value = '';
    connect();
  });
  $('again').addEventListener('click', connect);
  addEventListener('hashchange', () => { if (location.hash) { readCode(); connect(); } });

  // ---- Bringing things. First the new device is asked which it has already, then the others go over,
  // several at a time so that many small ones don't wait for an answer each.

  const mover = {
    part: 262144,
    next: 0,             // the number for the next file
    files: new Map(),    // number: { file, shelf, path, card }, all that is not settled yet
    ask: [],             // numbers the new device was not asked about yet
    fresh: [],           // numbers it wants, until it is known that all of them fit
    send: [],            // numbers to send
    asked: 0, need: 0, room: Infinity, tooMuch: 0,
    left: 0, ahead: 0, sending: false, looking: 0,
    came: 0, had: 0, all: 0, allBytes: 0,
    stays: new Map(), told: false, // what could not come: { path: { name, why } }, and whether all of it was said

    async add(card, list, looking = false) {
      // What was dropped is looked through first, which takes a while for a full disk.
      if (!looking) this.looking++;
      this.tooMuch = 0;
      let at = 0;
      for (const { file, shelf, path } of list) {
        // Chosen once more, it may work this time.
        if (this.stays.delete(`${shelf}/${path}`)) this.told = false;
        if (++at % 500 === 0) { this.show(); await new Promise(go => setTimeout(go)); }
        if (/\.(csv|tsv|txt|json)$/i.test(file.name) && file.size < 5e6) {
          let start = '';
          try { start = await file.slice(0, 500).text(); } catch { /* the same happens when it is sent */ }
          if (Sort.holdsPasswords(start)) { this.stay(`${shelf}/${path}`, file.name, 'passwords'); continue; }
        }
        this.files.set(this.next, { file, shelf, path, card });
        this.ask.push(this.next++);
        card.total++;
        this.all++;
        this.allBytes += file.size;
      }
      this.looking--;
      this.start();
    },
    stay(path, name, why) {
      this.stays.set(path, { name, why });
      this.told = false;
    },
    start() {
      this.show();
      if (!isIn || this.looking) return;
      // Not all lists at once: that of a million files would not fit into the new device's memory.
      while (this.ask.length && this.asked < 8) {
        const some = this.ask.splice(0, 500);
        this.asked++;
        say({ t: 'list', files: some.map(i => { const { file, shelf, path } = this.files.get(i); return { i, shelf, path, size: file.size, when: Math.max(0, Math.floor(file.lastModified || 0)) }; }) });
      }
      if (!this.asked) this.go();
    },
    settle(i) {
      const one = this.files.get(i);
      if (!one) return null;
      this.files.delete(i);
      one.card.settled++;
      return one;
    },
    hear(said) {
      if (said.t === 'want') {
        this.asked--;
        if (said.room >= 0) this.room = said.room;
        for (const i of said.have) {
          const one = this.settle(i);
          if (one) one.tried ? this.came++ : this.had++;
        }
        for (const i of said.want) { const one = this.files.get(i); if (one) { this.fresh.push(i); this.need += one.file.size; } }
        if (this.ask.length) this.start();
        else if (!this.asked) this.announce();
      } else if (said.t === 'got') {
        this.ahead -= said.size;
        this.left = Math.max(0, this.left - said.size);
      } else if (said.t === 'kept') {
        let same = said.same;
        for (const i of said.ids) if (this.settle(i)) same-- > 0 ? this.had++ : this.came++;
      } else if (said.t === 'refused') {
        const one = this.settle(said.i);
        if (one) {
          one.refused = true;
          this.left = Math.max(0, this.left - (one.file.size - (one.sent || 0)));
          this.stay(`${one.shelf}/${one.path}`, one.file.name, said.why);
        }
      }
      this.show();
      this.go();
    },
    announce() {
      // Better to say so before than when the disk is full.
      if (this.left + this.need > this.room) {
        this.tooMuch = this.left + this.need;
        for (const i of this.fresh) {
          const one = this.settle(i);
          one.card.total--;
          one.card.settled--;
          this.all--;
          this.allBytes -= one.file.size;
        }
      } else {
        this.left += this.need;
        this.send = this.send.concat(this.fresh);
      }
      this.fresh = [];
      this.need = 0;
      say({ t: 'sum', files: this.files.size, bytes: this.left });
    },
    async go() {
      if (this.sending || !isIn || this.asked) return;
      if (!this.send.length) {
        if (!this.files.size && !this.looking && this.all) { say({ t: 'rest' }); this.show(); }
        return;
      }
      this.sending = true;
      const here = socket;
      const gone = () => socket !== here || !isIn;
      const later = () => new Promise(go => { this.wake = go; });
      while (this.send.length && !this.asked && !gone()) {
        if (this.files.size - this.send.length > 400) { await later(); continue; }
        const i = this.send.shift(), one = this.files.get(i);
        if (!one) continue;
        one.tried = true;
        one.sent = 0;
        const { file, shelf, path } = one;
        say({ t: 'file', i, shelf, path, size: file.size, when: Math.max(0, Math.floor(file.lastModified || 0)) });
        for (let at = 0; at < file.size && !one.refused;) {
          if (this.ahead >= 16 * this.part) { await later(); if (gone()) break; continue; }
          let bytes = null;
          try { bytes = new Uint8Array(await file.slice(at, at + this.part).arrayBuffer()); } catch { /* below */ }
          if (gone() || one.refused) break;
          if (!bytes || !bytes.length) {
            // Deleted meanwhile, locked by a program, or only online.
            say({ t: 'stop' });
            this.left = Math.max(0, this.left - (file.size - at));
            if (this.settle(i)) this.stay(`${shelf}/${path}`, file.name, 'unread');
            break;
          }
          at += bytes.length;
          one.sent = at;
          this.ahead += bytes.length;
          socket.send(seal.close(join([1], bytes)));
        }
      }
      this.sending = false;
      this.show();
      this.go(); // Also when the connection is another one by now: that one could not start this meanwhile.
    },
    // Whatever was not safe yet is asked about again when the new device is back.
    lost() {
      this.ask = [...this.files.keys()];
      this.send = [];
      this.fresh = [];
      this.asked = this.need = this.left = this.ahead = 0;
      this.told = false;
      if (this.wake) this.wake();
      this.show();
    },
    drawing: 0,
    show() {
      if (this.wake) { const wake = this.wake; this.wake = null; wake(); }
      this.drawing = this.drawing || setTimeout(() => { this.drawing = 0; this.draw(); }, 200);
    },
    draw() {
      const busy = this.files.size > 0 || this.looking > 0;
      $('state').hidden = !this.all && !this.tooMuch && !this.looking && !this.stays.size && !(drawn && !isIn);
      $('state').classList.toggle('bad', !!this.tooMuch && !busy);
      const write = (first, more) => { if ($('state-text').textContent !== first) $('state-text').textContent = first; $('state-more').textContent = more; };
      const sums = [w('%1 came over', number(this.came))];
      if (this.had) sums.push(w('%1 were there already', number(this.had)));
      if (!isIn) write(w('The connection is gone'), w('It goes on by itself as soon as the new device answers. Leave this page open.'));
      else if (this.looking || this.asked) write(w('Looking at what is there…'), w('%1 files so far', number(this.all)));
      else if (busy) write(w('Bringing it over. Leave this page open'), w('%1 of %2 files, %3 to go', number(this.all - this.files.size), number(this.all), size(this.left)));
      else if (this.tooMuch) write(w('This does not fit'), w('It is %1, and the new device has room for %2. Choose fewer folders, or bring the largest later.', size(this.tooMuch), size(this.room)));
      else write(w('All done. You can bring more, or close this page'), sums.join(' · '));
      $('bar').hidden = !busy || !isIn || this.looking > 0;
      $('bar').value = this.allBytes ? 1 - Math.min(1, this.left / this.allBytes) : 0;
      $('left').hidden = !this.stays.size;
      $('left').firstElementChild.textContent = w('%1 stayed here', number(this.stays.size));
      const whys = { passwords: w('Holds passwords'), unread: w('Could not be read. Is it open in a program, or only online?'), room: w('There was no room for it'), name: w('Has a name that cannot be used'), disk: w('Could not be written down') };
      if (!this.told) {
        const stays = [...this.stays.values()];
        $('left').lastElementChild.replaceChildren(...stays.slice(0, 500).map(({ name, why }) => Object.assign(document.createElement('li'), { textContent: `${name}: ${whys[why] || ''}` })));
        say({ t: 'left', count: stays.length, first: stays.slice(0, 100).map(({ name, why }) => ({ name: name.slice(0, 300), why })) });
        this.told = isIn;
      }
      for (const card of cards) {
        card.line.classList.toggle('done', card.total > 0 && card.settled === card.total);
        card.line.textContent = !card.total ? card.about : card.settled === card.total ? w('Done: %1 files', number(card.total)) : w('%1 of %2 files', number(card.settled), number(card.total));
      }
    },
  };
  addEventListener('beforeunload', event => { if (mover.files.size) { event.preventDefault(); event.returnValue = ''; } });

  // ---- What can be chosen

  const cards = [];
  function draw(contacts) {
    const picks = [];
    const folder = w('Choose a folder'), some = w('Choose files');
    // [shelf, title, about, [button, what the browser is asked for]...]
    const photos = hand ? [[w('Choose photos'), { accept: 'image/*,video/*' }]] : [];
    if (folders) photos.push([folder, { folder: true }]);
    else if (!hand) photos.push([some, { accept: 'image/*,video/*' }]);
    const plain = folders ? [[folder, { folder: true }]] : [[some, {}]];
    picks.push(['pictures', w('Photos'), kind === 'Mac' ? w('Your folder “Pictures”. For those in the app Photos, see below.')
      : kind === 'Android phone' && folders ? w('The camera keeps them in the folder “DCIM”.') : hand ? w('And the videos you took.') : w('Your folder “Pictures”.'), photos]);
    picks.push(['documents', w('Documents'), hand ? w('Files you saved or downloaded.') : w('Your folder “Documents”.'), hand && folders ? [...plain, [some, {}]] : plain]);
    if (!/iP/.test(kind)) {
      picks.push(['music', w('Music'), w('Your folder “Music”.'), plain], ['videos', w('Videos'), kind === 'Mac' ? w('Your folder “Movies”.') : w('Your folder “Videos”.'), plain]);
      picks.push(['downloads', w('Downloads'), w('Only if you still need them.'), plain]);
    }
    if (!hand) picks.push(['desktop', w('Desktop'), w('What lies on your desktop.'), plain]);
    picks.push(['contacts', w('Contacts'), {
      'iPhone': w('In Contacts, tap Lists, hold a list and tap Export. Save it to Files, then choose it here.'), 'iPad': w('In Contacts, tap Lists, hold a list and tap Export. Save it to Files, then choose it here.'),
      'Android phone': w('In the app Contacts, tap Fix & manage, then Export to file. Then choose that file here.'),
    }[kind] || w('Export them from your address book as vCard (.vcf), then choose that file here.'), [[some, { accept: '.vcf,.vcard,text/vcard,text/x-vcard' }]]]);
    if (!contacts) picks[picks.length - 1][2] += ' ' + w('The new device has no address book of its own yet, so the file goes to Documents.');
    if (!hand) picks.push(['documents', w('Bookmarks'), w('In your browser, export the bookmarks as an HTML file, then choose it here. It goes to Documents.'), [[some, { accept: '.html,.htm' }]]]);

    for (const [shelf, title, about, buttons] of picks) {
      const item = document.createElement('li');
      item.innerHTML = '<b></b><p></p><div></div>';
      item.querySelector('b').textContent = title;
      const card = { about, total: 0, settled: 0, line: item.querySelector('p') };
      card.line.textContent = about;
      cards.push(card);
      for (const [label, want] of buttons) {
        const input = document.createElement('input');
        input.type = 'file';
        input.multiple = true;
        input.hidden = true;
        if (want.folder) input.webkitdirectory = true;
        if (want.accept) input.accept = want.accept;
        const button = document.createElement('button');
        button.textContent = label;
        button.setAttribute('aria-label', `${title}: ${label}`);
        button.addEventListener('click', () => input.click());
        input.addEventListener('change', () => {
          const list = [], files = [...input.files], paths = files.map(file => file.webkitRelativePath || file.name);
          Sort.chosen(shelf, paths).forEach((to, at) => { if (to) list.push({ file: files[at], ...to }); });
          input.value = '';
          mover.add(card, list);
        });
        item.lastElementChild.append(button, input);
      }
      $('cards').append(item);
    }

    const tips = [w('Leave this page open and this device awake until it is done. If it is interrupted, choose the same folder again: only what is missing comes over.')];
    if (kind === 'iPhone' || kind === 'iPad') tips.unshift(w('To get photos exactly as they were taken, tap Options while choosing them and set the format to Current. With very many, take some hundred at a time.'));
    if (kind === 'Mac') tips.unshift(w('Photos in the app Photos: open it, choose all, then File, Export, Export Unmodified Original, into a new folder. Then choose that folder here.'));
    tips.push(kind === 'Windows computer' ? w('Files that are only in OneDrive are downloaded to this computer first. That takes time, room and an internet connection.')
      : w('What is only in a cloud, such as iCloud or Google Photos, is not on this device. Download it first, or sign in there on the new one.'));
    if (hand) tips.push(w('Photos and files show up at once. Calendars, notes and alarms stay in their apps, unless those can save them as a file.'));
    for (const tip of tips) $('tips').append(Object.assign(document.createElement('li'), { textContent: tip }));

    if (hand) return;
    $('drop').hidden = false;
    const card = { about: '', total: 0, settled: 0, line: document.createElement('p') };
    cards.push(card);
    let over = 0;
    const files = event => event.dataTransfer && [...event.dataTransfer.types].includes('Files');
    addEventListener('dragenter', event => { if (files(event)) { event.preventDefault(); over++; document.body.classList.add('over'); } });
    addEventListener('dragleave', () => { if (--over <= 0) { over = 0; document.body.classList.remove('over'); } });
    addEventListener('dragover', event => { if (files(event)) event.preventDefault(); });
    addEventListener('drop', async event => {
      if (!files(event)) return;
      event.preventDefault();
      over = 0;
      document.body.classList.remove('over');
      // The browser takes these away as soon as this function waits for something.
      const entries = [...event.dataTransfer.items].map(item => item.webkitGetAsEntry && item.webkitGetAsEntry()).filter(one => one);
      mover.looking++;
      mover.show();
      const inside = folder => new Promise(done => {
        const reader = folder.createReader(), all = [];
        const more = () => reader.readEntries(some => { if (!some.length) return done(all); all.push(...some); more(); }, () => { mover.stay(folder.fullPath, folder.name, 'unread'); done(all); });
        more();
      });
      const tops = [];
      for (const entry of entries) tops.push({ entry, name: entry.name, in: entry.isDirectory ? await inside(entry) : null });
      const list = [];
      const walk = async (entry, shelf, path) => {
        if (entry.isDirectory) {
          for (const one of await inside(entry)) await walk(one, shelf, `${path}/${one.name}`);
          return;
        }
        const to = Sort.place(shelf, path);
        if (!to) return;
        const file = await new Promise(done => entry.file(done, () => done(null)));
        if (file) list.push({ file, ...to });
        else mover.stay(entry.fullPath, entry.name, 'unread');
      };
      for (const { at, shelf, within } of Sort.dropped(tops.map(top => ({ name: top.name, folders: top.in && top.in.filter(one => one.isDirectory).map(one => one.name), files: top.in && top.in.filter(one => one.isFile).map(one => one.name) })))) {
        const top = tops[at];
        if (!within) await walk(top.entry, shelf, top.name);
        else for (const one of top.in) if (one.name === within) await walk(one, shelf, one.name);
      }
      mover.add(card, list, true);
    });
  }

  door(w('Looking for the new device'), '', '');
  connect();
})();
