#include "snake.hpp"
#include <array>
#include <cmath>
#include <chrono>
#include <cstring>
using namespace snake;
namespace {
constexpr int N=16384, INF=20000;
int n, m, me, alive, rem, size, len[8], hp[8], head[8], tail[8];
int adj[N][4], owner[N], rel[N], food[N], possible[8], rivals[N], tieLen[N];
int dist[8][N], que[N], freeArea, total;
int id(Pos p){return p.x+p.y*size;}
int md(int a,int b){return std::abs(a%size-b%size)+std::abs(a/size-b/size);}
void init(const State&s){
 size=s.size;n=size*size; m=s.players.size(); me=s.me; alive=0; rem=s.limit-s.turn;
 std::fill(rel,rel+n,INF); std::fill(food,food+n,0);std::fill(owner,owner+n,-1);
 for(int i=0;i<n;i++)if(s.is_land({i%size,i/size})) rel[i]=0;
 for(auto p:s.walls)rel[id(p)]=INF;
 for(auto p:s.food)food[id(p)]=1;
 for(auto p:s.neutral)food[id(p)]=1;
 total=0;
 for(int i=0;i<n;i++){
  if(rel[i]==0)total++;
  for(int k=0;k<4;k++){
   Pos p=move({i%size,i/size},Dir(k));
   adj[i][k]=(s.is_land(p)&&rel[id(p)]==0)?id(p):-1;
  }
 }
 freeArea=total;
 for(auto &p:s.players){
  int a=p.id;len[a]=p.length();hp[a]=p.hp;
  if(!p.alive) continue;
  alive++; head[a]=id(p.head());tail[a]=id(p.body.back());freeArea-=len[a];
  int t=len[a];
  for(auto b:p.body){rel[id(b)]=t--;owner[id(b)]=a;}
  possible[a]=0;
  for(int v:adj[head[a]])if(v>=0&&food[v])possible[a]++;
 }
}
void bfs(int start,int a,int *d,int offset){
 std::fill(d,d+n,INF); d[start]=offset;
 int l=0,r=1;que[0]=start;
 while(l<r){
  int u=que[l++],t=d[u]+1;
  for(int v:adj[u])if(v>=0&&d[v]==INF&&rel[v]<=t){
   if(rel[v]&&owner[v]!=a&&possible[owner[v]]&&rel[v]==t)continue;
   d[v]=t;que[r++]=v;
  }
 }
}
// Compare earliest arrival times, with head clashes decided by pre-move length.
double position(int x){
 int *d=dist[me];
 int grow=food[x];
 if(grow)for(int i=0;i<n;i++)if(owner[i]==me)rel[i]++;
 int old=rel[x],o=owner[x]; rel[x]=len[me]+1+grow;owner[x]=me;
 bfs(x,me,d,1);
 if(grow)for(int i=0;i<n;i++)if(owner[i]==me&&i!=x)rel[i]--;
 owner[x]=o;rel[x]=old;
 double terr=0,local=0, first=0, second=0, harvest=0;
 int reach=0,bestDist=INF,close=0, safe=0,outs=0, access=INF;
 int L=len[me]+grow;
 for(int v:adj[x])if(v>=0&&rel[v]+(owner[v]==me?grow:owner[v]>=0&&possible[owner[v]])<=2){
  outs++;
  if(rivals[v]>2||(rivals[v]==2&&L>tieLen[v]))safe++;
 }
 for(int i=0;i<n;i++)if(d[i]<INF){
  int t=d[i],e=rivals[i];
  reach++;
  if(t<=6)close++;
  if(owner[i]==me)access=std::min(access,t);
  double share=t<e?1:t==e?(L>tieLen[i]?.94:L==tieLen[i]?.45:.09):0;
  terr+=share;
  if(t<=9)local+=share*(10-t)*.1;
  if(food[i]&&t<=rem){
   double chance=t==1||t<e?1:t==e?(L>tieLen[i]?.98:L==tieLen[i]?.37:.09):.08;
   if(chance>.3)bestDist=std::min(t,bestDist);
   double z=chance*std::exp(-.20*(t-1));
   harvest+=z;
   if(z>first){second=first;first=z;}else second=std::max(second,z);
  }
 }
 double val=first*68+second*22+harvest*10+grow*18;
 val+=terr*(total<250?.38:.10)+local*1.4+std::min(3,outs)*1.4+safe*2;
 if(rem>1){
  if(!outs)val-=10000;
  else if(!safe)val-=145;
  if(reach<L+4&&access==INF)val-=240*(L+4-reach)/(L+4.);
  if(close<10)val-=5*(10-close);
  if(terr<std::min(55,L+9))val-=5*(std::min(55,L+9)-terr);
  if(bestDist>hp[me]&&hp[me]<35)val-=150;
  if(bestDist<INF&&hp[me]<30)val-=bestDist*3.;
 }
 return val;
}
}
namespace fight {
using Clock=std::chrono::steady_clock;
Clock::time_point start;
int idx[N], side[N], eat[N], D[2][N], gone[3], nodes, answer, preferred;
bool abortSearch;
double weight[128];
struct Unit{int h,L,H;};
struct Move{int x,k,score;};
int moves(Unit u,Unit other,Move* out){
 int c=0;
 for(int k=0;k<4;k++){
  int x=adj[u.h][k]; if(x<0||idx[x]>gone[side[x]]+1||(!eat[x]&&u.H<=1))continue;
  int score=eat[x]*100+((u.L>other.L)?-1:1)*md(x,other.h);
  for(int v:adj[x])if(v>=0&&idx[v]<=gone[side[v]]+2)score+=5+eat[v]*7;
  int j=c++;while(j&&out[j-1].score<score){out[j]=out[j-1];j--;}
  out[j]={x,k,score};
 }
 return c;
}
double evaluate(Unit a,Unit b){
 int dif=a.L-b.L,sign=(dif>0)-(dif<0);
 double score=std::clamp(dif,-4,4)*25+sign*28+dif*10;
 int r=0,l=0;
 std::fill(D[0],D[0]+n,0);
 auto push=[&](int x,int s){
  D[0][x]=s;que[r++]=x;
 };
 // First mover of each wave is the side that wins an equal-distance race.
 if(sign>=0){push(a.h,1);push(b.h,-1);}
 else{push(b.h,-1);push(a.h,1);}
 int near[2]={},space[2]={},first[2]={127,127};
 double sum=0;
 while(l<r){
  int x=que[l++],d=D[0][x],t=std::abs(d),k=d<0;
  if(d==0x10000)continue;
  if(t<=6)near[k]++;
  space[k]++;
  if(eat[x]){
   first[k]=std::min(first[k],t-1);
   sum+=(k?-1:1)*weight[std::min(t-1,127)];
  }
  for(int v:adj[x])if(v>=0){
   if(idx[v]>gone[side[v]]+t)continue;
   if(!D[0][v])push(v,k?-t-1:t+1);
   else if(!sign&&D[0][v]==(k?t+1:-t-1))D[0][v]=0x10000;
  }
 }
 for(int i=0;i<2;i++){
  Unit u=i?b:a;
  int critical=std::min(u.L+4,total/3);
  double val=space[i]*(total>280?.105:.38)+near[i]*1.1;
  if(space[i]<critical)val-=140.*(critical-space[i])/critical;
  if(near[i]<9)val-=6*(9-near[i]);
  if(u.H<36&&first[i]>u.H)val-=(36-u.H)*2;
  val+=35*weight[first[i]];
  score+=i?-val:val;
 }
 return score+sum*16;
}
double search(Unit a,Unit b,int depth,int ply,double alpha,double beta){
 if(!(++nodes&31)&&Clock::now()-start>std::chrono::microseconds(3400))abortSearch=true;
 if(abortSearch)return 0;
 if(ply==rem)return (a.L>b.L?1:a.L<b.L?-1:0)*9000;
 if(depth==0)return evaluate(a,b);
 Move ma[4],mb[4];int na=moves(a,b,ma),nb=moves(b,a,mb);
 if(!na||!nb)return ((na>0)-(nb>0))*(10000-ply*10);
 if(!ply)for(int i=1;i<na;i++)if(ma[i].k==preferred)std::swap(ma[i],ma[0]);
 double best=-1e8;
 for(int i=0;i<na;i++){
  int x=ma[i].x,fx=eat[x];Unit aa{x,a.L+fx,fx?100:a.H-1};
  double worst=1e8;
  for(int j=0;j<nb;j++){
   int y=mb[j].x,fy=eat[y];Unit bb{y,b.L+fy,fy?100:b.H-1};
   gone[0]+=1-fx;gone[1]+=1-fy;
   bool dead=idx[x]>gone[side[x]]||(x==y&&a.L<=b.L);
   bool kill=idx[y]>gone[side[y]]||(x==y&&a.L>=b.L);
   double z;
   if(dead||kill)z=(int(kill)-int(dead))*(10000-ply*10);
   else{
    int ix=idx[x],iy=idx[y],sx=side[x],sy=side[y];
    side[x]=0;side[y]=1;idx[x]=gone[0]+aa.L;idx[y]=gone[1]+bb.L;
    eat[x]=eat[y]=0;
    z=search(aa,bb,depth-1,ply+1,alpha,std::min(beta,worst));
    eat[x]=fx;eat[y]=fy;side[x]=sx;side[y]=sy;idx[x]=ix;idx[y]=iy;
   }
   gone[0]-=1-fx;gone[1]-=1-fy;
   if(abortSearch)return 0;
   worst=std::min(z,worst);
   if(worst<=alpha)break;
  }
  if(worst>best){best=worst;if(!ply)answer=ma[i].k;}
  alpha=std::max(alpha,best);
  if(alpha>=beta)break;
 }
 return best;
}
// Search for a forced escape against the nearest pursuer. Other teams' bodies
// remain on the board with independent release times.
int escape(Unit a,Unit b,int depth,int ply){
 if(depth==0||ply==rem)return 0;
 Move ma[4],mb[4];int na=moves(a,b,ma),nb=moves(b,a,mb);
 if(!na)return -500-depth*50;
 if(!nb)return 0;
 int best=-10000;
 for(int i=0;i<na;i++){
  int x=ma[i].x,fx=eat[x];Unit aa{x,a.L+fx,fx?100:a.H-1};
  int worst=0;
  for(int j=0;j<nb;j++){
   int y=mb[j].x,fy=eat[y];Unit bb{y,b.L+fy,fy?100:b.H-1};
   gone[0]+=1-fx;gone[1]+=1-fy;
   bool dead=idx[x]>gone[side[x]]||(x==y&&a.L<=b.L);
   bool kill=idx[y]>gone[side[y]]||(x==y&&a.L>=b.L);
   int z=dead?-500-depth*50:0;
   if(!dead&&!kill){
    int ix=idx[x],iy=idx[y],sx=side[x],sy=side[y];
    side[x]=0;side[y]=1;idx[x]=gone[0]+aa.L;idx[y]=gone[1]+bb.L;
    eat[x]=eat[y]=0;
    z=escape(aa,bb,depth-1,ply+1);
    eat[x]=fx;eat[y]=fy;side[x]=sx;side[y]=sy;idx[x]=ix;idx[y]=iy;
   }
   gone[0]-=1-fx;gone[1]-=1-fy;
   worst=std::min(z,worst);
   if(worst<=best)break;
  }
  best=std::max(best,worst);
  if(!best)break;
 }
 return best;
}
int safety(int x){
 int penalty=0;
 for(int b=0;b<m;b++)if(b!=me&&len[b]&&dist[b][x]<=6){
  for(int i=0;i<n;i++){
   idx[i]=owner[i]<0?0:rel[i];
   side[i]=owner[i]==me?0:owner[i]==b?1:2;
   eat[i]=food[i];
  }
  gone[0]=1-food[x];gone[1]=0;gone[2]=1;
  side[x]=0;idx[x]=len[me]+1;eat[x]=0;
  Unit a{x,len[me]+food[x],food[x]?100:hp[me]-1};
  Unit other{head[b],len[b],hp[b]};Move movesB[4];
  int count=moves(other,a,movesB);
  for(int k=0;k<count;k++){
   int y=movesB[k].x;
   if(y==x)continue;
   int f=eat[y],sy=side[y],iy=idx[y];
   gone[1]=1-f;if(iy>gone[sy])continue;
   side[y]=1;idx[y]=other.L+1;eat[y]=0;
   penalty=std::min(penalty,escape(a,{y,other.L+f,f?100:other.H-1},4,1));
   side[y]=sy;idx[y]=iy;eat[y]=f;
  }
 }
 return penalty;
}
Dir duel(Dir fallback,int opponent){
 start=Clock::now();nodes=0;abortSearch=false;
 for(int i=0;i<128;i++)weight[i]=std::exp(-.19*i);
 for(int i=0;i<n;i++){
  idx[i]=owner[i]<0?0:rel[i];side[i]=owner[i]==me?0:1;eat[i]=food[i];
 }
 gone[0]=gone[1]=0;
 Unit a{head[me],len[me],hp[me]},b{head[opponent],len[opponent],hp[opponent]};
 answer=preferred=fallback;
 for(int depth=1;depth<=std::min(14,rem);depth++){
  double v=search(a,b,depth,0,-1e8,1e8);
  if(abortSearch)break;
  preferred=answer;if(std::abs(v)>8000)break;
 }
 return Dir(preferred);
}
}
namespace plan {
constexpr int DEP=20,W=32;
struct Path{
 int p[DEP+1],g;
 double score,key;
 int last;
};
Path buf[W],opts[W*4];
int count[N],frontier[N],seen[N],stamp=0;
double decay[DEP+1];
bool contains(const Path &path,int q,int lo,int hi){
 for(int j=lo;j<=hi;j++)if(path.p[j]==q)return true;
 return false;
}
// At the end of a route, verify the head can reach open space or a vacating tail.
int connectivity(const Path &path,int t){
 int L=len[me]+path.g,cap=std::min(65,L+10);
 int start=path.p[t],l=0,r=1;frontier[0]=start;
 ++stamp;seen[start]=stamp;
 for(int j=std::max(0,t-L+2);j<t;j++)seen[path.p[j]]=stamp;
 while(l<r&&r<cap){
  int x=frontier[l++];
  for(int v:adj[x])if(v>=0&&seen[v]!=stamp){
   if(owner[v]==me&&rel[v]>t-path.g+1)continue;
   if(owner[v]>=0&&owner[v]!=me&&rel[v]>t*2/3)continue;
   seen[v]=stamp;frontier[r++]=v;
  }
 }
 return std::max(0,cap-r);
}
double run(int x){
 int lim=std::min(rem,DEP);
 Path path{};path.p[0]=head[me];path.p[1]=x;path.g=food[x];path.score=food[x]*31;path.last=food[x]?1:0;
 buf[0]=path;int w=1;
 double best=path.score;
 for(int t=2;t<=lim;t++){
  int c=0;
  for(int k=0;k<w;k++){
   const Path &p=buf[k];int u=p.p[t-1];
   for(int v:adj[u])if(v>=0){
    int f=food[v]&&!contains(p,v,1,t-1);
    int L=len[me]+p.g+f;
    if(rel[v]&&rel[v]+(owner[v]==me?p.g+f:possible[owner[v]]?1:0)>t)continue;
    if(contains(p,v,std::max(0,t-L+1),t-1))continue;
    if(t<=5&&owner[v]>=0&&owner[v]!=me&&rel[v]>=t-1&&rivals[v]<=t+2)continue;
    if(!p.last&&!f&&hp[me]<=t)continue;
    int e=rivals[v],adv=len[me]+p.g-tieLen[v];
    double risk=0;
    if(e<t)risk=(t<=4?75:t<=7?21:7);
    if(e==t)risk=adv>0?0:adv==0?28:44;
    if(e<=t&&t<=3&&(adv<=0||e<t))risk+=54;
    double gain=f?(e>t||e==t&&adv>0?31:e==t?12:4):0;
    if(!p.last&&f&&hp[me]<35)gain+=60;
    Path &q=opts[c++]; q=p;q.p[t]=v;q.g+=f;
    if(f)q.last=t;
    q.score+=(gain-risk)*decay[t];
    int exits=0,next=0;
    for(int y:adj[v])if(y>=0&&y!=u&&rel[y]<=t+1&&rivals[y]>t){
     exits++;next+=food[y];
    }
    if(t<=9&&exits<2)q.score-=(2-exits)*3.2*decay[t];
    if((t==5||t==11)&&t<rem)q.score-=connectivity(q,t)*1.1;
    q.key=q.score+decay[t]*(exits*3+next*10);
   }
  }
  if(!c)return best-std::max(0,17-t)*39;
  std::sort(opts,opts+c,[](const Path&a,const Path&b){return a.key>b.key;});
  w=0;best=-1e8;
  for(int j=0;j<c;j++)count[opts[j].p[t]]=0;
  for(int j=0;j<c&&w<W;j++){
   auto &q=opts[j];if(++count[q.p[t]]>2)continue;
   buf[w++]=q;
   double val=q.score;
   if(t==lim&&t<rem)val-=connectivity(q,t)*1.25;
   best=std::max(best,val);
  }
 }
 return best;
}
}
Dir decide(const State&s){
 if(s.size>128){for(int k=0;k<4;k++)if(s.can_move(Dir(k))&&s.occupant(move(s.players[s.me].head(),Dir(k)))<0)return Dir(k);return s.players[s.me].dir;}
 init(s);
 std::fill(rivals,rivals+n,INF);std::fill(tieLen,tieLen+n,0);
 for(int a=0;a<m;a++)if(a!=me&&len[a]){
  bfs(head[a],a,dist[a],0);
  for(int i=0;i<n;i++){
   int t=dist[a][i];
   if(t<rivals[i])rivals[i]=t,tieLen[i]=len[a];
   else if(t==rivals[i])tieLen[i]=std::max(tieLen[i],len[a]);
  }
 }
 for(int j=0;j<=plan::DEP;j++)plan::decay[j]=std::exp(-.122*(j-1));
 Dir choice=s.players[me].dir;double best=-1e20;
 for(int k=0;k<4;k++){
  int x=adj[head[me]][k];if(x<0||rel[x]>1||(!food[x]&&hp[me]<=1))continue;
  double val=position(x);
  if(alive>2)val=val*.61+plan::run(x)+fight::safety(x);
  if(owner[x]>=0&&owner[x]!=me&&possible[owner[x]])val-=20000;
  if(rivals[x]==1&&tieLen[x]>=len[me])val-=tieLen[x]==len[me]?30000:50000;
  if(val>best){best=val;choice=Dir(k);}
 }
 if(alive==2)for(int a=0;a<m;a++)if(a!=me&&len[a])return fight::duel(choice,a);
 return choice;
}

