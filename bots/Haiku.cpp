#include "snake.hpp"
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <vector>
using namespace snake;

namespace {

constexpr int MAXC = 100 * 100;
constexpr int INF = 30000;
static const int DX[4] = {0, 1, 0, -1};
static const int DY[4] = {-1, 0, 1, 0};

uint8_t gLand[MAXC];
uint8_t gWall[MAXC];
int gN = 0, gCells = 0;

uint8_t lFood[MAXC], lNeut[MAXC], lOth[MAXC], lOwn[MAXC], lDanger[MAXC];
int16_t lDist[MAXC], lQueue[MAXC];

inline int cellOf(int x, int y, int n) { return y * n + x; }

inline bool atFood(const State& st, Pos t) {
    for (const Pos& f : st.food) if (f == t) return true;
    return false;
}
inline bool atNeutral(const State& st, Pos t) {
    for (const Pos& f : st.neutral) if (f == t) return true;
    return false;
}

float leafEval(const State& st, int me, int rootTurn) {
    const int n = st.size, cells = n * n;
    const Player& mp = st.players[me];
    if (!mp.alive || mp.body.empty()) {
        float sc = -1.0e6f;
        for (const Player& q : st.players) {
            if (q.id == me) continue;
            if (q.alive && !q.body.empty()) sc -= 3000.0f;
            else {
                if (q.death < mp.death) sc += 3000.0f;
                else if (q.death == mp.death) sc += 0.0f;
                else sc -= 3000.0f;
            }
        }
        return sc;
    }
    const int myLen = mp.length();
    const Pos mh = mp.head();
    const int mhp = mp.hp;

    std::memset(lFood, 0, cells);
    std::memset(lNeut, 0, cells);
    std::memset(lOth, 0, cells);
    std::memset(lOwn, 0, cells);
    std::memset(lDanger, 0, cells);
    for (const Pos& f : st.food) if (f.x >= 0 && f.y >= 0 && f.x < n && f.y < n) lFood[cellOf(f.x, f.y, n)] = 1;
    for (const Pos& f : st.neutral) if (f.x >= 0 && f.y >= 0 && f.x < n && f.y < n) lNeut[cellOf(f.x, f.y, n)] = 1;

    int sumLen = 0, maxLen = -1, aliveOthers = 0, deadOthers = 0;
    struct OInfo { int len; Pos head; int lastIdx; bool canGrow; };
    OInfo oi[8];
    for (const Player& q : st.players) {
        if (q.id == me) {
            int L = q.length();
            for (int i = 0; i + 1 < L; ++i) {
                const Pos& c = q.body[i];
                if (c.x >= 0 && c.y >= 0 && c.x < n && c.y < n) lOwn[cellOf(c.x, c.y, n)] = 1;
            }
            continue;
        }
        if (q.alive && !q.body.empty()) {
            int L = q.length();
            OInfo& o = oi[q.id];
            o.len = L; o.head = q.head(); o.lastIdx = L - 1;
            for (int i = 0; i + 1 < L; ++i) {
                const Pos& c = q.body[i];
                if (c.x >= 0 && c.y >= 0 && c.x < n && c.y < n) lOth[cellOf(c.x, c.y, n)] = 1;
            }
            bool cg = false;
            for (int d = 0; d < 4; ++d) {
                Pos t = move(o.head, Dir(d));
                if (L >= 2 && t == q.body[1]) continue;
                if (t.x < 0 || t.y < 0 || t.x >= n || t.y >= n) continue;
                int tc = cellOf(t.x, t.y, n);
                if (lFood[tc] || lNeut[tc]) { cg = true; break; }
            }
            o.canGrow = cg;
            ++aliveOthers; sumLen += L; if (L > maxLen) maxLen = L;
        } else ++deadOthers;
    }
    for (const Player& q : st.players) {
        if (q.id == me || !q.alive || q.body.empty()) continue;
        if (oi[q.id].canGrow) {
            const Pos& c = q.body[q.length() - 1];
            if (c.x >= 0 && c.y >= 0 && c.x < n && c.y < n) lOth[cellOf(c.x, c.y, n)] = 1;
        }
    }

    const int hi = cellOf(mh.x, mh.y, n);
    std::memset(lDist, 0xFF, sizeof(int16_t) * cells);
    int qh = 0, qt = 0;
    lDist[hi] = 0;
    lQueue[qt++] = (int16_t)hi;
    int area = 0, dFood = INF, dNeut = INF, nFood = 0, nNeut = 0;
    bool tailReach = false;
    int tailC = -1;
    if (myLen >= 2) {
        const Pos& tc = mp.body[myLen - 1];
        if (tc.x >= 0 && tc.y >= 0 && tc.x < n && tc.y < n) tailC = cellOf(tc.x, tc.y, n);
    }
    while (qh < qt) {
        int c = lQueue[qh++];
        int dc = lDist[c];
        ++area;
        if (lFood[c]) { ++nFood; if (dc < dFood) dFood = dc; }
        if (lNeut[c]) { ++nNeut; if (dc < dNeut) dNeut = dc; }
        if (c == tailC) tailReach = true;
        int x = c % n, y = c / n;
        int nd = dc + 1;
        for (int k = 0; k < 4; ++k) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx < 0 || ny < 0 || nx >= n || ny >= n) continue;
            int nc = ny * n + nx;
            if (lDist[nc] != -1) continue;
            if (!gLand[nc] || gWall[nc] || lOth[nc] || lOwn[nc]) continue;
            lDist[nc] = (int16_t)nd;
            lQueue[qt++] = (int16_t)nc;
        }
    }

    for (const Player& q : st.players) {
        if (q.id == me || !q.alive || q.body.empty()) continue;
        int L = q.length();
        if (L < myLen) continue;
        Pos h = q.head();
        for (int d = 0; d < 4; ++d) {
            Pos t = move(h, Dir(d));
            if (L >= 2 && t == q.body[1]) continue;
            if (t.x < 0 || t.y < 0 || t.x >= n || t.y >= n) continue;
            int tc = cellOf(t.x, t.y, n);
            if (!gLand[tc] || gWall[tc]) continue;
            bool bad = false;
            for (int j = 0; j + 1 < L; ++j) if (q.body[j] == t) { bad = true; break; }
            if (bad) continue;
            if (t == q.body[L - 1] && (lFood[tc] || lNeut[tc])) continue;
            lDanger[tc] = 1;
        }
    }

    int safe = 0;
    for (int d = 0; d < 4; ++d) {
        Pos t = move(mh, Dir(d));
        if (myLen >= 2 && t == mp.body[1]) continue;
        if (t.x < 0 || t.y < 0 || t.x >= n || t.y >= n) continue;
        int tc = cellOf(t.x, t.y, n);
        if (!gLand[tc] || gWall[tc]) continue;
        bool growAt = lFood[tc] || lNeut[tc];
        if (lOwn[tc]) continue;
        if (lOth[tc]) continue;
        if (lDanger[tc]) continue;
        if (mhp <= 1 && !growAt) continue;
        ++safe;
    }

    float sc = 100000.0f;
    sc += 38.0f * myLen - 14.0f * sumLen;
    if (aliveOthers == 0) sc += 200000.0f;
    else sc += 12.0f * (myLen - maxLen);
    sc += 2500.0f * deadOthers;
    sc += 1.2f * mhp;

    float wf = 4.0f;
    if (mhp <= 35) wf += (35 - mhp) * 0.5f;
    if (dFood < INF) sc -= wf * dFood;
    else if (mhp <= 35) sc -= 25.0f + (35 - mhp) * 2.2f;
    if (dNeut < INF) sc -= 4.6f * dNeut;
    sc += 2.5f * nFood + 3.0f * nNeut;

    float need = myLen * 1.5f + 3.0f;
    if (area < need) sc -= (need - area) * 22.0f;
    sc += std::min(area, 160) * 0.35f;
    sc += tailReach ? 25.0f : -120.0f;
    if (safe == 0) sc -= 6000.0f;
    else if (safe == 1) sc -= 60.0f;
    else sc += 12.0f * (safe - 1);
    (void)rootTurn;
    return sc;
}

