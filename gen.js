'use strict';
/* Map scripts for Civilization III: Conquests. generate(opt, rules) returns a World; save.js writes it. */
const D=0,P=1,G=2,T=3,FP=4,HILL=5,MTN=6,FOR=7,JUN=8,MARSH=9,VOLC=10,COAST=11,SEA=12,OCEAN=13;
const DIRS=[['N',0,-2],['NE',1,-1],['E',2,0],['SE',1,1],['S',0,2],['SW',-1,1],['W',-2,0],['NW',-1,-1]];
const kN=0,kNE=1,kE=2,kSE=3,kS=4,kSW=5,kW=6,kNW=7;
const STRATEGIC=[[0,'Horses'],[1,'Iron'],[2,'Saltpeter'],[3,'Coal']];
const BALANCE_STEPS=3;

function rngOf(seed){let a=seed>>>0;return()=>{a=(a+0x6D2B79F5)>>>0;let t=a;t=Math.imul(t^t>>>15,t|1);t^=t+Math.imul(t^t>>>7,t|61);return((t^t>>>14)>>>0)/4294967296}}
const pmod=(a,n)=>((a%n)+n)%n;

/* The sea at the poles, in rows; two rows make a tile's height. Land keeps POLE rows from the top and the bottom,
 * four tiles, and in a few scattered places comes as near as GAP rows, two tiles. */
const POLE=8,GAP=4;
function poles(w){
  const g=w.noise(9,2),far=i=>Math.min(w.y[i],w.H-1-w.y[i]),band=i=>far(i)>=GAP&&far(i)<POLE,open=quant(g,band,.1),jag=quant(g,i=>far(i)>=POLE&&far(i)<POLE+2,.6);
  return w.mask(i=>far(i)<GAP||band(i)&&g[i]<=open||far(i)>=POLE&&far(i)<POLE+2&&g[i]<jag)}

class World{
  /* Tile i is row y = floor(i/C), x = 2*(i%C) + (y odd). Its sides touch its NE, SE, SW and NW tiles. */
  constructor(W,H,seed,wrap,sym){
    Object.assign(this,{W,H,wrap,seed,sym});this.C=W/2;const n=this.n=this.C*H;this.rand=rngOf(seed);
    this.x=new Int32Array(n);this.y=new Int32Array(n);this.nb=DIRS.map(()=>new Int32Array(n));
    for(let i=0;i<n;i++){const y=this.y[i]=Math.floor(i/this.C);this.x[i]=2*(i%this.C)+(y&1)}
    for(let i=0;i<n;i++)DIRS.forEach(([,dx,dy],k)=>this.nb[k][i]=this.at(this.x[i]+dx,this.y[i]+dy));
    const a=v=>new Int16Array(n).fill(v);
    this.base=a(OCEAN);this.over=a(-1);this.good=a(-1);this.river=a(0);this.hut=a(0);this.snow=a(0);this.pine=a(0);this.bonus=a(0);this.starts=[];this.notes=[];
    this.canon=new Int32Array(n);for(let i=0;i<n;i++)this.canon[i]=sym?Math.min(...this.images(i)):i;
  }
  at(x,y){if(y<0||y>=this.H)return-1;if(this.wrap)x=pmod(x,this.W);else if(x<0||x>=this.W)return-1;return y*this.C+(x>>1)}
  /* the copies of a tile on a mirrored map: shifted by whole sectors, and turned half round */
  images(i){
    if(!this.sym)return[i];const{k,rot}=this.sym,p=this.W/k,o=[];
    for(let s=0;s<k;s++){const x=this.x[i]+s*p,y=this.y[i];o.push(this.at(x,y));if(rot)o.push(this.at(-1-x,this.H-1-y))}
    return o}
  random(){const a=new Float32Array(this.n);for(let i=0;i<this.n;i++)a[i]=this.rand();if(this.sym)for(let i=0;i<this.n;i++)a[i]=a[this.canon[i]];return a}
  isLand(i){return this.base[i]<COAST}
  kind(i){return this.over[i]>=0?this.over[i]:this.base[i]}
  mask(f){const m=new Uint8Array(this.n);for(let i=0;i<this.n;i++)m[i]=f(i)?1:0;return m}
  field(f){const m=new Float32Array(this.n);for(let i=0;i<this.n;i++)m[i]=f(i);return m}
  /* fractal gradient noise, seamless east-west; freq = features across the map's height */
  noise(freq,oct=5,gain=.5,ridged=false){
    const{n,W,H}=this,out=new Float32Array(n),K=this.sym?this.sym.k:1;let amp=1,tot=0;
    for(let o=0;o<oct;o++){
      const f=freq*2**o,nx=Math.max(this.sym?1:2,Math.round(f*W/H/K)),ny=Math.ceil(f)+2,A=[],B=[];
      for(let q=0;q<(ny+1)*nx;q++){const t=this.rand()*2*Math.PI;A.push(Math.cos(t));B.push(Math.sin(t))}
      const ox=this.rand(),oy=this.rand(),q=t=>t*t*t*(t*(t*6-15)+10);
      for(let i=0;i<n;i++){
        const u=(this.x[i]/W*K+ox)*nx,v=this.y[i]/H*f+oy,a=Math.floor(u),b=Math.floor(v),fu=u-a,fv=v-b,U=q(fu),V=q(fv);
        const g=(di,dj)=>{const e=(b+dj)*nx+(a+di)%nx;return A[e]*(fu-di)+B[e]*(fv-dj)};
        const z=(g(0,0)*(1-U)+g(1,0)*U)*(1-V)+(g(0,1)*(1-U)+g(1,1)*U)*V;
        out[i]+=amp*(ridged?1-2.8*Math.abs(z):z*1.4)}
      tot+=amp;amp*=gain}
    for(let i=0;i<n;i++)out[i]/=tot;
    if(this.sym&&this.sym.rot){const r=new Float32Array(n);for(let i=0;i<n;i++)r[i]=(out[i]+out[this.at(-1-this.x[i],H-1-this.y[i])])*(ridged?.5:.707);return r}
    return out}
  /* signed east-west distance from fraction f of the width, in map heights */
  dx(i,f){let d=this.x[i]/this.W-f;if(this.wrap)d=pmod(d+.5,1)-.5;return d*this.W/this.H}
  /* north to south, -1 to 1 over the part of the map that has land; past that in the sea at the poles */
  yy(i){return(2*(this.y[i]+.5)/this.H-1)/(1-2*POLE/this.H)}
  lat(i){return Math.abs(this.yy(i))}
  dist(m,max=9999,pass=null){
    const d=new Int32Array(this.n).fill(9999),q=[];for(let i=0;i<this.n;i++)if(m[i]){d[i]=0;q.push(i)}
    for(let h=0;h<q.length;h++){const i=q[h];if(d[i]>=max)continue;for(const b of this.nb){const j=b[i];if(j>=0&&d[j]===9999&&(!pass||pass(j))){d[j]=d[i]+1;q.push(j)}}}
    return d}
  /* connected areas, largest first. As the game has it, land also joins at corners; water only along
   * sides (side = 1). A water of 20 tiles or fewer is a fresh water lake, which gives more food. */
  label(m,side=0){
    const l=new Int32Array(this.n).fill(-1),c=[];
    for(let s=0;s<this.n;s++)if(m[s]&&l[s]<0){const q=[s];l[s]=c.length;for(let h=0;h<q.length;h++)for(let k=side;k<8;k+=1+side){const j=this.nb[k][q[h]];if(j>=0&&m[j]&&l[j]<0){l[j]=c.length;q.push(j)}}c.push(q.length)}
    const o=c.map((v,i)=>i).sort((a,b)=>c[b]-c[a]),to=[];o.forEach((v,i)=>to[v]=i);
    for(let i=0;i<this.n;i++)if(l[i]>=0)l[i]=to[l[i]];
    return[l,o.map(v=>c[v])]}
}
function quant(h,ok,frac){const v=[];for(let i=0;i<h.length;i++)if(ok(i))v.push(h[i]);if(!v.length)return 9;v.sort((a,b)=>a-b);return v[Math.max(0,Math.min(v.length-1,Math.floor((1-frac)*v.length)))]}
/* land gets this share of the whole map, but never more than nine tenths of what the poles leave */
const level=(w,h,land)=>{const open=1-w.pole.reduce((a,b)=>a+b,0)/w.n,q=quant(h,i=>!w.pole[i],Math.min(.9,land/open));return h.map(v=>v-q)};
const pos=v=>Math.max(v,0);

