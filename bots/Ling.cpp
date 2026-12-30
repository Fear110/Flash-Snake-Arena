#include "snake.hpp"
#include <vector>
#include <algorithm>
#include <random>
#include <climits>
#include <cstdlib>
#include <cstdio>
using namespace snake;

#ifndef DBG
#define DBG 0
#endif

namespace {

constexpr double NEG = -1e18;
constexpr int BIGD = 1 << 28;

int N = 0, me = 0, n = 0;
const State* S = nullptr;

std::vector<int> grid;        // 0 sea, 1 land, 2 wall
std::vector<int> foodMaskS;   // scratch: 1 if food/neutral (sim)
std::vector<int> foodMaskCur; // current-state food/neutral mask
std::vector<int> foodDistField;

std::vector<int> blk;         // scratch blocked grid
std::vector<int> bfsD, bfsQ, bfsV;
std::vector<int> foodQ;       // separate queue for food distance field
int stampCnt = 0;

std::vector<Dir> straight, greedy, attacker;
std::vector<std::vector<int>> safeDirs;
std::vector<std::vector<Dir>> randModels;

inline int ID(int x, int y) { return y * N + x; }
inline bool inb(int x, int y) { return x >= 0 && y >= 0 && x < N && y < N; }

bool acceptsFor(const Player& q, Dir d) {
    return q.alive && !q.body.empty() && d >= UP && d <= LEFT &&
           (q.length() < 2 || move(q.head(), d) != q.body[1]);
}

// BFS over blk==0 cells. goal: >=0 specific cell; -1 count reachable; -2 nearest food.
int bfsRun(Pos start, int goal) {
    if (!inb(start.x, start.y)) return goal == -1 ? 0 : BIGD;
    int st = ID(start.x, start.y);
    if (blk[st]) return goal == -1 ? 0 : BIGD;
    ++stampCnt;
    int h = 0, t = 0;
    bfsQ[t++] = st; bfsV[st] = stampCnt; bfsD[st] = 0;
    while (h < t) {
        int c = bfsQ[h++];
        if (goal == -2) { if (foodMaskS[c]) return bfsD[c]; }
        else if (goal >= 0 && c == goal) return bfsD[c];
        int x = c % N, y = c / N, nd = bfsD[c] + 1;
        if (x > 0)     { int nc = c - 1; if (!blk[nc] && bfsV[nc] != stampCnt) { bfsV[nc] = stampCnt; bfsD[nc] = nd; bfsQ[t++] = nc; } }
        if (x < N - 1) { int nc = c + 1; if (!blk[nc] && bfsV[nc] != stampCnt) { bfsV[nc] = stampCnt; bfsD[nc] = nd; bfsQ[t++] = nc; } }
        if (y > 0)     { int nc = c - N; if (!blk[nc] && bfsV[nc] != stampCnt) { bfsV[nc] = stampCnt; bfsD[nc] = nd; bfsQ[t++] = nc; } }
        if (y < N - 1) { int nc = c + N; if (!blk[nc] && bfsV[nc] != stampCnt) { bfsV[nc] = stampCnt; bfsD[nc] = nd; bfsQ[t++] = nc; } }
    }
    if (goal == -1) return t;
    return BIGD;
}

void computeFoodDistField() {
    int tot = N * N;
    foodDistField.assign(tot, BIGD);
    foodQ.clear();
    for (int c = 0; c < tot; ++c)
        if (foodMaskCur[c] && grid[c] == 1) { foodDistField[c] = 0; foodQ.push_back(c); }
    for (size_t h = 0; h < foodQ.size(); ++h) {
        int c = foodQ[h]; int d = foodDistField[c]; int nd = d + 1;
        int x = c % N, y = c / N;
        if (x > 0)     { int nc = c - 1; if (grid[nc] == 1 && foodDistField[nc] > nd) { foodDistField[nc] = nd; foodQ.push_back(nc); } }
        if (x < N - 1) { int nc = c + 1; if (grid[nc] == 1 && foodDistField[nc] > nd) { foodDistField[nc] = nd; foodQ.push_back(nc); } }
        if (y > 0)     { int nc = c - N; if (grid[nc] == 1 && foodDistField[nc] > nd) { foodDistField[nc] = nd; foodQ.push_back(nc); } }
        if (y < N - 1) { int nc = c + N; if (grid[nc] == 1 && foodDistField[nc] > nd) { foodDistField[nc] = nd; foodQ.push_back(nc); } }
    }
}

void init(const State& s) {
    S = &s; N = s.size; me = s.me; n = (int)s.players.size();
    grid.assign(N * N, 0);
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
        Pos p{ x, y };
        grid[ID(x, y)] = !s.is_land(p) ? 0 : (s.is_wall(p) ? 2 : 1);
    }
    int tot = N * N;
    foodMaskS.assign(tot, 0);
    blk.assign(tot, 0);
    bfsD.assign(tot, 0);
    bfsQ.assign(tot, 0);
    bfsV.assign(tot, 0);
    foodQ.assign(tot, 0);
    stampCnt = 0;
    foodMaskCur.assign(tot, 0);
    for (Pos p : s.food) if (inb(p.x, p.y)) foodMaskCur[ID(p.x, p.y)] = 1;
    for (Pos p : s.neutral) if (inb(p.x, p.y)) foodMaskCur[ID(p.x, p.y)] = 1;
    computeFoodDistField();