struct Search {
    int me = 0;
    int rootTurn = 0;
    int actors[8];
    int nActors = 0;
    int branchR = 1000000;
    double limitMs = 5.0;
    std::chrono::steady_clock::time_point t0;
    long long nodes = 0;
    bool aborted = false;
};

inline bool timeUp(Search& c) {
    if ((++c.nodes & 7) != 0) return false;
    double el = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c.t0).count();
    if (el >= c.limitMs) c.aborted = true;
    return c.aborted;
}

Dir defaultOrder(const State& st, int q) {
    const Player& p = st.players[q];
    if (!p.alive || p.body.empty()) return p.dir;
    Pos h = p.head();
    int L = p.length();
    const int n = st.size;
    Pos bestT{-1, -1};
    int bestD = INF;
    for (const Pos& f : st.food) {
        int dd = std::abs(f.x - h.x) + std::abs(f.y - h.y);
        if (dd < bestD) { bestD = dd; bestT = f; }
    }
    for (const Pos& f : st.neutral) {
        int dd = std::abs(f.x - h.x) + std::abs(f.y - h.y);
        if (dd - 1 < bestD) { bestD = dd - 1; bestT = f; }
    }
    int score[4];
    for (int d = 0; d < 4; ++d) {
        Pos t = move(h, Dir(d));
        if (t.x < 0 || t.y < 0 || t.x >= n || t.y >= n) { score[d] = -1000000; continue; }
        if (st.land[t.y][t.x] != '1' || gWall[t.y * n + t.x]) { score[d] = -1000000; continue; }
        if (L >= 2 && t == p.body[1]) { score[d] = -1000000; continue; }
        bool bad = false;
        for (int j = 0; j + 1 < L; ++j) if (p.body[j] == t) { bad = true; break; }
        if (bad) { score[d] = -1000000; continue; }
        if (t == p.body[L - 1] && (atFood(st, t) || atNeutral(st, t))) { score[d] = -1000000; continue; }
        int s = 0;
        if (bestT.x >= 0) s -= (std::abs(t.x - bestT.x) + std::abs(t.y - bestT.y)) * 10;
        if (Dir(d) == p.dir) s += 2;
        if (p.hp <= 1 && !(atFood(st, t) || atNeutral(st, t))) s -= 100000;
        score[d] = s;
    }
    int bd = -1, bs = -1000001;
    for (int d = 0; d < 4; ++d) if (score[d] > bs) { bs = score[d]; bd = d; }
    if (bd < 0 || bs <= -1000000) return p.dir;
    return Dir(bd);
}