/* ---- map scripts: make returns a height field, land where it is above 0. climate, where a script has one,
 * changes what grows there: lat replaces the latitude; temp, moist and high are added to warmth, rain and
 * height; paint goes over the finished ground; peaks, hills, rivers multiply; trees widens forests and jungles. w.off marks land no civ starts on, w.region the parts that share the civs out. ---- */
const MIDDLES=[['sea','Sea'],['tundra','Tundra'],['mountains','Mountains'],['desert','Desert'],['gold','Gold rush']];
const SCRIPTS={
terra:{name:'Terra',land:34,blurb:'Everyone starts in the Old World. A New World lies empty across the ocean.',make(w,o){
  const n=w.noise(3,6,.6),m=w.noise(2.1,3),e=w.noise(6,3),s=w.seed%7,a=w.W/w.H;w.old=w.mask(i=>Math.abs(w.dx(i,.3))<.335*a);
  const h0=w.field(i=>{const yy=w.yy(i);return w.old[i]?1.7*n[i]+.5*m[i]-1.3*Math.abs(w.dx(i,.3)/(.33*a))**3-1.2*Math.abs(yy)**4
    :1.7*n[i]-1.5*Math.abs((w.dx(i,.8)/a+.16*m[i]+.05*Math.sin(yy*3+s))/.17)**2.5-1.1*Math.abs(yy)**5});
  const f=o.land,A=w.old.reduce((p,v)=>p+v,0),qo=quant(h0,i=>w.old[i],Math.min(.85,f*.68*w.n/A)),qn=quant(h0,i=>!w.old[i],Math.min(.85,f*.32*w.n/(w.n-A)));
  return w.field(i=>{const gap=Math.abs(Math.abs(w.dx(i,.3)/a)-.335);return gap<.025?-1:h0[i]-(w.old[i]?qo:qn)-pos(.09+.05*e[i]-gap)*14})}},
continents:{name:'Continents+',land:33,blurb:'A few large continents with ocean between them, and islands off their shores.',make(w,o){
  const k=o.civs>=12?4:o.civs>=6?3:2,n=w.noise(3,6,.58),m=w.noise(1.6,2),isl=w.noise(9,3),off=w.rand(),a=w.W/w.H;
  const c=[...Array(k)].map((_,j)=>[off+(j+(w.rand()-.5)*.2)/k,(w.rand()-.5)*.35]);
  const h=w.field(i=>{const yy=w.yy(i);let b=-9,near=9,sec=9;for(const[cx,cy]of c){const d=Math.hypot(w.dx(i,pmod(cx,1))/a*k/.52*.5*2,(yy-cy)/.95);b=Math.max(b,1-d);if(d<near){sec=near;near=d}else if(d<sec)sec=d}
    return 1.5*n[i]+.4*m[i]+.9*Math.min(b,.6)-1.6*pos(.22-(sec-near))/.22*.6-1.2*Math.abs(yy)**6});
  const l=level(w,h,o.land*.93),d=w.dist(w.mask(i=>l[i]>0)),q=quant(isl,i=>d[i]>=3&&d[i]<=9,.10);
  return w.field(i=>l[i]>0?l[i]:d[i]>=3&&d[i]<=9&&isl[i]>q?.05:l[i])}},
pangaea:{name:'Pangaea',land:34,blurb:'One great landmass with ragged coasts, and a scatter of small islands.',make(w,o){
  const n=w.noise(3,6,.6),isl=w.noise(10,3),a=w.W/w.H;
  const h=level(w,w.field(i=>{const yy=w.yy(i);return 1.25*n[i]-1.5*Math.hypot(w.dx(i,.5)/a/.40,yy/.92)**2.4}),o.land*.96);
  const [l,c]=w.label(w.mask(i=>h[i]>0)),big=w.mask(i=>l[i]===0),d=w.dist(big),q=quant(isl,i=>d[i]>=3,.03);
  return w.field(i=>l[i]===0?h[i]:l[i]>0?(c[l[i]]>45?-.2:h[i]):d[i]>=3&&isl[i]>q?.05:Math.min(h[i],-.01))}},
inland_sea:{name:'Inland Sea',land:42,blurb:'Land all round one great sea. Coasts face each other across the middle.',make(w,o){
  const n=w.noise(3,6,.55),a=w.W/w.H;return level(w,w.field(i=>{const yy=w.yy(i);return 1.3*n[i]+Math.min(Math.hypot(w.dx(i,.5)/a/.36,yy/.72)-1,.5)-(w.wrap?1.4*pos(.035-Math.abs(w.dx(i,0)/a))/.035:0)}),o.land)}},
fractal:{name:'Fractal',land:33,blurb:'Unplanned shapes: could be snaking continents, could be one twisted mass.',make(w,o){
  const n=w.noise(2.2,7,.62);return level(w,w.field(i=>n[i]-2.5*pos(w.lat(i)-.82)),o.land)}},
lakes:{name:'Lakes',land:74,blurb:'Nearly all land, broken by many lakes. Little use for navies.',make(w,o){
  const n=w.noise(9,4,.55),m=w.noise(3,3);return level(w,w.field(i=>-Math.max(n[i]*1.25,n[i]+.45*m[i])),o.land)}},
islands:{name:'Island Chains',land:26,blurb:'Long arcs of islands, each civ on a home island. Everything goes by sea.',make(w,o){
  /* one home island a civ, spread out, then chains between them */
  const n=w.noise(8,4,.6),r=w.noise(3.2,3,.5,true),c=[],home=Math.min(o.land*w.n*.55/o.civs,110),R=Math.sqrt(home/Math.PI*2);
  for(let t=0;c.length<o.civs;t++){const i=Math.floor(w.rand()*w.n);if(w.lat(i)>.74)continue;const far=t<4000?1.45*Math.sqrt(w.n*2*.74/o.civs)*.62*(1-t/5000):0;
    if(c.every(j=>gap(w,i,j)>=far))c.push(i)}
  const ds=w.field(i=>Math.min(...c.map(j=>gap(w,i,j)/R)));w.homes=c;
  const s=w.field(i=>.9*r[i]+.9*n[i]-3*pos(w.lat(i)-.84)-1.3*pos(1-Math.abs(ds[i]-1.45)/.35)),q=quant(s,i=>ds[i]>1.2,Math.max(.02,(o.land*w.n-home*o.civs)/w.n));
  return w.field(i=>ds[i]<1.15?1.02+.38*n[i]-ds[i]:s[i]-q)}},
mirror:{name:'Mirror',land:40,blurb:'Fair starts: the world is one piece repeated, so every civ gets exactly the same land.',sym:true,make(w,o){
  const n=w.noise(3.2,6,.58),m=w.noise(1.7,2);return level(w,w.field(i=>n[i]+.5*m[i]-1.3*pos(w.lat(i)-.8)*4),o.land)}},
small_continents:{name:'Small Continents',land:31,blurb:'Many middling landmasses, each with room for a civ or two. Ships matter early.',make(w,o){
  const k=Math.max(4,Math.round(o.civs*.8)),c=[],room=Math.sqrt(w.W*w.H*.8/k),n=w.noise(5,5,.58);
  for(let t=0;c.length<k;t++){const i=Math.floor(w.rand()*w.n);if(w.lat(i)<.8&&c.every(j=>gap(w,i,j)>=room*.85*(1-t/3000)))c.push(i)}
  const size=c.map(()=>.8+.45*w.rand());
  return level(w,w.field(i=>{let a=9,b=9;c.forEach((j,q)=>{const d=gap(w,i,j)/room/size[q];if(d<a){b=a;a=d}else if(d<b)b=d});return 1.1*n[i]+1-1.7*a-1.8*pos(.24-(b-a))/.24-2*pos(w.lat(i)-.85)*5}),o.land)}},
hemispheres:{name:'Hemispheres',land:36,blurb:'Two great continents of the same size, wide ocean between, and half the civs on each.',make(w,o){
  const n=w.noise(3.2,6,.58),isl=w.noise(9,3),a=w.W/w.H,off=w.wrap?w.rand():.25,far=i=>Math.min(Math.abs(w.dx(i,off)),Math.abs(w.dx(i,pmod(off+.5,1))))/a,
   h=w.field(i=>1.15*n[i]-1.5*(far(i)/.185)**3-1.6*w.lat(i)**6),west=w.mask(i=>Math.abs(w.dx(i,off))/a<.25),half=w.n*o.land*.47;w.region=west;
  const q=[0,1].map(z=>quant(h,i=>west[i]===z,half/west.reduce((p,v)=>p+(v===z),0))),l=w.field(i=>far(i)>.222?-1:h[i]-q[west[i]]),d=w.dist(w.mask(i=>l[i]>0)),e=quant(isl,i=>d[i]>=3,.05);
  return w.field(i=>l[i]>0?l[i]:d[i]>=3&&isl[i]>e?.05:Math.min(l[i],-.01))}},
ring:{name:'Ring',land:34,blurb:'A chain of lands joined end to end around a central sea. Two neighbours each, and a sea route to everyone.',make(w,o){
  const k=Math.max(3,Math.min(o.civs,12)),n=w.noise(5,5,.55),ph=w.rand()*2*Math.PI,a=w.W/w.H,X=w.field(i=>w.dx(i,.5)/a/.5),Y=w.field(i=>w.yy(i)),r=w.field(i=>Math.hypot(X[i],Y[i])),no=i=>r[i]<.26||Math.abs(X[i])>.95;
  const h=w.field(i=>no(i)?-9:.42*n[i]+.21+.085*Math.cos(k*Math.atan2(Y[i],X[i])+ph)-Math.abs(r[i]-.66)),q=quant(h,()=>true,o.land);
  return w.field(i=>no(i)?-1:Math.max(h[i]-q,.035-Math.abs(r[i]-.66-.05*n[i])))}},
donut:{name:'Donut',land:50,blurb:'One round continent with nobody in the middle. Choose below what lies there.',make(w,o){
  const n=w.noise(3.5,6,.55),a=w.W/w.H,r=w.field(i=>Math.hypot(w.dx(i,.5)/a/.5,w.yy(i))+.12*n[i]),roll=Math.floor(w.rand()*MIDDLES.length);
  w.heart=r;w.middle=MIDDLES.some(m=>m[0]===o.middle)?o.middle:MIDDLES[roll][0];w.off=w.mask(i=>r[i]<.4);
  return level(w,w.field(i=>w.middle==='sea'&&r[i]<.36?-9:.95-r[i]+.35*n[i]*pos(r[i]-.45)),o.land)},
  climate:w=>({lat:w.field(i=>.02+.75*w.lat(i)),moist:w.field(()=>.24),paint(){
    const u=w.random(),v=w.random(),m=w.middle,put=(i,base,over)=>{w.base[i]=over===HILL||over===MTN||over===VOLC?G:base;w.over[i]=over;w.snow[i]=w.pine[i]=w.bonus[i]=0},high=i=>w.over[i]===HILL||w.over[i]===MTN||w.over[i]===VOLC;
    for(let i=0;i<w.n;i++){const r=w.heart[i];if(!w.isLand(i)||r>=.36)continue;
      if(m==='mountains'){if(r<.28)put(i,G,u[i]<.72?MTN:u[i]<.76?VOLC:HILL);else if(u[i]<.6)put(i,G,HILL)}
      else if(m==='gold'){put(i,G,u[i]<.45?HILL:-1);if(w.over[i]<0&&v[i]<.6)w.bonus[i]=1}
      else if(!high(i)){if(m==='desert')put(i,D,-1);if(m==='tundra'){put(i,T,u[i]<.25?FOR:-1);if(u[i]<.25)w.pine[i]=1}}}}})},
four_corners:{name:'Four Corners',land:50,blurb:'Four lands divided by arms of the sea, with a land bridge from each to the next. The civs are shared out evenly.',make(w,o){
  const n=w.noise(4,6,.55),e=w.noise(5,3),a=w.W/w.H,X=w.field(i=>w.dx(i,.5)/a/.5+.05*e[i]),Y=w.field(i=>w.yy(i)+.08*e[i]),at=[0,1,2,3].map(()=>.4+.2*w.rand());
  w.region=w.mask(()=>0);for(let i=0;i<w.n;i++)w.region[i]=(X[i]>0?1:0)+(Y[i]>0?2:0);
  const bridge=i=>Math.abs(X[i])<.16&&Math.abs(Math.abs(Y[i])-at[Y[i]>0?1:0])<.045||Math.abs(Y[i])<.16&&Math.abs(Math.abs(X[i])-at[X[i]>0?3:2])<.035;
  const h=w.field(i=>.6*n[i]+.35-3*pos(.13-Math.min(Math.abs(X[i]),Math.abs(Y[i])))/.12-1.2*pos(.42-Math.hypot(X[i],Y[i]))-3*pos(Math.abs(X[i])-.86)/.1-2*pos(Math.abs(Y[i])-.9)/.1),q=quant(h,()=>true,o.land);
  return w.field(i=>bridge(i)?Math.max(.05,h[i]-q):Math.min(Math.abs(X[i]),Math.abs(Y[i]))<.05?-1:h[i]-q)}},
north_south:{name:'North vs South',land:60,blurb:'One broad continent cut in two by a belt of desert and mountains with a few green passes. Half the civs live on each side.',make(w,o){
  const n=w.noise(3.2,6,.57),b=w.noise(2.5,4),a=w.W/w.H;w.belt=w.field(i=>(w.yy(i)+.3*b[i])/.17);w.off=w.mask(i=>Math.abs(w.belt[i])<1.25);w.region=w.mask(i=>w.belt[i]>0);
  return level(w,w.field(i=>1.1*n[i]-1.5*Math.abs(w.dx(i,.5)/a/.47)**3.5-1.1*w.lat(i)**7+(Math.abs(w.belt[i])<1.3?.7:0)*pos(1-(w.dx(i,.5)/a/.45)**4)),o.land)},
  climate(w){const p=w.noise(5,2);return{lat:w.field(i=>.1+.85*w.lat(i)),moist:w.field(i=>Math.abs(w.belt[i])<1?p[i]>.3?.3:-1:.2),high:w.field(i=>Math.abs(w.belt[i])<.55?p[i]>.3?-.8:.65:-.1)}}},
oval:{name:'Oval',land:40,blurb:'One compact continent with a solid middle and deep bays cut into its coast. A few islands lie offshore.',make(w,o){
  const n=w.noise(4,6,.55),isl=w.noise(10,3),a=w.W/w.H,k=6+Math.floor(w.rand()*4),t0=w.rand(),bay=[...Array(k)].map((_,j)=>[2*Math.PI*(t0+(j+.5*w.rand())/k),.42+.25*w.rand(),.07+.07*w.rand()]);
  const h=level(w,w.field(i=>{const X=w.dx(i,.5)/a/.47,Y=w.yy(i)/.97,r=Math.hypot(X,Y),t=Math.atan2(Y,X);let cut=0;
    for(const[u,to,wide]of bay){const d=Math.abs(pmod(t-u+Math.PI,2*Math.PI)-Math.PI)*r;if(r>to)cut=Math.max(cut,pos(1-d/(wide*(.4+1.6*(r-to))/.6)))}return .9-r+.2*n[i]-1.2*cut}),o.land*.96);
  const d=w.dist(w.mask(i=>h[i]>0)),q=quant(isl,i=>d[i]>=3,.06);return w.field(i=>h[i]>0?h[i]:d[i]>=3&&isl[i]>q?.05:Math.min(h[i],-.01))}},
tiny_islands:{name:'Tiny Islands',land:20,blurb:'Hundreds of specks in a wide sea. Every civ has one small island and must sail for the rest.',make(w,o){
  const n=w.noise(13,3,.6),c=[],R=Math.sqrt(34/Math.PI*2);
  for(let t=0;c.length<o.civs;t++){const i=Math.floor(w.rand()*w.n);if(w.lat(i)<.78&&c.every(j=>gap(w,i,j)>=1.2*Math.sqrt(w.n*1.5/o.civs)*(1-t/5000)))c.push(i)}
  w.homes=c;w.own=true;const d=w.field(i=>Math.min(...c.map(j=>gap(w,i,j)/R))),near=w.field(i=>c.reduce((b,j,z)=>gap(w,i,j)<gap(w,i,c[b])?z:b,0)),sea=w.mask(i=>d[i]>1.6&&!w.pole[i]&&w.lat(i)<=.93),q=quant(n,i=>sea[i],Math.max(.03,(o.land*w.n-34*o.civs)/sea.reduce((a,b)=>a+b,0)));w.region=near;
  return w.field(i=>d[i]<1.3?1+.45*n[i]-d[i]:d[i]<1.6||w.lat(i)>.93?-1:n[i]-q)}},
highlands:{name:'Highlands',land:76,blurb:'Mountain ranges in every direction, with settled valleys between them. Little sea.',make(w,o){
  const n=w.noise(5,4,.55),m=w.noise(2.5,3);return level(w,w.field(i=>-n[i]-.7*m[i]-1.5*pos(w.lat(i)-.9)*4),o.land)},
  climate(w){const r=w.noise(5,4,.5,true);return{high:w.field(i=>.9*r[i]),moist:w.field(()=>.14),peaks:2.3,hills:1.7}}},
great_plains:{name:'Great Plains',land:72,blurb:'Open grain and cattle country. Mountains wall off the west, and woods close in the east.',make(w,o){
  const n=w.noise(3,6,.55),b=w.noise(3,3),a=w.W/w.H;w.east=w.field(i=>w.dx(i,.5)/a+.5+.16*b[i]);
  return level(w,w.field(i=>.95*n[i]-1.4*Math.abs(w.dx(i,.5)/a/.48)**5-1.1*w.lat(i)**6),o.land)},
  climate:w=>({lat:w.field(i=>.52+.3*w.lat(i)),temp:w.field(()=>.05),moist:w.field(i=>w.east[i]<.3?.12:w.east[i]<.7?-.02:.42),high:w.field(i=>w.east[i]<.24?1:w.east[i]<.3?.3:-.35),peaks:.75,trees:w.field(i=>w.east[i]>.72?.3:w.east[i]>.3?-.2:.1)})},
sandstorm:{name:'Sandstorm',land:64,blurb:'A desert world. Life gathers in green pockets and along the rivers, with sand between neighbours.',make(w,o){
  const n=w.noise(3,6,.57);return level(w,w.field(i=>n[i]-2.5*pos(w.lat(i)-.84)),o.land)},
  climate(w){const g=w.noise(6,3),q=quant(g,i=>true,.36);return{lat:w.field(i=>.1+.5*w.lat(i)),moist:w.field(i=>g[i]>q?.3:-1),rivers:1.5}}},
rainforest:{name:'Rainforest',land:58,blurb:'Hot, wet and overgrown. Jungle covers most of the land, and great rivers run through it.',make(w,o){
  const n=w.noise(3.2,6,.57);return level(w,w.field(i=>n[i]-2.5*pos(w.lat(i)-.84)),o.land)},
  climate:w=>({lat:w.field(i=>.4*w.lat(i)),temp:w.field(()=>.16),moist:w.field(()=>.42),trees:w.field(()=>.12),rivers:2})},
ice_age:{name:'Ice Age',land:44,blurb:'Ice has taken all but the middle of the world. Good land is a narrow belt, and everyone wants it.',make(w,o){
  const n=w.noise(3,6,.6);return level(w,w.field(i=>1.2*n[i]-1.5*pos(w.lat(i)-.88)*4+.25*Math.exp(-((w.lat(i)/.3)**2))),o.land)},
  climate:w=>({lat:w.field(i=>Math.min(1,.3+1.4*w.lat(i))),moist:w.field(()=>.2),trees:w.field(()=>-.04)})},
tilted_axis:{name:'Tilted Axis',land:36,blurb:'The world lies on its side: tundra in the far north, heat and jungle in the far south.',make(w,o){
  const n=w.noise(2.8,6,.6);return level(w,w.field(i=>n[i]-2.5*pos(w.lat(i)-.85)),o.land)},climate:w=>({lat:w.field(i=>pos(.5-.5*w.yy(i)))})},
/* rolls: the seed decides what the sliders decide on other maps */
shuffle:{name:'Shuffle',land:40,rolls:true,blurb:'No plan at all. The seed makes up the land, the climate, the hills, the mountains and the rivers.',make(w){
  const roll=(a,b)=>a+(b-a)*w.rand(),a=w.W/w.H,land=roll(.22,.62),
   broad=w.noise(roll(1.6,4),6,roll(.5,.65)),fine=w.noise(roll(5,11),4,.6),where=w.noise(1.5,2),chain=w.noise(roll(2,4),4,.5,true),
   split=roll(-.25,.35),chains=w.rand()<.35?roll(.25,.6):0,pull=roll(.2,1.1),
   lumps=[...Array(Math.floor(w.rand()*8))].map(()=>({x:w.rand(),y:roll(-.75,.75),r:roll(.12,.45),long:roll(.5,1.5),up:w.rand()<.3?-1:1}));
  w.roll={odd:w.rand()<.5,mid:roll(-.3,.3),temp:roll(-.18,.18),wet:roll(-.25,.25),peaks:roll(.3,2),hills:roll(.4,1.8),rivers:roll(.4,2)};
  /* broad land in some parts of the world and broken land in others, with lumps that raise or sink it */
  return level(w,w.field(i=>{const Y=w.yy(i),t=1/(1+Math.exp(-9*(where[i]-split)));let v=1.3*(broad[i]*(1-t)+fine[i]*t)+chains*chain[i];
    for(const l of lumps)v+=l.up*pull*Math.exp(-(((w.dx(i,l.x)/a*2*l.long)**2+((Y-l.y)/l.long)**2)/4/l.r**2));return v-10*pos(w.lat(i)-.88)}),land)},
  climate(w){const r=w.roll,n=w.noise(1.4,2);return{lat:w.field(i=>r.odd?Math.min(1,Math.abs(.7*w.yy(i)+1.3*n[i]+r.mid)):w.lat(i)),temp:w.field(()=>r.temp),moist:w.field(()=>r.wet),peaks:r.peaks,hills:r.hills,rivers:r.rivers}}},
};
function gap(w,i,j){let d=Math.abs(w.x[i]-w.x[j]);if(w.wrap)d=Math.min(d,w.W-d);return Math.hypot(d,w.y[i]-w.y[j])}

