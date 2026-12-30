#include "snake.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <deque>
#include <limits>
#include <queue>
#include <vector>
using namespace snake;

namespace {
struct Grid {
    const State& s; int n, sz, me, mylen;
    std::vector<unsigned char> land, food;
    std::vector<int> owner, release;
    std::vector<int> foods;
    std::array<std::vector<float>, 5> danger;
    std::vector<int> dangerDist;
    std::array<std::vector<int>, 8> distEnemy;
    std::array<int, 8> nearestEnemyFood{};
    std::vector<std::array<int,4>> adj;
    Grid(const State& state):s(state),n(state.size),sz(n*n),me(state.me),mylen(state.players[state.me].length()),land(sz),food(sz),owner(sz,-1),release(sz),dangerDist(sz,100000),adj(sz) {
        for (int y=0;y<n;y++) for (int x=0;x<n;x++) {
            int k=y*n+x; land[k]=s.is_land({x,y});
            adj[k] = {y>0?k-n:-1, x+1<n?k+1:-1, y+1<n?k+n:-1, x>0?k-1:-1};
        }
        for (Pos p:s.walls) if (inside(p)) land[id(p)]=0;
        for (Pos p:s.food) if (inside(p) && !food[id(p)]) {food[id(p)]=1;foods.push_back(id(p));}
        for (Pos p:s.neutral) if (inside(p) && !food[id(p)]) {food[id(p)]=1;foods.push_back(id(p));}
        for (const Player& p:s.players) if (p.alive) for (int i=0;i<p.length();i++) {
            int k=id(p.body[i]); if(k<0||k>=sz) continue;
            owner[k]=p.id; release[k]=p.length()-i;
        }
        for(auto& d:danger) d.assign(sz,0.f);
        for(auto& v:distEnemy) v.clear();
        nearestEnemyFood.fill(100000);
    }
    bool inside(Pos p) const {return p.x>=0 && p.x<n && p.y>=0 && p.y<n;}
    int id(Pos p) const {return p.y*n+p.x;}
    bool valid0(int k) const {return k>=0 && k<sz && land[k];}
    // Opponent reachability in the next few turns, with old tails moving.
    void buildThreats() {
        for (const Player& p:s.players) if(p.alive && p.id!=me && p.id<8 && !p.body.empty()) {
            std::vector<unsigned char> markedState(sz*4,0),markedCell(sz,0);
            std::vector<int> cur{ id(p.head())*4+int(p.dir) },nxt, cells;
            for(int t=1;t<=4;t++) {
                nxt.clear();cells.clear();
                for(int state:cur) {
                    int k=state/4,d=state%4;
                    for(int nd=0;nd<4;nd++) if(nd!=((d+2)&3)) {
                        int v=adj[k][nd];
                        if(!valid0(v) || (owner[v]>=0 && (release[v]>t || (t==1 && food[v])))) continue;
                        int z=v*4+nd;
                        if(!markedState[z]) {markedState[z]=1;nxt.push_back(z);}
                        if(!markedCell[v]) {markedCell[v]=1;cells.push_back(v);}
                    }
                }
                int gap=p.length()-mylen;
                float strength=gap>=0 ? 1.f : (gap>=-1 && t>=3 ? .4f : 0.f);
                if(strength>0) for(int k:cells) danger[t][k]+=strength;
                for(int z:nxt) markedState[z]=0;
                for(int k:cells) markedCell[k]=0;
                cur.swap(nxt);
            }
            // Earliest possible approach, also used to judge competition for food.
            auto& dist=distEnemy[p.id]; dist.assign(sz,100000);
            std::vector<int> q(sz); int a=0,b=0, h=id(p.head()); dist[h]=0; q[b++]=h;
            while(a<b) {
                int u=q[a++], t=dist[u];
                if(sz>2500 && t>=80) continue;
                for(int d=0;d<4;d++) {
                    if(t==0 && d==((int(p.dir)+2)&3)) continue;
                    int v=adj[u][d]; if(!valid0(v) || dist[v]<=t+1) continue;
                    if(owner[v]>=0 && release[v]>t+1) continue;
                    dist[v]=t+1; q[b++]=v;
                }
            }
            for(int k=0;k<sz;k++) {
                if(p.length()>=mylen) dangerDist[k]=std::min(dangerDist[k],dist[k]);
                if(food[k]) nearestEnemyFood[p.id]=std::min(nearestEnemyFood[p.id],dist[k]);
            }
        }
    }
    // Can this opponent keep its old tail by growing on this turn?
    bool mayKeepTail(const Player& p) const {
        int h=id(p.head());
        for(int d=0;d<4;d++) if(d!=((int(p.dir)+2)&3)) {
            int v=adj[h][d];
            if(valid0(v) && food[v] && (owner[v]<0 || release[v]<=1)) return true;
        }
        return false;
    }
};

struct FillInfo { int area=0, exits=0; bool tail=false; };
// After a proposed path, measure the connected open space and tail access.
FillInfo measure(const Grid& g, const std::vector<int>& body, int elapsed) {
    FillInfo z;
    if(body.empty()) return z;
    std::vector<unsigned char> block(g.sz,0), seen(g.sz,0);
    for(int i=1;i+1<(int)body.size();i++) block[body[i]]=1;
    for(const Player& p:g.s.players) if(p.alive && p.id!=g.me) {
        for(int i=0;i<p.length();i++) {
            int k=g.id(p.body[i]);
            if(p.length()-i+1>elapsed) block[k]=1;
        }
    }
    int h=body.front(), tail=body.back();
    for(int d=0;d<4;d++) { int v=g.adj[h][d]; if(g.valid0(v) && !block[v]) z.exits++; }
    std::vector<int> q(g.sz); int a=0,b=0; q[b++]=h;seen[h]=1;
    while(a<b) {
        int u=q[a++]; z.area++; if(u==tail) z.tail=true;
        for(int d=0;d<4;d++) {int v=g.adj[u][d]; if(g.valid0(v) && !block[v] && !seen[v]) {seen[v]=1;q[b++]=v;}}
    }
    return z;
}
// Check that a chosen position has a collision-free continuation, accounting
// for body movement and unavoidable growth. Threats are exact for short horizons.
struct Escape {
    const Grid& g;
    int nodes=0, maxNodes=1600;
    std::vector<int> body;
    std::vector<unsigned char> occupied;
    std::vector<unsigned short> eaten;
    Escape(const Grid& gg,const std::vector<int>& initial):g(gg),body(initial),occupied(g.sz,0),eaten(g.sz,0) {
        for(int k:body) occupied[k]=1;
        if(g.food[body.front()]) eaten[body.front()]=1;
    }
    int dfs(int dir,int depth,int horizon,int hp) {
        if(depth>=horizon) return 1;
        if(++nodes>maxNodes) return 1; // Unknown is not treated as a proven trap.
        int h=body.front();
        struct Move { int k,d,quality; } opts[3]; int count=0;
        for(int d=0;d<4;d++) if(d!=((dir+2)&3)) {
            int v=g.adj[h][d]; if(!g.valid0(v)) continue;
            bool grows=g.food[v]!=0 && !eaten[v];
            if(!grows && hp<=1) continue;
            if(occupied[v] && !(v==body.back() && !grows)) continue;
            if(g.owner[v]>=0 && g.owner[v]!=g.me && g.release[v]+std::min(4,depth+1)>depth+1) continue;
            int degree=0;
            for(int j=0;j<4;j++) {
                int w=g.adj[v][j];
                if(g.valid0(w) && w!=h && (!occupied[w] || w==body.back())) degree++;
            }
            int threat=depth+1<=4 ? int(g.danger[depth+1][v]*10) : 0;
            opts[count++]={v,d,degree*3-threat};
        }
        std::sort(opts,opts+count,[](const Move& a,const Move& b){return a.quality>b.quality;});
        for(int i=0;i<count;i++) {
            int v=opts[i].k, tail=body.back(); bool grows=g.food[v]!=0 && !eaten[v];
            if(!grows) { occupied[tail]=0;body.pop_back(); } else eaten[v]++;
            body.insert(body.begin(),v); occupied[v]=1;
            int good=dfs(opts[i].d,depth+1,horizon,grows?100:hp-1);
            body.erase(body.begin()); occupied[v]=0;
            if(!grows) {body.push_back(tail);occupied[tail]=1;} else eaten[v]--;
            if(good) return 1;
        }
        return 0;
    }
};
float safetyPenalty(const FillInfo& f, int len) {
    if(f.exits==0) return 110.f;
    float p=0;
    if(f.exits==1) p+=2.0f;
    if(!f.tail) {
        p+=7.f;
        if(f.area<len+3) p+=16.f + .5f*std::min(25,len+3-f.area);
        else if(f.area<len*2) p+=3.f;
    } else {
        int threshold=std::max(5,std::min(16,len/3));
        if(f.area<threshold) p+=(threshold-f.area)*.8f;
    }
    return p;
}

struct Search {
    const Grid& g; int first, initialGrow;
    std::vector<int> dist, parent, growth, hp;
    std::vector<float> risk;
    Search(const Grid& grid,int v,int grow):g(grid),first(v),initialGrow(grow),dist(g.sz,100000),parent(g.sz,-1),growth(g.sz,0),hp(g.sz,0),risk(g.sz,1e9f) {}
    void run() {
        std::vector<int> q(g.sz); int a=0,b=0;
        dist[first]=1; parent[first]=-1; growth[first]=initialGrow;
        hp[first]=initialGrow?100:g.s.players[g.me].hp-1;
        risk[first]=0; q[b++]=first;
        const int horizon=std::min(g.sz>2500?80:150,g.s.limit-g.s.turn);
        while(a<b) {
            int u=q[a++], t=dist[u];
            if(t>=horizon) continue;
            for(int d=0;d<4;d++) {
                int v=g.adj[u][d], nt=t+1;
                if(!g.valid0(v)) continue;
                int ng=growth[u]+(g.food[v]?1:0);
                if(g.owner[v]>=0) {
                    int freeAt=g.release[v]+(g.owner[v]==g.me?ng:1);
                    if(freeAt>nt) continue;
                }
                if(!g.food[v] && hp[u]<=1) continue;
                int nh=g.food[v]?100:hp[u]-1;
                float nr=risk[u];
                if(nt==2) nr+=3.0f*g.danger[2][v];
                if(nt==3) nr+=1.35f*g.danger[3][v];
                if(nt==4) nr+=.55f*g.danger[4][v];
                if(dist[v]>nt) {
                    dist[v]=nt; parent[v]=u; growth[v]=ng; hp[v]=nh; risk[v]=nr; q[b++]=v;
                } else if(dist[v]==nt && (nr+0.15f*ng<risk[v]+0.15f*growth[v])) {
                    parent[v]=u; growth[v]=ng; hp[v]=nh; risk[v]=nr;
                }
            }
        }
    }
    bool makeBody(int goal, std::vector<int>& body) const {
        std::vector<int> path;
        int u=goal;
        while(u>=0) {path.push_back(u);u=parent[u]; if((int)path.size()>g.sz) return false;}
        std::reverse(path.begin(),path.end());
        body.clear(); for(Pos p:g.s.players[g.me].body) body.push_back(g.id(p));
        for(int k:path) {
            bool grows=g.food[k];
            if(!grows) body.pop_back();
            for(int z:body) if(z==k) return false;
            body.insert(body.begin(),k);
        }
        return true;
    }
};

// A local simultaneous-move search for close two-snake interactions.  It
// evolves both bodies and growth exactly, while treating distant teams as
// slowly vacating obstacles. The opponent chooses its most damaging safe move.
struct Tactical {
    const Grid& g;
    const Player& a0; const Player& b0;
    std::vector<int> a,b; // tail to head
    std::vector<unsigned char> oa,ob,used;
    int nodes=0, maxNodes=8000;
    std::chrono::steady_clock::time_point deadline;
    bool aborted=false;
    Tactical(const Grid& gg, const Player& aa, const Player& bb,
             std::chrono::steady_clock::time_point dl):g(gg),a0(aa),b0(bb),oa(g.sz),ob(g.sz),used(g.sz),deadline(dl) {
        for(auto it=aa.body.rbegin();it!=aa.body.rend();++it) {int k=g.id(*it); a.push_back(k);oa[k]=1;}
        for(auto it=bb.body.rbegin();it!=bb.body.rend();++it) {int k=g.id(*it); b.push_back(k);ob[k]=1;}
    }
    bool fruit(int k) const {return g.food[k] && !used[k];}
    bool other(int k,int depth) const {
        if(depth==0) return false;
        int o=g.owner[k];
        return o>=0 && o!=a0.id && o!=b0.id && g.release[k]+std::min(depth-1,3)>depth;
    }
    bool bodyHit(int k,const std::vector<int>& x,const std::vector<unsigned char>& ox,bool grows) const {
        return ox[k] && !(k==x.front() && !grows);
    }
    // Return a signed final-state estimate, in units suitable for root scoring.
    float evaluate(int depth,int hpa,int hpb) {
        int h=a.back(), e=b.back();
        std::vector<int> dist(g.sz,-1),q(g.sz); int rd=0,wr=0;
        dist[h]=0;q[wr++]=h;
        int area=0, closeFood=99, territory=0; bool tail=false;
        while(rd<wr && area<130) {
            int u=q[rd++],du=dist[u]; area++;
            if(u==a.front()) tail=true;
            if(fruit(u)) closeFood=std::min(closeFood,du);
            int md=std::abs(u/g.n-e/g.n)+std::abs(u%g.n-e%g.n);
            if(du<md) territory++;
            for(int d=0;d<4;d++) {
                int v=g.adj[u][d]; if(!g.valid0(v) || dist[v]>=0 || other(v,depth+du+1)) continue;
                if((oa[v] && v!=a.front()) || (ob[v] && v!=b.front())) continue;
                dist[v]=du+1;q[wr++]=v;
            }
        }
        int options=0;
        for(int d=0;d<4;d++) {
            int v=g.adj[h][d]; if(!g.valid0(v)) continue;
            bool ga=fruit(v);
            if(bodyHit(v,a,oa,ga) || bodyHit(v,b,ob,false) || other(v,depth+1)) continue;
            options++;
        }
        float score=0;
        if(options==0) score-=90;
        else if(options==1) score-=6;
        if(!tail) {
            score-=5;
            if(area<(int)a.size()+3) score-=25;
        }
        score+=.38f*std::sqrt(float(territory));
        score+=.08f*std::min(area,80);
        if(closeFood<99) score+=7.f/(closeFood+3.f);
        score+=.4f*(int(a.size())-int(a0.length()));
        if(hpa<12) score-=(12-hpa)*1.5f;
        return score;
    }
    float choose(int da,int db,int depth,int left,int hpa,int hpb,float alpha,float beta) {
        if((++nodes & 31)==0 && std::chrono::steady_clock::now()>=deadline) {aborted=true;return 0;}
        if(nodes>maxNodes) {aborted=true;return 0;}
        if(left==0) return evaluate(depth,hpa,hpb);
        float best=-1e8f;
        for(int ad=0;ad<4;ad++) if(ad!=((da+2)&3)) {
            float v=one(ad,db,depth,left,hpa,hpb,alpha,beta);
            if(aborted) return 0;
            if(v>best) best=v;
            alpha=std::max(alpha,best); if(alpha>=beta) break;
        }
        return best;
    }
    float one(int ad,int db,int depth,int left,int hpa,int hpb,float alpha,float beta) {
        int ah=a.back(),bh=b.back();
        int av=g.adj[ah][ad];
        bool ga=g.valid0(av) && fruit(av);
        if(!g.valid0(av) || (!ga && hpa<=1) || other(av,depth+1)) return -1000.f+depth;
        bool uncertainA=false;
        if(depth==0 && g.owner[av]>=0 && g.owner[av]!=a0.id && g.owner[av]!=b0.id && g.release[av]==1) {
            const Player& q=g.s.players[g.owner[av]]; uncertainA=g.mayKeepTail(q);
        }
        float worst=1e8f;
        for(int bd=0;bd<4;bd++) if(bd!=((db+2)&3)) {
            int bv=g.adj[bh][bd];
            bool gb=g.valid0(bv) && fruit(bv);
            bool deadA=bodyHit(av,a,oa,ga);
            bool deadB=!g.valid0(bv) || (!gb && hpb<=1) || (g.valid0(bv) && other(bv,depth+1));
            if(!g.valid0(bv)) deadA=deadA || bodyHit(av,b,ob,false);
            if(g.valid0(bv)) {
                deadA=deadA || bodyHit(av,b,ob,gb);
                deadB=deadB || bodyHit(bv,a,oa,ga) || bodyHit(bv,b,ob,gb);
                if(av==bv) {
                    if(a.size()<=b.size()) deadA=true;
                    if(b.size()<=a.size()) deadB=true;
                }
            }
            float v;
            if(deadA && deadB) v=-100.f;
            else if(deadA) v=-1000.f+depth;
            else if(deadB) v=1000.f-depth;
            else {
                int at=a.front(),bt=b.front();
                if(!ga) {oa[at]=0;a.erase(a.begin());} else used[av]=1;
                if(!gb) {ob[bt]=0;b.erase(b.begin());} else used[bv]=1;
                a.push_back(av);oa[av]=1; b.push_back(bv);ob[bv]=1;
                v=choose(ad,bd,depth+1,left-1,ga?100:hpa-1,gb?100:hpb-1,alpha,beta);
                a.pop_back();oa[av]=0; b.pop_back();ob[bv]=0;
                if(!ga) {a.insert(a.begin(),at);oa[at]=1;} else used[av]=0;
                if(!gb) {b.insert(b.begin(),bt);ob[bt]=1;} else used[bv]=0;
                if(aborted) return 0;
            }
            if(uncertainA) v-=30.f;
            worst=std::min(worst,v); beta=std::min(beta,worst);
            if(beta<=alpha) break;
        }
        return worst;
    }
};
}

