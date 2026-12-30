#include "snake.hpp"
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>

using namespace snake;

namespace {
constexpr int MAXSIDE = 80;
constexpr int MAXCELLS = MAXSIDE * MAXSIDE;

struct Board {
    int n, cells;
    std::array<unsigned char, MAXCELLS> land{}, item{};
    std::array<short, MAXCELLS> owner{}, index{};
    const State& s;
    const Player& me;
    int myid;
    Board(const State& st): n(st.size), cells(st.size*st.size), s(st), me(st.players[st.me]), myid(st.me) {
        owner.fill(-1);
        index.fill(-1);
        for(int y=0; y<n; ++y) for(int x=0; x<n; ++x) land[y*n+x] = s.is_land({x,y});
        for(Pos p:s.walls) if(inside(p)) land[id(p)]=0;
        for(Pos p:s.food) if(inside(p)) item[id(p)]=1;
        for(Pos p:s.neutral) if(inside(p)) item[id(p)]=1;
        for(const Player& p:s.players) if(p.alive)
            for(int i=0;i<p.length();++i) if(inside(p.body[i])) {
                owner[id(p.body[i])] = p.id;
                index[id(p.body[i])] = i;
            }
    }
    bool inside(Pos p) const {return p.x>=0&&p.y>=0&&p.x<n&&p.y<n;}
    int id(Pos p) const {return p.y*n+p.x;}
    Pos pos(int v) const {return {v%n,v/n};}
    bool legal_dir(Dir d) const {
        if(me.length()>1 && move(me.head(),d)==me.body[1]) return false;
        Pos h=move(me.head(),d);
        return inside(h)&&land[id(h)];
    }
    bool can_enter(int v) const {
        int o=owner[v];
        if(o<0) return true;
        const Player& p=s.players[o];
        if(index[v]!=p.length()-1) return false;
        if(o==myid) return !item[v];
        return true;
    }
};

struct Forecast {
    const Board& b;
    std::array<std::array<float,MAXCELLS>,7> risk{};
    Forecast(const Board& board): b(board) {
        for(const Player& q:b.s.players) if(q.alive && q.id!=b.myid) {
            std::vector<int> path;
            expand(q,b.id(q.head()),q.dir,1,1.0f,path,
                   q.length()<b.me.length()?0.04f:1.0f);
        }
    }
    void expand(const Player& q,int cell,Dir prev,int t,float prob,std::vector<int>& path,float danger) {
        if(t>6 || prob<0.0001f) return;
        int x=cell%b.n,y=cell/b.n;
        struct Option {int cell;Dir dir;float w;};
        Option opt[3];int count=0;float sum=0;
        for(int k=0;k<4;++k) {
            Dir d=Dir(k);
            if(d==opposite(prev)) continue;
            Pos p=move({x,y},d);
            if(!b.inside(p)) continue;
            int v=b.id(p);
            if(!b.land[v]) continue;
            int o=b.owner[v];
            if(o>=0 && !(o==q.id && b.index[v]==q.length()-1 && t==1)) continue;
            if(std::find(path.begin(),path.end(),v)!=path.end()) continue;
            float w=d==prev?1.6f:1.0f;
            if(b.item[v]) w*=4.0f;
            opt[count++]={v,d,w};sum+=w;
        }
        for(int i=0;i<count;++i) {
            float p=prob*opt[i].w/sum;
            risk[t][opt[i].cell]+=p*danger;
            path.push_back(opt[i].cell);
            expand(q,opt[i].cell,opt[i].dir,t+1,p,path,danger);
            path.pop_back();
        }
    }
};

double future_path(const Board& b,const Forecast& forecast,int cell,Dir dir,
                   const std::vector<int>& body,std::vector<int>& eaten,int t) {
    double penalty=std::min(1.0f,forecast.risk[t][cell]) *
                   (t==1?300.0:t==2?125.0:t==3?60.0:t==4?25.0:t==5?12.0:6.0);
    if(t>=6) return -penalty;
    double best=-1e10;
    int x=cell%b.n,y=cell/b.n;
    for(int k=0;k<4;++k) {
        Dir d=Dir(k);
        if(d==opposite(dir)) continue;
        Pos p=move({x,y},d);
        if(!b.inside(p)) continue;
        int v=b.id(p);
        if(!b.land[v]) continue;
        bool item=b.item[v] && std::find(eaten.begin(),eaten.end(),v)==eaten.end();
        int o=b.owner[v];
        if(o>=0 && o!=b.myid) continue;
        bool clash=false;
        for(int i=0;i<int(body.size())-(item?0:1);++i) if(body[i]==v) {clash=true;break;}
        if(clash) continue;
        std::vector<int> next;
        next.reserve(body.size()+1);
        next.push_back(v);
        next.insert(next.end(),body.begin(),body.end()-(item?0:1));
        if(item) eaten.push_back(v);
        double val=future_path(b,forecast,v,d,next,eaten,t+1);
        if(item) eaten.pop_back();
        best=std::max(best,val);
    }
    if(best< -1e9) best=-125.0+15.0*t;
    return best-penalty;
}

double evaluate(const Board& b,const Forecast& forecast, Dir d) {
    const State& s=b.s;
    const Player& me=b.me;
    Pos nh=move(me.head(),d);
    int start=b.id(nh);
    if(!b.can_enter(start)) return -1e12;
    const bool eats=b.item[start];
    int newlen=me.length()+(eats?1:0);

    double score=0;
    if(b.owner[start]>=0 && b.owner[start]!=me.id) score-=30.0;
    if(s.players.size()==2) {
        const Player& q=s.players[1-me.id];
        if(q.alive && q.length()>=me.length()) {
            int md=std::abs(q.head().x-nh.x)+std::abs(q.head().y-nh.y);
            if(md<8) score-=2.5*(8-md);
        }
    }

    std::vector<int> own;
    own.reserve(me.length()+1);
    own.push_back(start);
    for(int i=0;i<me.length()-(eats?0:1);++i) own.push_back(b.id(me.body[i]));
    std::vector<int> eaten;
    if(eats) eaten.push_back(start);
    score+=future_path(b,forecast,start,d,own,eaten,1);

    std::array<unsigned char,MAXCELLS> open{};
    for(int v=0;v<b.cells;++v) {
        if(!b.land[v]) continue;
        int o=b.owner[v];
        if(o<0 || v==start) {open[v]=1;continue;}
        const Player& p=s.players[o];
        if(b.index[v]==p.length()-1 && (o!=me.id || !eats) && b.can_enter(v)) open[v]=1;
    }
    open[b.id(me.head())]=0;
    open[start]=1;

    std::array<short,MAXCELLS> dist;
    dist.fill(-1);
    std::array<short,MAXCELLS> que;
    int front=0,back=0;
    dist[start]=0;que[back++]=start;
    double target=-1e9;
    int reachable=0;
    int tail=b.id(me.body.back());
    bool tail_connection=false;
    int nearby=0;
    while(front<back) {
        int v=que[front++];
        int steps=dist[v];
        ++reachable;
        if(v==tail) tail_connection=true;
        if(steps==1) ++nearby;
        if(b.item[v]) {
            int enemyDist=1000;
            Pos p=b.pos(v);
            for(const Player& q:s.players) if(q.alive && q.id!=me.id)
                enemyDist=std::min(enemyDist,std::abs(q.head().x-p.x)+std::abs(q.head().y-p.y));
            double race=enemyDist==1000?0:std::max(-7.0,std::min(6.0,0.85*(enemyDist-steps-1)));
            double val=35.0-2.6*steps+race;
            if(steps==0) val+=7;
            target=std::max(target,val);
        }
        int x=v%b.n,y=v/b.n;
        auto add=[&](int u) { if(open[u] && dist[u]<0) {dist[u]=steps+1;que[back++]=u;} };
        if(y>0) add(v-b.n);
        if(x+1<b.n) add(v+1);
        if(y+1<b.n) add(v+b.n);
        if(x>0) add(v-1);
    }
    if(target > -1e8) score+=target*0.75;
    else score-=18;
    int desired=std::min(b.cells, newlen+6);
    if(reachable<desired) score-=std::min(90.0,3.0*(desired-reachable));
    score+=std::min(reachable,desired)*0.09;
    if(tail_connection) score+=3.0;
    if(nearby<=1) score-=4.0;
    if(me.hp<20 && target> -1e8) score+=std::max(0.0,18.0-1.4*(35.0-target));
    if(d==me.dir) score+=0.12;
    return score;
}
}

Dir decide(const State& s) {
    if(s.me<0 || s.me>=int(s.players.size()) || !s.players[s.me].alive ||
       s.size<1 || s.size>MAXSIDE) return RIGHT;
    Board b(s);
    Forecast forecast(b);
    Dir best=s.players[s.me].dir;
    double value=-1e15;
    for(int k=0;k<4;++k) {
        Dir d=Dir(k);
        if(!b.legal_dir(d)) continue;
        double v=evaluate(b,forecast,d);
        if(v>value) {value=v;best=d;}
    }
    return best;
}