Pos bestTargetPos(const State& st, Pos h) {
    Pos best{-1, -1};
    int bd = INF;
    for (const Pos& f : st.food) {
        int dd = std::abs(f.x - h.x) + std::abs(f.y - h.y);
        if (dd < bd) { bd = dd; best = f; }
    }
    for (const Pos& f : st.neutral) {
        int dd = std::abs(f.x - h.x) + std::abs(f.y - h.y);
        if (dd - 1 < bd) { bd = dd - 1; best = f; }
    }
    return best;
}

void genOppMoves(const State& st, int q, Dir* out, int& cnt, Pos targetHead) {
    cnt = 0;
    const Player& p = st.players[q];
    if (!p.alive || p.body.empty()) return;
    Pos h = p.head();
    int L = p.length();
    const int n = st.size;
    Dir cand[4];
    int dist[4];
    for (int d = 0; d < 4; ++d) {
        Pos t = move(h, Dir(d));
        if (L >= 2 && t == p.body[1]) continue;
        if (t.x < 0 || t.y < 0 || t.x >= n || t.y >= n) continue;
        if (st.land[t.y][t.x] != '1' || gWall[t.y * n + t.x]) continue;
        bool bad = false;
        for (int j = 0; j + 1 < L; ++j) if (p.body[j] == t) { bad = true; break; }
        if (bad) continue;
        if (t == p.body[L - 1] && (atFood(st, t) || atNeutral(st, t))) continue;
        cand[cnt] = Dir(d);
        dist[cnt] = std::abs(t.x - targetHead.x) + std::abs(t.y - targetHead.y);
        ++cnt;
    }
    for (int i = 1; i < cnt; ++i) {
        Dir cd = cand[i]; int di = dist[i]; int j = i - 1;
        while (j >= 0 && dist[j] > di) { cand[j + 1] = cand[j]; dist[j + 1] = dist[j]; --j; }
        cand[j + 1] = cd; dist[j + 1] = di;
    }
    for (int i = 0; i < cnt; ++i) out[i] = cand[i];
}