Dir decide(const State& s) {
    if(s.me<0 || s.me>=(int)s.players.size() || !s.players[s.me].alive || s.players[s.me].body.empty()) return UP;
    auto decisionStart=std::chrono::steady_clock::now();
    const Player& me=s.players[s.me]; Grid g(s); g.buildThreats();
    int head=g.id(me.head());
    std::array<bool,8> keep{};
    for(const Player& p:s.players) if(p.alive && p.id!=s.me && p.id<8) keep[p.id]=g.mayKeepTail(p);
    float best=-1e9f; Dir bestDir=me.dir;
    std::array<float,4> scores; scores.fill(-1e9f);
    for(int d=0;d<4;d++) {
        if(d==((int(me.dir)+2)&3)) continue;
        int v=g.adj[head][d];
        if(!g.valid0(v)) continue;
        int occ=g.owner[v], rel=g.release[v];
        bool grows=g.food[v]!=0;
        if(occ>=0 && rel>1) continue;
        if(occ==s.me && grows) continue;
        if(me.hp<=1 && !grows) continue;
        float immediate=0;
        if(occ>=0 && occ!=s.me && occ<8 && keep[occ]) immediate-=35.f;
        immediate-=45.f*g.danger[1][v];
        // Favor a move that still has multiple exits after the opponents react.
        int exits=0, safeExits=0, bestNextExits=0;
        for(int nd=0;nd<4;nd++) {
            int w=g.adj[v][nd]; if(!g.valid0(w) || w==head) continue;
            int ng=(grows?1:0)+(g.food[w]?1:0);
            if(g.owner[w]>=0 && g.release[w]+(g.owner[w]==s.me?ng:1)>2) continue;
            if(!g.food[w] && (grows?100:me.hp-1)<=1) continue;
            exits++; if(g.danger[2][w]<.5f) safeExits++;
            int branches=0;
            for(int nd2=0;nd2<4;nd2++) {
                int z=g.adj[w][nd2];
                if(!g.valid0(z) || z==v || z==head) continue;
                int ng2=ng+(g.food[z]?1:0);
                if(g.owner[z]>=0 && g.release[z]+(g.owner[z]==s.me?ng2:1)>3) continue;
                if(g.danger[3][z]<1.f) branches++;
            }
            bestNextExits=std::max(bestNextExits,branches);
        }
        if(exits==0) immediate-=1000.f;
        else if(bestNextExits==0) immediate-=100.f;
        else if(safeExits==0) immediate-=8.f;
        else if(safeExits==1) immediate-=1.5f;
        Search search(g,v,grows); search.run();
        std::vector<int> firstbody; if(!search.makeBody(v,firstbody)) continue;
        FillInfo local=measure(g,firstbody,1);
        float localPenalty=safetyPenalty(local,(int)firstbody.size());
        Escape escape(g,firstbody);
        if(!escape.dfs(d,1,14,grows?100:me.hp-1)) localPenalty+=150.f;
        // Select promising foods by distance and tactical risk, then verify each route.
        struct Item { float priority; int k; };
        std::vector<Item> targets;
        for(int k:g.foods) if(search.dist[k]<100000) {
            int t=search.dist[k], gc=search.growth[k];
            float gain=s.players.size()==2 ? std::sqrt(float(gc)) : float(gc);
            float pri=60.f*gain/(t+3.f)-search.risk[k]*.3f;
            // A food the opponent can reach first may already be gone.
            for(const Player& p:s.players) if(p.alive && p.id!=s.me && p.id<8 && !g.distEnemy[p.id].empty()) {
                int ed=g.distEnemy[p.id][k];
                if(ed<=t && ed<=g.nearestEnemyFood[p.id]+2) {
                    float factor=ed+2<t ? .68f : .83f;
                    pri*=std::sqrt(factor);
                }
            }
            targets.push_back({pri,k});
        }
        std::sort(targets.begin(),targets.end(),[](const Item& a,const Item& b){return a.priority>b.priority;});
        float goalBest=-100.f;
        int tested=0;
        for(const auto& item:targets) {
            if(tested>=(g.sz>2500?4:7)) break;
            int k=item.k,t=search.dist[k];
            std::vector<int> b; if(!search.makeBody(k,b)) continue;
            tested++;
            FillInfo f=measure(g,b,t);
            float score=item.priority-search.risk[k]*.5f - safetyPenalty(f,(int)b.size());
            // A tiny preference for a position from which more food is close.
            float chain=0;
            for(int j:g.foods) if(j!=k && search.dist[j]>t) {
                int md=std::abs(j/g.n-k/g.n)+std::abs(j%g.n-k%g.n);
                chain=std::max(chain,8.f/(md+3.f));
            }
            score+=chain;
            if(score>goalBest) goalBest=score;
        }
        // Discount moves that surrender a disproportionate share of reachable
        // territory to an equal or longer opponent. Dynamic body release is
        // considered by each side's breadth-first search.
        double territory=0;
        const auto& md=search.dist;
        for(int k=0;k<g.sz;k++) if(md[k]<100000 && md[k]<=35) {
            int ed=g.dangerDist[k];
            if(md[k]<ed) territory+=1.;
            else if(md[k]==ed) territory+=.3;
        }
        // When food routes are dangerous, follow open space and the moving tail.
        float fallback=-2.f;
        if(local.tail) fallback+=1.f;
        fallback+=std::min(local.area,120)*.006f;
        if(me.hp<20) fallback-=(20-me.hp)*.6f;
        float value=immediate-localPenalty+std::max(goalBest,fallback);
        value+=float((s.players.size()==2 ? .45 : .15)*std::sqrt(territory));
        if(d==int(me.dir)) value+=.015f;
        scores[d]=value;
        if(value>best) {best=value;bestDir=Dir(d);}
    }
    // The search is only useful when heads can interact before the horizon.
    const Player* opponent=nullptr; int nearest=100000;
    for(const Player& p:s.players) if(p.alive && p.id!=s.me) {
        int dis=std::abs(p.head().x-me.head().x)+std::abs(p.head().y-me.head().y);
        if(dis<nearest) {nearest=dis;opponent=&p;}
    }
    if(opponent && nearest<=9) {
        Tactical fight(g,me,*opponent,decisionStart+std::chrono::microseconds(4200));
        std::array<float,4> tactical; tactical.fill(-1e8f);
        // Search all candidates completely before changing the baseline choice.
        for(int d=0;d<4;d++) if(scores[d]>-1e8f) {
            tactical[d]=fight.one(d,int(opponent->dir),0,5,me.hp,opponent->hp,-1e7f,1e7f);
            if(fight.aborted) break;
        }
        if(!fight.aborted) {
            float top=-1e9f;
            for(int d=0;d<4;d++) if(scores[d]>-1e8f) {
                float t=tactical[d], adjustment;
                if(t<-900) adjustment=-200.f;
                else if(t<-50) adjustment=-80.f;
                else if(t>900) adjustment=(s.players.size()==2 ? 100.f : 3.f);
                else adjustment=t*.8f;
                float v=scores[d]+adjustment;
                if(v>top) {top=v;bestDir=Dir(d);}
            }
        }
    }
    return bestDir;
}































