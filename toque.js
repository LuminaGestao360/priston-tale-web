// toque.js - painel de toque do Eternal Priston Tales (celular.md, "Painel de toque").
// Basta carregar na pagina do jogo, depois do game.js: <script src="toque.js"></script>
// So aparece em tela de toque e so quando o game.wasm tem as funcoes novas. Nao muda regra nenhuma: pede ao jogo.
(function () {
  'use strict';
  if (window.ptToque) return;
  if (!(window.matchMedia && matchMedia('(pointer: coarse)').matches) && !/[?&]toque=1/.test(location.search)) return;

  var view = '', names = 0, timer = 0;
  var STATS = [['str', 'Força'], ['spi', 'Inteligência'], ['tal', 'Talento'], ['agi', 'Agilidade'], ['hea', 'Vitalidade']];

  function M() { return window.Module || {}; }
  function call(name) {
    var f = M()['_PtWeb_' + name];
    if (!f || !(M().ptFrames > 0)) return null;
    try { return f.apply(null, [].slice.call(arguments, 1)); } catch (e) { return null; }
  }
  function el(tag, cls, text) {
    var e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text != null) e.textContent = text;       // nunca innerHTML: os nomes vem do jogo
    return e;
  }
  function button(text, cls, fn) {
    var b = el('button', cls, text);
    b.type = 'button';
    b.addEventListener('click', function (ev) { ev.stopPropagation(); fn(); });
    return b;
  }

  var css = el('style');
  css.textContent =
    '#ptq{position:fixed;left:calc(8px + env(safe-area-inset-left,0px));top:38%;z-index:60;font:15px/1.3 system-ui,sans-serif;color:#f3ead7}' +
    '#ptq[hidden],#ptq [hidden]{display:none}' +
    '#ptq button{min-height:44px;border:1px solid #8a6d3b;border-radius:10px;background:#221a10;color:#f3ead7;font:inherit;padding:6px 12px;touch-action:manipulation}' +
    '#ptq button:disabled{opacity:.45}' +
    '#ptq .open{min-width:48px;font-weight:700}' +
    '#ptq .box{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);width:min(340px,92vw);max-height:80vh;overflow:auto;background:#171109f2;border:1px solid #8a6d3b;border-radius:14px;padding:12px;box-sizing:border-box}' +
    '#ptq .top{display:flex;justify-content:space-between;align-items:center;gap:8px;margin-bottom:8px;font-weight:700}' +
    '#ptq .row{display:flex;justify-content:space-between;align-items:center;gap:8px;margin:6px 0}' +
    '#ptq .row>button:first-child:last-child{width:100%;text-align:left}' +
    '#ptq .ok{border-color:#4caf50}#ptq .no{border-color:#666;color:#aaa}#ptq p{margin:6px 0;color:#cbbd9f}';
  var root = el('div'); root.id = 'ptq'; root.hidden = true;
  var opener = button('Ajuda', 'open', function () { show(view ? '' : 'menu'); });
  var box = el('div', 'box'); box.hidden = true;
  root.appendChild(opener); root.appendChild(box);
  // o dedo no painel nao pode andar com o personagem
  ['touchstart', 'touchmove', 'touchend', 'pointerdown', 'pointerup', 'mousedown', 'mouseup'].forEach(function (n) {
    root.addEventListener(n, function (ev) { ev.stopPropagation(); }, { passive: true });
  });

  function head(title, back) {
    box.textContent = '';
    var t = el('div', 'top'); t.appendChild(el('span', '', title));
    t.appendChild(button(back ? 'Voltar' : 'Fechar', '', function () { if (view === 'warp') call('WarpPick', -1); show(back ? 'menu' : ''); }));
    box.appendChild(t);
  }
  function row(text, cls, fn, off) {
    var r = el('div', 'row'), b = button(text, cls, fn); b.disabled = !!off; r.appendChild(b); box.appendChild(r);
  }
  function near(list) { return (list || []).slice().sort(function (a, b) { return a.dist - b.dist; }); }

  var last = '';
  var views = {
    menu: function () {
      var free = call('Stats'), bag = call('BagInfo'), item = M().ptBagItem;
      return { key: [free, bag, names, bag && item ? item.id + ':' + item.code + ':' + item.worn : ''].join(), draw: function () {
        head('O que você quer fazer?');
        row('Itens no chão', '', function () { show('ground'); });
        row('Falar com NPC', '', function () { show('npc'); });
        row(names ? 'Esconder nomes dos itens' : 'Mostrar nomes dos itens', '', function () { names = names ? 0 : 1; call('GroundNames', names); draw(true); });
        row('Pontos' + (free > 0 ? ' (' + free + ' para usar)' : ''), free > 0 ? 'ok' : '', function () { show('stats'); });
        if (bag && item && !item.worn) row('Largar: ' + item.name, 'no', function () { show('drop'); });
        else if (bag) box.appendChild(el('p', '', 'Para largar um item, toque nele na bolsa e abra este menu.'));
      } };
    },
    ground: function () {
      call('Ground', 1200);
      var l = near(M().ptGround).slice(0, 12);
      return { key: l.map(function (i) { return i.id + ':' + i.code; }).join(), draw: function () {
        head('Itens no chão', true);
        if (!l.length) box.appendChild(el('p', '', 'Nenhum item por perto.'));
        l.forEach(function (i) { row(i.name, '', function () { call('GroundPick', i.id, i.code); show(''); }); });
      } };
    },
    npc: function () {
      call('Npcs');
      var l = near(M().ptNpcs).slice(0, 20);
      return { key: l.map(function (i) { return i.id; }).join(), draw: function () {
        head('Falar com NPC', true);
        if (!l.length) box.appendChild(el('p', '', 'Nenhum NPC por perto.'));
        l.forEach(function (i) { row(i.name, '', function () { call('NpcTalk', i.id); show(''); }); });
      } };
    },
    stats: function () {
      call('Stats');
      var s = M().ptStats || {};
      return { key: JSON.stringify(s), draw: function () {
        head('Pontos para usar: ' + (s.free || 0), true);
        STATS.forEach(function (d, n) {
          var r = el('div', 'row'); r.appendChild(el('span', '', d[1] + ': ' + s[d[0]]));
          var g = el('span');
          [1, 5].forEach(function (q) {
            var b = button('+' + q, 'ok', function () { call('StatAdd', n + 1, q); });
            b.disabled = !(s.free >= q); g.appendChild(b); g.appendChild(document.createTextNode(' '));
          });
          r.appendChild(g); box.appendChild(r);
        });
      } };
    },
    drop: function () {
      var i = M().ptBagItem;
      if (!call('BagInfo') || !i) { show(''); return null; }
      return { key: i.id + ':' + i.code, draw: function () {
        head('Largar item', true);
        box.appendChild(el('p', '', 'Largar "' + i.name + '" no chão? Outro jogador pode pegar.'));
        row('Sim, largar', 'no', function () {
          M().ptBagDrop = null;
          var ok = call('BagDrop', i.id, i.code);
          M().ptBagItem = null; show('');
          setTimeout(function () { if (!ok || M().ptBagDrop === 0) { view = 'msg'; box.hidden = false; head('Não deu para largar'); box.appendChild(el('p', '', 'Este item não pode ser largado agora.')); } }, 500);
        });
      } };
    },
    warp: function () {
      var n = call('Warps');
      if (n === null || n < 0) { show(''); return null; }
      var l = M().ptWarps || [];
      return { key: JSON.stringify(l), draw: function () {
        head('Para onde?');
        l.forEach(function (w) {
          var why = w.here ? 'você está aqui' : (w.level ? 'nível ' + w.level : '') + (w.cost ? (w.level ? ', ' : '') + w.cost + ' de ouro' : '');
          row(w.name + (why ? ' (' + why + ')' : ''), w.ok ? 'ok' : 'no', function () { view = ''; box.hidden = true; call('WarpPick', w.id); }, !w.ok);
        });
      } };
    }
  };

  function draw(force) {
    if (!view || !views[view]) return;
    var v = views[view]();
    if (!v || (!force && v.key === last)) return;     // so redesenha quando algo muda, para o dedo nao errar
    last = v.key; v.draw();
  }
  function show(v) { view = v; last = ''; box.hidden = !v; if (v) draw(true); }

  function tick() {
    var ready = !!M()._PtWeb_Warps && M().ptFrames > 0 && call('Stats') !== null && call('Stats') >= 0;
    root.hidden = !ready;
    if (!ready) { if (view) show(''); return; }
    var open = call('Warps') >= 0;
    if (open && view !== 'warp') show('warp');
    else draw(false);
  }
  function start() { document.body.appendChild(css); document.body.appendChild(root); timer = setInterval(tick, 400); }
  window.ptToque = { show: show, tick: tick, stop: function () { clearInterval(timer); root.remove(); } };
  if (document.body) start(); else addEventListener('DOMContentLoaded', start);
})();
