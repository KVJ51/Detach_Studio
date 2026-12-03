// dock.js — Figma-inspired floating bottom toolbar for PopkaStudio: Selection/Hand/Scale, Frame/Grid,
// Shapes (hardware FL_SHAPE), Pen/Pencil vector paths, 5-font Text Foundry, Components, Comments & Dev Inspector.
import {
  state, activeScreen, selected, select, change, emit, newLayer, KIND_INDEX, allowedOn,
  TEXT_FONTS, SHAPE_LOOKS, CUSTOM_FACES, KINDS, screens, layerById, screenOf,
} from './state.js';
import { addScreen, makeHome } from './panels.js';
import { TW, TH, BOARD } from './screen.js';

const $ = (id) => document.getElementById(id);

const ICONS = {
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
  comp: '<svg viewBox="0 0 20 20"><path d="M7.5 4.2C6 4.2 5.6 5 5.6 6.4v1.7c0 1-.6 1.5-1.4 1.9.8.4 1.4.9 1.4 1.9v1.7c0 1.4.4 2.2 1.9 2.2M12.5 4.2c1.5 0 1.9.8 1.9 2.2v1.7c0 1 .6 1.5 1.4 1.9-.8.4-1.4.9-1.4 1.9v1.7c0 1.4-.4 2.2-1.9 2.2"/></svg>',
  comment: '<svg viewBox="0 0 20 20"><path d="M4.5 10.2a5.5 5.5 0 0 1 5.5-5.7h.5a5.5 5.5 0 0 1 0 11H4.5l-.1-5.3z"/></svg>',
  spark: '<svg viewBox="0 0 20 20"><path d="M7.5 3.5l1.1 3.1 3.1 1.1-3.1 1.1L7.5 12l-1.1-3.2L3.3 7.7l3.1-1.1L7.5 3.5zM13.8 10.6l.6 1.7 1.7.6-1.7.6-.6 1.7-.6-1.7-1.7-.6 1.7-.6.6-1.7zM14.2 4.4l.4 1 1 .4-1 .4-.4 1-.4-1-1-.4 1-.4.4-1z"/></svg>',
  chev: '<svg viewBox="0 0 12 12"><path d="M3 4.5l3 3 3-3"/></svg>',
  draw: '<svg viewBox="0 0 20 20"><path d="M3.5 13.5c2-4.5 3.8-4.5 3.8 0 0 3 1.7 3 3.2-1.5 1.5-4.5 3-4.5 3-.5 0 4 1.5 4 3 1.5"/></svg>',
  design: '<svg viewBox="0 0 20 20"><path d="M4.2 3.8v12.4h6.8M4.2 7.2h2M4.2 10.2h2M4.2 13.2h2"/><path d="M11 8.5l5.5 3.5-2.6.8-1 2.7L11 8.5z"/></svg>',
  measure: '<svg viewBox="0 0 20 20"><path d="M10 3.8l5.5 5.5-5.5 5.5-5.5-5.5z"/><path d="M5.5 13.5l4.5 3.2 4.5-3.2"/></svg>',
  code: '<svg viewBox="0 0 20 20"><path d="M7.5 6.5L4 10l3.5 3.5M12.5 6.5L16 10l-3.5 3.5M11 5.2l-2 9.6"/></svg>',
};

const COMP_ITEMS = [
  ['shape', 'Shape', 'Rect, pill, ring, line, star'],
  ['text', 'Text', '5 custom fonts on any page'],
  ['status', 'Status bar', 'Wi-Fi & live battery pill'],
  ['btn', 'Action button', 'Link, chime, AOD, sleep'],
  ['gauge', 'Arc gauge', '270° CPU, RAM, steps dial'],
  ['clock', 'Time clock', 'Primary timepiece digits'],
  ['sclock', '16-Look clock', 'Neon, Sunset, Serif, LCD'],
  ['date', 'Date', 'Weekday and calendar'],
  ['weather', 'Weather pill', 'Condition icon & temp'],
  ['batring', 'Battery ring', 'Perimeter charge arc'],
  ['stepring', 'Steps ring', 'Activity progress arc'],
  ['agent', 'Agent orb', 'Expressive AI dot moods'],
  ['stars', 'Stars sky', 'Twinkling meteor field'],
  ['shade', 'Quick shade', 'Frosted control sheet'],
];

const TEXT_PRESETS = [
  ['Heading 28px', { text: 'Heading', look: 'sans', size: 28, weight: 700, pill: false, color: '#FFF8EE' }],
  ['Badge Pill', { text: 'ACTIVE', look: 'mono', size: 12, weight: 700, pill: true, color: '#6DD58C', color2: '#13261B' }],
  ['Editorial', { text: 'Studio', look: 'italic', size: 24, weight: 400, pill: false, color: '#FFE2B8' }],
  ['Caption 13px', { text: 'Subtitle text', look: 'round', size: 13, weight: 600, pill: false, color: '#9DA5B4' }],
];