/* The game's art has corners only for some terrain mixes: tundra meets only grass and coast; desert,
 * plains, grass and coast never all meet; land meets coast, not sea. What breaks that becomes grass (or coast). */
function fix(w){
  const b=w.base,q=[0,0,0,0];
  for(let pass=0;pass<80;pass++){let bad=0;
    for(let i=0;i<w.n;i++){
      q[0]=i;q[1]=w.nb[kN][i];q[2]=w.nb[kNW][i];q[3]=w.nb[kNE][i];let s=0;for(const j of q)if(j>=0)s|=1<<b[j];
      const has=t=>s>>t&1,set=(m,to)=>{bad++;for(const j of q)if(j>=0&&m>>b[j]&1)for(const z of w.images(j))b[z]=to};
      if(has(T)&&(has(D)||has(P))){set(1<<D|1<<P,G);continue}
      if(has(D)&&has(P)&&has(G)&&has(COAST)){set(1<<D,G);continue}
      if((s&15)&&(s&(1<<SEA|1<<OCEAN)))set(1<<SEA|1<<OCEAN,COAST)}
    if(!bad)return}
  throw Error('terrain did not settle')}

/* Rivers run along tile sides, from corner to corner. Corner (x,y) is the north corner of tile (x,y). */
function side(w,x,y,sx,sy){
  if(sy<0)return side(w,x+sx,y-1,-sx,1);
  return[[w.at(x,y),sx>0?2:128],[w.at(x+sx,y-1),sx>0?32:8]]}
