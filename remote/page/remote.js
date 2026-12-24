// The phone's side. How the two talk is described in src/seal.h, and what they say in
// src/visit.cpp. Browsers give their own cryptography only to pages that came over https, and a TV
// has no certificate that a phone would trust: so nacl.js does it.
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

  // ---- Words. English is written here and in the page. For others the TV has a file, for the first
  // language in the phone's own order that is one of these.
  const app = document.documentElement.dataset.app; // what the TV calls it, in the TV's language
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
    document.title = w('Phone as remote');
    const all = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
    while (all.nextNode()) {
      const text = all.currentNode.data.trim();
      if (words[text]) all.currentNode.data = all.currentNode.data.replace(text, () => words[text]);
    }
    for (const one of document.querySelectorAll('[aria-label]')) one.setAttribute('aria-label', w(one.getAttribute('aria-label')));
  }

  // What this phone was given when it was paired. Some private windows keep nothing.
  let own = null;
  const keep = what => {
    own = what;
    try { what ? localStorage.setItem('tv', JSON.stringify(what)) : localStorage.removeItem('tv'); } catch { /* until the page is closed */ }
  };
  try { own = JSON.parse(localStorage.getItem('tv')); } catch { /* the same */ }

  // The code came with the address. It works once, so it need not stay in the phone's history.
  let code = '';
  const readCode = () => {
    if (!location.hash) return;
    code = location.hash.slice(1);
    history.replaceState(null, '', '/');
  };
  readCode();

  // ---- Talking to the TV

  let socket = null, seal = null, isIn = false, waits = 500, retry = 0;
  let before = ''; // what the TV called the last connection of this page: it may not know yet that it is gone

  class Seal {
    constructor(secret, mine, theirs) {
      const keys = nacl.hash(join(utf8.encode('crumpet-remote keys '), secret, nacl.scalarMult(mine.secretKey, theirs), mine.publicKey, theirs));
      this.out = keys.slice(0, 32);
      this.in = keys.slice(32);
      this.sent = this.got = 0;
    }
    static count(n) {
      const nonce = new Uint8Array(24);
      new DataView(nonce.buffer).setUint32(0, n, true);
      return nonce;
    }
    close(plain) { return nacl.secretbox(plain, Seal.count(this.sent++), this.out); }
    open(sealed) { return nacl.secretbox.open(sealed, Seal.count(this.got++), this.in); }
  }

  const say = what => {
    if (!isIn || socket.readyState !== WebSocket.OPEN) return false;
    socket.send(seal.close(utf8.encode(JSON.stringify(what))));
    return true;
  };

  // A TV without power or network cannot say that it is gone, and the phone finds out only after
  // minutes. So it is asked, and one that says nothing at all counts as gone.
  let quiet = 0;
  const heard = () => { clearTimeout(quiet); quiet = 0; };
  const ask = patience => {
    if (quiet || !say({ t: 'there' })) return;
    quiet = setTimeout(() => {
      heard();
      const end = socket.onclose;
      socket.close(); // It says so itself only much later.
      if (end) end({ reason: '' });
    }, patience);
  };
  setInterval(() => { if (!document.hidden) ask(8000); }, 5000);

  function connect() {
    clearTimeout(retry);
    heard();
    sending.lost();
    if (socket) { socket.onclose = null; socket.close(); }
    isIn = false;
    let byCode = !!code; // until it is in: from then on it has a key of its own
    if (!byCode && !own) return door(w('Connect to the TV'), w('On the TV, open “%1” and type the code it shows.', app), 'code');
    const secret = byCode ? nacl.hash(utf8.encode('crumpet-remote code ' + tidy(code))).slice(0, 32) : from64(own.key);
    const pair = nacl.box.keyPair();
    const here = socket = new WebSocket(`ws://${location.host}/talk`);
    here.binaryType = 'arraybuffer';
    const slow = setTimeout(() => here.close(), 8000);
    here.onopen = () => here.send(JSON.stringify({ who: byCode ? 'code' : own.id, key: to64(pair.publicKey) }));
    here.onmessage = ({ data }) => {
      if (socket === here) heard();
      if (typeof data === 'string') {
        if (seal && seal.of === here) return here.close();
        seal = new Seal(secret, pair, from64(JSON.parse(data).key));
        seal.of = here;
        here.send(seal.close(utf8.encode(JSON.stringify({ t: 'hello', was: own ? own.id : '', before }))));
        return;
      }
      const plain = seal && seal.of === here && seal.open(new Uint8Array(data));
      // Someone else answered in the TV's place.
      if (!plain) return here.close();
      const said = JSON.parse(text.decode(plain));
      if (said.t !== 'in') return hear(said);
      clearTimeout(slow);
      isIn = true;
      before = said.visit;
      waits = 500;
      if (byCode) {
        byCode = false;
        code = '';
        keep({ id: said.id, key: said.key, name: said.name });
      }
      room(said);
    };
    here.onclose = ({ reason }) => {
      clearTimeout(slow);
      if (socket !== here) return;
      here.onclose = null;
      heard();
      const was = isIn;
      isIn = false;
      sending.lost();
      if (byCode && reason === 'code') {
        code = '';
        // Paired before, and only the code in the address is old.
        if (own) return connect();
        return door(w('That code does not work'), w('Each code works once, and only while it is on the TV. Scan the one that is there now, or type it.'), 'code');
      }
      if (reason === 'full') return door(w('The TV could not remember this device'), w('It may have no room left.'), 'again');
      if (!byCode && reason === 'unknown') {
        // Not thrown away: anyone could say this in the TV's place. A new code replaces it.
        return door(w('The TV does not know this device any more'), w('On the TV, open “%1” and scan the code, or type it here.', app), 'code');
      }
      if (was || !$('room').hidden) $('room').classList.add('away');
      else door(w('The TV does not answer'), w('Is it on, and is this device on the same network?'), 'again');
      waits = Math.min(waits * 1.6, 15000);
      if (!byCode) retry = setTimeout(() => { if (!document.hidden) connect(); }, waits);
    };
  }

  const tidy = typed => typed.toUpperCase().replace(/[-\s]/g, '').replace(/O/g, '0').replace(/[IL]/g, '1');

  function door(title, words, shows) {
    $('room').hidden = true;
    $('door').hidden = false;
    $('door-title').textContent = title;
    $('door-text').textContent = words;
    $('code-form').hidden = shows !== 'code';
    $('again').hidden = shows !== 'again';
  }
  function room(said) {
    $('door').hidden = true;
    $('room').hidden = false;
    $('room').classList.remove('away');
    const tv = said.tv && said.tv !== 'localhost' ? said.tv : w('TV');
    $('tv').textContent = tv;
    document.title = w('%1 remote', tv);
    $('about-text').textContent = w('This device is called “%1” on the TV. Bookmark this page to come back without a new code.', said.name);
    $('warning').hidden = said.steers;
    $('warning').textContent = w('The TV does not let phones press keys at the moment. Sending files works.');
    $('link-form').hidden = !said.opens;
    sending.part = said.part;
    sending.next();
  }
  function hear(said) {
    if (said.t === 'opened') $('link-said').textContent = said.ok ? w('The TV is opening it.') : said.why === 'child' ? w('The TV does not open this while a child has it.') : w('That is not a web address.');
    else if (said.t === 'shown') sending.shown(said);
    else sending.hear(said);
  }

  $('code-form').addEventListener('submit', event => {
    event.preventDefault();
    if (tidy($('code').value).length !== 8) return $('code').focus();
    code = $('code').value;
    $('code').value = '';
    connect();
  });
  $('again').addEventListener('click', () => { door(w('Looking for the TV'), '', ''); connect(); });
  addEventListener('hashchange', () => { readCode(); connect(); });
  // Back from the pocket: the old connection may be dead without anyone having said so.
  document.addEventListener('visibilitychange', () => {
    heard();
    if (document.hidden) letGo();
    else if (isIn && socket.readyState === WebSocket.OPEN) ask(sending.now ? 8000 : 2500); // An answer waits behind a file.
    else if (own || code) connect();
  });

  // ---- Buttons. They go down and up as fingers do, so that holding one works.

  for (const ring of document.querySelectorAll('[data-pad]')) {
    for (const [key, place, label, shape] of [['up', 'up', w('Up'), 'M6 15l6-6 6 6'], ['left', 'left', w('Left'), 'M15 6l-6 6 6 6'], ['ok', 'ok', w('OK'), ''],
                                              ['right', 'right', w('Right'), 'M9 6l6 6-6 6'], ['down', 'down-key', w('Down'), 'M6 9l6 6 6-6']]) {
      const button = document.createElement('button');
      button.className = place;
      button.dataset.key = key;
      button.setAttribute('aria-label', label);
      if (shape) button.innerHTML = `<svg viewBox="0 0 24 24"><path d="${shape}"/></svg>`;
      else button.textContent = label;
      ring.append(button);
    }
  }
  const held = new Map();
  let holding = 0;
  const release = button => {
    if (!held.has(button)) return;
    held.delete(button);
    button.classList.remove('down');
    say({ t: 'key', key: button.dataset.key, down: false });
    if (!held.size) { clearInterval(holding); holding = 0; }
  };
  function letGo() { for (const button of [...held.keys()]) release(button); }
  const tap = key => { say({ t: 'key', key, down: true }); say({ t: 'key', key, down: false }); };
  for (const button of document.querySelectorAll('[data-key]')) {
    button.addEventListener('pointerdown', event => {
      if (event.button || held.has(button)) return;
      // So that the phone's keyboard stays, if it is there.
      event.preventDefault();
      button.setPointerCapture(event.pointerId);
      if (!say({ t: 'key', key: button.dataset.key, down: true })) return;
      held.set(button, true);
      button.classList.add('down');
      if (navigator.vibrate) navigator.vibrate(8);
      holding = holding || setInterval(() => say({ t: 'holding' }), 200);
    });
    for (const over of ['pointerup', 'pointercancel', 'lostpointercapture']) button.addEventListener(over, () => release(button));
    // A screen reader or a keyboard only says "click", without a finger.
    button.addEventListener('click', event => { if (!event.detail) tap(button.dataset.key); });
  }
  addEventListener('blur', letGo);
  addEventListener('contextmenu', event => { if (event.target.tagName !== 'INPUT') event.preventDefault(); });

  // ---- Touchpad

  const pad = $('pad'), fingers = new Map();
  let moved = 0, most = 0, began = 0, sum = null, dragging = false, lastTap = 0;
  const flush = () => {
    if (sum) say({ t: sum.t, x: +sum.x.toFixed(2), y: +sum.y.toFixed(2) });
    sum = null;
  };
  // One message for each picture the phone draws, however often it reports the finger.
  const add = (t, x, y) => {
    if (sum && sum.t !== t) flush();
    if (!sum) { sum = { t, x: 0, y: 0 }; requestAnimationFrame(flush); }
    sum.x += x;
    sum.y += y;
  };
  const click = (right = false) => { say({ t: 'click', right, down: true }); say({ t: 'click', right, down: false }); };
  pad.addEventListener('pointerdown', event => {
    event.preventDefault();
    pad.setPointerCapture(event.pointerId);
    pad.classList.add('used');
    if (!fingers.size) { moved = 0; most = 0; began = event.timeStamp; }
    fingers.set(event.pointerId, { x: event.clientX, y: event.clientY });
    most = Math.max(most, fingers.size);
    // Tap, then touch again and slide: drags.
    if (fingers.size === 1 && event.timeStamp - lastTap < 250) {
      dragging = say({ t: 'click', down: true });
      holding = holding || setInterval(() => say({ t: 'holding' }), 200);
    }
  });
  pad.addEventListener('pointermove', event => {
    const was = fingers.get(event.pointerId);
    if (!was) return;
    const x = event.clientX - was.x, y = event.clientY - was.y;
    was.x = event.clientX;
    was.y = event.clientY;
    moved += Math.hypot(x, y);
    if (moved < 6) return;
    if (fingers.size > 1) return add('scroll', -x / fingers.size, -y / fingers.size);
    // Slowly for a small button, quickly across the whole TV.
    const speed = 1.6 + Math.min(Math.hypot(x, y) / 4, 4);
    if (most === 1) add('move', x * speed, y * speed);
  });
  const lift = event => {
    if (!fingers.delete(event.pointerId) || fingers.size) return;
    flush();
    if (dragging) {
      dragging = false;
      say({ t: 'click', down: false });
      if (!held.size) { clearInterval(holding); holding = 0; }
      if (moved < 6) lastTap = 0;
    } else if (moved < 6 && event.timeStamp - began < 300 && event.type === 'pointerup') {
      click(most > 1);
      lastTap = most > 1 ? 0 : event.timeStamp;
    }
  };
  pad.addEventListener('pointerup', lift);
  pad.addEventListener('pointercancel', lift);

  // ---- Typing. Every letter goes over as it comes. Phones also change words that were already
  // typed, so what is sent is the difference: how much to take back, and what to add.

  const field = $('text');
  let there = [];
  const letters = window.Intl && Intl.Segmenter
    ? words => [...new Intl.Segmenter(undefined, { granularity: 'grapheme' }).segment(words)].map(part => part.segment)
    : words => [...words];
  field.addEventListener('input', () => {
    const now = letters(field.value);
    let same = 0;
    while (same < now.length && same < there.length && now[same] === there[same]) same++;
    if (say({ t: 'type', erase: there.length - same, text: now.slice(same).join('') })) there = now;
  });
  const clear = () => { field.value = ''; there = []; };
  const enter = () => { tap('ok'); clear(); };
  field.addEventListener('keydown', event => {
    if (event.key === 'Enter' && !event.isComposing) { event.preventDefault(); enter(); }
    // With nothing left here, there may still be something on the TV.
    if (event.key === 'Backspace' && !field.value) tap('delete');
  });
  $('enter').addEventListener('pointerdown', event => event.preventDefault());
  $('enter').addEventListener('click', enter);
  $('hide').addEventListener('change', event => { field.type = event.target.checked ? 'password' : 'text'; });
  // Deleting takes the last letter here too. Held, nobody knows how many it took on the TV, and with
  // any other key another field on the TV may be next: then it starts afresh here.
  $('page-type').addEventListener('pointerdown', event => {
    const button = event.target.closest('[data-key]');
    if (!button) return;
    if (button.dataset.key !== 'delete') return clear();
    there.pop();
    field.value = there.join('');
    const long = setTimeout(clear, 400);
    button.addEventListener('lostpointercapture', () => clearTimeout(long), { once: true });
  });

  // ---- Sending files, one after the other, in parts. The TV says when it has written one down.

  const sending = {
    part: 65536, list: [], now: null, any: false,
    add(files) {
      for (const file of files) {
        const line = document.createElement('li');
        line.innerHTML = '<b></b><span></span><progress max="1" value="0"></progress>';
        line.firstChild.textContent = file.name;
        line.querySelector('span').textContent = w('Waiting');
        $('sending').prepend(line);
        this.list.push({ file, line });
      }
      this.next();
    },
    next() {
      if (this.now || !isIn) return;
      this.now = this.list.shift();
      if (!this.now) {
        if (this.any) say({ t: 'files done' });
        this.any = false;
        return;
      }
      this.now.sent = 0;
      say({ t: 'file', name: this.now.file.name, size: this.now.file.size });
    },
    async more() {
      // A few parts ahead, so that the network never waits for an answer.
      const now = this.now;
      if (now.reading) return;
      now.reading = true;
      while (this.now === now && now.sent < now.file.size && now.sent - now.got < 1 << 20) {
        const at = now.sent;
        let bytes;
        try {
          bytes = new Uint8Array(await now.file.slice(at, at + this.part).arrayBuffer());
        } catch {
          if (this.now !== now) return;
          say({ t: 'stop' });
          return this.finish(w('This device could not read it.'), true);
        }
        // The connection may have gone in the meantime.
        if (this.now !== now || !isIn) return;
        now.sent += bytes.length;
        socket.send(seal.close(join([1], bytes)));
      }
      now.reading = false;
    },
    finish(words, bad = false, show = undefined) {
      this.now.line.classList.toggle('bad', bad);
      this.now.line.querySelector('span').textContent = words;
      this.now.line.querySelector('progress').remove();
      if (show !== undefined) {
        const button = document.createElement('button');
        button.textContent = w('Show on the TV');
        button.dataset.which = show;
        button.addEventListener('click', () => say({ t: 'show', which: show }));
        this.now.line.append(button);
      }
      this.now = null;
      this.next();
    },
    shown({ ok, which }) {
      const button = document.querySelector(`#sending [data-which="${which}"]`);
      if (button) button.parentElement.querySelector('span').textContent = ok ? w('On the TV') : w('The TV does not open this while a child has it.');
    },
    hear(said) {
      if (!this.now) return;
      if (said.t === 'ready') { this.now.got = 0; this.now.line.querySelector('span').textContent = '0%'; this.more(); }
      if (said.t === 'got') {
        this.now.got = said.size;
        const share = said.size / (this.now.file.size || 1);
        this.now.line.querySelector('progress').value = share;
        this.now.line.querySelector('span').textContent = `${Math.floor(share * 100)}%`;
        this.more();
      }
      if (said.t === 'saved') { this.any = true; this.finish(w('On the TV'), false, said.show); }
      if (said.t === 'refused') this.finish(w(said.why), true);
    },
    // The TV has thrown away what was half there. It starts over when the TV is back.
    lost() {
      // What it was sent before, it does not remember either.
      for (const button of document.querySelectorAll('#sending button')) button.remove();
      if (!this.now) return;
      this.list.unshift({ file: this.now.file, line: this.now.line });
      this.now.line.querySelector('span').textContent = w('Waiting');
      this.now = null;
    },
  };
  for (const [button, input] of [['pick-photos', 'photos'], ['pick-files', 'files']]) {
    $(button).addEventListener('click', () => $(input).click());
    $(input).addEventListener('change', () => { sending.add($(input).files); $(input).value = ''; });
  }

  // ---- A web address, to open on the TV

  // Shared texts often have words around the address. One inside another address is part of that.
  const linkIn = typed => {
    const all = typed.trim(), alone = /^(https?:\/\/\S+|([^\s/:?#]+\.[^\s/:?#]+|localhost|\[[\da-f:]+\])(:\d+)?([/?#]\S*)?)$/i.test(all);
    const found = !alone && all.match(/(https?:\/\/[^\s<>"”»。，、！？）」』】》]+)/i);
    let link = found ? found[1] : all;
    if (found && link !== all) {
      link = link.replace(/[.,;:!?]+$/, '');
      if (!link.includes('(')) link = link.replace(/\)+[.,;:!?]*$/, '');
    }
    // Mostly typed without the start. Things at home rarely have a certificate.
    if (!/^[a-z][a-z0-9+.-]*:(?!\d)/i.test(link)) link = `${/^(\d+\.){3}\d+([:/]|$)/.test(link) ? 'http' : 'https'}://${link}`;
    // Browsers take more than the rules for addresses allow, and the TV keeps to the rules.
    try { return new URL(link).href.replace(/%(?![0-9a-f]{2})/gi, '%25').replace(/[|^`{}\\]/g, encodeURIComponent); } catch { return ''; }
  };
  let last = '', lastAt = 0;
  const openLink = typed => {
    if (!typed.trim()) return;
    const link = linkIn(typed);
    $('link').value = typed.trim();
    if (link === last && performance.now() - lastAt < 1200) return; // pressed twice
    $('link-said').textContent = !link ? w('That is not a web address.') : say({ t: 'open', link }) ? '' : w('The TV does not answer');
    last = link;
    lastAt = performance.now();
  };
  $('link-form').addEventListener('submit', event => { event.preventDefault(); openLink($('link').value); });

  // ---- Dragging from a computer, onto any part of the page

  // A folder is only a name to the browser until someone looks into it.
  const inside = async entry => {
    if (entry.isFile) return [await new Promise((good, bad) => entry.file(good, bad))];
    const reader = entry.createReader(), all = [];
    for (;;) {
      const some = await new Promise((good, bad) => reader.readEntries(good, bad)); // a hundred at most
      if (!some.length) return all;
      for (const one of some) all.push(...await inside(one));
    }
  };
  const brings = event => !$('room').hidden && ['Files', 'text/uri-list'].some(kind => event.dataTransfer.types.includes(kind));
  let over = 0;
  const hold = event => {
    event.preventDefault(); // Or the browser would open the file in the place of this page.
    if (!brings(event)) { event.dataTransfer.dropEffect = 'none'; return; }
    event.dataTransfer.dropEffect = 'copy';
    if ($('page-send').hidden) open($('tab-send'));
    $('room').classList.add('over');
    clearTimeout(over); // It comes again and again as long as something is held over the page.
    over = setTimeout(() => $('room').classList.remove('over'), 400);
  };
  // Both, as the page may change under the pointer.
  addEventListener('dragenter', hold);
  addEventListener('dragover', hold);
  addEventListener('drop', async event => {
    event.preventDefault();
    if (!brings(event)) return;
    // All of this is gone after the first wait.
    const link = event.dataTransfer.getData('text/uri-list').split('\n').find(line => /^https?:/i.test(line));
    const files = [...event.dataTransfer.files];
    const entries = [...event.dataTransfer.items].filter(item => item.kind === 'file').map(item => item.webkitGetAsEntry && item.webkitGetAsEntry());
    if (!files.length) { if (link && !$('link-form').hidden) openLink(link.trim()); return; }
    if (!entries.some(entry => entry && entry.isDirectory)) return sending.add(files);
    for (const [i, entry] of entries.entries()) {
      try { sending.add(entry ? await inside(entry) : [files[i]]); } catch { sending.add([files[i]]); } // And that says why not.
    }
  });

  // ---- The pages

  const tabs = [...document.querySelectorAll('[role=tab]')];
  const open = tab => {
    letGo();
    for (const one of tabs) {
      one.setAttribute('aria-selected', one === tab);
      $(one.getAttribute('aria-controls')).hidden = one !== tab;
    }
    if (tab.id === 'tab-type') field.focus();
  };
  for (const tab of tabs) tab.addEventListener('click', () => open(tab));
  $('more').addEventListener('click', () => {
    $('about').hidden = !$('about').hidden;
    $('more').setAttribute('aria-expanded', !$('about').hidden);
  });
  $('forget').addEventListener('click', () => {
    say({ t: 'forget me' });
    keep(null);
    $('about').hidden = true;
    if (!isIn) connect();
  });

  // A computer is there to send something. Its arrows are not what anyone steers a TV with.
  if (matchMedia('(hover: hover) and (pointer: fine)').matches) open($('tab-send'));
  door(w('Looking for the TV'), '', '');
  connect();
})();
