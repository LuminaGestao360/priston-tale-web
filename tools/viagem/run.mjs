import { createRequire } from 'node:module'; import path from 'node:path';
const HERE=import.meta.dirname, REPO=path.join(HERE,'../..');
const require = createRequire(import.meta.url);
globalThis.window=globalThis; globalThis.self=globalThis;
export async function start(js=(process.env.VIAGEM_OUT||'/tmp/viagem')+'/sim.js', quiet){
  const lines=[];
  const M = await require(js)({ noInitialRun:true, preRun:[m=>{ const FS=m.FS; FS.mkdir('/game'); FS.mkdir('/game/Field'); FS.mount(m.NODEFS,{root:REPO+'/data/Field'},'/game/Field'); FS.mkdir('/game/char'); FS.mount(m.NODEFS,{root:REPO+'/data/char'},'/game/char'); FS.chdir('/game'); }],
    print:s=>{ if(/^[RF ]|LOADF/.test(s)&&!/^F /.test(s)&&!quiet) console.log(s); lines.push(s) }, printErr:s=>{ if(!/pthread|worker/i.test(s)) lines.push('E '+s) } });
  M._SimInit(); M.lines=lines; return M;
}