function rivers(w,ridge,o){
  const L=w.mask(i=>w.isLand(i)),dc=w.dist(w.mask(i=>!L[i])),jit=w.noise(9,3);let lo=9;for(const v of ridge)lo=Math.min(lo,v);
  const e=w.field(i=>L[i]?Math.min(dc[i],12)*.09+.45*(ridge[i]-lo)+.15*jit[i]:-1),memo=new Map();
  const X=x=>w.wrap?pmod(x,w.W):x,key=(x,y)=>X(x)*1000+y;
  const elev=(x,y)=>{const k=key(x,y);if(memo.has(k))return memo.get(k);let s=0,r=null;for(const j of[w.at(x,y-2),w.at(x-1,y-1),w.at(x+1,y-1),w.at(x,y)]){if(j<0){r=9;break}if(e[j]<0)r=-1;s+=e[j]}if(r===null)r=s/4;memo.set(k,r);return r};
  const used=new Set(),done=new Set(),land=L.reduce((a,b)=>a+b,0),want=Math.round(land/55*o.rivers/(w.sym?w.images(0).length:1));let made=0;
  const cand=[];for(let i=0;i<w.n;i++)if(L[i]&&w.canon[i]===i)cand.push([elev(w.x[i],w.y[i])*(.6+.6*w.rand()),i]);cand.sort((a,b)=>b[0]-a[0]);
  const imgs=(x,y)=>w.sym?w.images(w.at(x,y)).map(j=>[w.x[j],w.y[j]]):[[X(x),y]];
  for(const[,i]of cand){
    if(made>=want)break;let x=w.x[i],y=w.y[i];if(elev(x,y)<=.3||elev(x,y)>=9)continue;
    let near=false;for(let a=-3;a<4&&!near;a++)for(let b=-3;b<4;b++)if(used.has(key(x+a,y+b))){near=true;break}if(near)continue;
    const path=[[x,y]],seen=new Set([key(x,y)]);let ok=false;
    for(let s=0;s<70;s++){let best=null;
      for(const[sx,sy]of[[1,1],[-1,1],[1,-1],[-1,-1]]){const qx=X(x+sx),qy=y+sy;if(seen.has(key(qx,qy)))continue;const v=elev(qx,qy);if(v>=9||side(w,x,y,sx,sy).some(z=>z[0]<0))continue;const c=v+.05*w.rand();if(!best||c<best[0])best=[c,qx,qy]}
      if(!best||best[0]>elev(x,y)+.16)break;[,x,y]=best;path.push([x,y]);seen.add(key(x,y));if(elev(x,y)<0||done.has(key(x,y))){ok=true;break}}
    if(!ok||path.length<4)continue;made++;
    for(let s=1;s<path.length;s++){const[x0,y0]=path[s-1],[x1,y1]=path[s],sx=X(x1-x0)===1||x1-x0===1?1:-1;
      for(const[t,bit]of side(w,x0,y0,sx,y1-y0))spread(w,t,bit)}
    for(const[px,py]of path){done.add(key(px,py));for(const[ix,iy]of w.sym?imgs(px,py):[[px,py]])used.add(key(ix,iy))}}
  w.nrivers=made*(w.sym?w.images(0).length:1)}
