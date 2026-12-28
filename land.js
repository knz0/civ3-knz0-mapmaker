'use strict';
/* The land of an ordinary game: our own version of the rules Civilization III: Conquests follows for its Pangaea,
 * Continents and Archipelago maps. The same seed, size, kind and water give the same land as the game does. */
class GameRandom{
  constructor(seed){this.s=seed>>>0}
  get(n){this.s=(Math.imul(this.s,0x41c64e6d)+0x3039)>>>0;return Math.trunc((this.s>>>16&0x7fff)/32768*n)}}

/* A height map of 129 by 65 points from 0 to 255, stretched over the world. Each round halves the distance between the
 * points it has and adds less at random; grain is how many rounds are skipped at the start, so more grain breaks the land up more. */
const GRID=65;
class HeightMap{
  constructor(W,H,seed,{grain,wrap,polar,center},rift){
    Object.assign(this,{wrap,polar,center,fx:128/W,fy:64/H});const a=this.a=new Uint8Array(129*GRID),r=new GameRandom(seed);r.get(1);
    const first=6-grain,more=wrap?0:1;let mask=0;
    for(let p=first;p>=0;p--){
      mask=(2<<p)-1;this.edges();
      for(let i=0;i<(128>>p)+more;i++)for(let j=0;j<(64>>p)+1;j++){
        const x=i<<p,y=j<<p;if(p===first){a[x*GRID+y]=r.get(256);continue}
        const w=(i-1)<<p,e=(i+1)<<p,n=(j-1)<<p,s=(j+1)<<p,spread=8-first+p,odd=(x&mask?2:0)+(y&mask?1:0);let v;
        if(odd===3)v=(a[w*GRID+n]+a[e*GRID+n]+a[w*GRID+s]+a[e*GRID+s])>>2;else if(odd===2)v=(a[w*GRID+y]+a[e*GRID+y])>>1;else if(odd===1)v=(a[x*GRID+n]+a[x*GRID+s])>>1;else continue;
        a[x*GRID+y]=Math.max(0,Math.min(255,v+r.get(1<<spread)-(1<<spread-1)))}}
    this.edges();if(rift)this.cut(rift)}
  edges(){const a=this.a;if(this.polar)for(let x=0;x<129;x++)a[x*GRID]=a[x*GRID+64]=0;if(this.wrap)for(let y=0;y<GRID;y++)a[128*GRID+y]=a[y]}
  /* an ocean from north to south, and on Continents a second one on the other side of the world */
  cut(rift){
    const a=this.a,round=x=>x<0?x+128:x>=128?x-128:x;
    for(let y=0;y<GRID;y++)for(let k=0;k<16;k++){
      let at=Math.trunc((rift.a[96*GRID+y]-128)/8);for(const x of[round(at+k),round(at-k)])a[x*GRID+y]=a[x*GRID+y]*k>>4;
      if(this.center){at=Math.trunc((rift.a[32*GRID+y]-128)/4)+64;for(const x of[round(at+k),round(at-k)])a[x*GRID+y]=(a[x*GRID+y]*k+16-k)>>4}}
    for(let y=0;y<GRID;y++)a[128*GRID+y]=a[y]}
  at(x,y){
    const X=x*this.fx,Y=y*this.fy,i=Math.trunc(X),j=Math.trunc(Y),u=X-i,v=Y-j,a=this.a,k=i*GRID+j;
    return Math.max(0,Math.min(255,Math.trunc(a[k]*(1-u)*(1-v)+a[k+GRID]*u*(1-v)+a[k+1]*(1-u)*v+a[k+GRID+1]*u*v)))}
  /* the height that this many percent of the points lie below */
  percent(p){
    let c=Math.trunc(p*255/100),lo=0,hi=255;if(!c)return 0;
    for(;;){let n=0;for(let x=0;x<128;x++)for(let y=0;y<64;y++)if(this.a[x*GRID+y]<c)n++;if((n*100>>13)>p)hi=c;else lo=c;c=(lo+hi)>>1;if(c===lo)return c}}}

