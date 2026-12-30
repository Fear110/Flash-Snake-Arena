#include "snake.hpp"
#include <queue>
#include <cmath>
using namespace snake;
Dir decide(const State& s) {
    const Player& me=s.players[s.me];
    const int n=s.size, N=n*n;
    if (N<=0 || me.body.empty()) return me.dir;
    auto id=[&](Pos p){return p.y*n+p.x;};
    auto inside=[&](Pos p){return p.x>=0&&p.y>=0&&p.x<n&&p.y<n;};
    std::vector<unsigned char> block(N,0), food(N,0), danger(N,0), enemy(N,0), body(N,0);
    for(int y=0;y<n;y++) for(int x=0;x<n;x++) if(!s.is_land({x,y})) block[y*n+x]=1;
    for(Pos p:s.walls) if(inside(p)) block[id(p)]=1;
    for(Pos p:s.food) if(inside(p)) food[id(p)]=1;
    for(Pos p:s.neutral) if(inside(p)) food[id(p)]=1;
    for(const Player& q:s.players) if(q.alive) {
        int len=q.length();
        for(int i=0;i<len;i++) if(inside(q.body[i])) {
            if(i<len-1 || food[id(q.body.back())]) block[id(q.body[i])]=1;
            body[id(q.body[i])]=1;
            if(q.id!=me.id) enemy[id(q.body[i])]=1;
        }
        if(q.id!=me.id && q.length()>=me.length()) for(int d=0;d<4;d++) {
            Dir dd=Dir(d); if(len>1 && move(q.head(),dd)==q.body[1]) continue;
            Pos p=move(q.head(),dd); if(inside(p)) danger[id(p)]=1;
        }
    }
    Pos head=me.head();
    double best=-1e30; Dir answer=me.dir;
    for(int di=0;di<4;di++) {
        Dir d=Dir(di); if(!s.can_move(d)) continue;
        Pos p=move(head,d); int start=id(p);
        if(block[start]) continue;
        // A tail can vacate this turn only when it is not growing.
        // Do not take this route when another team might preserve its tail.
        if(body[start]) {
            bool safeTail=false;
            for(const Player& q:s.players) if(q.alive && !q.body.empty() && q.body.back()==p && !food[start])safeTail=true;
            if(!safeTail)continue;
        }
        int exits=0;
        for(int k=0;k<4;k++){Pos q=move(p,Dir(k));if(inside(q)&&!block[id(q)]&&q!=head)exits++;}
        std::vector<int> dist(N,-1); std::queue<int> que;
        dist[start]=0;que.push(start);
        int area=0, nearest=9999; double attract=0;
        while(!que.empty()) {
            int u=que.front();que.pop();int dd=dist[u];area++;
            if(food[u]) {nearest=std::min(nearest,dd); attract+=1.0/(dd+2.0);}
            if(dd>=std::min(80,me.hp+6)) continue;
            Pos a{u%n,u/n};
            for(int k=0;k<4;k++) {Pos b=move(a,Dir(k));if(!inside(b))continue;int v=id(b);if(!block[v]&&dist[v]<0){dist[v]=dd+1;que.push(v);}}
        }
        double score=0;
        // Check whether the new head can still reach the tail of its own body.
        // A route to the tail is a useful escape condition for long snakes.
        bool tailReach=false;
        if(me.length()>3 && inside(me.body.back())){
            std::vector<unsigned char> seen(N,0), occupied(N,0);
            for(int i=0;i<me.length()-1;i++) if(inside(me.body[i])) occupied[id(me.body[i])]=1;
            occupied[start]=0;
            std::queue<int> tq;tq.push(start);seen[start]=1;
            int tail=id(me.body.back());
            while(!tq.empty()){
                int u=tq.front();tq.pop();if(u==tail){tailReach=true;break;}
                Pos a{u%n,u/n};
                for(int k=0;k<4;k++){Pos b=move(a,Dir(k));if(!inside(b))continue;int v=id(b);
                    if(!seen[v]&&!enemy[v]&&!occupied[v]&&s.is_land(b)&&!s.is_wall(b)){seen[v]=1;tq.push(v);}
                }
            }
        }else tailReach=true;
        if(danger[start]) score-=10000;
        if(!tailReach && me.length()>6)score-=65;
        if(exits==0) score-=10000;
        if(exits==1) score-=35;
        if(food[start]) score+=20+std::max(0,50-me.hp)*2;
        score+=std::min(area,150)*0.50;
        if(area<me.length()+5)score-=200;
        if(nearest<9999) score+=65.0/(nearest+1.5)+std::min(15.0,attract*5);
        else score-=80;
        if(nearest>=me.hp-3)score-=90;
        if(d==me.dir)score+=0.05;
        if(score>best){best=score;answer=d;}
    }
    return answer;
}
