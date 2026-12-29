'use strict';
/* A 4000 BC save, written from scratch. Reads nothing of the game's: what the standard rules decide is in facts.js. */
if(typeof require!=='undefined'&&typeof module!=='undefined')Object.assign(globalThis,require('./gen.js'),require('./facts.js'));
class Out{constructor(n){this.b=new Uint8Array(n);this.v=new DataView(this.b.buffer);this.p=0}
  tag(t){for(const c of t)this.b[this.p++]=c.charCodeAt(0);return this}
  i(...a){for(const x of a){this.v.setInt32(this.p,x|0,true);this.p+=4}return this}
  r(x,n){while(n--)this.i(x);return this}
  h(x){this.v.setInt16(this.p,x,true);this.p+=2;return this}
  y(...a){for(const x of a)this.b[this.p++]=x;return this}
  z(n){this.p+=n;return this}
  s(t,n){[...t].slice(0,n-1).forEach((c,k)=>this.b[this.p+k]=c.charCodeAt(0));this.p+=n;return this}
  at(p){this.p=p;return this}}
const TRIPLES=[[0,[T,G,COAST]],[1,[P,G,COAST]],[2,[D,G,COAST]],[3,[D,P,COAST]],[4,[D,G,P]],[6,[COAST,SEA,OCEAN]]],NEXT={0:2,1:0,2:1,5:5};
/* the picture at each tile's north corner: a sheet for the terrain mix and a base-3 index into it */
function textures(w){
  const F=new Uint8Array(w.n),X=new Uint8Array(w.n),b=w.base,q=[0,7,1].map(k=>w.nb[k]),R=n=>Math.floor(w.rand()*n),mixed=i=>{let s=1<<b[i];for(const a of q)if(a[i]>=0)s|=1<<b[a[i]];return s};
  for(let i=0;i<w.n;i++){
    const v=[...q.map(a=>a[i]<0?b[i]:b[a[i]]),b[i]];let s=0,n;for(const t of v)s|=1<<t;
    if(s===1<<SEA||s===1<<OCEAN){F[i]=s===1<<SEA?7:8;X[i]=R(81);continue}
    if(s===(1<<G|1<<COAST)){let f=-1;for(const k of[7,1]){const j=w.nb[k][i];if(j>=0&&j<i&&F[j]in NEXT&&mixed(j)>>COAST&1){f=NEXT[F[j]];break}}
      F[i]=f<0?[0,1,2,5][R(4)]:f;n=v.map(t=>t===COAST?2:F[i]===5?R(2):1)}
    else if(s===1<<G){F[i]=5;n=v.map(()=>R(2))}
    else{const f=TRIPLES.find(([,m])=>v.every(t=>m.includes(t)));if(!f)throw Error('no picture for this terrain mix');F[i]=f[0];n=v.map(t=>f[1].indexOf(t))}
    X[i]=n[0]+3*n[1]+9*n[2]+27*n[3]}
  return[F,X]}
/* which of the 25 tiles around a tile its units can see: own 9 always; the 16 beyond unless something as high stands between */
const RING=[[1,-3],[2,-2],[3,-1],[3,1],[2,2],[1,3],[-1,3],[-2,2],[-3,1],[-3,-1],[-2,-2],[-1,-3],[0,-4],[4,0],[0,4],[-4,0]];
const BET=[[[0,-2],[1,-1]],[[1,-1]],[[2,0],[1,-1]],[[2,0],[1,1]],[[1,1]],[[0,2],[1,1]],[[0,2],[-1,1]],[[-1,1]],[[-2,0],[-1,1]],[[-2,0],[-1,-1]],[[-1,-1]],[[0,-2],[-1,-1]],[[0,-2]],[[2,0]],[[0,2]],[[-2,0]]];
function sight(w){const K=Array.from({length:w.n},(_,i)=>w.kind(i)),G=k=>k===6||k===10?3:k===5?2:k>=11?0:1,B=k=>k===7||k===8?2:G(k),m=new Int32Array(w.n);
  for(let i=0;i<w.n;i++){let v=1;[1,2,3,4,5,6,7,0].forEach((k,b)=>{if(w.nb[k][i]>=0)v|=2<<b});const e=G(K[i]),x=w.x[i],y=w.y[i];RING.forEach(([a,b],k)=>{const t=w.at(x+a,y+b);if(t<0)return;if(BET[k].some(([c,d])=>{const j=w.at(x+c,y+d);if(j<0)return false;const o=B(K[j]);return o<e||o===0||G(K[t])>o}))v|=1<<k+9});m[i]=v}return m}
