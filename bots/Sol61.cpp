#include "snake.hpp"
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <chrono>
#include <numeric>
#include <cstdint>
using namespace snake;
namespace agent {
static constexpr int INF=1000000;
struct Board {
 int n,N,P,me,turn; const State& s;
 std::vector<std::array<int,4>> nb;
 std::vector<unsigned char> good,food;
 std::vector<int> own,ind,release;
 std::vector<std::vector<int>> body,dist;
 std::vector<std::vector<int>> legal;
 std::vector<int> danger,nearEnemy;
 Board(const State& x):n(x.size),N(n*n),P((int)x.players.size()),me(x.me),turn(x.turn),s(x),nb(N),good(N),food(N),own(N,-1),ind(N,-1),release(N),body(P),dist(P),legal(P),danger(N),nearEnemy(N,INF) {
  for(int y=0;y<n;y++)for(int xx=0;xx<n;xx++){int a=y*n+xx;good[a]=s.is_land({xx,y});for(int d=0;d<4;d++){auto z=move({xx,y},Dir(d));nb[a][d]=z.x>=0&&z.y>=0&&z.x<n&&z.y<n?z.y*n+z.x:-1;}}
  for(auto z:s.walls)if(valid(z))good[id(z)]=0;
  for(auto z:s.food)if(valid(z))food[id(z)]=1;
  for(auto z:s.neutral)if(valid(z))food[id(z)]=1;
  for(int p=0;p<P;p++)if(s.players[p].alive){for(auto z:s.players[p].body)body[p].push_back(id(z));int L=body[p].size();for(int i=0;i<L;i++){int a=body[p][i];own[a]=p;ind[a]=i;release[a]=L-i;}}
  for(int p=0;p<P;p++)if(!body[p].empty())for(int d=0;d<4;d++){
   int a=nb[body[p][0]][d]; if(a<0||!good[a]||(body[p].size()>1&&a==body[p][1]))continue;
   if(own[a]>=0){int q=own[a];if(ind[a]!=(int)body[q].size()-1)continue;
    bool mayGrow=false;for(int e=0;e<4;e++){int b=nb[body[q][0]][e];if(b>=0&&good[b]&&food[b]&&own[b]<0)mayGrow=true;}
    if(q==p&&food[a])continue;if(q!=p&&mayGrow)continue;
   }
   if(s.players[p].hp<=1&&!food[a])continue;
   legal[p].push_back(d);
  }
  int myL=body[me].size();
  for(int p=0;p<P;p++)if(p!=me&&!body[p].empty())for(int d:legal[p]){int a=nb[body[p][0]][d];if((int)body[p].size()>=myL)danger[a]++;}
  for(int p=0;p<P;p++)if(!body[p].empty()){
   dist[p]=bfs(body[p][0],release,0);
   if(p!=me)for(int a=0;a<N;a++)nearEnemy[a]=std::min(nearEnemy[a],dist[p][a]);
  }
 }
 bool valid(Pos z)const{return z.x>=0&&z.x<n&&z.y>=0&&z.y<n;}
 int id(Pos z)const{return z.y*n+z.x;}
 std::vector<int> bfs(int h,const std::vector<int>& rel,int extra=0)const{
  std::vector<int> ds(N,INF),q(N);int l=0,r=0;ds[h]=0;q[r++]=h;
  while(l<r){int a=q[l++];int t=ds[a]+1;for(int d=0;d<4;d++){int b=nb[a][d];if(b<0||!good[b]||ds[b]!=INF||rel[b]>t+extra)continue;ds[b]=t;q[r++]=b;}}
  return ds;
 }
 struct Eval {double score=-1e12;int area=0,foodDist=INF,tailDist=INF;};
 Eval evaluate(int d) const {
  Eval ans;int h=nb[body[me][0]][d],L=body[me].size();
  if(h<0||!good[h])return ans;
  std::vector<int> newbody=body[me];newbody.insert(newbody.begin(),h);bool eat=food[h];if(!eat)newbody.pop_back();
  std::vector<int> rel=release;
  for(int a:body[me])rel[a]=0;
  for(int a=0;a<N;a++)if(own[a]>=0&&own[a]!=me)rel[a]=std::max(0,rel[a]-1);
  for(int i=0;i<(int)newbody.size();i++)rel[newbody[i]]=newbody.size()-i;
  auto ds=bfs(h,rel);
  std::vector<int> fixed=rel;for(int a=0;a<N;a++)if(fixed[a]>1)fixed[a]=INF;
  auto fsd=bfs(h,fixed);
  int qhp=eat?100:s.players[me].hp-1;
  double score=0,foodscore=-40;
  int cnt=0,safe=0;double terr=0;
  for(int a=0;a<N;a++)if(ds[a]<INF){
   cnt++;int enemy=nearEnemy[a];if(ds[a]+1<enemy)safe++;
   if(ds[a]<enemy-1)terr+=1;else if(ds[a]<=enemy+1)terr+=0.25;
   if(food[a]&&a!=h){
    int dd=fsd[a]+1; if(dd>=INF)continue;ans.foodDist=std::min(ans.foodDist,dd);
    double race=0;for(int p=0;p<P;p++)if(p!=me&&!body[p].empty()){
     int ed=dist[p][a];if(ed<dd)race=std::max(race,12.0+std::min(12,(dd-ed)*2));
     else if(ed==dd&&body[p].size()>=newbody.size())race=std::max(race,15.0);
     else if(ed<=dd+2)race=std::max(race,3.0);
    }
    double fs=52.0-3.0*dd-race;
    if(dd>=qhp)fs-=500+10*(dd-qhp);
    foodscore=std::max(foodscore,fs);
   }
  }
  ans.area=cnt;ans.tailDist=ds[newbody.back()];
  // Conservative flood with current bodies, to recognize enclosed pockets.
  std::vector<unsigned char> seen(N);std::vector<int> q(N);int l=0,r=0;q[r++]=h;seen[h]=1;
  while(l<r){int a=q[l++];for(int e=0;e<4;e++){int b=nb[a][e];if(b<0||!good[b]||seen[b]||(rel[b]>1&&b!=newbody.back()))continue;seen[b]=1;q[r++]=b;}}
  int space=r;int mobility=0;for(int e=0;e<4;e++){int b=nb[h][e];if(b>=0&&good[b]&&rel[b]<=1)mobility++;}
  score+=foodscore;
  if(eat)score+=48.0;
  score+=0.025*terr+0.035*std::min(cnt,150)+1.0*mobility;
  if(space<L+4)score-=12.0*(L+4-space)/(L+4);
  if(ans.tailDist>=INF&&space<L+2)score-=180.0+20*(L+2-space);
  if(cnt<L+5)score-=80+20*(L+5-cnt);
  if(mobility==0)score-=10000;
  score-=danger[h]*100000.0;
  // Keep an escape route when another head is close enough to intervene next turn.
  int alternatives=0,threatened=0;
  for(int e=0;e<4;e++){int b=nb[h][e];if(b<0||!good[b]||rel[b]>1)continue;alternatives++;for(int p=0;p<P;p++)if(p!=me&&!body[p].empty()&&body[p].size()>=newbody.size()&&dist[p][b]<=2){threatened++;break;}}
  if(alternatives>0&&alternatives==threatened)score-=35;
  if(s.turn>340){int best=0;for(int p=0;p<P;p++)if(p!=me&&s.players[p].alive)best=std::max(best,(int)body[p].size());if(L>=best)score+=std::min(space,80)*0.03;}
  score+=d==(int)s.players[me].dir?0.03:0;
  ans.score=score;return ans;
 }
};
}
// Incremental, deterministic tactical search. Each move uses only local state.
namespace tactical {
using Clock=std::chrono::steady_clock;
static constexpr int INF=100000;
struct Engine {
 struct P {int front=0,len=0,hp=0,dir=0;bool alive=false;std::vector<int> ring;};
 struct Undo {std::array<int,8> front,len,hp,dir,writeCell,writeOld;std::array<bool,8> alive;std::vector<std::pair<int,int>> changes;std::array<int,8> eaten;int eatCount=0;};
 int n,N,np,me,enemy,step=0,nodes=0; bool stop=false;double milliseconds;
 Clock::time_point started;
 std::vector<std::array<int,4>> nb;
 std::vector<unsigned char> good,food;
 std::vector<int> occ;
 std::array<double,4> rootPrior{};
 
