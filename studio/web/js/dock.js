// dock.js — Figma-inspired floating bottom toolbar for PopkaStudio: Selection/Hand/Scale, Frame/Grid,
// Shapes (hardware FL_SHAPE), Pen/Pencil vector paths, 5-font Text Foundry, unified All Elements & Icons
// drag-and-drop drawer, Comments & Dev Inspector.
import {
  state, activeScreen, selected, select, change, newLayer, KIND_INDEX, allowedOn,
  TEXT_FONTS, SHAPE_LOOKS, CUSTOM_FACES, KINDS, screens, screenOf, FACE_PRESETS,
  ICONS as FA_ICONS, RADIO_PARTS, isRadio, home,
  copyLayer, pasteLayer, hasClipboard, autoLinkScreens, sync as saved,
} from './state.js';
import { ROUND } from './screen.js';
import {
  ICON, SCREEN_CARDS, SHELVES, SHADES, placesOf, fits, IN_GALLERY,
  toGallery, toGames, toHomeFace, addScreen, makeHome, arrangeIcons, remove,
} from './panels.js';
import { TW, TH, BOARD } from './screen.js';

const $ = (id) => document.getElementById(id);

const DOCK_ICONS = {
  select: '<svg viewBox="0 0 20 20"><path d="M5 3.5l10.5 6.2-4.6 1.5-2.1 4.8L5 3.5z"/></svg>',
  hand: '<svg viewBox="0 0 20 20"><path d="M7.5 10V4.8a1 1 0 0 1 2 0V9.5m0-4.7V3.5a1 1 0 0 1 2 0v6m0-4.2V4.5a1 1 0 0 1 2 0v5.5m0-3.2a1 1 0 0 1 2 0v4.8c0 3.2-2.2 5.4-5.2 5.4-2.1 0-3.7-1.1-4.8-3.1l-1.5-2.7a1 1 0 0 1 1.7-1l1.1 1.6"/></svg>',
  scale: '<svg viewBox="0 0 20 20"><rect x="3.5" y="10.5" width="6" height="6" rx="1.2"/><path d="M10.5 9.5l5.5-5.5m-4 0h4v4M4 7V4.5A1.5 1.5 0 0 1 5.5 3H15a2 2 0 0 1 2 2v9.5A1.5 1.5 0 0 1 15.5 16H13"/></svg>',
  frame: '<svg viewBox="0 0 20 20"><path d="M6.5 3v14M13.5 3v14M3 6.5h14M3 13.5h14"/></svg>',
  rect: '<svg viewBox="0 0 20 20"><rect x="4" y="4" width="12" height="12" rx="1.8"/></svg>',
  pill: '<svg viewBox="0 0 20 20"><rect x="3" y="6" width="14" height="8" rx="4"/></svg>',
  circle: '<svg viewBox="0 0 20 20"><circle cx="10" cy="10" r="6"/></svg>',
  ring: '<svg viewBox="0 0 20 20"><circle cx="10" cy="10" r="6"/><circle cx="10" cy="10" r="2.7"/></svg>',
  line: '<svg viewBox="0 0 20 20"><path d="M4.2 15.8L15.8 4.2"/></svg>',
  star: '<svg viewBox="0 0 20 20"><path d="M10 3.2l2 4.3 4.7.6-3.5 3.2.9 4.7L10 13.7 5.9 16l.9-4.7L3.3 8.1 8 7.5z"/></svg>',
  pen: '<svg viewBox="0 0 20 20"><path d="M11.8 4.2l4 4-6.8 6.8-4.8 1 1-4.8 6.6-7z"/><path d="M4.2 16l3.3-3.3"/><circle cx="9.8" cy="10.2" r="1"/></svg>',
  pencil: '<svg viewBox="0 0 20 20"><path d="M13.5 3.5l3 3-9.2 9.2-3.8.8.8-3.8 9.2-9.2z"/><path d="M11.6 5.4l3 3"/></svg>',
  text: '<svg viewBox="0 0 20 20"><path d="M4.5 5.2V4h11v1.2M10 4v12M7.6 16h4.8"/></svg>',
  icons: '<svg viewBox="0 0 20 20"><circle cx="6.2" cy="6.2" r="2.3"/><rect x="11.5" y="4" width="4.5" height="4.5" rx="1.2"/><path d="M6.2 11.4l2.2 4.4H4l2.2-4.4zM13.8 11.3l.8 1.6 1.7.2-1.2 1.2.3 1.7-1.6-.8-1.5.8.3-1.7-1.2-1.2 1.7-.2z"/></svg>',
  comp: '<svg viewBox="0 0 20 20"><path d="M7.5 4.2C6 4.2 5.6 5 5.6 6.4v1.7c0 1-.6 1.5-1.4 1.9.8.4 1.4.9 1.4 1.9v1.7c0 1.4.4 2.2 1.9 2.2M12.5 4.2c1.5 0 1.9.8 1.9 2.2v1.7c0 1 .6 1.5 1.4 1.9-.8.4-1.4.9-1.4 1.9v1.7c0 1.4-.4 2.2-1.9 2.2"/></svg>',
  comment: '<svg viewBox="0 0 20 20"><path d="M4.5 10.2a5.5 5.5 0 0 1 5.5-5.7h.5a5.5 5.5 0 0 1 0 11H4.5l-.1-5.3z"/></svg>',
  spark: '<svg viewBox="0 0 20 20"><path d="M7.5 3.5l1.1 3.1 3.1 1.1-3.1 1.1L7.5 12l-1.1-3.2L3.3 7.7l3.1-1.1L7.5 3.5zM13.8 10.6l.6 1.7 1.7.6-1.7.6-.6 1.7-.6-1.7-1.7-.6 1.7-.6.6-1.7zM14.2 4.4l.4 1 1 .4-1 .4-.4 1-.4-1-1-.4 1-.4.4-1z"/></svg>',
  chev: '<svg viewBox="0 0 12 12"><path d="M3 4.5l3 3 3-3"/></svg>',
  draw: '<svg viewBox="0 0 20 20"><path d="M3.5 13.5c2-4.5 3.8-4.5 3.8 0 0 3 1.7 3 3.2-1.5 1.5-4.5 3-4.5 3-.5 0 4 1.5 4 3 1.5"/></svg>',
  design: '<svg viewBox="0 0 20 20"><path d="M4.2 3.8v12.4h6.8M4.2 7.2h2M4.2 10.2h2M4.2 13.2h2"/><path d="M11 8.5l5.5 3.5-2.6.8-1 2.7L11 8.5z"/></svg>',
  measure: '<svg viewBox="0 0 20 20"><path d="M10 3.8l5.5 5.5-5.5 5.5-5.5-5.5z"/><path d="M5.5 13.5l4.5 3.2 4.5-3.2"/></svg>',
  code: '<svg viewBox="0 0 20 20"><path d="M7.5 6.5L4 10l3.5 3.5M12.5 6.5L16 10l-3.5 3.5M11 5.2l-2 9.6"/></svg>',
};