/* who plays: the civs asked for, and random ones for the rest; each gets one of the map's starts at random */
function players(o,random=Math.random,shore=99,inland=false){
  const want=[o.civ,...Array.from({length:o.civs-1},(_,i)=>o.rivals[i]||0)],left=shuffled(FACTS.races.map(r=>r.id).filter(i=>!want.includes(i)),random),sails=i=>SEAFARING.includes(i),got=want.map(i=>i||left.pop());
  /* no more seafaring civs than there are starts by the sea, as far as the random ones allow */
  for(let k=got.length-1,over=got.filter(sails).length-shore;k>=0&&over>0;k--)if(!want[k]&&sails(got[k])){const j=left.findIndex(i=>!sails(i));if(j<0)break;got[k]=left.splice(j,1)[0];over--}
  /* and a player who starts inland on Horror- does not draw one */
  if(inland&&!o.civ&&sails(got[0])){const k=got.findIndex((i,k)=>k&&!want[k]&&!sails(i));if(k>0)[got[0],got[k]]=[got[k],got[0]];else{const j=left.findIndex(i=>!sails(i));if(j>=0)got[0]=left[j]}}
  return got}
const shuffled=(a,random=Math.random)=>{a=[...a];for(let i=a.length;i>1;){const j=Math.floor(random()*i--);[a[i],a[j]]=[a[j],a[i]]}return a};
/* culturally linked starts: civs of one culture group near each other; found by swapping places while that helps */
function seats(w,o,random=Math.random){
  /* on Horror- one start is meant for the player */
  const kept=w.mine===undefined?0:1,at=[...(kept?[w.mine]:[]),...shuffled(w.starts.filter(i=>i!==w.mine),random)],sea=coastal(w),n=at.length,sails=o.races.map(id=>SEAFARING.includes(id)),swap=(a,b)=>{[at[a],at[b]]=[at[b],at[a]]};
  /* seafaring civs start by the sea */
  for(let a=kept;a<n;a++)if(sails[a]&&!sea[at[a]]){const b=at.findIndex((i,b)=>b>=kept&&!sails[b]&&sea[i]);if(b>=0)swap(a,b)}
  if(!(o.bits>>6&1))return at;
  const c=o.races.map(id=>FACTS.races.find(r=>r.id===id).culture),pull=a=>c.reduce((s,v,b)=>b!==a&&v===c[a]?s+gap(w,at[a],at[b]):s,0),fair=(a,b)=>!(sails[a]&&sea[at[a]]&&!sea[at[b]]);
  for(let better=true,t=0;better&&t<60;t++){better=false;for(let a=kept;a<n;a++)for(let b=kept;b<a;b++){if(c[a]===c[b]||!fair(a,b)||!fair(b,a))continue;const was=pull(a)+pull(b);swap(a,b);if(pull(a)+pull(b)<was-1e-6)better=true;else swap(a,b)}}
  return at}
/* what a civ begins with beyond its scout: [unit, how many]; the normal start unless it is the player's cheat start, or the AI gets it too */
const NORMAL={settlers:1,workers:1,explorers:0,armor:0,gold:10};
function begins(o,c){const k=o.cheat&&(c===0||o.cheat.ai)?{...NORMAL,...o.cheat}:NORMAL;return{units:[[0,k.settlers],[1,k.workers],[3,k.explorers],[21,k.armor]],gold:k.gold}}
/* the game counts a civ's units by what the AI uses them for: the place of each count in the player's record */
const ROLE={0:270,1:268,2:250,3:250,21:244};
/* Rivers with their corners. gen.js marks the sides they run along (NE 2, SE 8, SW 32, NW 128). For a step north,
 * east, south or west (1, 4, 16, 64) the game looks at a mark of its own: set where a river passes through the
 * corner between the two tiles, not where one ends there. Without it the step costs no more than on dry land. */
