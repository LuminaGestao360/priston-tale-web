import {start} from './run.mjs'; import {fields} from './lib.mjs';
const [k,n]=[+process.argv[2],+process.argv[3]]; const M=await start(undefined,1); const F=Object.values(fields(M.lines)); M.lines.length=0;
F.forEach((f,i)=>{ if(i%n===k&&f.i!==16) M._SimDiff(f.i,40000,f.i+1)}); console.log(M.lines.filter(l=>/^D/.test(l)).join('\n')); process.exit(0)