export function initDock(stage) {
  const dock = $('dock'), pop = $('dock-pop'), notePop = $('note-pop'), devBox = $('dock-dev');
  if (!dock || !pop) return;

  let openMenu = null, devOpen = false, activeNote = null;

  const closeMenu = () => {
    openMenu = null;
    pop.hidden = true;
    pop.innerHTML = '';
    for (const g of dock.querySelectorAll('.dk-grp')) g.classList.remove('open');
  };

  const addOnActive = (kind, patch = {}) => {
    const s = activeScreen();
    if (!allowedOn(kind, s)) return;
    const base = stage.live?.bases?.[KIND_INDEX[kind]];
    const l = newLayer(kind, patch, s);
    if (!('dx' in patch) && !('dy' in patch) && base) l.dx = 0, l.dy = 0;
    change(() => {
      if (kind === 'stars') s.layers.unshift(l);
      else s.layers.push(l);
    }, { structure: true });
    select({ type: 'layer', id: l.id });
    return l;
  };

  const openDropdown = (id, anchorEl, render) => {
    if (openMenu === id) return closeMenu();
    closeMenu();
    openMenu = id;
    anchorEl.closest('.dk-grp')?.classList.add('open');
    pop.innerHTML = '';
    render(pop);
    pop.hidden = false;
    const ar = anchorEl.getBoundingClientRect(), sr = document.querySelector('.stage').getBoundingClientRect();
    const left = Math.max(12, Math.min(sr.width - pop.offsetWidth - 12, ar.left - sr.left));
    pop.style.left = left + 'px';
  };

  const menuBtn = (label, icon, subOrKey, onClick, active = false) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'dk-item' + (active ? ' on' : '');
    b.innerHTML = `<span class="dk-ic">${icon}</span><span class="dk-lbl">${label}</span>${subOrKey ? `<span class="dk-k">${subOrKey}</span>` : ''}`;
    b.onclick = () => { closeMenu(); onClick(); };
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
    b.onclick = () => { closeMenu(); onMain(); };
    g.appendChild(b);
    if (onDrop) {
      const d = document.createElement('button');
      d.type = 'button';
      d.className = 'dk-arr';
      d.title = tip + ' options';
      d.innerHTML = ICONS.chev;
      d.onclick = (e) => { e.stopPropagation(); openDropdown(id, g, onDrop); };
      g.appendChild(d);
    }
    return g;
  };

  // Build dock groups cleanly matching Figma toolbar order
  const gPtr = mkGrp('ptr', ICONS.select, 'Select / Move (V)', () => stage.setTool('select'), (p) => {
    p.append(
      menuBtn('Move', ICONS.select, 'V', () => stage.setTool('select'), stage.tool === 'select'),
      menuBtn('Hand / Pan', ICONS.hand, 'H', () => stage.setTool('hand'), stage.tool === 'hand'),
      menuBtn('Scale', ICONS.scale, 'K', () => stage.setTool('scale'), stage.tool === 'scale'),
    );
  });

  const gFrame = mkGrp('frame', ICONS.frame, 'Frame & Grid (G)', () => {
    stage.showGrid = !stage.showGrid;
    syncDock();
    stage.rev++;
  }, (p) => {
    p.append(
      menuBtn('New screen', ICONS.frame, 'F', () => { const s = addScreen(stage); select({ type: 'screen', id: s.id }); stage.focus(s); }),
      menuBtn(stage.showGrid ? 'Hide 20px grid' : 'Show 20px grid', ICONS.frame, 'G', () => { stage.showGrid = !stage.showGrid; syncDock(); stage.rev++; }, stage.showGrid),
      menuBtn('Date frame', ICONS.rect, '', () => addOnActive('dateframe')),
    );
  });

  const gShape = mkGrp('shape', ICONS.rect, 'Shapes (R) — click or drag on screen', () => stage.setTool('shape'), (p) => {
    for (const [k, name, sc] of [['rect', 'Rectangle', 'R'], ['pill', 'Pill capsule', ''], ['circle', 'Circle', 'O'], ['ring', 'Ring halo', ''], ['line', 'Line divider', 'L'], ['star', 'Star badge', '']]) {
      p.append(menuBtn(name, ICONS[k], sc, () => stage.setTool('shape', { shapeSub: k }), stage.tool === 'shape' && stage.shapeSub === k));
    }
  });

  const gPen = mkGrp('pen', ICONS.pen, 'Pen Vector Path (P)', () => stage.setTool(stage.tool === 'pencil' ? 'pencil' : 'pen'), (p) => {
    p.append(
      menuBtn('Pen vector path', ICONS.pen, 'P', () => stage.setTool('pen'), stage.tool === 'pen'),
      menuBtn('Pencil freehand', ICONS.pencil, '', () => stage.setTool('pencil'), stage.tool === 'pencil'),
    );
  });

  const gText = mkGrp('text', ICONS.text, 'Text (T) — click on screen', () => stage.setTool('text'), (p) => {
    p.classList.add('wide');
    const hdr = document.createElement('div');
    hdr.className = 'dk-hd';
    hdr.textContent = '5 Fonts · Pick font or preset';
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
      b.innerHTML = `<span class="dk-aa" style="font-family:${fam};${id === 'italic' ? 'font-style:italic' : ''}">Aa</span><span class="dk-lbl">${name}</span><span class="dk-k">Place</span>`;
      b.onclick = () => { closeMenu(); stage.setTool('text', { textFont: id }); };
      p.appendChild(b);
    }
    const sep = document.createElement('div');
    sep.className = 'dk-sep-h';
    p.appendChild(sep);
    for (const [lbl, cfg] of TEXT_PRESETS) {
      p.append(menuBtn(`+ ${lbl}`, ICONS.text, '', () => addOnActive('text', { ...cfg })));
    }
  }, { shadedDrop: true });

  const gComp = mkGrp('comp', ICONS.comp, 'Watch Components', () => openDropdown('comp', gComp, renderCompMenu), renderCompMenu);
  function renderCompMenu(p) {
    p.classList.add('grid');
    for (const [kind, name, sub] of COMP_ITEMS) {
      const ok = allowedOn(kind, activeScreen());
      const b = document.createElement('button');
      b.type = 'button';
      b.className = 'dk-card';
      b.disabled = !ok;
      b.innerHTML = `<b>${name}</b><span>${sub}</span>`;
      b.onclick = () => { closeMenu(); addOnActive(kind); };
      p.appendChild(b);
    }
  }

  const gComment = mkGrp('comment', ICONS.comment, 'Pin comment note (C)', () => stage.setTool(stage.tool === 'comment' ? 'select' : 'comment'));

  const gSpark = mkGrp('spark', ICONS.spark, 'Quick Faces, Align & FX', () => openDropdown('spark', gSpark, renderActionsMenu), renderActionsMenu);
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
    const h2 = document.createElement('div');
    h2.className = 'dk-hd';
    h2.textContent = 'Apply curated watch face';
    p.appendChild(h2);
    for (const [key, title] of [['cyberorb', 'Cyber Orb'], ['telemetry', 'Telemetry Pro'], ['minglass', 'Minimal Glass'], ['foursides', 'Four Sides']]) {
      p.append(menuBtn(title, ICONS.spark, 'Apply', () => makeHome(stage, key)));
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
  const mDraw = mkMode('draw', ICONS.draw, 'Continuous Draw mode', () => {
    stage.drawKeep = !stage.drawKeep;
    if (stage.drawKeep && stage.tool === 'select') stage.setTool('pencil');
    syncDock();
  });
  const mDesign = mkMode('design', ICONS.design, 'Design mode (V)', () => {
    stage.drawKeep = false;
    stage.setTool('select');
    syncDock();
  });
  const mMeasure = mkMode('measure', ICONS.measure, 'Redline edge spacing & dimensions', () => {
    stage.showMeasure = !stage.showMeasure;
    syncDock();
    stage.rev++;
  });
  const mCode = mkMode('code', ICONS.code, 'Dev Inspector — pixel bounds & layer spec', () => {
    devOpen = !devOpen;
    syncDock();
    renderDevInspector();
  });
  modes.append(mDraw, mDesign, mMeasure, mCode);

  dock.append(gPtr, gFrame, gShape, gPen, gText, gComp, gComment, gSpark, divider, modes);

  function syncDock() {
    const setOn = (grpId, on) => dock.querySelector(`[data-grp="${grpId}"]`)?.classList.toggle('on', !!on);
    const ptrBtn = gPtr.querySelector('.dk-btn');
    ptrBtn.innerHTML = stage.tool === 'hand' ? ICONS.hand : stage.tool === 'scale' ? ICONS.scale : ICONS.select;
    setOn('ptr', ['select', 'hand', 'scale'].includes(stage.tool));
    setOn('frame', stage.showGrid);
    gShape.querySelector('.dk-btn').innerHTML = ICONS[stage.shapeSub] || ICONS.rect;
    setOn('shape', stage.tool === 'shape');
    gPen.querySelector('.dk-btn').innerHTML = stage.tool === 'pencil' ? ICONS.pencil : ICONS.pen;
    setOn('pen', stage.tool === 'pen' || stage.tool === 'pencil');
    setOn('text', stage.tool === 'text');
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
  return { sync: syncDock, closeMenu };
}
