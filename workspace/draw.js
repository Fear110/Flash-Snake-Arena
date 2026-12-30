(() => {
  'use strict';
  const colors = ['#ff6055','#4285ff','#a46aff','#14b888','#f4a21c','#f164af','#0caccf','#849529'];
  const dark = ['#b42c42','#234fba','#603baf','#087965','#b16a16','#af396f','#117594','#51651c'];
  const ink = '#26364b', white = '#fffdf4', tau = Math.PI * 2;
  let c, size, unit, clock, terrain, cacheKey, theme, palette, topY, span;
  const skins={
    meadow:{sky:['#bdefff','#8dcfe8','#569fc7'],tiles:['#b6e483','#82cf69'],light:'#e6fbab',shade:'#267941',cliff:['#428245','#649c4b','#bc865f','#9c6552','#694f4a','#4f4453'],speck:'#e6ffc1'},
    snow:{sky:['#dce9ff','#8daedb','#476597'],tiles:['#f7ffff','#bfdfef'],light:'#ffffff',shade:'#3573a5',cliff:['#d6f5ff','#7fd9f2','#58b4e1','#4789c2','#4467a7','#384d83'],speck:'#ffffff'},
  };
  const hash = (x,y,k=0) => {const r=Math.sin(x*543.79+y*91.31+k*118.7)*43758.545;return r-Math.floor(r)};
  const mix = (a,b,t) => a+(b-a)*t;
  function point(x,y) {return [600+(x/size-.5)*(1040+122*y/size),topY+y*span/size]}
  function path(p,close=true){c.beginPath();c.moveTo(p[0],p[1]);for(let i=2;i<p.length;i+=2)c.lineTo(p[i],p[i+1]);if(close)c.closePath()}
  function poly(color,...p){path(p);c.fillStyle=color;c.fill()}
  function stroke(color,w,...p){path(p,false);c.lineWidth=w;c.strokeStyle=color;c.stroke()}
  function box(color,x,y,w,h,r=0){c.fillStyle=color;if(!r){c.fillRect(x,y,w,h);return}c.beginPath();c.roundRect(x,y,w,h,r);c.fill()}
  function oval(color,x,y,w,h){c.fillStyle=color;c.beginPath();c.ellipse(x,y,w,h,0,0,tau);c.fill()}
  function square(a,b,d){return [...point(a,b),...point(a+d,b),...point(a+d,b+d),...point(a,b+d)]}
  function place(x,y,s=1){const p=point(x+.5,y+.5);c.save();c.translate(...p);const k=s*unit*(.94+.11*y/size);c.scale(k,k)}
  function mountain(x,y,h,snow){
    poly(snow?'#91b4d7':'#54203a',x-h*1.4,y,x-h*.25,y-h,x+h*.16,y-h*.93,x+h*1.45,y);
    poly(snow?'#628cb7':'#381e32',x-h*.25,y-h,x+h*.16,y-h*.93,x+h*1.45,y,x+.35*h,y);
    if(snow)poly('#f2fcff',x-h*.25,y-h,x+h*.16,y-h*.93,x+h*.53,y-h*.66,x+h*.2,y-h*.75,x,y-h*.6,x-.23*h,y-.78*h,x-.6*h,y-.7*h);
  }
  function sky(){
    const cold=theme==='snow';
    if(cold){
      for(let j=0;j<2;j++){
        c.save();c.globalAlpha=.42+j*.28;
        for(let i=-1;i<8;i++){const x=i*184+j*65,h=130+hash(j,i)*240;mountain(x,300+j*126,h,cold)}
        c.restore();
      }
    }
      for(let j=0;j<15;j++){
        const x=((hash(j,2)*1490+clock*(2+j%3))%1490)-145,y=hash(j,3)*1100;
        c.save();c.globalAlpha=.3+hash(j,9)*.28;
        for(let k=-2;k<=2;k++)oval('#f9ffff',x+k*32,y+Math.abs(k)*9,48,22+hash(j,k)*14);
        c.restore();
      }
  }
  function airborne(front){
    const cold=theme==='snow';
    for(let j=front?0:22;j<(front?22:90);j++){
      const a=hash(j,7),p=clock*(22+a*39),x=(1300+hash(j,35)*1300+Math.sin(clock*.81+j)*32+p*.33)%1300-50;
      const y=((hash(j,49)*1160+p)%1160+1160)%1160-30;
      c.save();c.translate(x,y);c.globalAlpha=(front?.54:.96)*(.67+.29*Math.cos(j+clock*2));
      if(cold){oval(white,0,0,2+3*a,2+3*a);if(a>.86){stroke(white,1,-9,0,9,0);stroke(white,1,0,-9,0,9)}}
      else{c.rotate(j+clock*1.9);oval(j%2?'#fffbe4':'#ffcada',0,0,3,4+3*a)}
      c.restore();
    }
  }
  function decoration(v){
    if(theme==='snow'){
      if(v<.22){oval('#ffffff99',-5,3,4.2,1.9);oval('#ffffff99',3,1,2.8,1.5)}
      if(v>.87){stroke('#8cc9df88',1.25,-11,6,-5,2,0,3,5,-5,10,-6);stroke('#f9ffff',1,0,4,6,6)}
      if(v>.975){stroke(white,2,-8,-3,4,-3);stroke(white,2,-2,-9,-2,3)}
    }else{
      if(v>.68){box('#70ba5199',-8,4,4,4);box('#72bf54ad',-4,1,3,6);box('#e6fa9480',1,5,5,2)}
      if(v<.12){box('#edffae82',3,-5,5,3);box('#edffae82',-6,-2,4,3)}
      if(v>.963){box('#5caf50',4,-6,3,8);box(v>.98?white:'#ffbdb9',1,-9,9,4,1);box(white,4,-12,3,9,1);box('#ffc446',4,-9,3,3)}
    }
  }
  function ground(rows){
    const land=(x,y)=>rows[y]?.[x]==='1';
    if(theme==='snow'&&size===17&&!land(8,8))return iceRing(land);
    const g=c.createLinearGradient(0,topY,0,topY+span);g.addColorStop(0,palette.tiles[0]);g.addColorStop(1,palette.tiles[1]);
    const cliff=palette.cliff;
    for(let y=0;y<size;y++)for(let x=0;x<size;x++){
      if(!land(x,y))continue;
      if(!land(x,y+1)){
        const [a,b]=point(x,y+1),[z]=point(x+1,y+1),w=z-a+1;
        let h=48+hash(x,y,4)*33;
        for(let j=y+2;j<size;j++)if(land(x,j)){h=Math.min(h,(j-y-1)*span/size*.54);break}
        for(let j=5;j>=0;j--)box(cliff[j],a,b-1,w,h*[.13,.28,.41,.67,.84,1][j]+1,2);
        poly('#100f2c21',a,b,a+w*.23,b+h*.51,a+w*.6,b+h,a,b+h);
        if(theme==='snow')poly('#edffffdf',a+5,b,a+w*.27,b+h*.57,a+w*.39,b);
        if(theme==='meadow'&&hash(x,y,6)>.57){box('#438c4a',a+w*.6,b+2,5,h*.64,2);oval('#9cd750',a+w*.6,b+h*.55,7,4)}
      }
      const tile=square(x,y,1);path(tile);c.fillStyle=g;c.fill();c.strokeStyle=palette.shade+'50';c.lineWidth=1.35;c.stroke();
      poly((x+y)%2?palette.speck+'13':palette.shade+'2c',...tile);
      for(const [q,dx,dy] of [[0,0,-1],[1,1,0],[2,0,1],[3,-1,0]]){
        if(!land(x+dx,y+dy))stroke(palette.light,3,...tile.slice(q*2,q*2+2),...tile.slice((q+1)%4*2,(q+1)%4*2+2));
      }
      place(x,y);decoration(hash(x,y));
      c.restore();
    }
  }
  function iceRing(land){
    // Trace both real shore loops. Round each exposed corner without moving the grid.
    const edges=new Map(),loops=[];
    for(let y=0;y<size;y++)for(let x=0;x<size;x++)if(land(x,y)){
      const v=[[x,y],[x+1,y],[x+1,y+1],[x,y+1]];
      [[0,-1],[1,0],[0,1],[-1,0]].forEach(([a,b],i)=>{if(!land(x+a,y+b))edges.set(v[i].join(),v[(i+1)%4])});
    }
    while(edges.size){let v=edges.values().next().value,pts=[];while(v&&edges.has(v.join())){pts.push(point(...v));const k=v.join();v=edges.get(k);edges.delete(k)}loops.push(pts)}
    loops.sort((a,b)=>b.length-a.length);
    function rim(index,down=0){const p=new Path2D(),pts=loops[index];for(let i=0;i<pts.length;i++){
      const [x,y]=pts[i],[a,b]=pts[(i+1)%pts.length];if(!i)p.moveTo((x+a)/2,(y+b)/2+down);else p.quadraticCurveTo(x,y+down,(x+a)/2,(y+b)/2+down);
    }const [x,y]=pts[0],[a,b]=pts[1];p.quadraticCurveTo(x,y+down,(x+a)/2,(y+b)/2+down);p.closePath();return p}
    const outer=rim(0),hole=rim(1),ring=new Path2D(outer);ring.addPath(hole);
    for(const [dy,col] of [[68,'#34558b'],[54,'#5284b6'],[29,'#7fcae6'],[13,'#baefff']]){c.fillStyle=col;c.fill(rim(0,dy))}
    c.save();c.clip(hole);c.fillStyle='#a9e1f6';c.fill(hole);
    for(const [dy,col] of [[12,'#66b3da'],[30,'#346598'],[58,'#203f70'],[82,'#142950']]){c.fillStyle=col;c.fill(rim(1,dy))}
    for(let k=0;k<13;k++){const x=440+26*k;poly('#c4f3ff85',x,412,x+12,412,x+4,437+hash(k,2)*27)}c.restore();
    c.save();c.clip(ring,'evenodd');c.fillStyle='#d7ebf6';c.fillRect(0,0,1200,1100);
    for(let y=0;y<size;y++)for(let x=0;x<size;x++){
      const tile=square(x,y,1);if(land(x,y)){
        poly((x+y)%2?'#f3fcff':'#c1e1f3',...tile);c.strokeStyle='#6697bc5c';c.lineWidth=1.4;c.stroke();
        place(x,y);decoration(hash(x,y));c.restore();
      }else poly('#96cce8',...tile);
    }
    c.restore();c.lineWidth=5;c.strokeStyle='#ffffff';c.stroke(outer);c.stroke(hole);
  }
  function block(x,y,w,h,d,face,top,side){
    box(face,x,y,w,h,2);poly(top,x,y,x+3,y-d,x+w+3,y-d,x+w,y);poly(side,x+w,y,x+w+3,y-d,x+w+3,y+h-d,x+w,y+h);
  }
  function wall(x,y){
    place(x,y);oval('#22482f44',2,6,19,8);
    if(theme==='snow'){
      for(const [a,h] of [[-6,34],[7,23]]){poly('#4678b8',a-9,4,a-6,5-h,a,-h,a+8,2-h/2,a+7,6);poly('#d3fbff',a-8,1,a-6,5-h,a,-h,a,3);poly('#72c5f7',a,-h,a+6,2-h/2,a+4,3,a,3)}
    }else if(hash(x,y,3)>.51){
      block(-5,-16,10,24,4,'#965432','#d79359','#633f33');
      block(-16,-25,30,19,8,'#299554','#81d64e','#1b794b');
      block(-12,-34,21,15,7,'#50b849','#a5e556','#369047');
      box('#a2e75c',-10,-31,5,5);box('#76d94a',-6,-27,4,4);box('#57c94c',7,-16,4,4);
    }else{
      block(-15,-10,23,17,10,'#879ba3','#cedcd7','#607482');block(1,-4,13,14,7,'#a6b7ba','#e5e9da','#6a8290');box('#afc2c3',-12,-8,6,4);box('#dbe6df',3,-2,4,3);
    } c.restore();
  }
  function apple(x,y){
    place(x,y);oval('#345c3655',1,7,11,5);c.translate(0,-1.7*Math.sin(clock*3+x+y));
    box('#79392e',-1,-17,3,9);poly('#126e41',1,-12,4,-19,12,-20,10,-14);stroke('#eaff9c',1.6,3,-14,9,-18);
    box('#9b3034',-11,-11,22,18,6);box('#ff4437',-10,-12,20,16,5);box('#ff9170',-8,-10,9,5,2);box(white,-7,-9,4,4,1);c.restore();
  }
  function hat(id,a,b){
    switch(id){
      case 0:poly(b,-12,-27,-24,-34,-22,-27,-26,-21,-11,-23);box('#ffdf61',-16,-31,32,5,1);box('#fff4ac',-3,-31,6,5);break;
      case 1:box(ink,-12,-38,24,5,2);for(const x of [-18,11]){box(ink,x,-29,7,13,3);box('#74e8ff',x+1,-27,5,8,2)}break;
      case 2:for(const x of [-14,5]){poly(b,x,-33,x+1,-43,x+10,-33);poly('#ffaee4',x+2,-33,x+3,-39,x+8,-33)}break;
      case 3:stroke('#176f4b',3,0,-35,2,-42);poly('#5aaa33',1,-39,-8,-39,-12,-46,-3,-45);poly('#c5f94e',1,-39,5,-47,14,-47,10,-40);break;
      case 4:poly('#ffe888',-12,-34,-14,-44,-6,-39,0,-46,6,-39,14,-44,12,-34);break;
      case 5:oval(b,0,-40,6,6);box('#ffe5f5',-16,-32,32,4,2);break;
      case 6:box('#e9fcff',-17,-31,34,6,2);box('#127488',-9,-30,18,4,2);break;
      case 7:box(b,-13,-42,26,10,3);box('#ffe584',-16,-36,32,4,1);break;
    }
  }
  // Keep identity out of game data. Cache every turn, including neutral handoffs,
  // so jumps and backward seeking are independent of playback order.
  const lineage=new WeakMap();
  function indexLooks(frames){
    let prev=null,roster=[],idle=new Map();
    for(const frame of frames){
      const prior=roster,available=new Map(idle);
      if(prev)for(const p of prev.players){
        if(p.alive&&!frame.players[p.id].alive)
          for(let j=1;j<p.body.length;j++)available.set(p.body[j].join(','),prior[p.id][j]);
      }
      roster=frame.players.map(p=>p.body.map((cell,j)=>{
        if(j===0)return p.id;
        if(j<(prior[p.id]?.length??0))return prior[p.id][j];
        return idle.get(p.body[0].join(','))??p.id;
      }));
      idle=new Map(frame.neutral.map(pos=>[pos.join(','),available.get(pos.join(','))]));
      lineage.set(frame,{roster,idle});prev=frame;
    }
  }
  for(const match of window.MATCHES||[])indexLooks(match.frames);
  function toy(id,x,y,s,phase,dir,moving,origin=id,jump=0){
    const neutral=id===-1,a=colors[origin]??'#e7eaed',b=dark[origin]??'#8795a5';
    place(x,y,s);oval('#20453255',1,7,17,7);
    if(neutral)c.filter='grayscale(100%)';
    const step=Math.sin(phase)*(moving?3:0);c.translate(0,-jump-Math.abs(step)-1.3*Math.sin(clock*4+phase));
    for(const side of [-1,1]){
      box(ink,side*6-4,side*step,8,8,2);box(white,side*6-4,side*step+3,8,4,1);
      box(b,side*11-3,-11-side*step,6,11,2);box('#ffdfbd',side*11-3,-5-side*step,6,6,2);
    }
    box(b,-10,-16,20,19,3);box(a,-9,-14,18,14,2);box(white,-3,-9,6,6,1);
    box(dark[id]??b,-16,-33,32,23,5);box(colors[id]??a,-16,-35,32,22,5);box('#ffffff62',-13,-35,26,3,2);
    const dx=dir==='L'?-2:dir==='R'?2:0,dy=dir==='U'?-2:0;
    box('#ffe0be',-12+dx,-26+dy,24,13,4);
    for(const side of [-1,1]){box(ink,side*6+dx-2,-23+dy,4,7,1);box(white,side*6+dx-1,-22+dy,1.7,2);box('#ed8a7677',side*9+dx-2,-17+dy,4,2,1)}
    hat(origin,a,b);
    c.restore();
  }
  window.drawArena=function(ctx,frame,nextFrame,t=0,timeSeconds=0,focusId=-1){
    c=ctx;size=frame.size;unit=29/size;clock=timeSeconds;t=Math.max(0,Math.min(1,t));
    const inside=([x,y])=>frame.land[y]?.[x]==='1';
    c.save();c.lineJoin='round';c.lineCap='round';c.clearRect(0,0,1200,1100);
    topY=Math.max(57,unit*56);span=1007-topY;
    theme=frame.theme==='snow'?'snow':'meadow';palette=skins[theme];
    const host=ctx.canvas?.parentElement;
    if(host?.style&&host.dataset?.arenaSkin!==theme){host.style.background=`linear-gradient(180deg,${palette.sky.join(',')})`;if(host.dataset)host.dataset.arenaSkin=theme}
    const key=theme+':'+size+':'+frame.land.join('');
    if(cacheKey!==key){terrain=document.createElement('canvas');terrain.width=1200;terrain.height=1100;c=terrain.getContext('2d');ground(frame.land);c=ctx;cacheKey=key}
    {const fill=c.createLinearGradient(0,0,0,1100);palette.sky.forEach((v,i)=>fill.addColorStop(i*.5,v));box(fill,0,0,1200,1100)}
    sky();airborne(false);c.drawImage(terrain,0,0);airborne(true);
    const items=[],looks=lineage.get(frame);
    for(const [x,y] of frame.walls.filter(inside))items.push([y,()=>wall(x,y)]);
    for(const [x,y] of frame.food.filter(inside))items.push([y,()=>apple(x,y)]);
    for(const [x,y] of frame.neutral.filter(inside))items.push([y,()=>toy(-1,x,y,.65,x+y,'D',false,looks?.idle.get(`${x},${y}`))]);
    const winningLength=frame.done?Math.max(...frame.players.filter(p=>p.alive).map(p=>p.body.length)):0;
    for(const player of frame.players){
      if(!player.alive||!player.body.length)continue;
      const {id,body}=player,next=nextFrame?.players[id],selected=focusId===id,alpha=focusId<0||selected?1:.38;
      const pos=body.map(([x,y],i)=>{const q=next?.body[i];return q?[mix(x,q[0],t),mix(y,q[1],t)]:[x,y]});
      if(selected){place(...pos[0]);oval('#ffffffb0',0,4,26,14);oval(colors[id],0,4,22,11);c.restore()}
      pos.forEach(([x,y],i)=>items.push([y+(i?0:.1),()=>{
        if(!inside(body[i]))return;
        const jump=body.length===winningLength?18*Math.abs(Math.sin(clock*5.4-i*.22)):0;
        c.save();c.globalAlpha=alpha;toy(id,x,y,i?.60:1,(frame.turn+t)*Math.PI+i*1.8,next?.dir||player.dir,!!next?.alive,looks?.roster[id][i],jump);c.restore();
      }]));
    }
    items.sort((a,b)=>a[0]-b[0]);for(const [,draw] of items)draw();c.restore();
  };
})();
