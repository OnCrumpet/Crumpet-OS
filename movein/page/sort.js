// What to bring of what someone chose, and where it belongs. Only decides, so that it can be tested
// without a browser. Whatever is left out here never leaves the old device.
'use strict';
const Sort = (() => {
  // What the folders are called on disk. Windows and Macs show them in the person's language but
  // keep the English name; Linux translates the name itself.
  const names = {
    pictures: 'pictures photos dcim bilder imágenes images immagini imagens изображения صور चित्र 画像 ピクチャ 사진 图片',
    videos: 'videos movies vídeos vidéos video видео فيديو वीडियो ビデオ 비디오 视频',
    music: 'music musik música musique musica музыка موسيقى संगीत ミュージック 음악 音乐',
    documents: 'documents dokumente documentos documenti документы مستندات दस्तावेज़ ドキュメント 문서 文档',
    downloads: 'downloads download descargas téléchargements scaricati загрузки تنزيلات डाउनलोड ダウンロード 다운로드 下载',
    desktop: 'desktop schreibtisch escritorio bureau scrivania рабочий_стол デスクトップ 바탕화면 桌面',
  };
  const shelves = new Map();
  for (const [shelf, list] of Object.entries(names)) for (const name of list.split(' ')) shelves.set(name, shelf);
  const shelfOf = name => shelves.get(name.normalize('NFC').toLowerCase().replace(/^my /, '').replace(/ /g, '_')) || '';

  // Where programs keep what only they can read, in a home folder.
  const systems = /^(appdata|application data|local settings|library|applications|public|templates|ntuser.*|\..*|\$.*)$/i;

  /// Which device this is, from how its browser introduces itself. An iPad says it is a Mac.
  const kindOf = (agent, fingers) => /iPhone/.test(agent) ? 'iPhone' : /iPad/.test(agent) || (/Macintosh/.test(agent) && fingers > 1) ? 'iPad'
    : /Android/.test(agent) ? 'Android phone' : /Windows/.test(agent) ? 'Windows computer' : /Macintosh/.test(agent) ? 'Mac'
    : /CrOS/.test(agent) ? 'Chromebook' : /Linux|X11/.test(agent) ? 'Linux computer' : 'Old device';

  /// What systems leave everywhere and nobody means by "my files".
  const isJunk = path => path.split('/').some((part, i, all) => i < all.length - 1
    ? /^(\$recycle\.bin|system volume information|\.trash.*|\.thumbnails|\.spotlight-v100|\.fseventsd|\.crumpet-movein)$/i.test(part)
    : /^(desktop\.ini|thumbs\.db|ehthumbs\.db|\.ds_store|\.localized|\.directory|\.nomedia|\._.*|~\$.*)$/i.test(part) || /\.(lnk|crdownload|part|partial)$/i.test(part));

  /// Where one file goes, or null if it stays. `path` begins with the folder that was chosen, or is
  /// only a name if a file was. `shelf` is what the button was for.
  const place = (shelf, path) => {
    if (isJunk(path)) return null;
    let parts = path.split('/');
    // The library of Photos on a Mac is a folder in disguise. The photos as they were taken are in
    // "originals"; the rest is its own bookkeeping. [Not tried on a Mac.]
    const library = parts.findIndex(part => /\.photoslibrary$/i.test(part));
    if (library >= 0) {
      if (!/^(originals|masters)$/i.test(parts[library + 1] || '')) return null;
      return { shelf: 'pictures', path: `Photos Library/${parts[parts.length - 1]}` };
    }
    if (parts.length === 1) {
      // Alone, as phones hand them over. They are one album then and not strewn about.
      const film = /\.(mp4|mov|m4v|webm|mkv|3gp|avi)$/i.test(path);
      return shelf === 'pictures' ? { shelf: film ? 'videos' : shelf, path: `Moved in/${path}` } : { shelf, path };
    }
    // "Pictures/Holiday/1.jpg" chosen for the pictures: the first is what we have already.
    if (shelfOf(parts[0]) === shelf) parts = parts.slice(1);
    return { shelf, path: parts.join('/') };
  };

  /// Folders that were dropped, each { name, folders: [names in it], files: [the same] }, or without
  /// both for a file. Gives [{ at, shelf, within }]: what to bring of each. `within` is one thing in it,
  /// or '' for all of it.
  const dropped = things => [].concat(...things.map(({ name, folders, files }, at) => {
    if (!folders) return [{ at, shelf: /\.(jpe?g|png|gif|webp|heic|heif|mp4|mov|m4v)$/i.test(name) ? 'pictures' : 'documents', within: '' }];
    if (shelfOf(name)) return [{ at, shelf: shelfOf(name), within: '' }];
    // Someone's whole folder, with all of these in it.
    if (folders.filter(shelfOf).length > 1)
      return [...folders, ...files].filter(one => !systems.test(one)).map(one => ({ at, shelf: folders.includes(one) && shelfOf(one) || 'documents', within: one }));
    return [{ at, shelf: 'documents', within: '' }];
  }));

  /// Where all files of one choice go, in their order, null for those that stay. Someone may have
  /// chosen their whole folder, whatever the button was for.
  const chosen = (shelf, paths) => {
    const folders = new Set(), files = new Set();
    for (const path of paths) { const parts = path.split('/'); if (parts.length > 1) (parts.length > 2 ? folders : files).add(parts[1]); }
    if ([...folders].filter(shelfOf).length < 2) return paths.map(path => place(shelf, path));
    const to = new Map(dropped([{ name: '', folders: [...folders], files: [...files] }]).map(one => [one.within, one.shelf]));
    return paths.map(path => {
      const inner = path.slice(path.indexOf('/') + 1), first = inner.split('/')[0];
      return to.has(first) ? place(to.get(first), inner) : null;
    });
  };

  /// Whether a table is what browsers and password managers write when they are asked for all
  /// passwords. Told by its first line, or by what Bitwarden's other kind begins with. It knows the usual
  /// ones, not every one there is.
  const holdsPasswords = start => {
    const text = start.replace(/^\ufeff/, '').replace(/^"?sep=."?\r?\n/i, '');
    if (/^\s*\{\s*"encrypted"\s*:\s*false/.test(text)) return true;
    const heads = text.split(/\r?\n/)[0].toLowerCase().split(/[,;\t]/).map(head => head.replace(/"/g, '').trim());
    return heads.some(head => /^((login_)?password|passwd|pwd|passwort|kennwort|contraseña|mot de passe|senha|пароль|パスワード|비밀번호|密码|पासवर्ड|كلمة المرور)$/.test(head)) && heads.some(head => /^(url|login_uri|website|web site|site|username|login_username|user name|user|login|e-?mail|benutzername|webseite|usuario|utilisateur|nome utente|usuário|имя пользователя|ユーザー名|사용자 이름|用户名|उपयोगकर्ता नाम|اسم المستخدم)$/.test(head));
  };

  return { shelfOf, kindOf, isJunk, place, dropped, chosen, holdsPasswords };
})();