float dfs(Search& c, const State& s, int round, int idx, std::vector<Dir>& orders, float alpha, float beta) {
    if (timeUp(c)) return 0.0f;
    if (idx >= c.nActors) {
        State nxt = simulate(s, orders);
        if (round <= 1 || nxt.done) {
            return leafEval(nxt, c.me, c.rootTurn);
        }
        std::vector<Dir> no(orders.size());
        for (size_t i = 0; i < no.size(); ++i) no[i] = defaultOrder(nxt, int(i));
        return dfs(c, nxt, round - 1, 0, no, alpha, beta);
    }
    int q = c.actors[idx];
    const Player& p = s.players[q];
    if (!p.alive || p.body.empty()) {
        orders[q] = defaultOrder(s, q);
        return dfs(c, s, round, idx + 1, orders, alpha, beta);
    }
    const int n = s.size, L = p.length();
    Pos h = p.head();
    if (q == c.me) {
        Pos target = bestTargetPos(s, h);
        Dir ord[4]; int oc = 0;
        int scv[4];
        for (int d = 0; d < 4; ++d) {
            Pos t = move(h, Dir(d));
            if (L >= 2 && t == p.body[1]) continue;
            bool g = (t.x >= 0 && t.y >= 0 && t.x < n && t.y < n) && (atFood(s, t) || atNeutral(s, t));
            int v = 0;
            if (g) v += 100000;
            if (Dir(d) == p.dir) v += 5;
            v -= (std::abs(t.x - target.x) + std::abs(t.y - target.y));
            ord[oc] = Dir(d); scv[oc] = v; ++oc;
        }
        for (int i = 1; i < oc; ++i) {
            Dir cd = ord[i]; int ci = scv[i]; int j = i - 1;
            while (j >= 0 && scv[j] < ci) { ord[j + 1] = ord[j]; scv[j + 1] = scv[j]; --j; }
            ord[j + 1] = cd; scv[j + 1] = ci;
        }
        if (oc == 0) {
            orders[q] = p.dir;
            return dfs(c, s, round, idx + 1, orders, alpha, beta);
        }
        float best = -1e30f;
        for (int i = 0; i < oc; ++i) {
            orders[q] = ord[i];
            float v = dfs(c, s, round, idx + 1, orders, alpha, beta);
            if (c.aborted) return 0.0f;
            if (v > best) best = v;
            if (best > alpha) alpha = best;
            if (alpha >= beta) break;
        }
        return best;
    } else {
        if (std::abs(h.x - s.players[c.me].head().x) + std::abs(h.y - s.players[c.me].head().y) > c.branchR) {
            orders[q] = defaultOrder(s, q);
            return dfs(c, s, round, idx + 1, orders, alpha, beta);
        }
        Dir moves[4]; int mc = 0;
        genOppMoves(s, q, moves, mc, s.players[c.me].head());
        if (mc == 0) {
            orders[q] = defaultOrder(s, q);
            return dfs(c, s, round, idx + 1, orders, alpha, beta);
        }
        float best = 1e30f;
        for (int i = 0; i < mc; ++i) {
            orders[q] = moves[i];
            float v = dfs(c, s, round, idx + 1, orders, alpha, beta);
            if (c.aborted) return 0.0f;
            if (v < best) best = v;
            if (best < beta) beta = best;
            if (alpha >= beta) break;
        }
        return best;
    }
}

} // namespace

