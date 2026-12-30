#include "snake.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>

using namespace snake;

// Strategy: risk-aware survival bot.
// 1) Hard rules: never step into sea/wall/other bodies (old heads always block),
//    own non-tail body. Enemy tail cells only block if that enemy may grow.
// 2) Contest model: any opponent that can reach my target cell with length >= mine
//    kills me (unique-longest wins; ties kill all). Shorter ones die instead (chance).
// 3) Opponent move model: weight their 3 legal moves by food interest, straight
//    momentum, tail following, suicide avoidance; normalize to probabilities.
// 4) Score each safe move: food value (urgency-scaled BFS distance), free space
//    (flood fill), escape degree, kill opportunity, momentum, minus death risk.
// 5) Cross-check with simulate() (all opponents straight); contradiction => dead.

namespace {

constexpr double DEAD_SCORE = -1e9;
constexpr int FAR = 61;

int S = 0;
std::vector<uint8_t> gLand, gWall, gFood, gNeu;
std::vector<int8_t> gOwn;
std::vector<uint8_t> gTyp;  // 0 empty, 1 head, 2 body, 3 tail
std::vector<int> gDist;
std::vector<int> gVis;
std::vector<int> gQ;
int gStamp = 1;

struct Opp {
    int id = -1, len = 0, hp = 100;
    Pos head{-1, -1}, tail{-1, -1};
    Dir dir = RIGHT;
    Dir dirs[3] {UP, UP, UP};
    Pos cells[3] {{-1, -1}, {-1, -1}, {-1, -1}};
    double w[3] {0, 0, 0};
    double p[3] {0, 0, 0};
    double grow = 0.0;
};

inline bool inb(Pos p) { return p.x >= 0 && p.y >= 0 && p.x < S && p.y < S; }
inline int idx(Pos p) { return p.y * S + p.x; }

inline bool passIdx(int i) {
    if (!gLand[i] || gWall[i]) return false;
    int8_t o = gOwn[i];
    return o < 0 || gTyp[i] == 3;  // bodies block, tail cells passable
}
inline bool passable(Pos p) { return inb(p) && passIdx(idx(p)); }
inline bool hasFood(int i) { return gFood[i] || gNeu[i]; }

int bfsFood(Pos start) {
    int si = idx(start);
    if (hasFood(si)) return 0;
    std::fill(gDist.begin(), gDist.end(), -1);
    gDist[si] = 0;
    int qh = 0, qt = 0;
    gQ[qt++] = si;
    static const int dx[4] = {0, 1, 0, -1};
    static const int dy[4] = {-1, 0, 1, 0};
    while (qh < qt) {
        if ((qh & 1023) == 0 && budget_left() < 1.0) return FAR;
        int c = gQ[qh++];
        int nd = gDist[c] + 1;
        int cx = c % S, cy = c / S;
        for (int k = 0; k < 4; ++k) {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (nx < 0 || ny < 0 || nx >= S || ny >= S) continue;
            int ni = ny * S + nx;
            if (gDist[ni] != -1 || !passIdx(ni)) continue;
            if (hasFood(ni)) return nd;
            gDist[ni] = nd;
            gQ[qt++] = ni;
        }
    }
    return FAR;
}

int floodArea(Pos start) {
    if (++gStamp >= 1000000000) {
        std::fill(gVis.begin(), gVis.end(), 0);
        gStamp = 1;
    }
    int si = idx(start);
    gVis[si] = gStamp;
    int qh = 0, qt = 0, cnt = 0;
    gQ[qt++] = si;
    static const int dx[4] = {0, 1, 0, -1};
    static const int dy[4] = {-1, 0, 1, 0};
    while (qh < qt) {
        if ((qh & 1023) == 0 && budget_left() < 1.0) return cnt;
        int c = gQ[qh++];
        ++cnt;
        int cx = c % S, cy = c / S;
        for (int k = 0; k < 4; ++k) {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (nx < 0 || ny < 0 || nx >= S || ny >= S) continue;
            int ni = ny * S + nx;
            if (gVis[ni] == gStamp || !passIdx(ni)) continue;
            gVis[ni] = gStamp;
            gQ[qt++] = ni;
        }
    }
    return cnt;
}

int escapeCount(Pos h, Dir nd) {
    int cnt = 0;
    for (int d = 0; d < 4; ++d) {
        if (d == opposite(nd)) continue;
        Pos n = move(h, (Dir)d);
        if (passable(n)) ++cnt;
    }
    return cnt;
}

double weightOf(const std::vector<Opp>& ops, const std::vector<double>& gp,
                const Opp& o, Pos c) {
    if (!inb(c)) return 0.0;
    int i = idx(c);
    if (!gLand[i] || gWall[i]) return 0.02;
    int8_t ow = gOwn[i];
    uint8_t tp = gTyp[i];
    double w = 1.0;
    if (ow >= 0) {
        if (ow == o.id) {
            if (tp != 3) return 0.02;  // would hit own body
            // own tail: no food on bodies, tail pops -> passable
        } else {
            if (tp != 3) return 0.02;  // would hit other body/head
            if (ow >= 0 && ow < (int)gp.size()) w *= (1.0 - gp[ow]);
            if (w < 0.001) return 0.02;
        }
    }
    for (const Opp& q : ops) {
        if (q.id == o.id) continue;
        bool r = false;
        for (int t = 0; t < 3; ++t)
            if (q.cells[t] == c) { r = true; break; }
        if (!r) continue;
        if (q.len >= o.len) w *= 0.12;  // would contest against >= length
        else w *= 1.4;
    }
    if (hasFood(i)) w *= (o.hp <= 3 ? 25.0 : 5.0);
    if (c == move(o.head, o.dir)) w *= 1.5;
    if (c == o.tail) w *= 1.2;
    return w + 0.05;
}

}  // namespace