function crossings(w){
  const v=Uint8Array.from(w.river);
  for(let y=0;y<w.H;y++)for(let x=y&1;x<w.W;x+=2){
    const n=w.at(x,y-2),e=w.at(x+1,y-1),s=w.at(x,y),q=w.at(x-1,y-1);if(n<0||e<0||s<0||q<0)continue;
    const ne=w.river[n]&8,se=w.river[e]&32,sw=w.river[s]&128,nw=w.river[q]&2;
    if((ne||se)&&(sw||nw)){v[n]|=16;v[s]|=1}
    if((ne||nw)&&(se||sw)){v[e]|=64;v[q]|=4}}
  return v}
/* A color for each civ. The player keeps the civ's own. The others get colors that are easy to tell apart, above all
 * from civs that start near them, and one of their civ's own where that costs nothing. Barbarians have color 0. */
function colors(w,F,st){
  const n=F.length,far=(a,b)=>FACTS.alike[Math.max(a,b)][Math.min(a,b)]/10,size=Math.sqrt(w.W*w.H),close=F.map((_,a)=>F.map((_,b)=>a===b?0:Math.max(0,1-gap(w,st[a],st[b])/(.6*size))));
  const pair=(d,near)=>(d<10?200+60*(10-d):0)*(1+4*near)+12*near*Math.max(0,18-d),c=[F[0].color[0]];
  const cost=(a,k)=>{const own=F[a].color.indexOf(k);let s=(own<0?45:own?4:0)+pair(far(k,0),0);for(let b=0;b<n;b++)if(b!==a&&c[b])s+=c[b]===k?1e6:pair(far(k,c[b]),close[a][b]);return s};
  const best=a=>{let k=c[a]||0,s=k?cost(a,k):Infinity;for(let q=1;q<32;q++){const t=cost(a,q);if(t<s-1e-6){s=t;k=q}}return k};
  for(let a=1;a<n;a++)c[a]=best(a);
  for(let more=true,t=0;more&&t<40;t++){more=false;
    for(let a=1;a<n;a++){const k=best(a);if(k!==c[a]){c[a]=k;more=true}}
    for(let a=1;a<n;a++)for(let b=1;b<a;b++){const was=cost(a,c[a])+cost(b,c[b]);[c[a],c[b]]=[c[b],c[a]];if(cost(a,c[a])+cost(b,c[b])<was-1e-6)more=true;else[c[a],c[b]]=[c[b],c[a]]}}
  return c}
