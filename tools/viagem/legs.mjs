// every leg of every map: from starts (spawns, start points, entries) to each neighbour
import {start} from './run.mjs'; import {spp,fields} from './lib.mjs';
const [k,n,ns,only,verbose]=[+process.argv[2],+process.argv[3],+(process.argv[4]||3),process.argv[5],+(process.argv[6]||0)];
const M=await start(process.env.JS,1); const F=fields(M.lines); M.lines.length=0;
const E=process.env; if(E.SP) M._SimSpeed(+E.SP,+E.W*256,+E.H*256);
const list=Object.values(F).filter(f=>f.st!=='b00'&&f.i!==16&&(f.g.length||f.w.some(w=>w[4]!==2)));
let ok=0,bad=0;const t0=Date.now();
const out=l=>{ for(const x of l) if(!/ OK /.test(x)||verbose) console.log(x.slice(0,330)) };
for(let q=0;q<list.length;q++){ const f=list[q]; if(only?!only.split(',').includes(String(f.i)):q%n!==k) continue;
  const p=spp(f.name); const st=f.s.slice(0,2); for(let i=0;i<ns&&p.length;i++) st.push(p[Math.floor((i+.5)*p.length/ns)]);
  const tg=new Set([...f.g.map(g=>g[0]),...f.w.filter(w=>w[4]!==2&&w[0]>=0).map(w=>w[0])]); tg.delete(f.i);
  if(f.i===20) tg.add(21); 
  for(const [x,z] of st) for(const t of tg){ if(!M._SimPut(f.i,x,z,-99999)){ console.log('NOGROUND',f.i,x,z); break; }
    const q0=Date.now(); const r=M._SimGo(t,0,0,0,600,verbose); if(process.env.TIME) console.log("L",f.i,x,z,t,Date.now()-q0); r?ok++:bad++; out(M.lines); M.lines.length=0; }
}
console.log('TOTAL',k,'ok',ok,'bad',bad,'s',(Date.now()-t0)/1000|0); process.exit(0);