Dir decide(const State& s) {
    const auto t0 = std::chrono::steady_clock::now();
    const int n = s.size, cells = n * n, me = s.me;
    if (s.done || me < 0 || me >= (int)s.players.size() || !s.players[me].alive || s.players[me].body.empty())
        return (me >= 0 && me < (int)s.players.size()) ? s.players[me].dir : RIGHT;
    gN = n; gCells = cells;
    std::memset(gWall, 0, cells);
    std::memset(gLand, 0, cells);
    for (int y = 0; y < n; ++y) {
        int rowLen = (y < (int)s.land.size()) ? (int)s.land[y].size() : 0;
        for (int x = 0; x < n; ++x) gLand[y * n + x] = (x < rowLen && s.land[y][x] == '1') ? 1 : 0;
    }
    for (const Pos& p : s.walls) if (p.x >= 0 && p.y >= 0 && p.x < n && p.y < n) gWall[p.y * n + p.x] = 1;

    const Player& mp = s.players[me];
    Pos mh = mp.head();
    int myLen = mp.length();

    Dir rootMoves[4]; int rc = 0;
    for (int d = 0; d < 4; ++d) {
        Pos t = move(mh, Dir(d));
        if (myLen >= 2 && t == mp.body[1]) continue;
        rootMoves[rc++] = Dir(d);
    }
    if (rc <= 1) return rc == 1 ? rootMoves[0] : mp.dir;

    double bl = budget_left();
    double limitMs;
    if (bl > 100.0) limitMs = std::min(1000.0, std::max(40.0, bl * 0.5));
    else limitMs = std::min(6.8, std::max(0.8, bl - 2.4));

    std::vector<Dir> baseOrders(s.players.size());
    for (size_t i = 0; i < baseOrders.size(); ++i) baseOrders[i] = defaultOrder(s, int(i));
    float ordScore[4];
    {
        std::vector<Dir> orders = baseOrders;
        for (int i = 0; i < rc; ++i) {
            orders[me] = rootMoves[i];
            State nxt = simulate(s, orders);
            ordScore[i] = leafEval(nxt, me, s.turn);
        }
        for (int i = 1; i < rc; ++i) {
            Dir md = rootMoves[i]; float sc = ordScore[i]; int j = i - 1;
            while (j >= 0 && ordScore[j] < sc) { rootMoves[j + 1] = rootMoves[j]; ordScore[j + 1] = ordScore[j]; --j; }
            rootMoves[j + 1] = md; ordScore[j + 1] = sc;
        }
    }
    Dir bestMove = rootMoves[0];
    if (!(bl > 100.0) && bl < 3.0) return bestMove;

    int np = (int)s.players.size();
    std::vector<std::pair<int, int>> opps;
    for (int q = 0; q < np; ++q) {
        if (q == me || !s.players[q].alive || s.players[q].body.empty()) continue;
        Pos h = s.players[q].head();
        int dist = std::abs(h.x - mh.x) + std::abs(h.y - mh.y);
        opps.push_back({dist, q});
    }
    std::sort(opps.begin(), opps.end());
    int maxRel = (np <= 2) ? 1 : 2;
    int R = (np <= 2) ? 100000 : (np <= 4 ? 11 : 9);
    int branchR = (np <= 2) ? 100000 : 7;
    Search ctx;
    ctx.me = me; ctx.rootTurn = s.turn; ctx.limitMs = limitMs; ctx.t0 = t0; ctx.branchR = branchR;
    ctx.actors[ctx.nActors++] = me;
    for (auto& it : opps) {
        if ((int)(ctx.nActors - 1) >= maxRel) break;
        if (it.first > R) break;
        ctx.actors[ctx.nActors++] = it.second;
    }

    int maxDepth = (np <= 2) ? 14 : 10;
    std::vector<Dir> rootList(rootMoves, rootMoves + rc);
    for (int depth = 1; depth <= maxDepth; ++depth) {
        float alpha = -1e30f, beta = 1e30f;
        Dir localBest = rootList[0];
        float bestVal = -1e30f;
        bool improved = false;
        std::vector<std::pair<float, Dir>> vals;
        for (int i = 0; i < (int)rootList.size(); ++i) {
            Dir d = rootList[i];
            std::vector<Dir> orders = baseOrders;
            orders[me] = d;
            float v = dfs(ctx, s, depth, 1, orders, alpha, beta);
            if (ctx.aborted) break;
            vals.push_back({v, d});
            if (!improved || v > bestVal) { bestVal = v; localBest = d; improved = true; }
            if (v > alpha) alpha = v;
        }
        if (ctx.aborted) { if (depth == 1) { bestMove = rootList[0]; } break; }
        if (improved) {
            bestMove = localBest;
            std::sort(vals.begin(), vals.end(), [](const std::pair<float,Dir>& a, const std::pair<float,Dir>& b) { return a.first > b.first; });
            rootList.clear();
            for (auto& pv : vals) rootList.push_back(pv.second);
        }
    }
    return bestMove;
}
