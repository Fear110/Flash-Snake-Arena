#include "snake.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

// Mini Legion controller, C++17.
// Compact, 1-based floor indices use cell zero for walls and ocean.
// Every decision starts from the public frame, including after a restart.
// Full simultaneous maximin in duels, route search and local combat in FFA.
// Search timers use steady wall time and reserve room for the SDK and output.
namespace astra {
using namespace snake;
using Clock = std::chrono::steady_clock;
using namespace std;
constexpr int M=10005, P=8, INF=30000, WIN=1000000, BIG=2000000;
int N, L, num, us, alive, leftTurns, live[P], limit, turn;
int cell[M], adj[M][4], posx[M], posy[M], center[M];
bool apple[M];
int food[M], nf;
int head[P], hp[P], len[P], face[P];
struct Piece { short who,stamp; };
Piece pieces[M];
int releaseAt[M];
Clock::time_point t0;
double elapsed() {return chrono::duration<double,milli>(Clock::now()-t0).count();}
inline int dist(int a,int b) {
    return abs(posx[a]-posx[b])+abs(posy[a]-posy[b]);
}
inline int id(Pos p){return cell[p.x+p.y*N];}
inline int release(int x) {
    return pieces[x].stamp+len[pieces[x].who];
}
// Body timestamps keep their release order when a growth delays the whole tail.
void load(const State &s) {
    t0=Clock::now(); N=s.size; L=0; num=int(s.players.size()); us=s.me;
    turn=s.turn; limit=s.limit; leftTurns=limit-turn;
    for(int y=0;y<N;++y)for(int x=0;x<N;++x)cell[y*N+x]=s.land[y][x]=='1';
    for(auto w:s.walls)cell[w.y*N+w.x]=0;
    for(int i=0;i<N*N;++i)if(cell[i]) {
        cell[i]=++L; posx[L]=i%N;posy[L]=i/N;
    }
    for(int i=1;i<=L;++i) {
        int x=posx[i],y=posy[i],a=x+y*N;
        auto &v=adj[i];v[0]=y?cell[a-N]:0;v[1]=x+1<N?cell[a+1]:0;
        v[2]=y+1<N?cell[a+N]:0;v[3]=x?cell[a-1]:0;
        center[i]=100-(abs(x*2-N+1)+abs(y*2-N+1))*50/N;
        pieces[i]={0,-1024}; apple[i]=false;
    }
    pieces[0]={0,1024}; nf=0;
    for(auto p:s.food) apple[food[nf++]=id(p)]=true;
    for(auto p:s.neutral)apple[food[nf++]=id(p)]=true;
    alive=0;
    for(auto &p:s.players) {
        int j=p.id;len[j]=p.length();hp[j]=p.hp;face[j]=int(p.dir);head[j]=0;
        if(!p.alive)continue;
        head[j]=id(p.head()); live[alive++]=j;
        for(int i=0;i<len[j];i++) {
            int z=id(p.body[i]);
            pieces[z]={short(j),short(-i)};
        }
    }
    for(int i=0;i<=L;++i) releaseAt[i]=release(i);
}
struct Action {
    int x, d, priority;
};
struct Moves {
    int n;
    Action m[4];
    void insert(int x,int d,int pr) {
        int j=n++;
        for(;j&&m[j-1].priority<pr;--j)m[j]=m[j-1];
        m[j]={x,d,pr};
    }
};
inline Moves moves(int p,int t,int preferred=-1) {
    Moves r; r.n=0;
    int h=head[p];
    for(int d=0;d<4;++d) {
        int x=adj[h][d]; if(release(x)>t+1||(!apple[x]&&hp[p]<=1))continue;
        int n=0;
        for(int y:adj[x])n+=(release(y)<=t+2);
        int pr=(preferred==d)*10000+apple[x]*500+120*n+center[x]+(face[p]==d)*8;
        r.insert(x,d,pr);
    }
    return r;
}

// Iterative-deepening duel search. Flood both heads concurrently, so a route
// through a square that the rival controls cannot yield a second territory.
namespace two {
int a,b,nodes,budgetNodes,rbdir,lastbest[32][2];
bool abortSearch;
double deadline;
int bfsQ[M],depthLimit;
short owner[M],level[M];
struct Reach {
    int area, exits, safe, early, foodPts, nearFood, second, tail, wide;
};
inline int position(const Reach &r,int p,int other,int t){
    int l=len[p], area=r.area;
    int score=area*740/max(30,min(L-l-len[other]+8,300));
    score+=min(40,area)*6+min(26,r.early)*8+min(15,r.wide)*5;
    score+=center[head[p]]/2+r.exits*20+r.safe*23;
    if(!r.safe)score-=600;
    else if(r.safe==1)score-=90;
    if(r.exits==1)score-=48;
    int risk=0;
    if(area<l+7) {
        risk=(l+7-area)*44;
        if(area<=l)risk+=min(3400,140*(l+1-area));
        if(r.tail>0)risk=risk/(r.tail>=2?5:3);
        else if(area<l)risk+=470;
        if(area<7)risk+=110*(7-area);
        if(area>=leftTurns-t)risk/=4;
    }
    bool ahead=len[p]>len[other];
    score-=risk*(ahead?12:10)/10;
    score+=min(670,r.foodPts)+4050/(r.nearFood+4)+1600/(r.second+5);
    if(hp[p]<40&&hp[p]<=leftTurns-t) {
        score-=max(0,37-hp[p])*6;
        if(r.nearFood>hp[p])score-=min(2100,(40-hp[p])*65);
        if(hp[p]<=8&&r.nearFood>hp[p])score-=3400;
    }
    return score;
}
inline int evaluate(int t) {
    int la=len[a],lb=len[b],diff=la-lb;
    int first=diff>=0?a:b,second=first==a?b:a;
    memset(owner,0xff,(L+1)*sizeof(short)); owner[0]=P;
    int f=head[first],s=head[second];bfsQ[0]=f;bfsQ[1]=s;
    owner[f]=first;owner[s]=second;level[f]=level[s]=0;
    Reach reach[P]{};
    reach[a].nearFood=reach[b].nearFood=reach[a].second=reach[b].second=INF;
    for(int p:{a,b})for(int x:adj[head[p]]) if(release(x)<=t+1&&(hp[p]>1||apple[x]))++reach[p].exits;
    if(!reach[a].exits||!reach[b].exits) {
        if(reach[a].exits==reach[b].exits)return 0;
        return (reach[a].exits?1:-1)*(WIN-(t+1)*1000);
    }
    int back=2;
    for(int i=0;i<back;++i){
        int z=bfsQ[i],p=owner[z],d=level[z];
        if(p==P)continue;
        Reach &r=reach[p];
        if(d>0) {
            ++r.area;r.early+=d<=4;r.safe+=d==1;
            if(pieces[z].who==p&&release(z)>t)++r.tail;
            if(apple[z]){
                if(d<r.nearFood){r.second=r.nearFood;r.nearFood=d;}
                else if(d<r.second)r.second=d;
                r.foodPts+=1000/(d+3);
            }
        }
        if(d>=depthLimit)continue;
        int out=0;
        for(int x:adj[z]){
            if(owner[x]<0){
                if(release(x)>t+d+1)continue;
                owner[x]=short(p);level[x]=short(d+1);bfsQ[back++]=x;++out;
            }else if(diff==0&&owner[x]!=p&&owner[x]!=P&&level[x]==d+1){
                owner[x]=P;
                if(apple[x]){reach[a].foodPts+=390/(d+4);reach[b].foodPts+=390/(d+4);}
            }
        }
        r.wide+=out>=2;
    }
    int score=position(reach[a],a,b,t)-position(reach[b],b,a,t);
    int lengthScore=min(4,abs(diff))*625 + abs(diff)*110+(diff?680:0);
    if(num==2&&len[a]+3<len[b]&&leftTurns>35){
        // While chasing the lead, value opening a route to actual food
        // more than denying distant space that may reopen.
        score+=2200/(reach[a].nearFood+3)-1600/(reach[b].nearFood+3);
    }
    if(leftTurns-t<=30) lengthScore+=min(4,abs(diff))*(31-leftTurns+t)*60;
    return score+(diff>=0?lengthScore:-lengthScore);
}

struct Undo {
    int p,oldH,oldD,oldHP,dst;
    Piece oldPiece;
    bool grew;
    inline Undo(int player,const Action &m,int t): p(player),oldH(head[p]),oldD(face[p]),oldHP(hp[p]),dst(m.x),
                  oldPiece(pieces[dst]),grew(apple[dst]) {
        if(grew){++len[p];hp[p]=100;apple[dst]=false;}
        else --hp[p];
        head[p]=dst; face[p]=m.d;
        pieces[dst]={short(p),short(t)};
    }
    inline void undo() {
        if(grew){--len[p];apple[dst]=true;}
        pieces[dst]=oldPiece;head[p]=oldH;face[p]=oldD;hp[p]=oldHP;
    }
};
int draw;
int urgency;
inline bool tailHit(int z,int other,int dest,int t) {
    return apple[dest]&&pieces[z].who==other&&release(z)==t+1;
}
int search(int t,int depth,int alpha,int beta) {
    if(++nodes>budgetNodes||((nodes&31)==0 && elapsed()>deadline)) {
        abortSearch=true;return 0;
    }
    if(t==leftTurns)return len[a]==len[b]?draw:(len[a]>len[b]?1:-1)*(WIN-t*1000);
    if(t>=depth)return evaluate(t);
    Moves am=moves(a,t,lastbest[t][0]),bm=moves(b,t,lastbest[t][1]);
    const int mate=WIN-(t+1)*1000;
    if(!am.n||!bm.n) {
        if(t==0&&am.n)rbdir=am.m[0].d;
        return am.n==bm.n?draw:(am.n?mate:-mate);
    }
    int best=-BIG,d=-1,reply=-1;
    for(int i=0;i<am.n;++i) {
        Action u=am.m[i]; int worst=BIG,bad=-1;
        for(int j=0;j<bm.n;++j) {
            Action v=bm.m[j];int score=0;
            if(u.x==v.x)score=len[a]==len[b]?draw:len[a]>len[b]?mate:-mate;
            else if(tailHit(u.x,b,v.x,t))score=-mate;
            else if(tailHit(v.x,a,u.x,t))score=mate;
            else {
                Undo one(a,u,t+1),two(b,v,t+1);
                // Earlier pickups extend the period in which we can win
                // a contested square, especially before a length lead exists.
                int delta=urgency*(int(one.grew)-int(two.grew))*(14-min(t,13))/14;
                score=search(t+1,depth,alpha-delta,min(beta,worst)-delta)+delta;
                two.undo();one.undo();
                if(abortSearch)return 0;
            }
            if(score<worst){worst=score;bad=v.d;}
            if(worst<=alpha||worst<=-mate)break;
        }
        if(worst>best) {
            best=worst; d=u.d;reply=bad;
            if(t==0)rbdir=d;
            alpha=max(best,alpha);
            if(alpha>=beta||alpha>=mate)break;
        }
    }
    lastbest[t][0]=d;lastbest[t][1]=reply;
    return best;
}
Dir choose(int foe) {
    a=us;b=foe;nodes=0;budgetNodes=8500;
    deadline=turn?3.55:40;
    if(turn==0)budgetNodes*=8;
    abortSearch=false;
    depthLimit=min(L, max(22,min(90,max(len[a],len[b])+7)));
    memset(lastbest,-1,sizeof(lastbest));
    rbdir=face[a]; int decision=rbdir;
    urgency=num==2&&len[a]<len[b]?275:0;
    draw=-480;
    for(int dep=1;dep<=min(28,leftTurns);++dep) {
        int v=search(0,dep,-BIG,BIG);
        if(abortSearch)break;
        decision=rbdir;
        if(abs(v)>WIN/2||elapsed()>deadline*.72)break;
    }
    return Dir(decision);
}
}

// Evaluate several routes in parallel. Each route has its own exact self tail,
// food history and occupancy clock. Opponent reach times bound short tactics.
namespace many {
constexpr int D=25, W=25;
int earliest[M],foodTime[P],sizeAt[M];
int estimated[M], target[M][4], val[M][4];
int step[P][M],q[M];
int distFood[M], consideration[M],nfocus;
bool edibleOne[P];
inline void flood(int player) {
    auto &d=step[player];
    fill(d,d+L+1,INF);d[0]=-1;
    int start=head[player];d[start]=0;q[0]=start;int back=1;
    int first=INF;
    for(int k=0;k<back;++k){
        int z=q[k],h=d[z]+1;
        for(int y:adj[z])if(d[y]>h&&releaseAt[y]<=h) {
            d[y]=h;q[back++]=y;
            if(apple[y])first=min(first,h);
        }
    }
    foodTime[player]=first; edibleOne[player]=first==1;
    if(player==us)return;
    for(int i=0;i<back;++i){
        int z=q[i];
        if(earliest[z]>d[z]){
            earliest[z]=d[z];sizeAt[z]=len[player];
        }else if(earliest[z]==d[z]){
            sizeAt[z]=max(sizeAt[z],len[player]);
        }
    }
}
void assignFood(int f) {
    fill(distFood,distFood+L+1,INF);distFood[0]=-1;distFood[f]=0;
    int back=1; q[0]=f;
    int host=earliest[f],usTime=step[us][f];
    // Discount food that a rival is likely to pick up first.
    int extra=min(12,max(0,usTime-host)*3)+
        (usTime==host&&len[us]<=sizeAt[f]?3:0);
    for(int i=0;i<back;++i) {
        int z=q[i],d=distFood[z],key=d+extra;
        if(key<val[z][3]){
            int t=3;
            while(t&&key<val[z][t-1]){
                val[z][t]=val[z][t-1];target[z][t]=target[z][t-1];--t;
            }
            val[z][t]=key;target[z][t]=f;
        }
        for(int y:adj[z])if(distFood[y]>d+1) {
            distFood[y]=d+1; q[back++]=y;
        }
    }
}
void prepare() {
    fill(earliest,earliest+L+1,INF); fill(sizeAt,sizeAt+L+1,0);
    for(int j=0;j<alive;++j)flood(live[j]);
    for(int x=0;x<=L;++x) {
        for(int k=0;k<4;++k){val[x][k]=INF;target[x][k]=0;}
        int who=pieces[x].who, block=releaseAt[x];
        if(block>=1&&who!=us&&block>=foodTime[who])
            block+=1+(block-foodTime[who])/5;
        estimated[x]=block;
    }
    nfocus=min(nf,max(4,60000/max(1,L)));
    for(int i=0;i<nf;++i)consideration[i]=food[i];
    if(nfocus<nf)nth_element(consideration,consideration+nfocus,consideration+nf,[](int x,int y){
        return step[us][x]<step[us][y];
    });
    for(int i=0;i<nfocus;++i)assignFood(consideration[i]);
}
struct Room {
    int area,secure,out,exits,tail;
};
int steps[M],pending[M];
// Shortest paths after actually taking the move, with a second flood limited to
// squares we can reach before another team. A tail reached in time is an exit.
Room room(int root,int gain){
    int mylen=len[us]+gain;
    Room r{};int maxSide=min(L,max(70,2*mylen+16));
    for(int i=1;i<=L;i++)pending[i]=pieces[i].who==us?releaseAt[i]+gain:estimated[i];
    pending[root]=mylen+1;
    for(int pass=0;pass<2;++pass) {
        fill(steps,steps+L+1,INF);steps[0]=-1;
        q[0]=root;int back=1;steps[root]=1;
        for(int k=0;k<back&&back<maxSide;++k){
            int z=q[k],t=steps[z]+1;
            for(int y:adj[z]) if(steps[y]>t&&pending[y]<=t) {
                if(pass&&(t>earliest[y]||(t==earliest[y]&&mylen<=sizeAt[y])))continue;
                if(pass&&pieces[y].who==us&&releaseAt[y]>=1)r.tail=1;
                steps[y]=t;q[back++]=y;
                if(t==2){if(pass)++r.out;else ++r.exits;}
            }
        }
        if(pass)r.secure=back;else r.area=back;
    }
    return r;
}

struct Route {
    int sq[D+1];
    int l,hp,gain;
    float score;
    inline int blocked(int y,int t) const {
        if(!y)return 1;
        int i=pieces[y].who;
        if(i==us){
            if(releaseAt[y]+gain>=t+1)return 1;
        } else if(estimated[y]>t)return 1;
        for(int k=t-1;k>=max(0,t-l+1);--k)if(sq[k]==y)return 1;
        return 0;
    }
    inline bool visited(int y,int t) const {
        for(int k=1;k<t;++k)if(sq[k]==y)return true;
        return false;
    }
    inline int attraction(int z,int t) const {
        int u=0,v=0;
        for(int j=0;j<4&&target[z][j];++j){
            if(visited(target[z][j],t+1))continue;
            int now=1800/(val[z][j]+2);
            if(!u)u=now;
            else{v=now;break;}
        }
        return u+v/3;
    }
};
Route pool[2][W+1];
struct Follow {
    int x,prev;
    int gain,health;
    float val,rank;
};
Follow cands[4*W];
float factor[D+5];
int used[M],mark=0;
inline float pressure(int x,int t,int length) {
    int r=earliest[x],sz=sizeAt[x];
    if(t<r)return min(5,r-t)*.8f;
    if(t==r&&length>sz)return t<=4?34.0f:9.0f;
    if(t==r&&length<=sz){
        if(t==2)return -3300;
        if(t==3)return -495;
        if(t==4)return -210;
        return -200.f/(t-2);
    }
    if(t<=3)return -530;
    if(t<=5)return -121;
    return -178.f/t;
}
inline float advance(int t,int x,int length,int gain,int exits) {
    float v=pressure(x,t,length)+center[x]*.065f+(exits-1)*8.f;
    if(gain){
        float chance=1;
        if(t>earliest[x])chance=t<=4?.13f:.32f;
        if(t==earliest[x]&&length<=sizeAt[x])chance=t<=3?.04f:.45f;
        v+=(num<=4?2050.f:1630.f)*chance;
        if(t==earliest[x]&&length>sizeAt[x])v+=270;
    }
    return v;
}

int verifyClock,verified[M],when[M],blockedUntil[M],lastTouch[M];
// Test future mobility on a projected path: mark our exact growing trail,
// delay likely rival tail releases and look for escape behind a vacating tail.
float exitsAhead(const Route &r,int t) {
    if(t>=leftTurns)return 0;
    int start=r.sq[t], l=r.l;
    int need=min(min(l+5,75),leftTurns-t);
    ++verifyClock;
    for(int i=t;i>=max(1,t-l+1);--i){
        int z=r.sq[i];
        if(lastTouch[z]!=verifyClock){lastTouch[z]=verifyClock;blockedUntil[z]=i+l;}
    }
    q[0]=start;when[start]=t;
    verified[start]=verifyClock;
    int back=1,freeFood=0,opening=0,wide=0;
    for(int i=0;i<back&&back<=need;++i) {
        int z=q[i],d=when[z]+1;
        int ext=0;
        for(int x:adj[z])if(x&&verified[x]!=verifyClock){
            int k=pieces[x].who,release=lastTouch[x]==verifyClock?blockedUntil[x]:
                k==us?releaseAt[x]+r.gain:estimated[x];
            if(release>d)continue;
            if(release>t&&((k==us&&releaseAt[x]>0)||lastTouch[x]==verifyClock))++opening;
            if(apple[x]&&lastTouch[x]!=verifyClock)++freeFood;
            q[back++]=x;verified[x]=verifyClock;when[x]=d;++ext;
        }
        wide+=ext>1;
    }
    float v=min(4,wide)*6+min(3,freeFood)*21+min(opening,3)*9;
    if(back<=need) {
        int risk=150+min(4900,(need+1-back)*155);
        if(opening)risk/=opening>2?6:3;
        if(back<=7&&back<leftTurns-t)risk+=1900;
        v-=risk;
    }
    return v;
}

float searchRoute(int root,int depth,int width,bool riskyRoute) {
    int g=apple[root];
    Route &a=pool[0][0];a.sq[0]=head[us];a.sq[1]=root;
    a.gain=g; a.l=len[us]+g; a.hp=g?100:hp[us]-1; a.score=advance(1,root,len[us],g,1);
    int count=1;float last=a.score;
    for(int t=2;t<=depth;t++) {
        auto base=pool[(t-2)&1], next=pool[(t-1)&1];int n=0;
        for(int i=0;i<count;++i) {
            const Route &r=base[i];int z=r.sq[t-1];
            for(int x:adj[z])if(!r.blocked(x,t)){
                const int grew=apple[x]&&!r.visited(x,t);
                int health=grew?100:r.hp-1;
                if(health<=0)continue;
                int exits=0;
                for(int y:adj[x])if(y!=z&&y&&!r.blocked(y,t))++exits;
                float score=r.score+factor[t]*advance(t,x,r.l,grew,exits);
                if(grew&&r.gain==0&&hp[us]<36&&hp[us]<=leftTurns)
                    score+=factor[t]*(36-hp[us])*160;
                if(exits==0&&t<leftTurns)score-=1000.f*factor[t];
                float val=score+factor[t]*(r.attraction(x,t-1)*.60f+exits*39.f+center[x]*.53f);
                if(health<18&&health<leftTurns-t)val+=factor[t]*r.attraction(x,t-1)*1.4f;
                cands[n++]={x,i,grew,health,score,val};
            }
        }
        if(!n)return last-max(650.f,22000.f*factor[t]);
        sort(cands,cands+n,[](const Follow &a,const Follow &b){return a.rank>b.rank;});
        count=0;last=cands[0].val;
        ++mark;
        for(int i=0;i<n&&count<width;++i) {
            auto &m=cands[i];
            if(used[m.x]==mark)continue;
            used[m.x]=mark;
            const auto &r=base[m.prev];auto &p=next[count++];
            memcpy(p.sq,r.sq,t*sizeof(int));p.sq[t]=m.x;
            p.gain=r.gain+m.gain;p.hp=m.health;p.l=r.l+m.gain;p.score=m.val;
        }
        if(t>=4&&t%5==0&&t<depth&&len[us]>=15&&riskyRoute&&elapsed()<2.85) {
            for(int k=0;k<count;++k) {
                float v=exitsAhead(next[k],t);
                next[k].score+=v*factor[t]*.92f;
            }
        }
        if(t>=4&&t%4==0&&elapsed()>4.7)break;
    }
    return last;
}

// Verify that confined routes survive long enough for the tail to get out.
// Maintain several distinct body configurations per endpoint.
constexpr int DE=110, EW=36;
struct Escape {
    short sq[DE+2];
    int l,health;
    float pts;
    inline bool blocked(int x,int t) const {
        if(!x)return true;
        int own=pieces[x].who==us;
        if((own?releaseAt[x]+l-len[us]:estimated[x])>t)return true;
        for(int j=t-1;j>=max(0,t-l+1);--j)if(sq[j]==x)return true;
        return false;
    }
};
Escape band[2][EW];
struct Branch { float rank,score; int id,x,hp,grow; };
Branch options[4*EW];
int escStamp[M],escN[M];
int escapeTurns(int first,int maxT) {
    auto &a=band[0][0];a.sq[0]=short(head[us]);a.sq[1]=short(first);
    a.l=len[us]+apple[first];a.health=apple[first]?100:hp[us]-1;a.pts=0;
    int n=1;
    maxT=min(maxT,DE);
    for(int t=2;t<=maxT;++t) {
        auto in=band[(t-2)&1]; auto out=band[(t-1)&1];
        int count=0;
        for(int i=0;i<n;++i) {
            auto &c=in[i]; int z=c.sq[t-1];
            for(int x:adj[z])if(!c.blocked(x,t)) {
                int grow=apple[x];
                if(grow)for(int u=1;u<t;++u)if(c.sq[u]==x){grow=0;break;}
                if(!grow&&c.health<=1)continue;
                if(t==2&&earliest[x]==2&&sizeAt[x]>=c.l)continue;
                int health=grow?100:c.health-1;
                int ne=0;
                for(int y:adj[x])if(y!=z&&!c.blocked(y,t))++ne;
                float pts=c.pts*.86f + (t<=5?pressure(x,t,c.l)*.08f:0);
                pts+=grow&&c.health<=15?14.f:grow?-2.f:0.f;
                pts+=ne*.7f;
                float v=pts+ne*5.f+center[x]*.045f+min(health,12)*.25f;
                if(pieces[x].who==us&&releaseAt[x]>0)v+=2;
                options[count++]={v,pts,i,x,health,grow};
            }
        }
        if(!count)return t-1;
        if(t%8==0&&elapsed()>4.6)return maxT;
        sort(options,options+count,[](const Branch &a,const Branch &b){return a.rank>b.rank;});
        ++mark;
        n=0;
        for(int i=0;i<count&&n<EW;++i){
            auto &m=options[i];
            if(escStamp[m.x]!=mark){escN[m.x]=0;escStamp[m.x]=mark;}
            if(++escN[m.x]>2)continue;
            auto &u=in[m.id];auto &w=out[n++];
            memcpy(w.sq,u.sq,t*sizeof(short));w.sq[t]=short(m.x);
            w.l=u.l+m.grow;w.health=m.hp;w.pts=m.score;
        }
    }
    return maxT;
}

// Anticipate plausible rival replies before choosing a route. The two closest
// opponents branch independently. More distant teams take their preferred move.
Moves prediction[P];
int close1,close2;
void planReplies() {
    close1=close2=-1;
    for(int j=0;j<alive;++j){
        int p=live[j];if(p==us)continue;
        auto &m=prediction[p];m.n=0;
        int h=head[p];
        for(int d=0;d<4;++d) {
            int x=adj[h][d];
            if(releaseAt[x]>1||(!apple[x]&&hp[p]<=1))continue;
            int ne=0,safe=0,danger=0,bonus=0;
            for(int y:adj[x])if(y&&y!=h){
                bool free=releaseAt[y]+(pieces[y].who==p&&apple[x])<=2;
                ne+=free;
                if(releaseAt[y]>0&&head[pieces[y].who]==y){
                    int oth=pieces[y].who;
                    if(len[oth]>=len[p])++danger;
                    else bonus=70;
                }
                if(free){
                    bool sure=true;
                    for(int k=0;k<alive;++k){
                        int q=live[k];
                        if(q!=p&&step[q][y]<=2&&len[q]>=len[p]+apple[x]){sure=false;break;}
                    }
                    safe+=sure;
                }
            }
            int targetPoints=0;
            for(int i=0;i<nf;++i){
                int f=food[i], arrive=step[p][f];
                if(arrive>20)continue;
                int eff=dist(x,f)+2;
                if(earliest[f]<arrive||step[us][f]<arrive)eff+=4;
                targetPoints=max(targetPoints,1300/eff);
            }
            int weight=apple[x]*900+(face[p]==d)*4+ne*13+safe*19+center[x]/2+targetPoints+bonus;
            if(!ne)weight-=3200;
            if(!safe)weight-=700;
            if(danger)weight-=5500;
            m.insert(x,d,weight);
        }
        if(!m.n)m.insert(0,face[p],-11000);
        int gap=dist(head[us],h);
        if(close1<0||gap<dist(head[us],head[close1])){close2=close1;close1=p;}
        else if(close2<0||gap<dist(head[us],head[close2]))close2=p;
    }
}
short boardOwner[M],depthAt[M];
int assigned[P],projected[P],line[M];
struct Claim { int area,tail,exits,near,food,early; };
float outlook(int root,int i,int j){
    for(int k=0;k<alive;++k){
        int p=live[k];int ix=p==close1?i:p==close2?j:0;
        assigned[p]=p==us?root:prediction[p].m[ix].x;
        projected[p]=len[p]+apple[assigned[p]];
    }
    bool gone[P]{};
    for(int k=0;k<alive;++k){
        int p=live[k];int x=assigned[p];
        if(!x||(releaseAt[x]==1&&apple[assigned[pieces[x].who]]))gone[p]=true;
        for(int r=0;r<alive;++r){
            int e=live[r];if(e!=p&&x==assigned[e]&&len[p]<=len[e])gone[p]=true;
        }
    }
    if(gone[us])return -18000;
    Claim claims[P]{};
    int ord[P],n=0;
    for(int k=0;k<alive;++k){
        int p=live[k];if(gone[p])continue;
        int val=projected[p]*2+(p!=us);int u=n++;
        while(u>0&&projected[ord[u-1]]*2+(ord[u-1]!=us)<val){ord[u]=ord[u-1];--u;}
        ord[u]=p;claims[p].near=INF;
    }
    memset(boardOwner,-1,(L+1)*sizeof(short));boardOwner[0]=P;
    for(int k=0;k<n;++k){
        int p=ord[k];line[k]=assigned[p];boardOwner[line[k]]=short(p);depthAt[line[k]]=1;
    }
    int back=n;
    for(int k=0;k<back;++k){
        int z=line[k],p=boardOwner[z],d=depthAt[z]+1;
        Claim &c=claims[p];
        if(d>min(leftTurns,32))break;
        for(int y:adj[z]){
            if(boardOwner[y]>=0)continue;
            int q=pieces[y].who,r=releaseAt[y];
            if(r>0&&!gone[q]&&r+apple[assigned[q]]>d)continue;
            ++c.area;
            if(r>0&&q==p)++c.tail;
            c.exits+=d==2;c.early+=d<=5;
            if(apple[y]){c.near=min(c.near,d);c.food+=540/(d+1);}
            depthAt[y]=short(d);boardOwner[y]=short(p);line[back++]=y;
        }
    }
    if(leftTurns<=1)return 0;
    Claim &c=claims[us];
    int l=projected[us], cap=min(l+7,leftTurns-1);
    float v=min(c.area,100)*6.f+min(c.area,30)*8.f+min(c.early,20)*13.f;
    v+=min(c.food,460)*.55f+620.f/(c.near+2)+c.exits*38;
    if(c.exits==0)v-=6900;
    if(hp[us]<=45&&hp[us]<=leftTurns&&!apple[root]&&c.near>hp[us])
        v-=(46-hp[us])*45;
    if(c.area<cap){
        float lack=(cap-c.area)*81.f;
        if(c.area<cap/2)lack+=min(2100,(cap/2-c.area)*138);
        if(c.area<=9&&c.area<leftTurns-1)lack+=190*(10-c.area);
        if(c.tail>0)lack*=c.tail>=3?.21f:.42f;
        v-=lack;
    }
    for(int k=0;k<alive;++k){
        int p=live[k];if(p==us||dist(head[p],root)>9)continue;
        Claim &r=claims[p];
        if(gone[p]||!r.exits)v+=390;
        else if(r.area<projected[p]&&!r.tail)v+=min(400,(projected[p]-r.area)*23);
    }
    return v;
}
float control(int root) {
    if(close1<0||L>2400||elapsed()>3.9)return 0;
    int n1=dist(head[us],head[close1])<13?prediction[close1].n:1;
    int n2=close2>=0&&dist(head[us],head[close2])<10?prediction[close2].n:1;
    float worst=1e6f,sum=0,weight=0;
    for(int i=0;i<n1;++i)for(int j=0;j<n2;++j){
        float v=outlook(root,i,j);
        float w=(i==0?4.f:1.f)*(j==0?4.f:1.f);
        if(i&&prediction[close1].m[i].priority<-1000)w*=.12f;
        if(j&&prediction[close2].m[j].priority<-1000)w*=.12f;
        sum+=v*w;weight+=w;
        if(w>=1.f)worst=min(worst,v);
    }
    return .69f*sum/weight+.31f*worst;
}

// Check for forced losses in a short simultaneous duel. Other
// snakes still block the board and release tails. We repeat for close enemies.
int proofNodes;
bool proofStop;
bool canLast(int a,int b,int t,int dep,int first=0) {
    if(t>=dep)return true;
    if((++proofNodes&255)==0&&(proofNodes>32000||elapsed()>4.5)) {
        proofStop=true;return true;
    }
    Moves am=moves(a,t);if(!am.n)return false;
    Moves bm=moves(b,t);if(!bm.n)return true;
    for(int i=0;i<am.n;++i){
        Action u=am.m[i];
        if(first&&u.x!=first)continue;
        bool safe=true;
        for(int j=0;j<bm.n;++j){
            Action v=bm.m[j];
            if(u.x==v.x)safe=len[a]>len[b];
            else if(two::tailHit(u.x,b,v.x,t))safe=false;
            else if(!two::tailHit(v.x,a,u.x,t)&&t+1<dep) {
                two::Undo m(a,u,t+1),r(b,v,t+1);
                safe=canLast(a,b,t+1,dep);
                r.undo();m.undo();
                if(proofStop)return true;
            }
            if(!safe)break;
        }
        if(safe)return true;
    }
    return false;
}
void survival(Moves &roots,float value[4]) {
    int refuted[4]={};
    proofNodes=0;proofStop=false;
    for(int depth:{4,6,8,10,12}) {
        if(leftTurns+1<depth&&depth>4)break;
        int horizon=min(leftTurns,depth);
        bool some=false;
        for(int p:{close1,close2}) {
            if(p<0)continue;
            int gap=dist(head[us],head[p]);
            if(gap>(depth>=10?5:depth==8?8:11))continue;
            for(int j=0;j<roots.n;++j){
                int dir=roots.m[j].d;
                if(refuted[dir])continue;
                if(!canLast(us,p,0,horizon,roots.m[j].x)) {
                    int loss=depth==4?54000:depth==6?31800:depth==8?18800:depth==10?10100:5600;
                    value[dir]-=loss;refuted[dir]=1;
                }else some=true;
                if(proofStop)return;
            }
        }
        if(!some||leftTurns<=depth)return;
    }
}

// When our closest rival can cut across our path, search that contact
// separately, with the other bodies remaining as timed obstacles.
void contact(Moves roots,float value[4]){
    int q=close1;
    if(q<0||dist(head[us],head[q])>8||leftTurns<=2||L>1250||elapsed()>3.2)return;
    using namespace two;
    int gap=dist(head[us],head[q]);
    a=us;b=q;nodes=0;budgetNodes=1450;deadline=4.45;abortSearch=false;
    urgency=0;
    draw=-20000;
    depthLimit=12;
    memset(lastbest,-1,sizeof(lastbest));
    Moves om=moves(b,0);
    if(!om.n)return;
    int maxDepth=gap<=6?4:3;
    float adjustment[4]{};
    for(int dep=3;dep<=min(maxDepth,leftTurns);++dep){
        bool complete=true;
        for(int i=0;i<roots.n;++i){
            Action u=roots.m[i];
            int worst=BIG;
            for(int j=0;j<om.n;++j){
                Action w=om.m[j];
                int v=0;
                if(w.x==u.x)v=len[a]>len[b]?WIN:-WIN;
                else if(tailHit(u.x,b,w.x,0))v=-WIN;
                else if(tailHit(w.x,a,u.x,0))v=WIN;
                else {
                    Undo first(a,u,1),second(b,w,1);
                    v=search(1,dep,-BIG,worst);
                    second.undo();first.undo();
                }
                if(abortSearch){complete=false;break;}
                worst=min(worst,v);
            }
            if(!complete)break;
            adjustment[u.d]=worst<-WIN/2?-2600.f:worst>WIN/2?3100.f:
                clamp(worst,-5400,5400)*(num==4?.21f:.12f);
        }
        if(!complete)break;
        for(int i=0;i<roots.n;++i){
            int d=roots.m[i].d;
            value[d]+=adjustment[d]*(maxDepth==4?.64f:1.f);
        }
        if(elapsed()>3.8)break;
    }
}

Dir choose() {
    prepare();planReplies();
    Moves roots=moves(us,0);
    int depth=min(leftTurns,min(D,16+len[us]/8)),width=min(W,max(10,21000/max(1,L)));
    float best=-1e10f;int choice=roots.m[0].d;float score[4]{};
    factor[1]=1;
    for(int i=2;i<=D;++i)factor[i]=factor[i-1]*(num<=4?.856f:.874f);
    for(int j=0;j<roots.n;++j){
        int x=roots.m[j].x,d=roots.m[j].d,other=pieces[x].who;
        float v=0;
        bool danger=earliest[x]==1&&sizeAt[x]>=len[us];
        if(danger)v-=140000.f;
        if(other!=us&&releaseAt[x]==1&&edibleOne[other])v-=120000.f;
        int l=len[us]+apple[x];
        Room r=room(x,apple[x]);
        if(leftTurns>1){
            int need=min(l,leftTurns-1);
            v+=min(39,r.secure)*4.2f+min(50,r.area)*.85f;
            if(r.secure<need+5) v-=(need+5-r.secure)*(r.tail?6.f:28.f);
            if(r.area<need+2)v-=min(7600,(need+2-r.area)*(r.tail?48:190));
            v+=r.exits*12.f+r.out*28.f+center[x]*.22f;
            if(!r.out)v-=3780;
            if(!r.exits)v-=20500;
        }
        if(earliest[x]==1&&sizeAt[x]<len[us])v+=190;
        if(apple[x]){
            v+=num<=4?630.f:455.f;
            if(hp[us]<36&&hp[us]<=leftTurns)v+=(36-hp[us])*160;
        }
        float ctrl=control(x);
        v+=(num<=4?.7f:.90f)*ctrl;
        v+=searchRoute(x,depth,width,r.area<l*2||r.secure<l+7||hp[us]<40);
        if(!danger&&r.area<l*2+12&&l>=9&&elapsed()<3.9){
            int horizon=min(DE,min(leftTurns, l+17));
            int safe=escapeTurns(x,horizon);
            if(safe<horizon)v-=5600+(horizon-safe)*120;
        }
        score[d]=v;
    }
    if(elapsed()<3.8)survival(roots,score);
    contact(roots,score);
    for(int j=0;j<roots.n;++j) {
        int d=roots.m[j].d;
        if(score[d]>best){best=score[d];choice=d;}
    }
    return Dir(choice);
}
}

}
snake::Dir decide(const snake::State &s) {
    using namespace astra;
    load(s);
    Moves r=moves(us,0);
    if(r.n==0){
        // Head collisions are resolved before hunger. A starving team may
        // still tie a close opponent who would otherwise outlast it.
        if(hp[us]==1)for(int j=0;j<alive;++j) {
            int p=live[j];
            if(p==us||len[p]>len[us])continue;
            for(int d=0;d<4;++d){
                int z=adj[head[us]][d];
                if(releaseAt[z]<=1&&dist(z,head[p])==1)return snake::Dir(d);
            }
        }
        return snake::Dir(face[us]);
    }
    if(r.n==1)return snake::Dir(r.m[0].d);
    if(alive==2&&L<1500)return two::choose(live[0]^live[1]^us);
    return many::choose();
}