const TURN={2:32,32:2,8:128,128:8},ACROSS={2:[kNE,32],8:[kSE,128],32:[kSW,2],128:[kNW,8]};
function spread(w,t,bit){
  if(!w.sym){w.river[t]|=bit;return}
  const rot=w.sym.rot;w.images(t).forEach((j,s)=>{const b=rot&&s%2?TURN[bit]:bit;w.river[j]|=b;const o=w.nb[ACROSS[b][0]][j];if(o>=0)w.river[o]|=ACROSS[b][1]})}

/* land a unit can walk to in BALANCE_STEPS moves (diagonals count as one), volcanoes excluded */
function around(w,s,steps=BALANCE_STEPS){
  const seen=new Map([[s,0]]),q=[s];for(let h=0;h<q.length;h++){const i=q[h],d=seen.get(i);if(d>=steps)continue;for(const b of w.nb){const j=b[i];if(j>=0&&!seen.has(j)&&w.isLand(j)&&w.over[j]!==VOLC){seen.set(j,d+1);q.push(j)}}}
  seen.delete(s);return seen}

/* the 20 tiles a city can work around its own: two out, without the far corners north, south, east and west */
const CROSS=[];for(let x=-3;x<=3;x++)for(let y=-3;y<=3;y++)if((x||y)&&(x+y)%2===0&&Math.abs(x)+Math.abs(y)<=4)CROSS.push([x,y]);
function works(w,s){return CROSS.map(([x,y])=>w.at(w.x[s]+x,w.y[s]+y)).filter(i=>i>=0)}
/* the game lets no one found a city on mountains, volcanoes or marsh */
function workable(w){const m=new Uint8Array(w.n);for(let s=0;s<w.n;s++)if(w.isLand(s)&&![MTN,VOLC,MARSH].includes(w.over[s]))for(const i of works(w,s))m[i]=1;return m}