const ARCHIPELAGO=0,CONTINENTS=1,PANGAEA=2;
/* the game's three water settings: how many percent of the height map stays under water, and the land that leaves on the map */
const WATERS=[{name:'80%',sea:82,land:16},{name:'70%',sea:72,land:26},{name:'60%',sea:62,land:36}];
const LAKE_FROM=75,LAKE_MOST=20;
/* Land as a mask over the tiles of w. water is one of WATERS; without one, land (0 to 1) says how much there should be. */
function gameLand(w,seed,kind,water,land){
  const{W,H,wrap,n}=w,given=WATERS[water],sea=given?given.sea:Math.max(4,Math.min(95,98-100*land)),rnd=new GameRandom(seed+0xcc98);rnd.get(1);rnd.get(1);
  const make=(grain,flags,s,rift)=>new HeightMap(W,H,s|0,{grain,...flags},rift),flags={wrap,polar:true,center:kind===CONTINENTS},next=(i,f)=>{for(const b of w.nb)if(b[i]>=0&&f(b[i]))return true;return false};
  let m,l,c,draws=0;
  for(let t=1;;t++){
    let h,shore,top;
    for(;;){
      const skip=113*draws++,s=(seed+skip)|0;
      if(kind===ARCHIPELAGO)h=make(3,flags,~s);
      else{const rift=make(2,{},s+12345);h=make(2,flags,~s,rift);if(kind===CONTINENTS){const fine=make(3,flags,s,rift);h.a.forEach((v,i)=>h.a[i]=(v+fine.a[i])>>1)}}
      shore=h.percent(sea);top=h.percent(96);
      /* the game takes a map whose shore is well off the middle of the scale at once, and gives up on that after 15 maps */
      if(!given||(skip<1130?shore<70||shore>130:skip<1695?shore<80||shore>120:true))break}
    /* one in fifty of the highest tiles is left out, and so is land that touches no other */
    m=new Uint8Array(n);const v=w.field(i=>h.at(w.x[i],w.y[i]));
    for(let i=0;i<n;i++)m[i]=v[i]>top&&!rnd.get(50)?0:v[i]>shore&&next(i,j=>v[j]>shore)?1:0;
    [l,c]=w.label(m);const[a,b=0,d=0]=c;
    if(t>=10||(kind===ARCHIPELAGO?d&&a<2*d:kind===CONTINENTS?b&&a<Math.trunc(3*b/2)&&a>4*d:a>8*b))break}
  /* a strip of sea between the two largest continents */
  if(kind===CONTINENTS){const R=2*Math.min(4,Math.trunc(((W+H)>>1)/50))+4,off=[];for(let a=-R;a<=R;a++)for(let b=-R;b<=R;b++)if(!((a+b)&1)&&Math.abs(a)+Math.abs(b)<=R)off.push([a,b]);
    for(let i=0;i<n;i++)if(l[i]===1&&off.some(([a,b])=>{const j=w.at(w.x[i]+a,w.y[i]+b);return j>=0&&l[j]===0}))m[i]=0}
  lakes(w,m,seed);return m}
/* land of LAKE_FROM tiles or more with no fresh water gets a lake of one tile, away from its coast */
function lakes(w,m,seed){
  const n=w.n,[l,c]=w.label(m),[wl,wc]=w.label(w.mask(i=>!m[i]),1),wet=new Set();
  for(let i=0;i<n;i++)if(!m[i]&&wc[wl[i]]<=LAKE_MOST)for(const b of w.nb)if(b[i]>=0&&m[b[i]])wet.add(l[b[i]]);
  const rnd=new GameRandom(seed+0x7c0),order=Array.from({length:n},(_,i)=>i);for(let k=0;k<3;k++)rnd.get(1);
  for(let i=0;i<n;i++){const j=i+rnd.get(n-i);[order[i],order[j]]=[order[j],order[i]]}
  c.forEach((size,k)=>{if(size<LAKE_FROM||wet.has(k))return;const i=order.find(i=>l[i]===k&&w.nb.every(b=>b[i]>=0&&m[b[i]]));if(i!==undefined)m[i]=0})}
if(typeof module!=='undefined')module.exports={gameLand,WATERS,ARCHIPELAGO,CONTINENTS,PANGAEA};