const TEXT_PRESETS = [
  ['Heading 28px', { text: 'Heading', look: 'sans', size: 28, weight: 700, pill: false, color: '#FFF8EE' }],
  ['Badge Pill', { text: 'ACTIVE', look: 'mono', size: 12, weight: 700, pill: true, color: '#6DD58C', color2: '#13261B' }],
  ['Editorial', { text: 'Studio', look: 'italic', size: 24, weight: 400, pill: false, color: '#FFE2B8' }],
  ['Caption 13px', { text: 'Subtitle text', look: 'round', size: 13, weight: 600, pill: false, color: '#9DA5B4' }],
];

const CAT_TABS = [
  ['all', 'All'],
  ['ctrl', 'Controls'],
  ['clock', 'Clocks'],
  ['widget', 'Widgets'],
  ['icon', 'Watch Icons'],
  ['app', 'Apps & Faces'],
];

const isFaceScreen = (kind) => kind === 'face' || kind === 'foursides' || kind === 'blankface' || !!CUSTOM_FACES[kind];

export function initDock(stage) {
  const dock = $('dock'), pop = $('dock-pop'), notePop = $('note-pop'), devBox = $('dock-dev');
  if (!dock || !pop) return;

  let openMenu = null, devOpen = false, activeNote = null;
  let allCat = 'all', allQuery = '';

  const closeMenu = () => {
    openMenu = null;
    pop.hidden = true;
    pop.className = 'dock-pop';
    pop.innerHTML = '';
    for (const g of dock.querySelectorAll('.dk-grp')) g.classList.remove('open');
    syncDock();
  };

  const applyShade = (shadeKey) => {
    const c = SHADES[shadeKey];
    if (!c) return;
    const s = home(), was = s.layers.find((l) => l.type === 'shade');
    const l = was && (ROUND || was.look === c.look) ? was : newLayer('shade', { look: c.look, color: was?.color ?? KINDS.shade.color }, s);
    if (ROUND && was) was.look = c.look;
    if (l !== was) change(() => { s.layers = s.layers.filter((o) => o.type !== 'shade'), s.layers.push(l); }, { structure: true });
    select({ type: 'layer', id: l.id });
  };

  const handleDockItem = (item, targetScreen, mx, my, x, y) => {
    const s = targetScreen || activeScreen();
    if (item.mode === 'section') {
      return KINDS[item.key]?.game ? toGames(stage, item.key) : toGallery(stage, item.key);
    }
    if (item.mode === 'shade') return applyShade(item.key);
    if (item.mode === 'screen') {
      const c = SCREEN_CARDS[item.key];
      if (!c) return;
      if (isFaceScreen(c.kind)) return toHomeFace(stage, c.kind);
      const ns = addScreen(stage, null, c.kind);
      if (mx !== undefined && my !== undefined) change(() => { ns.x = Math.round(mx - TW / 2); ns.y = Math.round(my - TH / 2); }, { history: false });
      stage.focus(ns);
      return ns;
    }
    if (!s) return;
    if (item.mode === 'preset') return stage.addPreset(item.key, s, x, y);
    if (item.mode === 'icon') {
      const r = stage.addIcon(item.key, s, x, y);
      if (!stage.drawKeep && stage.tool !== 'select') stage.setTool('select');
      return r;
    }
    if (item.mode === 'kind') {
      if (IN_GALLERY.has(item.key) && !targetScreen) return toGallery(stage, item.key);
      const dst = RADIO_PARTS.has(item.key) && !isRadio(s) ? (screens().find(isRadio) || s) : s;
      return stage.add(item.key, dst, x, y, item.patch || {});
    }
  };

  stage.onDockDrop = (item, s, mx, my, x, y) => handleDockItem(item, s, mx, my, x, y);

  const attachDrag = (el, payloadFn, fromPopover = true) => {
    el.draggable = true;
    el.addEventListener('dragstart', (e) => {
      const payload = typeof payloadFn === 'function' ? payloadFn() : payloadFn;
      e.dataTransfer.setData('text/x-popka-dock', JSON.stringify(payload));
      if (payload.mode === 'kind') e.dataTransfer.setData('text/x-popka-kind', payload.key);
      e.dataTransfer.effectAllowed = 'copy';
      if (fromPopover) setTimeout(() => pop.classList.add('dragging'));
    });
    el.addEventListener('dragend', () => pop.classList.remove('dragging'));
  };

  const addOnActive = (kind, patch = {}) => {
    const s = activeScreen();
    if (!allowedOn(kind, s)) return;
    return stage.add(kind, s, undefined, undefined, patch);
  };

  const openDropdown = (id, anchorEl, render, opts = {}) => {
    if (openMenu === id) return closeMenu();
    closeMenu();
    openMenu = id;
    anchorEl.closest('.dk-grp')?.classList.add('open');
    pop.className = 'dock-pop' + (opts.cls ? ' ' + opts.cls : '');
    pop.innerHTML = '';
    render(pop);
    pop.hidden = false;
    const sr = document.querySelector('.stage').getBoundingClientRect();
    if (opts.center) {
      const left = Math.max(12, Math.round((sr.width - pop.offsetWidth) / 2));
      pop.style.left = left + 'px';
    } else {
      const ar = anchorEl.getBoundingClientRect();
      const left = Math.max(12, Math.min(sr.width - pop.offsetWidth - 12, ar.left - sr.left));
      pop.style.left = left + 'px';
    }
    syncDock();
  };

  const menuBtn = (label, icon, subOrKey, onClick, active = false, dragPayload = null) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'dk-item' + (active ? ' on' : '');
    b.innerHTML = `<span class="dk-ic">${icon}</span><span class="dk-lbl">${label}</span>${subOrKey ? `<span class="dk-k">${subOrKey}</span>` : ''}`;
    b.onclick = () => { closeMenu(); onClick(); };
    if (dragPayload) attachDrag(b, dragPayload, true);
    return b;
  };

  const mkGrp = (id, mainHtml, tip, onMain, onDrop, opts = {}) => {
    const g = document.createElement('div');
    g.className = 'dk-grp' + (opts.shadedDrop ? ' shaded' : '');
    g.dataset.grp = id;
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'dk-btn';
    b.title = tip;
    b.innerHTML = mainHtml;
    b.onclick = () => { if (!opts.keepMenu) closeMenu(); onMain(); };
    if (opts.drag) attachDrag(b, opts.drag, false);
    g.appendChild(b);
    if (onDrop) {
      const d = document.createElement('button');
      d.type = 'button';
      d.className = 'dk-arr';
      d.title = tip + ' options';
      d.innerHTML = DOCK_ICONS.chev;
      d.onclick = (e) => { e.stopPropagation(); openDropdown(id, g, onDrop, opts.dropOpts); };
      g.appendChild(d);
    }
    return g;
  };

  // Build unified All Elements & Icons catalog (same board rules as panels.js + all Watch Icons)
  function buildCatalog() {
    const items = [], seen = new Set();
    const push = (entry) => {
      const sig = `${entry.mode}:${entry.key}:${entry.patch ? JSON.stringify(entry.patch) : ''}`;
      if (seen.has(sig)) return;
      seen.add(sig);
      items.push(entry);
    };

    // 1. Controls & Vector Primitives
    for (const [sub, name] of SHAPE_LOOKS) {
      if (sub === 'path' || !fits('shape')) continue;
      push({
        mode: 'kind', key: 'shape', cat: 'ctrl', name,
        sub: 'Drag or click shape layer',
        svg: DOCK_ICONS[sub] || ICON.shape,
        patch: { look: sub, name },
        watchKey: 'shape',
      });
    }
    for (const k of ['text', 'status', 'btn', 'gauge']) {
      if (!fits(k)) continue;
      push({ mode: 'kind', key: k, cat: 'ctrl', name: KINDS[k].name, sub: KINDS[k].sub, svg: ICON[k] || ICON.stack, watchKey: k });
    }

    // 2. All items from Faces, Layers, App shelves (filtering by current board & fits())
    const catMap = {
      Clock: 'clock',
      Controls: 'ctrl',
      Date: 'widget',
      Weather: 'widget',
      Steps: 'widget',
      Battery: 'widget',
      Combined: 'widget',
      Backgrounds: 'widget',
      Agent: 'widget',
      Radio: 'widget',
      More: 'widget',
      'Built-in': 'app',
      Gallery: 'app',
      'Clean UI': 'app',
      Shade: 'app',
      Media: 'app',
      Info: 'app',
      Games: 'app',
      Tools: 'app',
    };

    for (const shelfId of ['face', 'app', 'faces']) {
      for (const cat of SHELVES[shelfId] || []) {
        const cTag = catMap[cat.name] || 'widget';
        for (const key of cat.items) {
          if (!fits(key)) continue;
          if (SCREEN_CARDS[key]) {
            const c = SCREEN_CARDS[key];
            push({ mode: 'screen', key, cat: 'app', name: c.name, sub: c.sub, svg: ICON[c.icon] || ICON.screen, watchKey: key });
          } else if (SHADES[key]) {
            const c = SHADES[key];
            push({ mode: 'shade', key, cat: 'app', name: c.name + ' shade', sub: KINDS.shade.sub, svg: ICON.shade, watchKey: key });
          } else if (FACE_PRESETS[key]) {
            const p = FACE_PRESETS[key];
            const firstKind = p.parts[0][0];
            push({ mode: 'preset', key, cat: cTag, name: p.name, sub: KINDS[firstKind]?.sub || 'Watch preset', svg: ICON[p.icon] || ICON[firstKind] || ICON.clock, watchKey: key });
          } else if (KINDS[key]) {
            const d = KINDS[key];
            const mode = d.group === 'section' ? 'section' : 'kind';
            const finalCat = IN_GALLERY.has(key) || mode === 'section' ? 'app' : cTag;
            push({ mode, key, cat: finalCat, name: d.name, sub: d.sub, svg: ICON[key] || ICON.widgets, watchKey: key });
          }
        }
      }
    }

    // Also include remaining gallery / weather / steps parts directly draggable
    for (const key of ['title', 'card', 'devcard', 'edge', 'scroll', 'city', 'wxicon', 'wxtemp', 'wxhilo', 'hourly', 'feels', 'dots', 'arc', 'stnum', 'stcap', 'stfoot', 'stchart', 'curve', 'weekarc', 'forecast', 'dateframe', 'dotclock', 'infoline']) {
      if (!fits(key) || !KINDS[key]) continue;
      const d = KINDS[key];
      const finalCat = IN_GALLERY.has(key) ? 'app' : 'widget';
      push({ mode: 'kind', key, cat: finalCat, name: d.name, sub: d.sub, svg: ICON[key] || ICON.widgets, watchKey: key });
    }

    // 3. All 45+ FontAwesome Watch Icons (drag onto screen -> compact icon button or gallery card)
    for (const [ik, code] of Object.entries(FA_ICONS)) {
      const label = ik[0].toUpperCase() + ik.slice(1);
      push({
        mode: 'icon', key: ik, cat: 'icon', name: label,
        sub: `Drag icon onto screen (${ik})`,
        glyph: String.fromCodePoint(code),
      });
    }
    return items;
  }

  // Dock toolbar groups matching Figma layout
  const gPtr = mkGrp('ptr', DOCK_ICONS.select, 'Select / Move (V)', () => stage.setTool('select'), (p) => {
    p.append(
      menuBtn('Move', DOCK_ICONS.select, 'V', () => stage.setTool('select'), stage.tool === 'select'),
      menuBtn('Hand / Pan', DOCK_ICONS.hand, 'H', () => stage.setTool('hand'), stage.tool === 'hand'),
      menuBtn('Scale', DOCK_ICONS.scale, 'K', () => stage.setTool('scale'), stage.tool === 'scale'),
    );
  });

  const gFrame = mkGrp('frame', DOCK_ICONS.frame, 'Frame & Grid (G) · drag DateFrame', () => {
    stage.showGrid = !stage.showGrid;
    syncDock();
    stage.rev++;
  }, (p) => {
    p.append(
      menuBtn('New screen', DOCK_ICONS.frame, 'F', () => { const s = addScreen(stage); select({ type: 'screen', id: s.id }); stage.focus(s); }, false, { mode: 'screen', key: 'empty' }),
      menuBtn(stage.showGrid ? 'Hide 20px grid' : 'Show 20px grid', DOCK_ICONS.frame, 'G', () => { stage.showGrid = !stage.showGrid; syncDock(); stage.rev++; }, stage.showGrid),
      menuBtn('Date frame', DOCK_ICONS.rect, 'Drag', () => addOnActive('dateframe'), false, { mode: 'kind', key: 'dateframe' }),
    );
  }, { drag: () => ({ mode: 'kind', key: 'dateframe' }) });

  const gShape = mkGrp('shape', DOCK_ICONS.rect, 'Shapes (R) — click, drag-draw, or drag onto screen', () => stage.setTool('shape'), (p) => {
    for (const [k, name, sc] of [['rect', 'Rectangle', 'R'], ['pill', 'Pill capsule', ''], ['circle', 'Circle', 'O'], ['ring', 'Ring halo', ''], ['line', 'Line divider', 'L'], ['star', 'Star badge', '']]) {
      p.append(menuBtn(name, DOCK_ICONS[k], sc, () => stage.setTool('shape', { shapeSub: k }), stage.tool === 'shape' && stage.shapeSub === k, { mode: 'kind', key: 'shape', patch: { look: k, name } }));
    }
  }, { drag: () => ({ mode: 'kind', key: 'shape', patch: { look: stage.shapeSub } }) });

  const gPen = mkGrp('pen', DOCK_ICONS.pen, 'Pen Vector Path (P)', () => stage.setTool(stage.tool === 'pencil' ? 'pencil' : 'pen'), (p) => {
    p.append(
      menuBtn('Pen vector path', DOCK_ICONS.pen, 'P', () => stage.setTool('pen'), stage.tool === 'pen'),
      menuBtn('Pencil freehand', DOCK_ICONS.pencil, '', () => stage.setTool('pencil'), stage.tool === 'pencil'),
    );
  });

  const gText = mkGrp('text', DOCK_ICONS.text, 'Text (T) — click screen or drag directly onto screen', () => stage.setTool('text'), (p) => {
    p.classList.add('wide');
    const hdr = document.createElement('div');
    hdr.className = 'dk-hd';
    hdr.textContent = '5 Fonts · Pick font or drag preset';
    p.appendChild(hdr);
    const fonts = [['sans', 'Google Sans', '"Google Sans Flex", sans-serif'],
      ['serif', 'Instrument Serif', '"Instrument Serif", Georgia, serif'],
      ['italic', 'Serif Italic', '"Instrument Serif", Georgia, serif'],
      ['mono', 'JetBrains Mono', '"JetBrains Mono", monospace'],
      ['round', 'Nunito Rounded', '"Nunito", sans-serif']];
    for (const [id, name, fam] of fonts) {
      const b = document.createElement('button');
      b.type = 'button';
      b.className = 'dk-item' + (stage.textFont === id ? ' on' : '');
      b.innerHTML = `<span class="dk-aa" style="font-family:${fam};${id === 'italic' ? 'font-style:italic' : ''}">Aa</span><span class="dk-lbl">${name}</span><span class="dk-k">Drag/Place</span>`;
      b.onclick = () => { closeMenu(); stage.setTool('text', { textFont: id }); };
      attachDrag(b, { mode: 'kind', key: 'text', patch: { look: id } }, true);
      p.appendChild(b);
    }
    const sep = document.createElement('div');
    sep.className = 'dk-sep-h';
    p.appendChild(sep);
    for (const [lbl, cfg] of TEXT_PRESETS) {
      p.append(menuBtn(`+ ${lbl}`, DOCK_ICONS.text, 'Drag', () => addOnActive('text', { ...cfg }), false, { mode: 'kind', key: 'text', patch: { ...cfg } }));
    }
  }, { shadedDrop: true, drag: () => ({ mode: 'kind', key: 'text', patch: { look: stage.textFont } }) });

  const gIcon = mkGrp('icons', DOCK_ICONS.icons, 'Watch Icons (I) — drag any icon onto screen or layer', () => openDropdown('icons', gIcon, renderIconsMenu, { cls: 'icons-tray', center: false }),
    (p) => renderIconsMenu(p), { keepMenu: true, dropOpts: { cls: 'icons-tray', center: false } });

  function renderIconsMenu(p) {
    const entries = Object.entries(FA_ICONS);
    const head = document.createElement('div');
    head.className = 'dk-tray-hd';
    head.innerHTML = `<div class="dk-tray-top"><span class="dk-tray-title">Icons <b id="dk-ic-n">${entries.length}</b></span><span class="dk-tray-tip">Drag &amp; drop or click</span></div>`;
    const search = document.createElement('input');
    search.type = 'search';
    search.className = 'dk-search';
    search.placeholder = 'Filter icons (battery, wifi, heart…)';
    search.addEventListener('keydown', (e) => e.stopPropagation());
    head.appendChild(search);
    const grid = document.createElement('div');
    grid.className = 'dk-fa-grid';
    const draw = () => {
      const q = search.value.trim().toLowerCase();
      const list = entries.filter(([k]) => !q || k.includes(q));
      head.querySelector('#dk-ic-n').textContent = String(list.length);
      grid.innerHTML = '';
      if (!list.length) {
        grid.innerHTML = '<div class="dk-empty">No matching icons</div>';
        return;
      }
      for (const [k, code] of list) {
        const b = document.createElement('button');
        b.type = 'button';
        b.className = 'dk-fa-btn';
        b.title = `${k[0].toUpperCase() + k.slice(1)} — drag onto watch screen or card, or click to add`;
        b.textContent = String.fromCodePoint(code);
        b.onclick = () => handleDockItem({ mode: 'icon', key: k });
        attachDrag(b, { mode: 'icon', key: k }, true);
        grid.appendChild(b);
      }
    };
    search.addEventListener('input', draw);
    p.append(head, grid);
    draw();
  }

  const gComp = mkGrp('comp', DOCK_ICONS.comp, 'All Elements & Icons (E) — drag & drop onto screen', () => openDropdown('comp', gComp, renderCompMenu, { cls: 'all-tray', center: true }),
    (p) => renderCompMenu(p), { keepMenu: true, dropOpts: { cls: 'all-tray', center: true } });

  function renderCompMenu(p) {
    const allItems = buildCatalog();
    const head = document.createElement('div');
    head.className = 'dk-tray-hd';
    head.innerHTML = `<div class="dk-tray-top"><span class="dk-tray-title">All Elements &amp; Icons <b id="dk-all-n">${allItems.length}</b></span><span class="dk-tray-tip">Drag &amp; drop onto watch screen or click</span></div>`;
    const search = document.createElement('input');
    search.type = 'search';
    search.className = 'dk-search';
    search.placeholder = 'Search clocks, shapes, widgets, apps, icons…';
    search.value = allQuery;
    search.addEventListener('keydown', (e) => e.stopPropagation());
    head.appendChild(search);

    const tabs = document.createElement('div');
    tabs.className = 'dk-tabs';
    const grid = document.createElement('div');
    grid.className = 'dk-all-grid';

    const drawGrid = () => {
      const q = allQuery.trim().toLowerCase();
      const filtered = allItems.filter((it) => (allCat === 'all' || it.cat === allCat)
        && (!q || it.name.toLowerCase().includes(q) || it.key.toLowerCase().includes(q) || (it.sub || '').toLowerCase().includes(q)));
      const nEl = head.querySelector('#dk-all-n');
      if (nEl) nEl.textContent = String(filtered.length);
      grid.innerHTML = '';
      if (!filtered.length) {
        const empty = document.createElement('div');
        empty.className = 'dk-empty';
        empty.textContent = 'No matching elements or icons';
        grid.appendChild(empty);
        return;
      }
      for (const it of filtered) {
        const b = document.createElement('button');
        b.type = 'button';
        b.className = 'dk-tile';
        const where = it.watchKey ? placesOf(it.watchKey) : [];
        if (where.length) b.classList.add('on-watch');
        b.title = `${it.name}${it.sub ? ' — ' + it.sub : ''}. Drag onto watch screen or click to add.`;
        const iconHtml = it.glyph
          ? `<span class="dk-tile-fa" aria-hidden="true">${it.glyph}</span>`
          : `<span class="dk-tile-ic" aria-hidden="true">${it.svg}</span>`;
        const badgeHtml = where.length ? `<span class="dk-tile-cnt" title="On watch: ${where.join(', ')}">${where.length}</span>` : '';
        b.innerHTML = `${badgeHtml}${iconHtml}<span class="dk-tile-nm">${it.name}</span>`;
        b.onclick = () => {
          handleDockItem(it);
          drawGrid();
        };
        attachDrag(b, { mode: it.mode, key: it.key, ...(it.patch ? { patch: it.patch } : {}) }, true);
        grid.appendChild(b);
      }
    };

    for (const [cid, cname] of CAT_TABS) {
      const t = document.createElement('button');
      t.type = 'button';
      t.className = 'dk-tab' + (allCat === cid ? ' on' : '');
      t.textContent = cname;
      t.onclick = () => {
        allCat = cid;
        for (const q of tabs.children) q.classList.toggle('on', q === t);
        drawGrid();
      };
      tabs.appendChild(t);
    }
    search.addEventListener('input', () => {
      allQuery = search.value;
      drawGrid();
    });

    p.append(head, tabs, grid);
    drawGrid();
  }

  const gComment = mkGrp('comment', DOCK_ICONS.comment, 'Pin comment note (C)', () => stage.setTool(stage.tool === 'comment' ? 'select' : 'comment'));

  const gSpark = mkGrp('spark', DOCK_ICONS.spark, 'Quick Faces, Align & FX', () => openDropdown('spark', gSpark, renderActionsMenu, { cls: 'wide' }), renderActionsMenu);
  function renderActionsMenu(p) {
    p.classList.add('wide');
    const h1 = document.createElement('div');
    h1.className = 'dk-hd';
    h1.textContent = 'Align selected layer';
    p.appendChild(h1);
    const l = selected();
    const row = document.createElement('div');
    row.className = 'dk-acts';
    for (const [lbl, fn] of [
      ['Center X', () => change(() => { l.dx = 0; })],
      ['Center Y', () => change(() => { l.dy = 0; })],
      ['Center Both', () => change(() => { l.dx = 0; l.dy = 0; })],
      ['Top', () => { const s = screenOf(l.id); change(() => { const a = s.layers; a.splice(a.indexOf(l), 1); a.push(l); }, { structure: true }); }],
    ]) {
      const b = document.createElement('button');
      b.type = 'button';
      b.className = 'dk-pill';
      b.textContent = lbl;
      b.disabled = !l || KINDS[l.type]?.fixed;
      b.onclick = () => { closeMenu(); fn(); };
      row.appendChild(b);
    }
    p.appendChild(row);
    const scr = activeScreen();
    const hasArrange = scr && scr.layers.some((q) => q.type === 'card' || q.type === 'devcard' || q.type === 'btn');
    const hArr = document.createElement('div');
    hArr.className = 'dk-hd';
    hArr.textContent = scr?.layers.some((q) => q.type === 'card' || q.type === 'devcard') ? 'Cards → Icon Buttons & Arrange' : 'Arrange Icon Buttons';
    p.appendChild(hArr);
    const arrRow = document.createElement('div');
    arrRow.className = 'dk-acts';
    for (const [lbl, mode, st] of [
      ['3-Col Grid', 'grid3', 'badge'],
      ['2-Col Grid', 'grid2', 'badge'],
      ['Icon Row', 'row', 'badge'],
      ['Circle Ring', 'circle', 'badge'],
      ['Square Grid', 'grid3', 'square'],
      ['Bare Icons', 'grid3', 'icon'],
    ]) {
      const b = document.createElement('button');
      b.type = 'button';
      b.className = 'dk-pill';
      b.textContent = lbl;
      b.disabled = !hasArrange;
      b.onclick = () => { closeMenu(); arrangeIcons(stage, scr, mode, st); };
      arrRow.appendChild(b);
    }
    p.appendChild(arrRow);
    const hClip = document.createElement('div');
    hClip.className = 'dk-hd';
    hClip.textContent = 'Clipboard & Smart Linking';
    p.appendChild(hClip);
    const clipRow = document.createElement('div');
    clipRow.className = 'dk-acts';
    for (const [lbl, dis, fn] of [
      ['Copy (⌘C)', !l, () => { if (copyLayer(l.id)) saved.note = `${l.name}: copied — paste anywhere with ⌘V or right-click`; }],
      ['Cut (⌘X)', !l, () => { if (copyLayer(l.id)) { const nm = l.name; remove(l.id); saved.note = `${nm}: cut — paste anywhere with ⌘V`; } }],
      ['Paste (⌘V)', !hasClipboard(), () => { const dst = activeScreen(), [px, py] = stage.pointerSpot(dst); pasteLayer(stage, dst, px, py); }],
      ['Auto-Link Apps', false, () => {
        let count = 0;
        change((proj) => { count = autoLinkScreens(proj); }, { structure: true });
        saved.note = count ? `Linked ${count} app button${count === 1 ? '' : 's'} to matching screens` : 'All matching app buttons are already linked';
      }],
    ]) {
      const b = document.createElement('button');
      b.type = 'button';
      b.className = 'dk-pill';
      b.textContent = lbl;
      b.disabled = !!dis;
      b.onclick = () => { closeMenu(); fn(); };
      clipRow.appendChild(b);
    }
    p.appendChild(clipRow);
    const h2 = document.createElement('div');
    h2.className = 'dk-hd';
    h2.textContent = 'Apply curated watch face';
    p.appendChild(h2);
    for (const [key, title] of [['cyberorb', 'Cyber Orb'], ['telemetry', 'Telemetry Pro'], ['minglass', 'Minimal Glass'], ['foursides', 'Four Sides']]) {
      p.append(menuBtn(title, DOCK_ICONS.spark, 'Apply', () => makeHome(stage, key)));
    }
  }

  const divider = document.createElement('span');
  divider.className = 'dk-div';

  const modes = document.createElement('div');
  modes.className = 'dk-modes';
  const mkMode = (id, svg, tip, onClick) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'dk-m';
    b.dataset.dkMode = id;
    b.title = tip;
    b.innerHTML = svg;
    b.onclick = () => { closeMenu(); onClick(); };
    return b;
  };
  const mDraw = mkMode('draw', DOCK_ICONS.draw, 'Continuous Draw mode', () => {
    stage.drawKeep = !stage.drawKeep;
    if (stage.drawKeep && stage.tool === 'select') stage.setTool('pencil');
    syncDock();
  });
  const mDesign = mkMode('design', DOCK_ICONS.design, 'Design mode (V)', () => {
    stage.drawKeep = false;
    stage.setTool('select');
    syncDock();
  });
  const mMeasure = mkMode('measure', DOCK_ICONS.measure, 'Redline edge spacing & dimensions', () => {
    stage.showMeasure = !stage.showMeasure;
    syncDock();
    stage.rev++;
  });
  const mCode = mkMode('code', DOCK_ICONS.code, 'Dev Inspector — pixel bounds & layer spec', () => {
    devOpen = !devOpen;
    syncDock();
    renderDevInspector();
  });
  modes.append(mDraw, mDesign, mMeasure, mCode);

  dock.append(gPtr, gFrame, gShape, gPen, gText, gIcon, gComp, gComment, gSpark, divider, modes);

  function syncDock() {
    const setOn = (grpId, on) => dock.querySelector(`[data-grp="${grpId}"]`)?.classList.toggle('on', !!on);
    const ptrBtn = gPtr.querySelector('.dk-btn');
    ptrBtn.innerHTML = stage.tool === 'hand' ? DOCK_ICONS.hand : stage.tool === 'scale' ? DOCK_ICONS.scale : DOCK_ICONS.select;
    setOn('ptr', ['select', 'hand', 'scale'].includes(stage.tool));
    setOn('frame', stage.showGrid);
    gShape.querySelector('.dk-btn').innerHTML = DOCK_ICONS[stage.shapeSub] || DOCK_ICONS.rect;
    setOn('shape', stage.tool === 'shape');
    gPen.querySelector('.dk-btn').innerHTML = stage.tool === 'pencil' ? DOCK_ICONS.pencil : DOCK_ICONS.pen;
    setOn('pen', stage.tool === 'pen' || stage.tool === 'pencil');
    setOn('text', stage.tool === 'text');
    setOn('icons', openMenu === 'icons');
    setOn('comp', openMenu === 'comp');
    setOn('comment', stage.tool === 'comment');

    mDraw.classList.toggle('on', stage.drawKeep);
    mDesign.classList.toggle('on', !stage.drawKeep && stage.tool === 'select');
    mMeasure.classList.toggle('on', stage.showMeasure);
    mCode.classList.toggle('on', devOpen);
    renderDevInspector();
  }

  function renderDevInspector() {
    if (!devBox) return;
    devBox.hidden = !devOpen || state.mode === 'try';
    if (devBox.hidden) return;
    const l = selected(), s = l ? screenOf(l.id) : activeScreen();
    if (!s) return;
    if (!l) {
      devBox.innerHTML = `<div class="dev-hd"><span>Dev Inspect · ${s.name}</span><button type="button" id="dev-close">×</button></div>`
        + `<div class="dev-grid"><span>Board</span><b>${BOARD.short} (${TW}×${TH})</b><span>Layers</span><b>${s.layers.length}</b><span>Notes</span><b>${(s.notes || []).length}</b></div>`;
    } else {
      const box = stage.boxes(s)[s.layers.indexOf(l)];
      const bx = box ? `${Math.round(box[0])}, ${Math.round(box[1])}` : '—';
      const sz = box && box[2] > box[0] ? `${Math.round(box[2] - box[0])} × ${Math.round(box[3] - box[1])} px` : '—';
      const cols = ['color', 'color2', 'color3'].filter((k) => k in l).map((k) => `<button type="button" class="dev-sw" data-hex="${l[k]}" title="Copy ${l[k]}"><i style="background:${l[k]}"></i>${l[k]}</button>`).join('');
      const meta = [`kind: FL_${l.type.toUpperCase()}`, `dx: ${Math.round(l.dx)}`, `dy: ${Math.round(l.dy)}`,
        'size' in l ? `size: ${l.size}px` : null, 'scale' in l ? `scale: ${Math.round(l.scale * 100)}%` : null,
        'span' in l ? `span: ${l.span}` : null, 'span2' in l ? `h/stroke: ${l.span2}` : null, l.look ? `look: ${l.look}` : null].filter(Boolean).join(' · ');
      devBox.innerHTML = `<div class="dev-hd"><span>${l.name} (${l.type})</span><button type="button" id="dev-close">×</button></div>`
        + `<div class="dev-grid"><span>Box XY</span><b>${bx}</b><span>Size</span><b>${sz}</b><span>Offset</span><b>${Math.round(l.dx)}, ${Math.round(l.dy)}</b></div>`
        + (cols ? `<div class="dev-cols">${cols}</div>` : '')
        + `<pre class="dev-code">${meta}</pre>`;
      for (const sw of devBox.querySelectorAll('.dev-sw')) {
        sw.onclick = () => navigator.clipboard?.writeText(sw.dataset.hex);
      }
    }
    devBox.querySelector('#dev-close').onclick = () => { devOpen = false; syncDock(); };
  }

  // Comment pin editor popup
  const closeNotePop = () => { activeNote = null; if (notePop) notePop.hidden = true; };
  stage.notesHook = (s, x, y, existing) => {
    if (!notePop) return;
    let note = existing;
    if (!note) {
      note = { id: 'n' + Date.now().toString(36), x, y, text: '' };
      change(() => { if (!s.notes) s.notes = []; s.notes.push(note); });
      if (!stage.drawKeep) stage.setTool('select');
    }
    activeNote = { screen: s, note };
    const [vx, vy] = stage.toView(s.x + note.x, s.y + note.y);
    notePop.innerHTML = `<textarea id="note-ta" rows="2" placeholder="Leave a design note…"></textarea>`
      + `<div class="note-acts"><button type="button" id="note-del" class="ghost small">Delete</button><button type="button" id="note-ok" class="primary small">Done</button></div>`;
    const ta = notePop.querySelector('#note-ta');
    ta.value = note.text || '';
    notePop.hidden = false;
    notePop.style.left = Math.max(12, Math.min(window.innerWidth - 250, vx + 16)) + 'px';
    notePop.style.top = Math.max(54, Math.min(window.innerHeight - 160, vy - 12)) + 'px';
    ta.focus();
    ta.oninput = () => change(() => { note.text = ta.value; }, { history: false });
    notePop.querySelector('#note-ok').onclick = () => { if (!note.text.trim()) s.notes = s.notes.filter((q) => q !== note); closeNotePop(); stage.rev++; };
    notePop.querySelector('#note-del').onclick = () => { change(() => { s.notes = (s.notes || []).filter((q) => q !== note); }); closeNotePop(); stage.rev++; };
  };

  stage.toolHook = syncDock;
  state && syncDock();
  window.addEventListener('pointerdown', (e) => {
    if (openMenu && !e.target.closest('#dock') && !e.target.closest('#dock-pop')) closeMenu();
    if (activeNote && !e.target.closest('#note-pop') && !e.target.closest('#viewport')) closeNotePop();
  });
  return {
    sync: syncDock,
    closeMenu,
    toggleIcons: () => openDropdown('icons', gIcon, renderIconsMenu, { cls: 'icons-tray', center: false }),
    toggleAll: () => openDropdown('comp', gComp, renderCompMenu, { cls: 'all-tray', center: true }),
    isOpen: () => !!openMenu,
  };
}