function starts(w,o){
  const v={0:1,1:3.2,2:3.6,3:.8,4:4.5,5:2.2,6:.6,7:2,8:.8,9:.8,10:0,11:1.5,12:1.1,13:.8};
  const t=w.field(i=>v[w.kind(i)]+(w.river[i]?.8:0)+(w.bonus[i]?.6:0)),near=w.field(i=>{let s=2*t[i];for(const b of w.nb)if(b[i]>=0)s+=t[b[i]];return s}),
   val=w.field(i=>{let s=near[i];for(const b of w.nb)if(b[i]>=0)s+=near[b[i]]/8;return s});
  const L=w.mask(i=>w.isLand(i)),[lab,cnt]=w.label(L),land=L.reduce((a,b)=>a+b,0);
  const room=w.homes?14:Math.min(60,Math.max(20,.5*land/o.civs));
  let ok=i=>(w.base[i]===P||w.base[i]===G)&&w.over[i]<0&&cnt[lab[i]]>=room&&!(w.old&&!w.old[i])&&!(w.off&&w.off[i])&&w.y[i]>2&&w.y[i]<w.H-3;
  let c=[];for(let i=0;i<w.n;i++)if(w.canon[i]===i&&ok(i))c.push(i);
  c=c.filter(i=>around(w,i).size>=12);
  if(w.sym){
    const all=w.images(0).length;let best=null;
    for(const i of c){const im=w.images(i);let d=99;for(let a=1;a<im.length;a++)d=Math.min(d,gap(w,i,im[a]));const s=Math.min(d,16)*3+val[i];if(d>=6&&(!best||s>best[0]))best=[s,i,d]}
    if(!best)throw Error('no room for the starts');const im=[...new Set(w.images(best[1]))];w.mindist=best[2];w.starts=shuffle(w,im).slice(0,o.civs);w.spare=all-o.civs;return}
  if(c.length<o.civs)throw Error('no room for the starts');
  const vs=c.map(i=>val[i]).sort((a,b)=>a-b),cut=vs[Math.floor(vs.length*(w.homes?.1:.4))],lo=vs[0],hi=vs[vs.length-1];
  let k=c.filter(i=>val[i]>=cut);if(k.length<o.civs*3)k=c;
  if(k.length>1600)k=shuffle(w,k).slice(0,1600);
  const V=k.map(i=>(val[i]-lo)/(hi-lo+1e-9)),N=k.length,dist=(a,b)=>gap(w,k[a],k[b]),ideal=1.25*Math.sqrt((o.script==='terra'?.68:1)*land*2/o.civs);let best=null;
  /* where a world is divided, each part gets its share of the civs */
  const part=k.map(i=>w.region?w.region[i]:0),parts=w.region?shuffle(w,[...new Set(part)]):[0],share=z=>Math.floor((o.civs+parts.length-1-parts.indexOf(z))/parts.length);
  if(w.own&&parts.length<o.civs)throw Error('no room for the starts');
  for(let trial=0;trial<8;trial++){
    const ch=[Math.floor(w.rand()*N)],full=z=>ch.reduce((a,c)=>a+(part[c]===z),0)>=share(z),dm=new Float32Array(N);for(let i=0;i<N;i++)dm[i]=dist(i,ch[0]);
    while(ch.length<o.civs){const shut=new Set(w.region?parts.filter(full):[]);let b=0,s=-1;for(let i=0;i<N;i++){if(shut.has(part[i]))continue;const q=dm[i]*(.75+.25*V[i]);if(q>s){s=q;b=i}}ch.push(b);for(let i=0;i<N;i++)dm[i]=Math.min(dm[i],dist(i,b))}
    for(let r=0;r<3;r++)for(let a=0;a<ch.length;a++){let b=ch[a],s=-1;for(let i=0;i<N;i++){if(part[i]!==part[ch[a]])continue;let d=99;for(let z=0;z<ch.length;z++)if(z!==a)d=Math.min(d,dist(i,ch[z]));const q=Math.min(d,ideal)*(.6+.4*V[i]);if(q>s){s=q;b=i}}ch[a]=b}
    let md=99,mv=1;ch.forEach((a,z)=>{mv=Math.min(mv,V[a]);for(let y=0;y<z;y++)md=Math.min(md,dist(a,ch[y]))});
    const s=md*(.5+.5*mv);if(!best||s>best[0])best=[s,md,ch.slice()]}
  if(best[1]<5)throw Error('no room for the starts');
  w.mindist=best[1];w.starts=shuffle(w,best[2].map(a=>k[a]));if(w.own&&new Set(w.starts.map(i=>lab[i])).size<o.civs)throw Error('no room for the starts')}
function shuffle(w,a){a=a.slice();for(let i=a.length-1;i>0;i--){const j=Math.floor(w.rand()*(i+1));[a[i],a[j]]=[a[j],a[i]]}return a}
const pick=(w,a)=>a[Math.floor(w.rand()*a.length)];

/* What every civ is promised, each on land nearer to it than to any other civ, in steps it can walk.
 * Strategic balance: horses, iron, saltpeter and coal within three. Legendary start: two different luxuries,
 * one within two steps, where the first city can work it, and one within five. Where the land has no place for one, a tile becomes a hill, or woods for a luxury that hills cannot hold. */
const LEGEND=[2,5];
const wanted=o=>[...(o.balance?STRATEGIC.map(z=>({g:z[0],d:BALANCE_STEPS})):[]),...(o.legendary?LEGEND.map(d=>({lux:true,d})):[])];
function owned(w,o,far=o.legendary?LEGEND[1]:BALANCE_STEPS){const reach=w.starts.map(s=>around(w,s,far)),owner=new Map();
  reach.forEach((m,a)=>m.forEach((d,i)=>{const p=owner.get(i);if(!p||d<p[0])owner.set(i,[d,a])}));
  return reach.map((m,a)=>new Map([...m].filter(([i])=>owner.get(i)[1]===a)))}
/* what can grow on flat grass to make it fit for a luxury: between them these hold every kind */
const COVER=[HILL,FOR,JUN];
function balance(w,o,rules){
  const luxes=w.pools?w.pools.common:luxuries(rules);
  for(let round=0;round<12;round++){
    let changed=false;w.good.fill(-1);const st=new Set(w.starts.flatMap(s=>w.images(s))),mine=owned(w,o),first=w.starts.map(s=>new Set(works(w,s)));
    for(let a=0;a<(w.sym?1:w.starts.length);a++){
      const tiles=shuffle(w,[...mine[a]].filter(([i])=>!st.has(i))),lux=shuffle(w,luxes),used=new Set();
      const free=n=>tiles.filter(([i,d])=>d<=n.d&&w.good[i]<0&&(!n.lux||n.d>LEGEND[0]||first[a].has(i))),kinds=n=>n.lux?lux.filter(g=>!used.has(g)):[n.g],can=n=>free(n).filter(([i])=>kinds(n).some(g=>rules.allowed(w.kind(i),g)));
      /* the pickiest first, so that saltpeter does not take the only hill */
      for(const want=wanted(o);want.length;){
        want.sort((p,q)=>can(p).length-can(q).length||p.d-q.d);const n=want.shift();let c=can(n);
        if(!c.length){
          const all=free(n),flat=all.filter(([i])=>w.over[i]!==MTN&&w.over[i]!==HILL&&w.base[i]!==T),any=flat.length?flat:all;
          const cover=COVER.find(v=>kinds(n).some(g=>rules.allowed(v,g)));
          if(!any.length||cover===undefined)throw Error('no room for the strategic balance');
          const t=pick(w,any);for(const z of w.images(t[0])){w.over[z]=cover;w.base[z]=G;w.bonus[z]=0;w.pine[z]=0;w.snow[z]=0}changed=true;c=[t]}
        const[i]=pick(w,c),g=kinds(n).find(g=>rules.allowed(w.kind(i),g));used.add(g);for(const z of w.images(i))w.good[z]=g}}
    if(changed){fix(w);tidy(w)}
    if(promise(w,rules,o).every(p=>p.ok))return}
  throw Error('the strategic balance did not settle')}
/* how the finished map keeps the promises, civ by civ */
function promise(w,rules,o=w.opt){
  return owned(w,o).map((m,a)=>{const near={},lux={},first=new Set(works(w,w.starts[a]));let own=false;for(const[i,d]of m){const g=w.good[i];if(g<0||!rules.allowed(w.kind(i),g))continue;const to=rules.goods[g].type===1?lux:near;if(to[g]===undefined||d<to[g])to[g]=d;if(to===lux&&first.has(i))own=true}
    const l=Object.values(lux).sort((a,b)=>a-b);
    return{near,lux,ok:(!o.balance||STRATEGIC.every(([g])=>near[g]<=BALANCE_STEPS))&&(!o.legendary||l.length>1&&own&&l[1]<=LEGEND[1])}})}
/* after terrain changes: what no longer fits its ground goes */
function tidy(w){for(let i=0;i<w.n;i++){if(w.base[i]!==G||w.over[i]>=0)w.bonus[i]=0;if(w.over[i]===FP&&w.base[i]!==D)w.over[i]=-1;if(w.over[i]===JUN&&w.base[i]!==G||w.over[i]===MARSH&&w.base[i]!==G)w.over[i]=-1}}

/* Luxuries come in two pools, drawn anew for each map. Common kinds: each near about half the civs, and every civ has
 * one. Rare kinds: each near one civ in eight, for half the civs at most, and never two near one civ. Near is within
 * NEAR steps on land and nearer than to any other civ. Mirror has no pools: every civ there has the same land. */
