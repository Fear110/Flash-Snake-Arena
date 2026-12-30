#pragma once
#include <algorithm>
#include <random>
#include <string>
#include <vector>

namespace snake {
struct Pos { int x, y; };
inline bool operator==(Pos a, Pos b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(Pos a, Pos b) { return !(a == b); }
enum Dir : int { UP=0, RIGHT=1, DOWN=2, LEFT=3 };
inline Pos move(Pos p, Dir d) {
    switch (d) {
        case UP: --p.y; break;
        case RIGHT: ++p.x; break;
        case DOWN: ++p.y; break;
        case LEFT: --p.x; break;
    }
    return p;
}
inline Dir opposite(Dir d) { return Dir((int(d)+2)&3); }
struct Player {
    int id=0, hp=100, kills=0, death=-1;
    bool alive=true;
    Dir dir=RIGHT;
    std::string reason;
    std::vector<Pos> body;
    Pos head() const { return body.empty() ? Pos{-1,-1} : body.front(); }
    int length() const { return int(body.size()); }
};
namespace detail {
inline bool contains(const std::vector<Pos>& cells, Pos p) {
    return std::find(cells.begin(),cells.end(),p) != cells.end();
}
inline bool accepts(const Player& p, Dir d) {
    return p.alive && !p.body.empty() && d>=UP && d<=LEFT &&
           (p.length()<2 || move(p.head(),d)!=p.body[1]);
}
}
struct State {
    int size=29, turn=0, limit=400, me=0;
    bool done=false;
    std::vector<std::string> land, events;
    std::vector<Pos> walls, food, neutral;
    std::vector<Player> players;
    bool is_land(Pos p) const {
        return p.x>=0 && p.y>=0 && p.x<size && p.y<size && p.y<int(land.size()) &&
               p.x<int(land[p.y].size()) && land[p.y][p.x]=='1';
    }
    bool is_wall(Pos p) const { return detail::contains(walls,p); }
    int occupant(Pos p) const {
        for (const Player& q: players) if (detail::contains(q.body,p)) return q.id;
        return -1;
    }
    // Static direction/terrain check only. Bodies and contested heads depend on orders.
    bool can_move(Dir d) const {
        if (done || me<0 || me>=int(players.size()) || !detail::accepts(players[me],d)) return false;
        Pos p=move(players[me].head(),d);
        return is_land(p) && !is_wall(p);
    }
};
namespace detail {
inline bool vacant(const State& s, Pos p) {
    return s.is_land(p) && !s.is_wall(p) && !contains(s.food,p) &&
           !contains(s.neutral,p) && s.occupant(p)<0;
}
inline void sample(std::vector<Pos>& free, int count, std::vector<Pos>& out, std::mt19937& rng) {
    for (int i=0; i<count && i<int(free.size()); ++i) {
        int j=std::uniform_int_distribution<int>(i,int(free.size())-1)(rng);
        std::swap(free[i],free[j]);
        out.push_back(free[i]);
    }
    std::sort(out.begin(),out.end(),[](Pos a, Pos b){
        return a.x==b.x ? a.y<b.y : a.x<b.x;
    });
}
}
inline void refill(State& s, std::mt19937& rng) {
    int missing=2*int(s.players.size())+1-int(s.food.size());
    if (missing<=0) return;
    std::vector<Pos> free;
    for (int x=0; x<s.size; ++x) for (int y=0; y<s.size; ++y)
        if (detail::vacant(s,{x,y})) free.push_back({x,y});
    detail::sample(free,missing,s.food,rng);
}
namespace detail {
inline State step(const State& old, const std::vector<Dir>& orders, std::mt19937* rng) {
    if (old.done) return old;
    static constexpr const char* team[]={"红队","蓝队","紫队","绿队","黄队","橙队","青队","粉队"};
    State s=old;
    ++s.turn;
    s.events.clear();
    // Keep the original heads in the collision set, even for doomed players.
    struct Intent { Pos head; bool grows; };
    std::vector<Intent> plans(s.players.size());
    for (Player& p: s.players) if (p.alive) {
        if (p.id<int(orders.size()) && accepts(p,orders[p.id])) p.dir=orders[p.id];
        Pos h=move(p.head(),p.dir);
        plans[p.id]={h,contains(s.food,h) || contains(s.neutral,h)};
        if (!plans[p.id].grows) p.body.pop_back();
    }
    for (Player& p: s.players) if (p.alive) {
        Pos h=plans[p.id].head;
        int owner=s.occupant(h), longest=-1, winner=-1, killer=-1;
        for (const Player& q: old.players) if (q.alive && plans[q.id].head==h) {
            if (q.length()>longest) { longest=q.length(); winner=q.id; }
            else if (q.length()==longest) winner=-1;
        }
        p.reason.clear();
        if (!s.is_land(h)) p.reason="坠海";
        else if (s.is_wall(h)) p.reason="撞石";
        else if (owner==p.id) p.reason="撞到自己";
        else if (owner>=0) { p.reason=std::string("撞上")+team[owner]; killer=owner; }
        else if (winner!=p.id) { p.reason="正面碰撞"; killer=winner; }
        else if (p.hp<=1 && !plans[p.id].grows) p.reason="饥饿";
        if (killer>=0) ++s.players[killer].kills;
    }
    int survivors=0;
    for (Player& p: s.players) if (p.alive) {
        if (!p.reason.empty()) {
            p.alive=false; p.hp=0; p.death=s.turn; p.body.clear();
            s.events.push_back(std::string(team[p.id])+"因"+p.reason+"出局");
            continue;
        }
        ++survivors;
        Pos h=plans[p.id].head;
        p.body.insert(p.body.begin(),h);
        if (!plans[p.id].grows) { --p.hp; continue; }
        p.hp=100;
        auto it=std::find(s.neutral.begin(),s.neutral.end(),h);
        if (it!=s.neutral.end()) {
            s.neutral.erase(it);
            s.events.push_back(std::string(team[p.id])+"招募了一名中立队员");
        } else s.food.erase(std::find(s.food.begin(),s.food.end(),h));
    }
    // Only original followers can drop; survivors may already occupy their old tails.
    if (rng) for (const Player& p: old.players) if (p.alive && !s.players[p.id].alive) {
        std::vector<Pos> free;
        for (int i=1; i<p.length(); ++i) if (vacant(s,p.body[i])) free.push_back(p.body[i]);
        sample(free,(int(free.size())+1)/2,s.neutral,*rng);
    }
    s.done=survivors<=1 || s.turn>=s.limit;
    if (s.turn>=s.limit) s.events.push_back("时间到，按存活军团人数结算");
    if (rng && !s.done) refill(s,*rng);
    return s;
}
}
inline State simulate(const State& s, const std::vector<Dir>& orders) {
    return detail::step(s,orders,nullptr);
}
inline State simulate(const State& s, const std::vector<Dir>& orders, std::mt19937& rng) {
    return detail::step(s,orders,&rng);
}
double budget_left();
} // namespace snake
snake::Dir decide(const snake::State&);
