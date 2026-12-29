import fs from 'node:fs';
export const D=import.meta.dirname+'/../../[project]/dist/server/GameServer/Field/';
const files=fs.readdirSync(D);
export function spp(name){ const b=name.split('\\').pop().toLowerCase()+'.spp'; const f=files.find(x=>x.toLowerCase()===b); if(!f) return []; const B=fs.readFileSync(D+f),o=[]; for(let i=0;i+12<=B.length;i+=12) if(B.readInt32LE(i)) o.push([B.readInt32LE(i+4),B.readInt32LE(i+8)]); return o; }
export function fields(lines){ const F={}; for(const l of lines){ const m=l.match(/^F (\d+) (\S+) st=(\w+) lim=(\d+)\/(\d+) c=(-?\d+),(-?\d+)/); if(!m) continue; const o=F[m[1]]={i:+m[1],name:m[2],st:m[3],lim:Math.max(+m[4],+m[5]),g:[],w:[],s:[]}; for(const x of l.matchAll(/ G(\d+)\((-?\d+),(-?\d+)\)/g)) o.g.push([+x[1],+x[2],+x[3]]); for(const x of l.matchAll(/ W(-?\d+)\((-?\d+),(-?\d+),(-?\d+);(\d)\)/g)) o.w.push([+x[1],+x[2],+x[3],+x[4],+x[5]]); for(const x of l.matchAll(/ S\((-?\d+),(-?\d+)\)/g)) o.s.push([+x[1],+x[2]]); } return F; }