/* o.races: the civs in the game, the player's first; w.starts: where each begins */
function writeSave(w,o){
  const facts=FACTS;
  const L=w.mask(i=>w.isLand(i)),[ll,lc]=w.label(L),[wl,wc]=w.label(w.mask(i=>!L[i]),1),nc=lc.length+wc.length,R=n=>Math.floor(w.rand()*n);
  const races=o.races,n=races.length,F=races.map(r=>facts.races.find(q=>q.id===r)),st=w.starts.slice(0,n),rnd=()=>R(2**31)|0;
  const color=colors(w,F,st);
  const kings=o.bits>>12&1?7:o.bits>>11&1?1:0,units=[],army=[];  /* regicide: the leader is a unit; mass regicide: seven of them */
F.forEach((f,c)=>{army[c]=[...begins(o,c).units.slice(0,2),[f.king,kings],[2,f.scout],...begins(o,c).units.slice(2)].filter(q=>q[1]);for(const[t,k]of army[c])for(let q=0;q<k;q++)units.push([c+1,f.id,t,st[c]])});
  const S=sight(w),seen=new Int32Array(w.n),cnt=[];
  st.forEach((s,c)=>{let k=0;const see=t=>{if(t>=0&&!(seen[t]>>c+1&1)){seen[t]|=1<<c+1;k++}};see(s);for(const b of w.nb)see(b[s]);RING.forEach(([a,b],q)=>{if(S[s]>>q+9&1){const t=w.at(w.x[s]+a,w.y[s]+b);if(t>=0)see(t)}});cnt.push(k)});
  const u=new Out(40000+212*w.n+32*12500+n*20*nc*2+units.length*536);
  /* file head, then the part a scenario would fill, as in an ordinary game: the rules are the ones the player has */
  u.tag('CIV3').y(0,0x1a,0x18,0,0,0,10,0,0,0);for(let k=0;k<16;k++)u.y(R(256));
  u.tag('BIC ').i(524,8081).z(520);
  const h=u.p;u.tag('BICQVER#').i(1,720,0,0,12,8).at(h+736);
  u.tag('GAME').i(1);
  const g=h+736+8;u.at(g);gameRec(u,g);u.at(g+7337);
  /* the game in progress */
  const g2=u.p,B=(p,...x)=>u.at(g2+p).i(...x);u.tag('GAME');
  B(4,848,1+R(1000),27174927,o.bits,0,o.difficulty,0,units.length);B(52,-1,-1);B(72,rnd(),0,2,(2**(n+1)-1)|0,rnd());B(300,nc,n);B(596,50000,540,600+R(200),-1);B(808,5,1,20000,100000,66,66,10,5,5,100,25,1000);
  u.at(g2+856+4*nc);for(let t=0;t<83;t++)u.i(F.reduce((a,f,c)=>f.tech.includes(t)?a|1<<c+1:a,0));
  u.r(-1,83).z(21*4);for(const[x,k]of facts.table)u.r(x,k);u.y(15,0,0);  /* what each tech, unit and building is good for: the game works this out for a new game only, and the AI uses it */
  const date=()=>u.tag('DATE').i(84).z(76).i(-4000,1);date();u.tag('PLGI').i(4,0).tag('PLGI').i(8,0,0);date();date();
  const sx=w.x[st[0]],sy=w.y[st[0]];
  u.i(0,o.aggression);const cn=u.p+8;u.tag('CNSL').i(228,1,-1,-1,-1).at(cn+144).i(5).at(cn+160).i(sx-2,sx+2,sy-4,sy+2,0,sx-8,sx+10,sy-12,sy+14,0,-1,-1,-1,-1,0,64*Math.max(0,sx-7),32*Math.max(0,sy-11));
  /* the world */
  const good=facts.goods.map((_,g)=>w.good.reduce((a,v)=>a+(v===g),0)),b=o.barbarians,size=sizeFor(o.ocn,w.W,w.H,L.reduce((a,b)=>a+b,0),n);
  u.tag('WRLD').i(2).h(nc).tag('WRLD').i(164,lc.length,w.H,Math.max(2,Math.floor(w.mindist)-2),n,Math.round(100*(1-L.reduce((a,b)=>a+b,0)/w.n)),0,w.W,-1,...st).r(-1,31-n).i(w.landSeed??w.seed,(w.wrap?1:0)|4);
  u.tag('WRLD').i(52,3,1,b,b,1,1,0,0,3,1,3,1,size);
  const river=crossings(w),[TF,TX]=textures(w),top=new Map();units.forEach(([,,,s],k)=>top.set(s,k));
  const OLD={11:9,12:10,13:11,9:8,10:6},old=k=>k in OLD?OLD[k]:k;
  for(let i=0;i<w.n;i++){const p=u.p,B=w.base[i],K=w.kind(i),ov=w.hut[i]?32:0,bo=(w.bonus[i]?1:0)|(st.includes(i)?8:0)|(w.snow[i]?16:0)|(w.pine[i]?32:0);
    u.tag('TILE').i(36,river[i],w.good[i],top.has(i)?top.get(i):-1).y(TX[i],TF[i],0,0,ov,old(K)<<4|old(B),bo,0).i(-1).h(-1).h(L[i]?ll[i]:lc.length+wl[i]).h(6).h(-1).i(0);
    u.tag('TILE').i(12,ov).y(0,K<<4|B,0,0,0,0).y(bo,0).tag('TILE').i(4,0).tag('TILE').i(128).at(p+84).i(seen[i],seen[i]).at(p+100).i(S[i]).r(-1,16).h(-1).at(p+212)}
  for(const c of lc)u.tag('CONT').i(8,1,c);for(const c of wc)u.tag('CONT').i(8,0,c);
  u.i(...good);
  /* 32 players: barbarians, the civs, empty places */
  for(let c=0;c<32;c++){const p=u.p,on=c>0&&c<=n,A=(o,...x)=>u.at(p+o).i(...x),f=F[c-1];
    u.tag('LEAD').i(5532);const key=12337+R(9);
    A(8,c,c?on?f.id:-1:0);A(24,-1);A(28,on&&c===1?o.difficulty:2);A(40,-1,4,-key,key+(on?begins(o,c-1).gold:10));A(140,1);A(220,-1);A(232,-1);A(404,5,5);A(3356,1);A(4508,c===1||!c?0:1,65280);
    if(on){A(148,cnt[c-1]);const own=army[c-1],many=own.reduce((a,q)=>a+q[1],0),add=(o,k)=>{const z=u.v.getInt16(p+o,true);u.at(p+o).h(z+k)};
      for(const[t,k]of own)add(t===f.king?282:ROLE[t],k);A(376,many,many-own.filter(q=>q[0]<4).reduce((a,q)=>a+q[1],0));A(392,nc,2);A(4324,color[c-1]);A(4512,65281)}
    if(!c){A(392,nc);u.at(p+3356).y(0);for(let k=1;k<32;k++)u.y(1);A(4512,65281)}
    u.at(p+4892).r(-1,96).r(0,32).r(-1,32).i(4,0);
    const q=u.at(p+5540).p;if(c)for(let k=0;k<32;k++)k&&k!==c?u.i(2,-1,1,0,0,0,0):u.i(0);  /* what it has with each other player */
    let e;if(!c){u.at(q+626).r(-1,83).at(q+4429+8*nc).r(-1,2*nc);e=q+4429+20*nc}
    else if(on){u.at(q+1346).r(-1,83);for(const[t,k]of army[c-1])u.at(q+1761+2*t).h(k);for(let r=0;r<16;r++)for(let k=0;k<n;k++)u.b[q+2632+96*r+3*k]=1;u.at(q+5149+8*nc).r(-1,2*nc);e=q+5149+20*nc}
    else e=q+848;
    u.at(e).tag('CULT').i(16,0,0,0,c);for(let k=1;k<3;k++)u.tag('ESPN').i(32,c,0,0,k,0,0,0,0);
    u.z(280).i(-1).z(12)}
  units.forEach(([c,r,t,s],k)=>{const p=u.p,A=(o,...x)=>u.at(p+o).i(...x);u.tag('UNIT');A(4,472,k,w.x[s],w.y[s],-1,-1,c,r,-1,t,1);A(64,-1);A(72,-1);A(84,-1,-1);A(152,-1,-1,-1,-1);A(428,-1,-1);A(440,-1);A(448,-1);A(456,-1,-1);A(472,2);
    u.at(p+480).tag('IDLS').i(8,1,10).r(-1,10).at(p+536)});
  u.z(256);for(let c=0;c<32;c++)u.tag('PALV').i(148,0).r(-1,32).z(16);
  u.tag('HIST').i(1,(2**(n+1)-2)|0,0,-4000,n);for(let k=1;k<=n;k++)u.i(k);u.z(12*n);
  u.tag('TUTR').i(92).z(92).tag('FAXX').i(88,0).r(-1,8).i(1,0).y(1,1,0,0,0,0,1,1).z(36).tag('RPLS').i(1).tag('RPLT').i(5,0).y(1,0,0,0,0,0,0,0,0).tag('PEER').i(24,0,0,0,-1,0,0);
  return u.b.subarray(0,u.p)}
/* the game settings of an ordinary game. No list of playable civs, which means all of them: with a list, save editors take the save for a scenario */
function gameRec(u,g){const A=(o,...x)=>u.at(g+o).i(...x);A(0,7333,1,1,0);
  for(const[o,x,k]of FACTS.gamerec)for(let q=0;q<k;q++)u.b[g+o+q]=x}
if(typeof module!=='undefined')module.exports={writeSave,crossings,colors,players,shuffled,seats,NORMAL,textures};