const NEAR=8,ISLAND=40;
const luxuries=rules=>rules.goods.map((g,i)=>g.type===1?i:-1).filter(i=>i>=0);
function pools(w,rules){const k=shuffle(w,luxuries(rules)),h=k.length>>1;return{common:k.slice(0,h),rare:k.slice(h)}}
function spreadLuxuries(w,o,rules,free){
  const{common,rare}=w.pools,size=Math.max(1,Math.round(2*[.6,1,1.6][o.resources])),civs=w.starts.map((_,a)=>a),zone=owned(w,o,NEAR).map(m=>[...m.keys()]);
  /* a group of one kind on these tiles, counting what is there; flat grass takes a new cover where nothing fits */
  const group=(tiles,g)=>{
    let at=tiles.filter(i=>w.good[i]===g),n=at.length;
    if(!n){let c=tiles.filter(i=>free(i,g));
      if(!c.length){const v=COVER.find(v=>rules.allowed(v,g));c=tiles.filter(i=>w.base[i]===G&&w.over[i]<0&&w.good[i]<0&&!w.starts.includes(i));if(!c.length)return false;const i=pick(w,c);w.over[i]=v;w.bonus[i]=w.pine[i]=0;c=[i]}
      const i=pick(w,c);w.good[i]=g;at=[i];n=1}
    if(n<size){const d=w.dist(w.mask(i=>i===at[0]),3);for(const i of shuffle(w,tiles.filter(i=>d[i]<=3&&free(i,g))).slice(0,size-n))w.good[i]=g}
    return true};
  /* a legendary start has its two common kinds already. Otherwise the first two kinds share the civs out, and each other kind goes to any half */
  const has=civs.map(a=>new Set(zone[a].map(i=>w.good[i]).filter(g=>common.includes(g)))),half=Math.ceil(civs.length/2);
  if(!o.legendary){const c=shuffle(w,civs);common.forEach((g,k)=>{for(const a of k===0?c.slice(0,half):k===1?c.slice(half):shuffle(w,civs).slice(0,half))has[a].add(g)})}
  civs.forEach(a=>{let any=false;for(const g of has[a])any=group(zone[a],g)||any;if(!any)common.some(g=>group(zone[a],g))});
  const lucky=shuffle(w,civs).slice(0,civs.length>>1),each=Math.max(1,civs.length>>3);
  for(let r=0;r<each;r++)for(const g of rare){const k=lucky.findIndex(a=>group(zone[a],g));if(k<0)break;lucky.splice(k,1)}
  /* land no civ starts on: small islands, and the rest */
  const[l,c]=w.label(w.mask(i=>w.isLand(i))),home=new Set(w.starts.map(i=>l[i])),lands=c.map(()=>[]);for(let i=0;i<w.n;i++)if(l[i]>=0)lands[l[i]].push(i);
  const small=[],large=[];lands.forEach((t,k)=>{if(!home.has(k))(t.length<=ISLAND?small:large).push(t)});
  const missing=()=>rare.filter(g=>!w.good.includes(g));
  if(o.islands){
    let left=small.length?Math.max(1,Math.round(small.length/4)):0,turn=[...missing(),...shuffle(w,rare.filter(g=>w.good.includes(g)))],placed=0;
    const one=t=>{const k=turn.findIndex(g=>group(t,g));if(k<0)return false;turn.push(...turn.splice(k,1));placed++;return true};
    for(const t of shuffle(w,small)){if(!left)break;if(one(t))left--}
    if(small.length<4)large.forEach(one);
    if(!placed)w.notes.push('This map has no islands for rare luxuries.')}
  /* common kinds where no civ is near, about as thick as elsewhere; and the rare kinds no civ has */
  const taken=new Set(zone.flat());if(o.islands)for(const i of small.flat())taken.add(i);
  const wild=[];for(let i=0;i<w.n;i++)if(w.isLand(i)&&!taken.has(i))wild.push(i);
  for(const g of missing()){const f=wild.filter(i=>free(i,g));if(f.length){const s=pick(w,f),d=w.dist(w.mask(i=>i===s),3);group(f.filter(i=>d[i]<=3),g)}}
  for(let n=Math.round(wild.length/240);n>0;n--){const g=pick(w,common),f=wild.filter(i=>free(i,g));if(!f.length)continue;const s=pick(w,f),d=w.dist(w.mask(i=>i===s),3);
    for(const i of[s,...shuffle(w,f.filter(i=>i!==s&&d[i]<=3)).slice(0,size-1)])w.good[i]=g}}
/* which luxury kinds are near each civ */
function nearby(w,o){return owned(w,o,NEAR).map(m=>new Set([...m.keys()].map(i=>w.good[i]).filter(g=>w.pools.common.includes(g)||w.pools.rare.includes(g))))}

function resources(w,o,rules){
  const per=w.sym?w.images(0).length:1,rich=[.6,1,1.6][o.resources],keep=new Set(w.starts.flatMap(s=>w.images(s))),sea=workable(w),free=(i,g)=>w.good[i]<0&&(w.isLand(i)||sea[i])&&!keep.has(i)&&w.canon[i]===i&&rules.allowed(w.kind(i),g);
  const put=(g,f)=>{const c=[];for(let i=0;i<w.n;i++)if(free(i,g)&&(!f||f(i)))c.push(i);if(!c.length)return false;const i=pick(w,c);for(const z of w.images(i))w.good[z]=g;return true};
  rules.goods.forEach((r,g)=>{if(r.type!==2)return;
    const want=Math.max(2,Math.round(r.ratio/100*o.civs*.7*rich));let have=0;for(const v of w.good)have+=v===g;
    for(;have<want;have+=per){const d=w.dist(w.mask(i=>w.good[i]===g));if(!put(g,i=>d[i]>=9)&&!put(g))break}});
  const areas=o.civs>=8?2:1;
  if(w.pools)spreadLuxuries(w,o,rules,free);
  else rules.goods.forEach((r,g)=>{if(r.type!==1)return;const n=Math.max(1,Math.round((3+Math.floor(w.rand()*3)+(o.civs>>3))*rich/per/areas));
    for(let a=0;a<areas;a++){const c=[];for(let i=0;i<w.n;i++)if(free(i,g))c.push(i);if(!c.length)break;const s=pick(w,c),z=new Uint8Array(w.n);z[s]=1;const d=w.dist(z,5);for(let q=0;q<n;q++)put(g,i=>d[i]<=5)}});
  /* gold rush: gold on the hills in the middle, cattle and wheat on the grass between */
  if(w.middle==='gold')for(let i=0;i<w.n;i++)if(w.heart[i]<.36&&w.good[i]<0&&w.isLand(i)){const g=w.over[i]===HILL?21:w.rand()<.5?19:20;if(w.rand()<(g===21?.7:.5)&&rules.allowed(w.kind(i),g))w.good[i]=g}
  const share={16:.075,18:.10,23:.14,24:.10,17:.12};
  rules.goods.forEach((r,g)=>{if(r.type!==0)return;let c=[];for(let i=0;i<w.n;i++)if(free(i,g))c.push(i);let n=Math.round(c.length*(share[g]||.065)*[.7,1,1.35][o.resources]);
    for(const i of shuffle(w,c)){if(n<=0)break;if(w.nb.some(b=>b[i]>=0&&w.good[b[i]]===g))continue;for(const z of w.images(i))w.good[z]=g;n--}});
  /* food near every start */
  const food=[17,18,19,20,23];for(const s of w.starts){if(w.canon[s]!==s&&w.sym&&!w.starts.includes(w.canon[s]))continue;const m=works(w,s).filter(i=>w.isLand(i));if(m.some(i=>food.includes(w.good[i])))continue;
    const c=m.filter(i=>w.good[i]<0&&!keep.has(i)&&rules.allowed(w.kind(i),19));if(c.length){const i=pick(w,c);for(const z of w.images(i))w.good[z]=19}}}
