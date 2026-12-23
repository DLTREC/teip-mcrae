// Puente entre la interfaz y el plugin. El audio lo hace el motor nativo; acá sólo se dibuja y se manda.
{
  const B = window.__JUCE__.backend, $ = i => document.getElementById(i), espera = new Map();
  let n = 0, api, ultimo = { pos: 0, t: 0, toca: false }, local = 0, proyecto = 0, bpmOriginal = '', tono = '';
  B.addEventListener('__juce__complete', ({ promiseId, result }) => { espera.get(promiseId)?.(result); espera.delete(promiseId); });
  const llamar = (name, ...params) => new Promise(ok => { const id = n++; espera.set(id, ok); B.emitEvent('__juce__invoke', { name, params, resultId: id }); });
  const b64 = u => { let s = ''; for (let i = 0; i < u.length; i += 32768) s += String.fromCharCode.apply(null, u.subarray(i, i + 32768)); return btoa(s); };

  const estado = e => {
    ultimo = { pos: e.pos, t: performance.now(), toca: e.toca };
    if (Date.now() - local > 500) api.perillas({ hz: e.hz, st: e.st, vs: e.vs, tape: e.tape });   // automatización del DAW
    api.toca(e.toca, e.manda, e.pos);
    if (e.bpm !== proyecto) { proyecto = e.bpm; igualar(); }
  };
  const igualar = () => {
    const b = $('igualar'), sale = +$('to').value;
    b.hidden = !proyecto || !sale;
    const va = Math.abs(sale - proyecto) < .05;
    b.textContent = va ? `Va con el proyecto (${proyecto.toFixed(1)})` : `Igualar al proyecto (${proyecto.toFixed(1)})`;
    b.setAttribute('aria-pressed', va);
  };

  // Ventana apaisada: el grabador a la izquierda, los controles a la derecha y exportar siempre a mano
  document.body.insertAdjacentHTML('beforeend', `<style>
    html,body{overscroll-behavior:none}
    #igualar{width:100%;max-width:240px}
    @media(min-width:1000px){
      .w{max-width:none;padding:10px 20px}header h1{font-size:40px}header>div{display:flex;align-items:baseline;gap:18px}header p{margin:0}
      #rig{max-width:none;padding:0 20px 18px;display:grid;grid-template-columns:minmax(0,1.32fr) minmax(0,1fr);grid-template-rows:auto 1fr;column-gap:20px;align-items:stretch;overflow:visible}
      #deck{grid-row:1/3;display:flex;flex-direction:column;overflow:clip}#deck .pan{flex:1;padding-block:14px 16px;border-radius:0 0 8px 8px}
      #wave{height:60px}.bar{margin-top:14px}
      #rig>.pan{padding:16px 20px;border-radius:8px 8px 0 0}#rig>.pan.s{border-radius:0 0 8px 8px;padding-bottom:26px;display:grid;align-content:center}
      #mods{grid-template-columns:minmax(0,1fr)}
      #mods section{display:grid;grid-template-columns:148px minmax(0,1fr);gap:7px 16px;align-content:center;justify-items:stretch;text-align:left;border:0;box-shadow:none;padding:7px 0}
      #mods section+section{border-top:1px solid #0005;box-shadow:inset 0 1px #ffffff45}
      #mods .knob{grid-row:1/6;grid-column:1;width:146px;align-self:center}#mods section>:not(.knob){grid-column:2}#mods section>p{display:none}
      #mods .val{display:flex;align-items:center;gap:12px}#mods .val input{width:124px;height:46px;font-size:20px}
      #mods .to{display:flex;align-items:center;gap:10px;margin:0}#mods .to input{width:112px}#igualar{max-width:none}
      .org{gap:10px;flex-wrap:nowrap}.org label{font-size:16px;white-space:nowrap}.org input{width:84px}.org select{width:112px}.org .sp{gap:8px}.org button{padding-inline:8px;letter-spacing:-.4px}
      #exp{position:sticky;bottom:0;margin-top:14px;z-index:2}#exp .w{padding:10px 20px}#cinta>div{padding-block:10px}
      #pre{grid-template-columns:repeat(4,minmax(0,1fr))}#pre button{grid-template-columns:minmax(0,1fr)}
    }</style>`);

  window.teipHost = {
    async arrancar(a) {
      api = a;
      document.querySelector('label.to').insertAdjacentHTML('afterend', '<button id="igualar" hidden></button>');
      $('igualar').onclick = () => { $('to').value = proyecto; $('to').dispatchEvent(new Event('change')); };
      document.querySelector('label.file').addEventListener('click', e => { e.preventDefault(); llamar('abrir'); });
      addEventListener('teipchange', () => { igualar(); const b = $('bpm').value, k = $('key').value; if (b !== bpmOriginal || k !== tono) { bpmOriginal = b; tono = k; llamar('datos', b, k); } });
      // La entrada se arrastra al DAW
      const tk = $('cinta'); tk.style.cssText = 'cursor:grab;user-select:none;-webkit-user-select:none';
      $('tkM').textContent = 'Arrastrá la entrada a la pista o al Finder';
      tk.querySelector('.tal').insertAdjacentHTML('beforeend', '<button id="finder">Ver en Finder</button>');
      $('finder').onclick = () => llamar('finder');
      let desde = null, propia = false;
      tk.addEventListener('pointerdown', e => { if (e.target.id !== 'finder') { e.preventDefault(); desde = [e.clientX, e.clientY]; } });
      addEventListener('pointermove', e => { if (desde && Math.hypot(e.clientX - desde[0], e.clientY - desde[1]) > 4) { desde = null; propia = true; setTimeout(() => { propia = false; }, 3000); llamar('arrastrar'); } });
      addEventListener('pointerup', () => { desde = null; });
      for (const t of ['dragover', 'drop']) document.addEventListener(t, e => { if (propia) { e.preventDefault(); e.stopImmediatePropagation(); } }, true);
      B.addEventListener('estado', estado);
      B.addEventListener('tema', api.tema);
      const r = await llamar('listo');
      api.tema(r.tema); estado(r.estado); if (r.estado.original) api.original(true);
    },
    pos() { return ultimo.pos + (ultimo.toca ? Math.min(.2, (performance.now() - ultimo.t) / 1000) * api.velocidad() : 0); },
    fijar(S) { local = Date.now(); llamar('fijar', S.hz, S.st, S.vs, S.tape); },
    tocar: v => llamar('tocar', v), original: v => llamar('original', v), ir: v => llamar('ir', v),
    exportar: v => llamar('exportar', v),
    async soltar(file) {
      const u = new Uint8Array(await file.arrayBuffer()), paso = 3 * 512 * 1024;
      for (let i = 0; i < u.length; i += paso) await llamar('soltar', file.name, b64(u.subarray(i, i + paso)), i + paso >= u.length);
    },
  };
}