    straight.resize(n);
    for (int i = 0; i < n; ++i) straight[i] = s.players[i].dir;
    greedy = straight;
    safeDirs.assign(n, {});
    for (int i = 0; i < n; ++i) {
        if (i == me) continue;
        const Player& q = s.players[i];
        if (!q.alive) continue;
        Dir best = q.dir; double bestSc = -1e18;
        for (int d = 0; d < 4; ++d) {
            Dir dd = (Dir)d;
            if (!acceptsFor(q, dd)) continue;
            Pos h = move(q.head(), dd);
            if (!s.is_land(h) || s.is_wall(h)) continue;
            std::vector<Dir> ord = straight; ord[i] = dd;
            State sim = simulate(s, ord);
            if (!sim.players[i].alive) continue;
            safeDirs[i].push_back(d);
            double sc = 0;
            if (foodMaskCur[ID(h.x, h.y)]) sc += 1000;
            else {
                int fd = foodDistField[ID(h.x, h.y)];
                if (fd > 10000) fd = 10000;
                sc -= fd;
            }
            if (d == (int)q.dir) sc += 3;
            if (sc > bestSc) { bestSc = sc; best = dd; }
        }
        greedy[i] = best;
        if (safeDirs[i].empty()) safeDirs[i].push_back((int)q.dir);
    }
    // attacker model: each opponent beelines toward our head
    attacker = straight;
    Pos myHead = s.players[me].head();
    for (int i = 0; i < n; ++i) {
        if (i == me) continue;
        const Player& q = s.players[i];
        if (!q.alive) continue;
        int bestD = INT_MAX; Dir best = q.dir;
        for (int d : safeDirs[i]) {
            Pos h = move(q.head(), (Dir)d);
            int dist = std::abs(h.x - myHead.x) + std::abs(h.y - myHead.y);
            if (dist < bestD) { bestD = dist; best = (Dir)d; }
        }
        attacker[i] = best;
    }
    randModels.clear();
    std::mt19937 rng(12345);
    for (int k = 0; k < 2; ++k) {
        std::vector<Dir> ord = straight;
        for (int i = 0; i < n; ++i) {
            if (i == me || !s.players[i].alive) continue;
            if (safeDirs[i].empty()) continue;
            int pick = (int)(rng() % safeDirs[i].size());
            ord[i] = (Dir)safeDirs[i][pick];
        }
        randModels.push_back(ord);
    }
}