 struct Entry {uint64_t key=0;double score=0;int depth=-1,flag=0,best=-1;};
 std::vector<Entry> table;
 static uint64_t mix(uint64_t x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
 uint64_t hash()const{uint64_t h=0x71afULL;for(int j=0;j<np;j++){h^=mix(j*1151+p[j].alive*7723+p[j].hp*8189+p[j].dir*3389);if(p[j].alive)for(int k=0;k<p[j].len;k++)h^=mix(0x43261ULL+j*998244353ULL+k*747796405ULL+at(j,k)*506832829ULL);}for(int a=0;a<N;a++)if(food[a])h^=mix(0x112413123ULL+a*1073676287ULL);return h;}

 std::array<P,8> p;
 const State& input;
 Engine(const State& s,double ms):n(s.size),N(n*n),np(s.players.size()),me(s.me),enemy(-1),milliseconds(ms),started(Clock::now()),nb(N),good(N),food(N),occ(N,-1),input(s){
  table.resize(16384);
  for(int y=0;y<n;y++)for(int x=0;x<n;x++){int a=y*n+x;good[a]=s.is_land({x,y});for(int d=0;d<4;d++){auto z=move({x,y},Dir(d));nb[a][d]=z.x>=0&&z.y>=0&&z.x<n&&z.y<n?z.y*n+z.x:-1;}}
  for(auto a:s.walls)good[a.y*n+a.x]=0;
  for(auto a:s.food)food[a.y*n+a.x]=1;
  for(auto a:s.neutral)food[a.y*n+a.x]=1;
  for(int j=0;j<np;j++){auto&q=p[j];auto&o=s.players[j];q.alive=o.alive;q.hp=o.hp;q.dir=o.dir;q.len=o.length();q.ring.resize(N+8);for(int k=0;k<q.len;k++){int a=o.body[k].y*n+o.body[k].x;q.ring[k]=a;occ[a]=j;}if(j!=me&&q.alive)enemy=j;}
 }
 int at(int j,int k)const{return p[j].ring[(p[j].front+k)%(N+8)];}
 bool expired(){++nodes;if(std::chrono::duration<double,std::milli>(Clock::now()-started).count()>milliseconds)stop=true;return stop;}
 std::vector<int> moves(int j)const{
  std::vector<int> out;if(!p[j].alive)return out;int h=at(j,0);
  for(int d=0;d<4;d++){int a=nb[h][d];if(a<0||!good[a]||(p[j].len>1&&a==at(j,1)))continue;
   if(occ[a]>=0){int k=occ[a];if(a!=at(k,p[k].len-1))continue;if(k==j&&food[a])continue;}
   if(p[j].hp<=1&&!food[a])continue;out.push_back(d);
  }
  return out;
 }

 double orderScore(int j,int d)const{
  int h=nb[at(j,0)][d];if(h<0||!good[h])return -1e10;double v=food[h]?50:0;int md=INF;
  for(int a=0;a<N;a++)if(food[a])md=std::min(md,std::abs(h%n-a%n)+std::abs(h/n-a/n));
  v-=md*2;int mob=0;for(int e=0;e<4;e++){int z=nb[h][e];if(z>=0&&good[z]&&(occ[z]<0||z==at(j,p[j].len-1)))mob++;}v+=mob*3;
  for(int k=0;k<np;k++)if(k!=j&&p[k].alive&&p[k].len>=p[j].len){int eh=at(k,0);for(int e=0;e<4;e++)if(nb[eh][e]==h)v-=1000;}
  return v;
 }
 void orderMoves(int j,std::vector<int>& ds)const{
  std::array<double,4> value;for(int d:ds)value[d]=orderScore(j,d);std::stable_sort(ds.begin(),ds.end(),[&](int a,int b){return value[a]>value[b];});
 }
 void change(Undo& u,int a,int val){if(occ[a]==val)return;u.changes.push_back({a,occ[a]});occ[a]=val;}
 Undo advance(const std::array<int,8>& dirs){
  Undo u;u.changes.reserve(32);std::array<int,8> h;std::array<bool,8> grow,dead;
  for(int j=0;j<np;j++){
   auto&q=p[j];u.front[j]=q.front;u.len[j]=q.len;u.hp[j]=q.hp;u.dir[j]=q.dir;u.alive[j]=q.alive;u.writeCell[j]=-1;dead[j]=false;
   if(!q.alive)continue;int d=dirs[j];if(d<0||d>3||(q.len>1&&nb[at(j,0)][d]==at(j,1)))d=q.dir;q.dir=d;h[j]=nb[at(j,0)][d];grow[j]=h[j]>=0&&food[h[j]];if(!grow[j])change(u,at(j,q.len-1),-1);
  }
  for(int j=0;j<np;j++)if(p[j].alive){int a=h[j];if(a<0||!good[a]||occ[a]>=0||(!grow[j]&&p[j].hp<=1)){dead[j]=true;continue;}
   for(int k=0;k<np;k++)if(k!=j&&p[k].alive&&h[k]==a&&p[k].len>=p[j].len){dead[j]=true;break;}
  }
  for(int j=0;j<np;j++)if(p[j].alive){auto&q=p[j];if(dead[j]){for(int k=0;k<q.len;k++){int a=at(j,k);if(occ[a]==j)change(u,a,-1);}q.alive=false;continue;}
   if(grow[j]){u.eaten[u.eatCount++]=h[j];food[h[j]]=0;q.hp=100;q.len++;}else q.hp--;
   q.front=(q.front+N+7)%(N+8);u.writeCell[j]=q.front;u.writeOld[j]=q.ring[q.front];q.ring[q.front]=h[j];change(u,h[j],j);
  }
  step++;return u;
 }
 void undo(Undo&u){step--;for(int j=0;j<np;j++){auto&q=p[j];if(u.writeCell[j]>=0)q.ring[u.writeCell[j]]=u.writeOld[j];q.front=u.front[j];q.len=u.len[j];q.hp=u.hp[j];q.dir=u.dir[j];q.alive=u.alive[j];}for(int k=u.eatCount-1;k>=0;k--)food[u.eaten[k]]=1;for(int k=(int)u.changes.size()-1;k>=0;k--)occ[u.changes[k].first]=u.changes[k].second;}

 int policy(int j,int style=0)const {
  auto ds=moves(j);if(ds.empty())return p[j].dir;int bestD=ds[0];double best=-1e20;
  int oldHead=at(j,0);
  for(int d:ds){int h=nb[oldHead][d],ln=p[j].len+(food[h]?1:0);bool eat=food[h];
   // Occupancy after this snake moves. Other tails are traversable only when safe.
   std::vector<unsigned char> blocked(N);for(int a=0;a<N;a++)blocked[a]=!good[a]||(occ[a]>=0);
   for(int k=0;k<np;k++)if(p[k].alive){bool grows=false;for(int e=0;e<4;e++){int z=nb[at(k,0)][e];if(z>=0&&good[z]&&food[z]&&occ[z]<0)grows=true;}if(k==j?!eat:!grows)blocked[at(k,p[k].len-1)]=0;}
   blocked[h]=0;blocked[oldHead]=1;
   std::vector<int> dist(N,INF),q(N);int l=0,r=0;dist[h]=0;q[r++]=h;
   while(l<r){int a=q[l++];for(int e=0;e<4;e++){int z=nb[a][e];if(z<0||blocked[z]||dist[z]!=INF)continue;dist[z]=dist[a]+1;q[r++]=z;}}
   double foodval=-20;int nearest=INF;
   for(int a=0;a<N;a++)if(food[a]&&a!=h&&dist[a]<INF){nearest=std::min(nearest,dist[a]);foodval=std::max(foodval,25.0-2.5*dist[a]);}
   int mobility=0;for(int e=0;e<4;e++){int z=nb[h][e];if(z>=0&&!blocked[z])mobility++;}
   double v=foodval+(eat?30:0)+0.02*std::min(r,100)+mobility;
   if(r<ln+5)v-=35+10*(ln+5-r);if(mobility==0)v-=10000;
   int hp=eat?100:p[j].hp-1;if(hp<30&&nearest>=hp)v-=200;
   for(int k=0;k<np;k++)if(k!=j&&p[k].alive){int eh=at(k,0);bool threatened=false;
    for(int e=0;e<4;e++){int z=nb[eh][e];if(z==h&&!(p[k].len>1&&z==at(k,1))){threatened=true;break;}}
    if(threatened){if(p[k].len>=p[j].len)v-=100000;else v+=style==1?15:2;}
    if(style==1&&p[k].len<p[j].len){int dd=std::abs(h%n-eh%n)+std::abs(h/n-eh/n);if(dd<8)v+=0.7*(8-dd);}
   }
   if(d==p[j].dir)v+=0.02;if(v>best){best=v;bestD=d;}
  }
  return bestD;
 }
 double generalEval()const {
  int alive=0;for(int j=0;j<np;j++)alive+=p[j].alive;
  if(!p[me].alive)return -100000+step*100;
  if(alive<=1)return 100000-step*100;
  auto a=metric(me);int ln=p[me].len;double z=ln*17.0+a.foodValue+0.045*std::min(a.area,150)+a.mob*2.0;
  if(a.area<ln+8)z-=40+12*(ln+8-a.area);
  if(a.mob==0)z-=10000;
  if(p[me].hp<35&&a.closest>=p[me].hp)z-=200+4*(35-p[me].hp);
  
  int safe=0,total=0,h=at(me,0);for(int d:moves(me)){int dest=nb[h][d];total++;bool attack=false;
   for(int j=0;j<np;j++)if(j!=me&&p[j].alive&&p[j].len>=p[me].len){for(int e:moves(j))if(nb[at(j,0)][e]==dest){attack=true;break;}}
   if(!attack)safe++;
  }
  if(total>0&&safe==0)z-=600;
  z+=(np-alive)*15.0;

  return z;
 }
 double predict(int depth,double alpha= -1e20){
  if(expired())return 0;if(!p[me].alive||depth<=0)return generalEval();
  auto my=moves(me);if(my.empty())my.push_back(p[me].dir);auto dirs=defaults();
  for(int j=0;j<np;j++)if(j!=me&&p[j].alive)dirs[j]=policy(j);
  double best=-1e20;
  for(int d:my){dirs[me]=d;auto u=advance(dirs);double v=predict(depth-1,best);undo(u);if(stop)return 0;best=std::max(best,v);}
  return best;
 }
 int chooseGeneral(int fallback){
  auto my=moves(me);if(my.empty())return fallback;int bd=fallback;std::array<double,4> previous;previous.fill(-1e20);
  for(int depth=1;depth<=8;depth++){
   std::stable_sort(my.begin(),my.end(),[&](int a,int b){return previous[a]>previous[b];});auto dirs=defaults();for(int j=0;j<np;j++)if(j!=me&&p[j].alive)dirs[j]=policy(j);
   double best=-1e20;int temp=bd;std::array<double,4> values;values.fill(-1e20);
   for(int d:my){dirs[me]=d;auto u=advance(dirs);double v=predict(depth-1);undo(u);if(stop)break;v+=rootPrior[d];values[d]=v;if(v>best){best=v;temp=d;}}
   if(stop)break;bd=temp;previous=values;if(best>50000)break;
  }
  return bd;
 }
 struct Metrics {int area=0,mob=0,closest=INF,tail=INF;double foodValue=-20,territory=0;std::vector<int> ds;};
 Metrics metric(int j)const{
  Metrics m;m.ds.assign(N,INF);std::vector<int> q(N);int l=0,r=0,h=at(j,0);q[r++]=h;m.ds[h]=0;
  while(l<r){int a=q[l++];for(int d=0;d<4;d++){int b=nb[a][d];if(b<0||!good[b]||m.ds[b]!=INF)continue;int owner=occ[b];if(owner>=0)continue;m.ds[b]=m.ds[a]+1;q[r++]=b;if(m.ds[b]==1)m.mob++;}}
  m.area=r;int tail=at(j,p[j].len-1);for(int d=0;d<4;d++){int z=nb[tail][d];if(z>=0&&m.ds[z]<INF)m.tail=std::min(m.tail,m.ds[z]+1);}
  for(int a=0;a<N;a++)if(food[a]&&m.ds[a]<INF){m.closest=std::min(m.closest,m.ds[a]);m.foodValue=std::max(m.foodValue,24.0-2.2*m.ds[a]);}
  return m;
 }
 double evaluate()const{
  if(!p[me].alive){if(enemy>=0&&!p[enemy].alive)return -10000+step*5;return -100000+step*100;}
  if(enemy<0||!p[enemy].alive)return 100000-step*100;
  auto a=metric(me),b=metric(enemy);double score=(p[me].len-p[enemy].len)*18.0;
  double terr=0;for(int i=0;i<N;i++)if(good[i]){if(a.ds[i]<b.ds[i])terr++;else if(a.ds[i]>b.ds[i])terr--;}
  score+=0.12*terr;
  auto val=[&](const Metrics&m,int j){
   double z=m.foodValue+0.03*std::min(100,m.area)+m.mob*1.5;
   int shortage=p[j].len+4-m.area;if(shortage>0){z-=10+3*shortage;if(m.tail>=INF)z-=40+8*shortage;}
   if(m.mob==0)z-=500;
   if(p[j].hp<35){if(m.closest>=p[j].hp)z-=150+4*(35-p[j].hp);else z+=0.4*(35-p[j].hp);}
   return z;
  };
  score+=val(a,me)-val(b,enemy);
  return score;
 }
 std::array<int,8> defaults()const{std::array<int,8> ds{};for(int j=0;j<np;j++)ds[j]=p[j].dir;return ds;}

 double solve(int depth,double alpha,double beta){
  if(expired())return 0;
  if(!p[me].alive||enemy<0||!p[enemy].alive||depth<=0)return evaluate();
  uint64_t key=hash();auto& entry=table[key&(table.size()-1)];int hint=-1;double initialAlpha=alpha,initialBeta=beta;
  if(entry.key==key){hint=entry.best;if(entry.depth>=depth){if(entry.flag==0)return entry.score;if(entry.flag==1)alpha=std::max(alpha,entry.score);if(entry.flag==2)beta=std::min(beta,entry.score);if(alpha>=beta)return entry.score;}}
  auto my=moves(me),en=moves(enemy);if(my.empty())my.push_back(p[me].dir);if(en.empty())en.push_back(p[enemy].dir);
  orderMoves(me,my);orderMoves(enemy,en);if(hint>=0){auto it=std::find(my.begin(),my.end(),hint);if(it!=my.end())std::rotate(my.begin(),it,it+1);}
  double best=-1e20;int bestMove=my[0];auto dirs=defaults();
  for(int d:my){double worst=1e20;dirs[me]=d;
   for(int e:en){dirs[enemy]=e;auto u=advance(dirs);double v=solve(depth-1,std::max(alpha,best),std::min(beta,worst));undo(u);if(stop)return 0;worst=std::min(worst,v);if(worst<=std::max(alpha,best))break;}
   if(worst>best){best=worst;bestMove=d;}if(best>=beta)break;
  }
  // Deeper recursive searches can replace this slot, so write through its index again.
  auto& save=table[key&(table.size()-1)];save.key=key;save.depth=depth;save.score=best;save.best=bestMove;save.flag=best<=initialAlpha?2:(best>=initialBeta?1:0);
  return best;
 }
 int choose(int fallback){
  if(enemy<0)return fallback;auto my=moves(me),en=moves(enemy);if(my.empty())return fallback;if(en.empty())en.push_back(p[enemy].dir);
  orderMoves(me,my);orderMoves(enemy,en);
  std::array<double,4> previous;previous.fill(-1e20);int bestdir=fallback;
  for(int depth=1;depth<=8;depth++){
   std::stable_sort(my.begin(),my.end(),[&](int a,int b){return previous[a]>previous[b];});
   auto ds=defaults();double best=-1e20;int bd=bestdir;std::array<double,4> value;value.fill(-1e20);
   for(int d:my){double worst=1e20;ds[me]=d;
    for(int e:en){ds[enemy]=e;auto u=advance(ds);double v=solve(depth-1,best,worst);undo(u);if(stop)break;worst=std::min(worst,v);if(worst<=best)break;}
    if(stop)break;value[d]=worst;if(worst>best){best=worst;bd=d;}
   }
   if(stop)break;bestdir=bd;previous=value;
   if(best>50000||best<-50000)break;
  }
  return bestdir;
 }
};
}

Dir decide(const State& s){
 if(s.me<0||s.me>=(int)s.players.size()||!s.players[s.me].alive)return UP;
 agent::Board b(s);double best=-1e30;int bd=(int)s.players[s.me].dir;
 std::array<double,4> scores;scores.fill(-100000);
 for(int d:b.legal[s.me]){auto v=b.evaluate(d);scores[d]=v.score;if(v.score>best){best=v.score;bd=d;}}
 int alive=0;for(auto&p:s.players)alive+=p.alive;
 tactical::Engine e(s,s.turn==0?60.0:(alive==2?3.7:2.6));
 if(alive==2)bd=e.choose(bd);else{for(int d=0;d<4;d++)e.rootPrior[d]=(scores[d]-best)*0.1;bd=e.chooseGeneral(bd);}
 return Dir(bd);
}