Dir decide(const State& s) {
    if (s.done || s.me < 0 || s.me >= (int)s.players.size()) return RIGHT;
    const Player& me = s.players[s.me];
    if (!me.alive || me.body.empty()) return me.dir;
    Dir cur = me.dir;
    if (cur < UP || cur > LEFT) cur = RIGHT;
    const int myId = me.id;

    S = s.size;
    if (S <= 1) return cur;
    int NN = S * S;
    gLand.assign(NN, 0);
    gWall.assign(NN, 0);
    gFood.assign(NN, 0);
    gNeu.assign(NN, 0);
    gOwn.assign(NN, -1);
    gTyp.assign(NN, 0);
    gDist.assign(NN, -1);
    if ((int)gVis.size() != NN) { gVis.assign(NN, 0); gStamp = 0; }
    if ((int)gQ.size() != NN) gQ.assign(NN, 0);

    int rows = (int)s.land.size();
    for (int y = 0; y < S && y < rows; ++y) {
        const std::string& row = s.land[y];
        int rl = (int)row.size();
        int base = y * S;
        for (int x = 0; x < S; ++x)
            gLand[base + x] = (x < rl && row[x] == '1') ? 1 : 0;
    }
    for (const Pos& p : s.walls) if (inb(p)) gWall[idx(p)] = 1;
    for (const Pos& p : s.food) if (inb(p)) gFood[idx(p)] = 1;
    for (const Pos& p : s.neutral) if (inb(p)) gNeu[idx(p)] = 1;
    for (const Player& p : s.players) {
        if (!p.alive || p.body.empty()) continue;
        int L = (int)p.body.size();
        for (int i = 0; i < L; ++i) {
            const Pos& c = p.body[i];
            if (!inb(c)) continue;
            int k = idx(c);
            gOwn[k] = (int8_t)p.id;
            gTyp[k] = (L == 1) ? 3 : (i == 0 ? 1 : (i == L - 1 ? 3 : 2));
        }
    }

    // Opponents: 3 legal (non-reverse) target cells each.
    std::vector<Opp> ops;
    int numAlive = 0;
    for (const Player& p : s.players) {
        if (!p.alive || p.body.empty()) continue;
        ++numAlive;
        if (p.id == myId) continue;
        Opp o;
        o.id = p.id;
        o.len = (int)p.body.size();
        o.hp = p.hp;
        o.head = p.body.front();
        o.tail = p.body.back();
        o.dir = p.dir;
        int k = 0;
        for (int d = 0; d < 4; ++d) {
            if (d == opposite(p.dir)) continue;
            o.dirs[k] = (Dir)d;
            o.cells[k] = move(o.head, (Dir)d);
            ++k;
        }
        ops.push_back(o);
    }

    // Two passes: pass1 estimates grow probabilities (tail-stay factors),
    // pass2 uses them for final move probabilities.
    int np = (int)s.players.size();
    std::vector<double> z(np, 0.0), g1(np, 0.0), g2(np, 0.0);
    auto pass = [&](const std::vector<double>& rd, std::vector<double>& wr) {
        for (Opp& o : ops) {
            for (int t = 0; t < 3; ++t)
                o.w[t] = weightOf(ops, rd, o, o.cells[t]);
            double sum = o.w[0] + o.w[1] + o.w[2];
            if (sum <= 1e-9) {
                o.p[0] = o.p[1] = o.p[2] = 1.0 / 3.0;
            } else {
                for (int t = 0; t < 3; ++t) o.p[t] = o.w[t] / sum;
            }
            o.grow = 0.0;
            for (int t = 0; t < 3; ++t)
                if (inb(o.cells[t]) && hasFood(idx(o.cells[t]))) o.grow += o.p[t];
            if (o.id >= 0 && o.id < np) wr[o.id] = o.grow;
        }
    };
    pass(z, g1);
    pass(g1, g2);

    const Player& m = me;
    Pos h0 = m.body.front();
    int myLen = (int)m.body.size();
    int myHp = m.hp;
    double urg = myHp < 100 ? (100.0 - myHp) / 100.0 : 0.0;
    if (urg > 1.0) urg = 1.0;
    double wDist = 12.0 + 45.0 * urg;
    double oppW = (numAlive <= 2) ? 800.0 : 60.0;

    std::vector<Dir> baseOrders(s.players.size());
    for (const Player& p : s.players) baseOrders[p.id] = p.dir;
    std::vector<Dir> ord = baseOrders;

    double best = -1e18;
    Dir bestD = cur;

    for (int d = 0; d < 4; ++d) {
        if (d == opposite(cur)) continue;
        Pos h = move(h0, (Dir)d);
        bool dead = false;
        double deathPen = 0.0;
        double oppSum = 0.0;
        int hi = -1;
        if (!inb(h)) {
            dead = true;
        } else {
            hi = idx(h);
            if (!gLand[hi] || gWall[hi]) {
                dead = true;
            } else {
                int8_t ow = gOwn[hi];
                uint8_t tp = gTyp[hi];
                if (ow >= 0 && tp != 3) dead = true;  // any non-tail body incl. heads
                else if (ow == myId && tp != 3) dead = true;
            }
        }
        bool atFood = false;
        int fd = FAR;
        bool doomed = false;
        if (!dead) {
            atFood = hasFood(hi);
            if (myHp <= 1 && !atFood) dead = true;  // starvation this turn
            if (!dead) {
                fd = bfsFood(h);
                if (fd > 60) fd = 60;
                // from h with hp (myHp-1) next turn, food must be within myHp-1 moves
                doomed = (!atFood && fd > myHp - 1);
            }
        }
        if (!dead) {
            // When already starving from here, gamble more to grab food at all;
            // otherwise never trade death for convenience.
            double rs = 1.0;
            if (doomed) rs = (myHp <= 25) ? 0.3 : 0.65;
            for (const Opp& o : ops) {
                bool tailHere = (gOwn[hi] == o.id && gTyp[hi] == 3);
                int hit = -1;
                for (int t = 0; t < 3; ++t)
                    if (o.cells[t] == h) { hit = t; break; }
                if (tailHere) deathPen += 2500.0 * o.grow * rs;  // tail stays if they eat
                if (hit >= 0) {
                    if (o.len > myLen) deathPen += 2500.0 * o.p[hit] * rs;
                    else if (o.len == myLen) deathPen += 2000.0 * o.p[hit] * rs;
                    else oppSum += o.p[hit];
                }
            }
            // Cross-check: if even the all-straight scenario kills me while the
            // model claims zero risk, treat as a model miss -> dead.
            if (deathPen == 0.0) {
                ord[myId] = (Dir)d;
                State ns = simulate(s, ord);
                if (!ns.players[s.me].alive) dead = true;
            }
        }
        if (dead) {
            double sc = DEAD_SCORE + (d == cur ? 1.0 : 0.0);
            if (sc > best) { best = sc; bestD = (Dir)d; }
            continue;
        }

        double sc = 0.0;
        if (atFood) sc += 130.0;
        sc -= wDist * fd;
        if (doomed) sc -= 300.0 * (fd - (myHp - 1));  // prefer least-doomed exit
        int area = floodArea(h);
        int need = myLen + 10;
        if (area < need) sc -= 16.0 * (need - area);
        if (area < 6) sc -= 80.0;
        if (escapeCount(h, (Dir)d) == 0) sc -= 60.0;
        sc += oppW * oppSum;
        if (d == cur) sc += 6.0;
        sc -= deathPen;
        if (sc > best) { best = sc; bestD = (Dir)d; }
    }
    return bestD;
}
