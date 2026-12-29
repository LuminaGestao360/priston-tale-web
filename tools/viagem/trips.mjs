// trips.mjs seconds seed speed w h liveStep every maxhops : random trips from any walkable place to any map or point
import {start} from './run.mjs'; import {spp,fields} from './lib.mjs';
const [sec,seed,sp,w,h,ls,ev,mode]=process.argv.slice(2).map(Number); let r=seed*7919+13; const rnd=n=>{r=(r*1103515245+12345)%2147483648;return Math.floor(r/2147483648*n)};
const M=await start(undefined,1); const F=fields(M.lines); M.lines.length=0; if(sp) M._SimSpeed(sp,w*256,h*256); M._SimLive(ls||0,ev||1);
const L=Object.values(F).filter(f=>f.st!=='b00'&&f.i!==16&&(f.g.length||f.w.some(w=>w[4]!==2))&&f.i<44&&f.i!==30); const P={}; for(const f of L) P[f.i]=[...f.s,...spp(f.name)];
let ok=0,bad=0,jams=0,km=0; const t0=Date.now();
while(Date.now()-t0<sec*1000){ const a=L[rnd(L.length)]; const p=P[a.i]; if(!p.length) continue; const [x,z]=p[rnd(p.length)]; if(!M._SimPut(a.i,x,z,-99999)) continue;
 let q; if(mode){ const b=p[rnd(p.length)]; q=M._SimGo(a.i,1,b[0],b[1],900,0); } else { const b=L[rnd(L.length)]; if(b.i===a.i) continue; q=M._SimGo(b.i,0,0,0,3000,0); }
 q?ok++:bad++; for(const l of M.lines){ const j=l.match(/jams=(\d+)/); if(j) jams+=+j[1]; const s=l.match(/ sec=(\d+)/); if(s) km+=+s[1]; if(/^R/.test(l)&&!/ OK /.test(l)) console.log(l.slice(0,190)); } M.lines.length=0; }
console.log('TOTAL sp',sp,'live',ls,'every',ev,mode?'points':'trips','ok',ok,'bad',bad,'jams',jams,'gamehours',(km/3600).toFixed(1)); process.exit(0)