double heuristic(const State& cur, const State& sim) {
    const Player& P = sim.players[me];
    if (!P.alive) return NEG;
    int tot = N * N;
    std::fill(foodMaskS.begin(), foodMaskS.end(), 0);
    for (Pos p : sim.food) if (inb(p.x, p.y)) foodMaskS[ID(p.x, p.y)] = 1;
    for (Pos p : sim.neutral) if (inb(p.x, p.y)) foodMaskS[ID(p.x, p.y)] = 1;

    double sc = 1000.0;
    for (int i = 0; i < n; ++i) {
        if (i == me) continue;
        if (cur.players[i].alive && !sim.players[i].alive) sc += 3000.0;
    }
    if (sim.done) {
        int pa = P.alive ? 1 : 0;
        int pk = P.alive ? P.length() : P.death;
        int better = 0, equal = 0;
        for (int i = 0; i < n; ++i) {
            if (i == me) continue;
            const Player& q = sim.players[i];
            int qa = q.alive ? 1 : 0;
            int qk = q.alive ? q.length() : q.death;
            if (qa > pa || (qa == pa && qk > pk)) ++better;
            else if (qa == pa && qk == pk) ++equal;
        }
        double rank = 1.0 + better + equal / 2.0;
        sc += (n - rank) * 1e6;
        int alive = 0; for (int i = 0; i < n; ++i) if (sim.players[i].alive) ++alive;
        if (alive == 1) sc += 1e6;
    }
    sc += P.hp * 2.0;
    sc += P.length() * 4.0;
    int curHp = cur.players[me].hp;
    bool ate = P.length() > cur.players[me].length();
    if (ate) sc += 300.0 + (curHp < 40 ? 400.0 : 0.0);

    // space: block sea/wall and ALL bodies (conservative self-trap detection)
    for (int c = 0; c < tot; ++c) blk[c] = (grid[c] != 1) ? 1 : 0;
    for (const Player& q : sim.players) if (q.alive)
        for (Pos p : q.body) if (inb(p.x, p.y)) blk[ID(p.x, p.y)] = 1;
    Pos hh = P.head(); blk[ID(hh.x, hh.y)] = 0;
    int space = bfsRun(hh, -1);
    if (space < 8) sc -= 100000.0;
    else if (space < 20) sc -= 20000.0;
    sc += space * 2.0;

    // food distance: block only OTHER bodies (optimistic guidance)
    for (int c = 0; c < tot; ++c) blk[c] = (grid[c] != 1) ? 1 : 0;
    for (const Player& q : sim.players) if (q.alive && q.id != me)
        for (Pos p : q.body) if (inb(p.x, p.y)) blk[ID(p.x, p.y)] = 1;
    int fd = bfsRun(P.head(), -2);
    int w = (curHp < 30) ? 30 : 4;
    if (fd >= BIGD) sc -= 2000.0; else sc -= fd * w;

    // tail reachability: block all bodies except head and tail
    for (int c = 0; c < tot; ++c) blk[c] = (grid[c] != 1) ? 1 : 0;
    for (const Player& q : sim.players) if (q.alive)
        for (Pos p : q.body) if (inb(p.x, p.y)) blk[ID(p.x, p.y)] = 1;
    blk[ID(hh.x, hh.y)] = 0;
    if (!P.body.empty()) {
        Pos tl = P.body.back(); blk[ID(tl.x, tl.y)] = 0;
        int td = bfsRun(hh, ID(tl.x, tl.y));
        if (td >= BIGD) sc -= 4000.0;
        else sc += 150.0 - td * 2.0;
    }

    // danger from nearby opponents
    Pos myh = P.head();
    for (int i = 0; i < n; ++i) {
        if (i == me || !sim.players[i].alive) continue;
        Pos oh = sim.players[i].head();
        int dx = std::abs(oh.x - myh.x), dy = std::abs(oh.y - myh.y);
        int cheb = std::max(dx, dy);
        if (cheb == 1) {
            if (sim.players[i].length() > P.length()) sc -= 1500.0;
            else sc += 100.0;
        } else if (cheb == 2) {
            if (sim.players[i].length() > P.length()) sc -= 100.0;
        }
    }
    return sc;
}

// Deep search with straight opponents. depth = number of additional our-moves.
double deepSearch(const State& orig, const State& s, int depth) {
    const Player& P = s.players[me];
    if (!P.alive) return NEG;
    if (s.done || depth == 0) return heuristic(orig, s);
    double best = NEG;
    int n2 = (int)s.players.size();
    for (int d = 0; d < 4; ++d) {
        Dir dd = (Dir)d;
        if (!acceptsFor(P, dd)) continue;
        Pos h = move(P.head(), dd);
        if (!s.is_land(h) || s.is_wall(h)) continue;
        std::vector<Dir> ord(n2);
        for (int i = 0; i < n2; ++i) ord[i] = s.players[i].dir;
        ord[me] = dd;
        State sim = simulate(s, ord);
        if (!sim.players[me].alive) continue;
        best = std::max(best, deepSearch(orig, sim, depth - 1));
    }
    if (best == NEG) return -50000.0;
    return best;
}

double evalMove(Dir d) {
    const State& s = *S;
    double wsum = 0, acc = 0;
    auto run = [&](const std::vector<Dir>& base, double w, double deathPen, bool deep) {
        std::vector<Dir> ord = base; ord[me] = d;
        State sim = simulate(s, ord);
        double val;
        if (sim.players[me].alive) {
            if (deep) val = deepSearch(s, sim, 2);
            else val = heuristic(s, sim);
        } else val = deathPen;
        acc += w * val; wsum += w;
    };
    run(straight, 1.0, -1e7, true);
    run(greedy, 1.0, -1e7, false);
    run(attacker, 0.4, -1e5, false);
    for (const auto& rm : randModels) run(rm, 0.2, -1e5, false);
    return acc / wsum;
}

} // namespace

Dir decide(const State& s) {
    if (s.done || s.me < 0 || s.me >= (int)s.players.size() || !s.players[s.me].alive) {
        return UP;
    }
    init(s);
    const Player& P = s.players[me];
    std::vector<Dir> cands;
    for (int d = 0; d < 4; ++d) if (s.can_move((Dir)d)) cands.push_back((Dir)d);
    if (cands.empty()) return P.dir;
    double bestSc = NEG; Dir best = cands[0];
    for (Dir d : cands) {
        double sc = evalMove(d);
        if (DBG) fprintf(stderr, "turn %d dir %d score %.1f\n", s.turn, (int)d, sc);
        if (sc > bestSc) { bestSc = sc; best = d; }
    }
    if (DBG) fprintf(stderr, "turn %d -> %d\n", s.turn, (int)best);
    return best;
}
