import {start} from '../viagem/run.mjs';
const M=await start(undefined,1); const L=M.lines; L.length=0;
const run=(w,m,a,n,b)=>M.ccall('FRun',null,['string','number','number','number','number'],[w,m,a,n,b]);
const both=(w,a,n)=>{for(const m of [0,1])run(w,m,a,n,1)};
// node passo.mjs <map> <x> <z> <maps for random walks, with commas>
const put=()=>M._SimPut(+process.argv[2]||3,+process.argv[3]||2592,+process.argv[4]||-18566,-99999);
console.log('put',put());
M._FClear(); both('free',0,100);
M._FBody(0,0,60,0x80); both('person ahead',0,150); both('a little aside',40,150);
M._FBody(1,20,60,0x80); M._FBody(2,-20,60,0x80); both('three abreast',0,200);
M._FClear(); for(let i=0;i<9;i++)M._FBody(i,(i-4)*20,60,1); both('wall of 9 monsters',0,300);
M._FClear(); M._FBody(0,3,4,0x80); both('starts inside',0,60); M._FRun&&run('starts inside',1,2048,3,0); M._FStand(40);
M._FClear(); for(let i=0;i<20;i++)M._FBody(i,((i*37)%120)-60,40+(i*53)%160,1); both('crowd of 20',0,300);
M._FClear();
if(process.argv[5])for(const f of process.argv[5].split(','))M._FMap(+f,400,7);
console.log(L.filter(l=>/^[TMEL]/.test(l)).join('\n'));process.exit(0)
