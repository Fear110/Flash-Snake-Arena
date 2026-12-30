#include "snake.hpp"
#include <vector>
#include <queue>
#include <algorithm>
#include <cmath>
using namespace snake;
Dir decide(const State& s) {
 const Player& me=s.players[s.me]; int n=s.size, N=n*n; if(me.body.empty()) return UP;
 auto id=[&](Pos p){return p.y*n+p.x;}; auto inside=[&](Pos p){return p.x>=0&&p.y>=0&&p.x<n&&p.y<n;};
 std::vector<int> block(N,0), grow(N,0), threat(N,0), danger(N,0);
 for(int y=0;y<n;y++) for(int x=0;x<n;x++) if(!s.is_land({x,y})) block[y*n+x]=10000;
 for(auto p:s.walls) if(inside(p)) block[id(p)]=10000;
 for(auto p:s.food) if(inside(p)) grow[id(p)]=1;
 for(auto p:s.neutral) if(inside(p)) grow[id(p)]=1;
 for(const auto& p:s.players) if(p.alive) for(int i=0;i<p.length();i++) if(inside(p.body[i])) block[id(p.body[i])]=std::max(block[id(p.body[i])],p.length()-i);
 for(const auto& p:s.players) if(p.alive&&p.id!=s.me && p.length()>0) {
  bool mightgrow=false;for(int k=0;k<4;k++){Pos h=move(p.head(),Dir(k));if(inside(h)&&grow[id(h)]&&!(p.length()>1&&h==p.body[1]))mightgrow=true;}
  if(mightgrow&&inside(p.body.back())) block[id(p.body.back())]=std::max(2,block[id(p.body.back())]);
 }
 for(const auto& p:s.players) if(p.alive&&p.id!=s.me) for(int k=0;k<4;k++) {Dir d=Dir(k); Pos q=move(p.head(),d); if(!inside(q)||!s.is_land(q)||s.is_wall(q)||(p.length()>1&&q==p.body[1]))continue; int z=id(q); if(block[z]>1 || (block[z]&&grow[z]))continue; threat[z]=std::max(threat[z],p.length()); danger[z]++;}
 double best=-1e30; Dir bd=me.dir;
 int fallback=-1000000;Dir fallbackdir=me.dir;
 for(int k=0;k<4;k++) { Dir d=Dir(k); if(!s.can_move(d))continue; Pos q=move(me.head(),d);int st=id(q); if(block[st]>1||(block[st]&&grow[st]))continue; if(me.hp<=1&&!grow[st])continue;
  int fallscore=1000-threat[st]*10; if(fallscore>fallback){fallback=fallscore;fallbackdir=d;}
  if(threat[st]>=me.length())continue;
  std::vector<int> dist(N,-1);std::queue<int> qu;dist[st]=0;qu.push(st); int area=0;double foodvalue=0;int maxd=0;
  while(!qu.empty()){int v=qu.front();qu.pop();int t=dist[v]+1; area++;maxd=std::max(maxd,dist[v]);if(grow[v]){double val=100.0/(t+3.0);if(t>=me.hp)val*=0.05;foodvalue=std::max(foodvalue,val);} int x=v%n,y=v/n;
   for(int j=0;j<4;j++){int xx=x+(j==1)-(j==3),yy=y+(j==2)-(j==0);if(xx<0||yy<0||xx>=n||yy>=n)continue;int w=yy*n+xx;if(dist[w]>=0||block[w]>=10000)continue; if(block[w]>t+1)continue;dist[w]=dist[v]+1;qu.push(w);}
  }
  // Penalize directions that lead to an immediate forced dead end.
  int safe2=0;
  for(int j=0;j<4;j++){Pos r=move(q,Dir(j));if(!inside(r)||r==me.head())continue;int z=id(r);if(block[z]>=10000)continue;
   bool eat1=grow[st],eat2=grow[z]&&z!=st;int leave=eat1?0:1;int allowed=2-leave-(eat2?0:1);
   if(block[z]>1+(!eat1)+(!eat2))continue;
   if(threat[z]>=me.length()+int(eat1))continue;
   safe2++;
  }
  // Conservative region after this move, with bodies stationary except departing tail.
  std::vector<char> seen(N,0);std::queue<int> cq;seen[st]=1;cq.push(st);int staticarea=0;bool tailreach=false;
  while(!cq.empty()){int v=cq.front();cq.pop();staticarea++;if(v==id(me.body.back()))tailreach=true;int x=v%n,y=v/n;for(int j=0;j<4;j++){int xx=x+(j==1)-(j==3),yy=y+(j==2)-(j==0);if(xx<0||yy<0||xx>=n||yy>=n)continue;int w=yy*n+xx;if(seen[w]||block[w]>1||(block[w]&&grow[w]))continue;seen[w]=1;cq.push(w);}}
  // Estimate free space after physically moving, accounting for enemy heads.
  std::vector<int> body;for(auto b:me.body)body.push_back(id(b));if(!grow[st])body.pop_back();body.insert(body.begin(),st);
  std::vector<char> occ(N,0);for(int z:body)occ[z]=1;std::vector<char> fseen(N,0);std::queue<int> fq;fseen[st]=1;fq.push(st);int freearea=0;
  while(!fq.empty()){int v=fq.front();fq.pop();freearea++;int x=v%n,y=v/n;for(int j=0;j<4;j++){int xx=x+(j==1)-(j==3),yy=y+(j==2)-(j==0);if(xx<0||yy<0||xx>=n||yy>=n)continue;int w=yy*n+xx;if(fseen[w]||occ[w]||block[w]>=10000)continue;if(block[w]>0&&!occ[w])continue;fseen[w]=1;fq.push(w);}}
  int exits=0;for(int j=0;j<4;j++){Pos x=move(q,Dir(j));if(inside(x)&&block[id(x)]<2&&! (x==me.head()))exits++;}
  // Prefer moves that preserve a reachable route to the moving tail.
  int tailid=id(me.body.back());int td=dist[tailid];double tailbonus=0;
  if(td>=0) tailbonus=10.0/(td+2);
  double score=tailbonus + (s.players.size()==4 ? foodvalue*3.0 + std::min(area,me.length()*3+20)*0.23 + exits*1.5 : foodvalue*1.5 + std::min(area,me.length()*5+80)*0.55 + exits*3.0);
  if(safe2==0)score-=200;else if(safe2==1)score-=8;
  if(s.players.size()==2){if(freearea<me.length()*2+5)score-=150.0*(me.length()*2+5-freearea)/(me.length()*2+5.0);}else if(freearea<me.length()+5)score-=100.0*(me.length()+5-freearea)/(me.length()+5.0);
  if(staticarea<me.length()+3)score-=90.0*(me.length()+3-staticarea)/(me.length()+3.0);
  if(!tailreach&&staticarea<me.length()*2)score-=s.players.size()==2?50:15;
  if(area<me.length()+3)score-=300.0*(me.length()+3-area)/(me.length()+3.0);
  // Empty space adjacent to the destination remains available as the body moves.
  if(s.players.size()==2 && me.length()>8)score+=std::min(freearea,80)*0.15;
  if(grow[st])score+=(s.players.size()==4?15:8);
  // Travel toward uncongested food; an enemy head near a food can reach it first.
  double targetBonus=0;
  if(s.players.size()==2)for(int z=0;z<N;z++)if(grow[z]&&dist[z]>=0){int mydist=dist[z]+1;int eDist=100000;for(const auto& e:s.players)if(e.alive&&e.id!=s.me)eDist=std::min(eDist,abs(e.head().x-z%n)+abs(e.head().y-z/n));if(eDist>=mydist)targetBonus=std::max(targetBonus,30.0/(mydist+3));}
  if(s.players.size()==2)score+=targetBonus;
  // Favor growth when trailing the largest surviving army late in the match.
  int leader=0;for(const auto& e:s.players)if(e.alive&&e.id!=s.me)leader=std::max(leader,e.length());
  if(s.limit-s.turn<100 && me.length()<leader) score+=foodvalue*1.0;
  if(threat[st])score-=10;
  // Keep separation from longer enemy heads that could cut off our next exits.
  for(const auto& e:s.players)if(e.alive&&e.id!=s.me){int md=abs(e.head().x-q.x)+abs(e.head().y-q.y);if(md<=4&&e.length()>=me.length())score-= (5-md)*2.5;}
  if(d==me.dir)score+=0.05;
  if(score>best){best=score;bd=d;}
 }
 return best < -1e20 ? fallbackdir : bd;
}