function huts(w){
  const L=w.mask(i=>w.isLand(i)),land=L.reduce((a,b)=>a+b,0),st=w.dist(w.mask(i=>w.starts.includes(i)||w.sym&&w.starts.some(s=>w.images(s).includes(i)))),c=[];
  for(let i=0;i<w.n;i++)if(w.canon[i]===i&&L[i]&&w.over[i]!==VOLC&&w.over[i]!==MTN&&w.good[i]<0&&st[i]>3)c.push(i);
  let n=Math.round(land/50/(w.sym?w.images(0).length:1));const got=[];
  for(const i of shuffle(w,c)){if(n<=0)break;if(got.some(j=>gap(w,i,j)<8))continue;n--;for(const z of w.images(i)){w.hut[z]=1;got.push(z)}}}

function attempt(o,seed,rules){
  const S=SCRIPTS[o.script];if(S.rolls)o={...o,temp:0,wet:0,hills:1,mountains:1,rivers:1};let W=o.width,sym=null,wrap=o.wrap;
  if(S.sym){wrap=true;const n=o.civs,rot=n>=4,k=rot?Math.ceil(n/2):Math.max(n,2);W=Math.max(1,Math.round(W/(2*k)))*2*k;sym={k,rot}}
  const w=new World(W,o.height,seed,wrap,sym),h=(w.pole=poles(w),S.make(w,{...o,land:o.land/100})),n=w.n,K=S.climate?S.climate(w):{},add=(k,i)=>K[k]?K[k][i]:0;
  for(let i=0;i<n;i++)if(w.pole[i]||!wrap&&(w.x[i]<2||w.x[i]>=W-2))h[i]=-1;
  const L=w.mask(i=>h[i]>0);
  for(const[v,to]of[[1,0],[0,1]]){const[l,c]=w.label(w.mask(i=>L[i]===v));for(let i=0;i<n;i++)if(l[i]>=0&&c[l[i]]<3)L[i]=to}
  const lat=K.lat||w.field(i=>w.lat(i)),dc=w.dist(w.mask(i=>!L[i])),tn=w.noise(4,4),temp=w.field(i=>1-lat[i]**1.25*1.05+.16*tn[i]+.17*o.temp+add('temp',i));
  const r1=w.noise(3.4,5,.55,true),r2=w.noise(7,3),r3=w.noise(12,3),ridge=w.field(i=>r1[i]+.35*r2[i]+.02*Math.min(dc[i],5)+add('high',i));
  const qm=quant(ridge,i=>L[i],.075*(o.mountains??o.hills)*(K.peaks||1)),mt=w.mask(i=>L[i]&&ridge[i]>qm),rough=w.field(i=>ridge[i]+.55*r3[i]),qh=quant(rough,i=>L[i]&&!mt[i],.17*o.hills*(K.hills||1)),hl=w.mask(i=>L[i]&&!mt[i]&&rough[i]>qh);
  const w1=w.noise(3.6,5),pa=w.noise(9,3),moist=w.field(i=>.62*w1[i]+.30*Math.exp(-((lat[i]/.17)**2))-.36*Math.exp(-(((lat[i]-.36)/.13)**2))-.03*Math.min(dc[i],9)+.12+.16*o.wet+add('moist',i));
  const j=w.noise(10,2),dl=w.dist(L);
  for(let i=0;i<n;i++){
    if(L[i]){let b=temp[i]<.2?T:moist[i]<-.26&&temp[i]>.42?D:moist[i]<-.02?P:G;if(b===G&&pa[i]>.3)b=P;else if(b===P&&pa[i]<-.38)b=G;w.base[i]=b}
    else w.base[i]=dl[i]<=1||dl[i]===2&&j[i]>.12?COAST:dl[i]<=2||dl[i]===3&&j[i]>-.1?SEA:OCEAN}
  {const[l,c]=w.label(w.mask(i=>!L[i]),1);for(let i=0;i<n;i++)if(l[i]>=0&&c[l[i]]<=20)w.base[i]=COAST}
  for(let i=0;i<n;i++)if(mt[i]||hl[i]){w.over[i]=mt[i]?MTN:HILL;w.base[i]=G}
  fix(w);
  const u1=w.random(),u2=w.random(),u3=w.random(),f1=w.noise(8,4),f2=w.noise(16,2);
  for(let i=0;i<n;i++){
    if(mt[i]&&u1[i]<.07)w.over[i]=VOLC;if(w.over[i]===MTN&&temp[i]<.45&&u2[i]<.7)w.snow[i]=1;if(!L[i]||w.over[i]>=0)continue;
    const b=w.base[i],f=.8*f1[i]+.5*f2[i]+add('trees',i),jt=o.wet*.08;
    if(b===G&&temp[i]>.8&&moist[i]>.1&&f>-.10-jt)w.over[i]=JUN;else if(b===G&&moist[i]>.12&&f<-.24)w.over[i]=MARSH;
    /* tundra has pines only: without the mark the game draws leafy trees there */
    else if(b===G&&f>.14||b===P&&f>.24||b===T&&f>0){w.over[i]=FOR;if(b===T||u2[i]<.35)w.pine[i]=1}
    else if(b===G&&u3[i]<.27)w.bonus[i]=1}
  if(K.paint){K.paint();fix(w);tidy(w)}
  rivers(w,ridge,K.rivers?{...o,rivers:o.rivers*K.rivers}:o);
  for(let i=0;i<n;i++)if(w.river[i]&&w.base[i]===D&&w.over[i]<0)w.over[i]=FP;
  starts(w,o);w.pools=w.sym?null:pools(w,rules);
  if(o.balance||o.legendary)balance(w,o,rules);
  resources(w,o,rules);if(o.huts)huts(w);
  const bad=audit(w,o,rules);if(bad)throw Error(bad);
  /* last of all, so that a seed gives the same map with and without them */
  if(o.volcanoes===false)for(let i=0;i<n;i++)if(w.over[i]===VOLC)w.over[i]=MTN;
  if(W!==o.width)w.notes.push(`Mirror needs a width it can divide evenly, so this map is ${W} wide.`);
  if(w.spare)w.notes.push(`${o.civs} civs is an odd number, so one of the ${o.civs+w.spare} equal pieces has no owner.`);
  w.opt=o;return w}
/* everything the game or the promise to the player depends on, checked on the finished map */
function audit(w,o,rules){
  if(new Set(w.starts).size!==o.civs)return'wrong number of starts';
  for(const s of w.starts)if(!w.isLand(s)||w.good[s]>=0||w.over[s]>=0)return'bad start';
  const sea=workable(w);for(let i=0;i<w.n;i++){
    if(w.good[i]>=0&&!w.isLand(i)&&!sea[i])return'sea resource on the wrong ground';
    if(w.good[i]>=0&&!rules.allowed(w.kind(i),w.good[i]))return'resource on the wrong ground';
    for(const b of[2,8,32,128])if(w.river[i]&b){const q=w.nb[ACROSS[b][0]][i];if(q<0||!(w.river[q]&ACROSS[b][1]))return'broken river'}}
  if((o.balance||o.legendary)&&!promise(w,rules,o).every(p=>p.ok))return'strategic balance not met';
  if(w.pools&&nearby(w,o).some(k=>!w.pools.common.some(g=>k.has(g))))return'a start without a luxury';
  return null}
function generate(o,rules){
  let last;for(let t=0;t<12;t++)try{const w=attempt(o,(o.seed+t*7919)|0,rules);w.tries=t+1;return w}catch(e){last=e;if(!/room|settle|start|balance|ground|river/.test(e.message))throw e}
  throw Error(/room|start|balance/.test(last.message)?`There is not enough good land for ${o.civs} civs on this map. Use a bigger map, ${SCRIPTS[o.script].rolls?'another seed':'more land'} or fewer civs.`:last.message)}
if(typeof module!=='undefined')module.exports={generate,SCRIPTS,MIDDLES,gap,promise,nearby,works,World,STRATEGIC,D,P,G,T,COAST,SEA,OCEAN,HILL,MTN,VOLC,MARSH};
