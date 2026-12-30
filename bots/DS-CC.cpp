#include "snake.hpp"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <vector>

using namespace snake;

namespace {

constexpr int MAXN = 104;
constexpr int MAXC = MAXN * MAXN;
constexpr int MAXP = 16;
constexpr int HORIZON = 120;
constexpr int16_t INF_T = 30000;

struct Scratch {
    uint8_t land[MAXC];
    uint8_t wall[MAXC];
    uint8_t food[MAXC];
    uint8_t neutral[MAXC];
    uint8_t blocked[MAXC];
    int16_t reach[MAXC];
    int16_t queue[MAXC];
    int16_t openDist[MAXC];
    int16_t oppDist[MAXC];
    int16_t freeT[MAXC];
    int16_t bestT[MAXC];
    int32_t stamp[MAXC];
    uint8_t foodMark[MAXC];
    int32_t blockGen[MAXC];
    int32_t foodGen[MAXC];
    int32_t reachGen[MAXC];
    int32_t occGen[MAXC];
    std::vector<int> buckets[HORIZON + 2];
};

Scratch G;
int gGen = 0;
int gEvalGen = 0;
int gOccGen = 0;

const int DX[4] = {0, 1, 0, -1};
const int DY[4] = {-1, 0, 1, 0};

// ===================== 2-player minimax =====================
constexpr int MAXL = 512;
constexpr double VAL_DEATH = 1e6;
constexpr double VAL_LIMIT = 2e5;

struct MS {
    int16_t b0[MAXL], b1[MAXL];
    int16_t l0, l1;
    int8_t d0, d1;
    int16_t h0, h1;
    int16_t turn;
    int16_t fc[24];
    int8_t fk[24];
    int16_t nf;
};

MS mstk[14];
int gLimitTurn = 400;

inline int nbCell(int c, int d, int N) {
    int x = c % N + DX[d], y = c / N + DY[d];
    if (x < 0 || y < 0 || x >= N || y >= N) return -1;
    return y * N + x;
}

inline void ms_side_eval(const MS& s, int side, int N, int& area, int& foodDist, bool& tailOk) {
    const int total = N * N;
    for (int c = 0; c < total; ++c) G.reach[c] = -1;
    int head = side == 0 ? s.b0[0] : s.b1[0];
    int tail = side == 0 ? s.b0[s.l0 - 1] : s.b1[s.l1 - 1];
    int qh = 0, qt = 0;
    G.reach[head] = 0;
    G.queue[qt++] = head;
    area = 0; foodDist = 30; tailOk = false;
    while (qh < qt) {
        int c = G.queue[qh++];
        int dist = G.reach[c];
        if (c == tail && dist > 0) tailOk = true;
        int cx = c % N, cy = c / N;
        for (int dd = 0; dd < 4; ++dd) {
            int nx = cx + DX[dd], ny = cy + DY[dd];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            int nc = ny * N + nx;
            if (G.reach[nc] != -1) continue;
            if (G.blocked[nc] && nc != tail) continue;
            G.reach[nc] = (int16_t)(dist + 1);
            if (nc != tail) {
                G.queue[qt++] = nc;
                ++area;
            }
            if (G.foodMark[nc] && dist + 1 < foodDist) foodDist = dist + 1;
        }
    }
}

double ms_eval(const MS& s, int N) {
    const int total = N * N;
    for (int c = 0; c < total; ++c) {
        G.blocked[c] = (!G.land[c] || G.wall[c]) ? 1 : 0;
        G.foodMark[c] = 0;
    }
    for (int i = 0; i < s.l0; ++i) G.blocked[s.b0[i]] = 1;
    for (int i = 0; i < s.l1; ++i) G.blocked[s.b1[i]] = 1;
    for (int i = 0; i < s.nf; ++i) G.foodMark[s.fc[i]] = 1;
    int a0, a1, f0, f1; bool t0, t1;
    ms_side_eval(s, 0, N, a0, f0, t0);
    ms_side_eval(s, 1, N, a1, f1, t1);
    double v = 140.0 * (double)(s.l0 - s.l1);
    v += 1.0 * (double)(a0 - a1);
    int fd = f0 - f1;
    if (fd > 15) fd = 15;
    if (fd < -15) fd = -15;
    v -= 8.0 * (double)fd;
    v += 20.0 * (double)((t0 ? 1 : 0) - (t1 ? 1 : 0));
    v += 0.05 * (double)(s.h0 - s.h1);
    {
        int n0 = s.l0 + 4, n1 = s.l1 + 4;
        if (a0 < n0) v -= 900.0 * (double)(n0 - a0);
        else if (a0 < 2 * s.l0 + 8) v -= 22.0 * (double)(2 * s.l0 + 8 - a0);
        if (a1 < n1) v += 900.0 * (double)(n1 - a1);
        else if (a1 < 2 * s.l1 + 8) v += 22.0 * (double)(2 * s.l1 + 8 - a1);
    }
    return v;
}

// returns 1 if terminal (termVal set), 0 if child state produced in t
inline int ms_step(const MS& s, int nd0, int nd1, int N, MS& t, double& termVal) {
    int dir0 = s.d0, dir1 = s.d1;
    if (nd0 >= 0 && nd0 != ((s.d0 + 2) & 3)) dir0 = nd0;
    if (nd1 >= 0 && nd1 != ((s.d1 + 2) & 3)) dir1 = nd1;
    int t0 = nbCell(s.b0[0], dir0, N);
    int t1 = nbCell(s.b1[0], dir1, N);
    int e0 = -1, e1 = -1;
    for (int i = 0; i < s.nf; ++i) {
        if (s.fc[i] == t0) e0 = i;
        if (s.fc[i] == t1) e1 = i;
    }
    bool grow0 = e0 >= 0, grow1 = e1 >= 0;
    bool dead0 = false, dead1 = false;
    {
        if (t0 < 0 || !G.land[t0] || G.wall[t0]) dead0 = true;
        else {
            int end0 = s.l0 - 1 - (grow0 ? 0 : 1);
            for (int i = 0; i <= end0; ++i) if (s.b0[i] == t0) { dead0 = true; break; }
            if (!dead0) {
                int end1 = s.l1 - 1 - (grow1 ? 0 : 1);
                for (int i = 0; i <= end1; ++i) if (s.b1[i] == t0) { dead0 = true; break; }
            }
        }
        if (t1 < 0 || !G.land[t1] || G.wall[t1]) dead1 = true;
        else {
            int end1 = s.l1 - 1 - (grow1 ? 0 : 1);
            for (int i = 0; i <= end1; ++i) if (s.b1[i] == t1) { dead1 = true; break; }
            if (!dead1) {
                int end0 = s.l0 - 1 - (grow0 ? 0 : 1);
                for (int i = 0; i <= end0; ++i) if (s.b0[i] == t1) { dead1 = true; break; }
            }
        }
        if (t0 == t1 && t0 >= 0 && !dead0 && !dead1) {
            if (s.l0 > s.l1) dead1 = true;
            else if (s.l1 > s.l0) dead0 = true;
            else { dead0 = true; dead1 = true; }
        }
        if (!dead0 && !grow0 && s.h0 <= 1) dead0 = true;
        if (!dead1 && !grow1 && s.h1 <= 1) dead1 = true;
    }
    if (dead0 || dead1) {
        if (dead0 && dead1) termVal = 0.0;
        else if (dead0) termVal = -VAL_DEATH + (double)s.turn;
        else termVal = VAL_DEATH - (double)s.turn;
        return 1;
    }
    t.d0 = (int8_t)dir0; t.d1 = (int8_t)dir1;
    int end0 = s.l0 - 1 - (grow0 ? 0 : 1);
    for (int i = end0; i >= 0; --i) t.b0[i + 1] = s.b0[i];
    t.b0[0] = (int16_t)t0;
    t.l0 = (int16_t)(end0 + 2);
    int end1 = s.l1 - 1 - (grow1 ? 0 : 1);
    for (int i = end1; i >= 0; --i) t.b1[i + 1] = s.b1[i];
    t.b1[0] = (int16_t)t1;
    t.l1 = (int16_t)(end1 + 2);
    t.h0 = (int16_t)(grow0 ? 100 : s.h0 - 1);
    t.h1 = (int16_t)(grow1 ? 100 : s.h1 - 1);
    t.turn = (int16_t)(s.turn + 1);
    t.nf = 0;
    int rm = (e0 >= 0) ? e0 : e1;
    for (int i = 0; i < s.nf; ++i) {
        if (i == rm) continue;
        t.fc[t.nf] = s.fc[i];
        t.fk[t.nf] = s.fk[i];
        ++t.nf;
    }
    if (t.turn >= gLimitTurn) {
        if (t.l0 > t.l1) termVal = VAL_LIMIT;
        else if (t.l1 > t.l0) termVal = -VAL_LIMIT;
        else termVal = 0.0;
        return 1;
    }
    return 0;
}

struct MMContext {
    int N;
    std::chrono::steady_clock::time_point deadline;
    int nodes;
    bool aborted;
};

inline bool mmTimeUp(MMContext& ctx) {
    if ((++ctx.nodes & 15) == 0 && std::chrono::steady_clock::now() > ctx.deadline) ctx.aborted = true;
    return ctx.aborted;
}

void mmOrderMoves(const MS& s, int side, int N, int oppTarget, int out[3], int& n) {
    int h = side == 0 ? s.b0[0] : s.b1[0];
    int sd = side == 0 ? s.d0 : s.d1;
    int tmpD[3]; double sc[3]; int cnt = 0;
    for (int d = 0; d < 4; ++d) {
        if (d == ((sd + 2) & 3)) continue;
        int tc = nbCell(h, d, N);
        double q = 0;
        if (side == 1 && tc >= 0 && tc == oppTarget) q += 200;
        if (tc >= 0) {
            for (int i = 0; i < s.nf; ++i) if (s.fc[i] == tc) { q += 60; break; }
        }
        if (d == sd) q += 8;
        tmpD[cnt] = d; sc[cnt] = q; ++cnt;
    }
    for (int i = 0; i < cnt; ++i)
        for (int j = i + 1; j < cnt; ++j)
            if (sc[j] > sc[i]) { std::swap(sc[i], sc[j]); std::swap(tmpD[i], tmpD[j]); }
    n = cnt;
    for (int i = 0; i < cnt; ++i) out[i] = tmpD[i];
    if (side == 0 && oppTarget >= 0) {
        // prefer previously best / straight already handled
    }
}

double mmSearch(const MS& s, int level, int pairs, double alpha, double beta, MMContext& ctx) {
    if (pairs == 0) return ms_eval(s, ctx.N);
    if (mmTimeUp(ctx)) return 0.0;
    const int N = ctx.N;
    int ord0[3]; int n0 = 0;
    mmOrderMoves(s, 0, N, -1, ord0, n0);
    double best = -1e18;
    for (int i0 = 0; i0 < n0; ++i0) {
        int d0 = ord0[i0];
        int myT = nbCell(s.b0[0], d0, N);
        int ord1[3]; int n1 = 0;
        mmOrderMoves(s, 1, N, myT, ord1, n1);
        double worst = 1e18;
        for (int i1 = 0; i1 < n1; ++i1) {
            double termVal = 0.0;
            MS& ch = mstk[level + 1];
            int term = ms_step(s, d0, ord1[i1], N, ch, termVal);
            double v;
            if (term) v = termVal;
            else v = mmSearch(ch, level + 1, pairs - 1, alpha, std::min(beta, worst), ctx);
            if (ctx.aborted) return 0.0;
            if (v < worst) worst = v;
            if (worst <= alpha) break;
        }
        if (worst > best) best = worst;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }
    return best;
}

bool mmChoose(const State& st, const Player& P, int oppId, int N, double budgetMs, int& outDir, double& outVal) {
    outVal = -1e18;
    MS& root = mstk[0];
    const Player& Q = st.players[oppId];
    int l0 = (int)P.body.size(), l1 = (int)Q.body.size();
    if (l0 > MAXL || l1 > MAXL) return false;
    root.l0 = (int16_t)l0; root.l1 = (int16_t)l1;
    for (int i = 0; i < l0; ++i) root.b0[i] = (int16_t)(P.body[i].y * N + P.body[i].x);
    for (int i = 0; i < l1; ++i) root.b1[i] = (int16_t)(Q.body[i].y * N + Q.body[i].x);
    root.d0 = (int8_t)P.dir; root.d1 = (int8_t)Q.dir;
    root.h0 = (int16_t)P.hp; root.h1 = (int16_t)Q.hp;
    root.turn = (int16_t)st.turn;
    root.nf = 0;
    for (const Pos& p : st.food) if (root.nf < 24) { root.fc[root.nf] = (int16_t)(p.y * N + p.x); root.fk[root.nf] = 0; ++root.nf; }
    for (const Pos& p : st.neutral) if (root.nf < 24) { root.fc[root.nf] = (int16_t)(p.y * N + p.x); root.fk[root.nf] = 1; ++root.nf; }
    gLimitTurn = st.limit;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds((long long)(budgetMs * 1000.0));
    int bestDir = -1;
    int ord0[3]; int n0 = 0;
    mmOrderMoves(root, 0, N, -1, ord0, n0);
    if (n0 == 0) return false;
    for (int pairs = 1; pairs <= 7; ++pairs) {
        MMContext ctx{N, deadline, 0, false};
        double alpha = -1e18, beta = 1e18;
        double best = -1e18;
        int iterBest = -1;
        // put previous best first
        int order[3]; int no = 0;
        if (bestDir >= 0) {
            order[no++] = bestDir;
            for (int i = 0; i < n0; ++i) if (ord0[i] != bestDir) order[no++] = ord0[i];
        } else {
            for (int i = 0; i < n0; ++i) order[no++] = ord0[i];
        }
        for (int i0 = 0; i0 < no; ++i0) {
            int d0 = order[i0];
            int myT = nbCell(root.b0[0], d0, N);
            int ord1[3]; int n1 = 0;
            mmOrderMoves(root, 1, N, myT, ord1, n1);
            double worst = 1e18;
            for (int i1 = 0; i1 < n1; ++i1) {
                double termVal = 0.0;
                MS& ch = mstk[1];
                int term = ms_step(root, d0, ord1[i1], N, ch, termVal);
                double v;
                if (term) v = termVal;
                else v = mmSearch(ch, 1, pairs - 1, alpha, std::min(beta, worst), ctx);
                if (ctx.aborted) break;
                if (v < worst) worst = v;
                if (worst <= alpha) break;
            }
            if (ctx.aborted) break;
            if (worst > best) { best = worst; iterBest = d0; }
            if (best > alpha) alpha = best;
        }
        if (ctx.aborted) break;
        if (iterBest >= 0) { bestDir = iterBest; outDir = bestDir; outVal = best; }
#ifdef PROBE
        fprintf(stderr, "mm pairs=%d nodes=%d best=%d val=%.1f\n", pairs, ctx.nodes, iterBest, best);
#endif
    }
    return bestDir >= 0;
}
// ===================== end 2-player minimax =====================

// ===================== 3-4 player minimax =====================
constexpr int MAXK4 = 5;
struct MSG {
    int16_t b[MAXK4][MAXL];
    int16_t l[MAXK4];
    int8_t d[MAXK4];
    int16_t hp[MAXK4];
    int16_t turn;
    int16_t fc[24];
    int8_t fk[24];
    int16_t nf;
    uint8_t alive;
};
MSG gstk[8];

double msgEval(const MSG& s, int N) {
    int gen = ++gEvalGen;
    for (int i = 0; i < MAXK4; ++i) if (s.alive & (1 << i))
        for (int j = 0; j < s.l[i]; ++j) G.blockGen[s.b[i][j]] = gen;
    for (int j = 0; j < s.nf; ++j) G.foodGen[s.fc[j]] = gen;
    int head = s.b[0][0];
    int tail = s.b[0][s.l[0] - 1];
    int qh = 0, qt = 0;
    G.reachGen[head] = gen;
    G.reach[head] = 0;
    G.queue[qt++] = head;
    int area = 0, fdist = 30;
    bool tok = false;
    while (qh < qt) {
        int c = G.queue[qh++];
        int dist = G.reach[c];
        if (c == tail && dist > 0) tok = true;
        int cx = c % N, cy = c / N;
        for (int dd = 0; dd < 4; ++dd) {
            int nx = cx + DX[dd], ny = cy + DY[dd];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            int nc = ny * N + nx;
            if (G.reachGen[nc] == gen) continue;
            if (!G.land[nc] || G.wall[nc]) continue;
            if (nc != tail && G.blockGen[nc] == gen) continue;
            G.reachGen[nc] = gen;
            G.reach[nc] = (int16_t)(dist + 1);
            if (nc != tail) { G.queue[qt++] = nc; ++area; }
            if (G.foodGen[nc] == gen && dist + 1 < fdist) fdist = dist + 1;
        }
    }
    double l0 = s.l[0];
    int maxLen = -1, sumLen = 0, sumHp = 0, nOpp = 0;
    for (int i = 1; i < MAXK4; ++i) if (s.alive & (1 << i)) {
        if (s.l[i] > maxLen) maxLen = s.l[i];
        sumLen += s.l[i];
        sumHp += s.hp[i];
        ++nOpp;
    }
    if (nOpp == 0) return 0.0;
    double avgLen = (double)sumLen / nOpp;
    double v = 0.0;
    v += 120.0 * (l0 - maxLen) + 20.0 * (l0 - avgLen);
    int capA = 2 * s.l[0] + 20;
    v += 0.5 * (double)(area < capA ? area : capA);
    int fc = fdist > 15 ? 15 : fdist;
    v -= 5.0 * fc;
    v += 16.0 * (tok ? 1.0 : 0.0);
    v += 0.04 * (s.hp[0] - (double)sumHp / nOpp);
    {
        int n0 = s.l[0] + 4;
        if (area < n0) v -= 900.0 * (double)(n0 - area);
        else if (area < 2 * s.l[0] + 8) v -= 22.0 * (double)(2 * s.l[0] + 8 - area);
    }
    return v;
}

inline int msgStep(const MSG& s, const int chosen[4], int N, MSG& t, double& termVal) {
    int tgt[MAXK4]; bool grow[MAXK4]; int eidx[MAXK4]; int dirs[MAXK4];
    for (int i = 0; i < MAXK4; ++i) {
        grow[i] = false; eidx[i] = -1; tgt[i] = -1; dirs[i] = s.d[i];
        if (!(s.alive & (1 << i))) continue;
        int nd = chosen[i]; int d = s.d[i];
        if (nd >= 0 && nd != ((d + 2) & 3)) d = nd;
        dirs[i] = d;
        tgt[i] = nbCell(s.b[i][0], d, N);
    }
    for (int i = 0; i < MAXK4; ++i) {
        if (!(s.alive & (1 << i))) continue;
        for (int j = 0; j < s.nf; ++j) if (s.fc[j] == tgt[i]) { eidx[i] = j; grow[i] = true; break; }
    }
    int ogen = ++gOccGen;
    for (int j = 0; j < MAXK4; ++j) {
        if (!(s.alive & (1 << j))) continue;
        int endj = s.l[j] - 1 - (grow[j] ? 0 : 1);
        for (int x = 0; x <= endj; ++x) G.occGen[s.b[j][x]] = ogen;
    }
    bool dead[MAXK4]; for (int i = 0; i < MAXK4; ++i) dead[i] = false;
    for (int i = 0; i < MAXK4; ++i) {
        if (!(s.alive & (1 << i))) continue;
        int tc = tgt[i];
        if (tc < 0 || !G.land[tc] || G.wall[tc]) { dead[i] = true; continue; }
        if (G.occGen[tc] == ogen) { dead[i] = true; continue; }
        if (!grow[i] && s.hp[i] <= 1) dead[i] = true;
    }
    for (int i = 0; i < MAXK4; ++i) {
        if (!(s.alive & (1 << i)) || dead[i]) continue;
        int tc = tgt[i];
        int mx = -1, cntMax = 0, who = -1;
        for (int j = 0; j < MAXK4; ++j) {
            if (!(s.alive & (1 << j))) continue;
            if (tgt[j] != tc) continue;
            if (s.l[j] > mx) { mx = s.l[j]; cntMax = 1; who = j; }
            else if (s.l[j] == mx) { ++cntMax; who = -1; }
        }
        if (!(cntMax == 1 && who == i)) dead[i] = true;
    }
    int aliveAfter = 0;
    for (int i = 0; i < MAXK4; ++i) if ((s.alive & (1 << i)) && !dead[i]) ++aliveAfter;
    if (!(s.alive & 1) || dead[0]) {
        termVal = -VAL_DEATH + (double)s.turn;
        return 1;
    }
    if (aliveAfter <= 1) {
        termVal = VAL_DEATH - (double)s.turn;
        return 1;
    }
    int newLen[MAXK4]; for (int i = 0; i < MAXK4; ++i) newLen[i] = 0;
    for (int i = 0; i < MAXK4; ++i) {
        if (!(s.alive & (1 << i)) || dead[i]) continue;
        newLen[i] = s.l[i] + (grow[i] ? 1 : 0);
    }
    if (s.turn + 1 >= gLimitTurn) {
        double better = 0, equal = 0;
        for (int i = 1; i < MAXK4; ++i) {
            if (!(s.alive & (1 << i)) || dead[i]) continue;
            if (newLen[i] > newLen[0]) better += 1.0;
            else if (newLen[i] == newLen[0]) equal += 1.0;
        }
        double rank = 1.0 + better + equal * 0.5;
        termVal = 200.0 * ((aliveAfter + 1) / 2.0 - rank);
        return 1;
    }
    t.alive = s.alive;
    for (int i = 0; i < MAXK4; ++i) {
        if (!(s.alive & (1 << i)) || dead[i]) {
            t.alive = (uint8_t)(t.alive & ~(1 << i));
            t.l[i] = 0; t.hp[i] = 0; t.d[i] = s.d[i]; t.b[i][0] = 0;
            continue;
        }
        int endi = s.l[i] - 1 - (grow[i] ? 0 : 1);
        for (int x = endi; x >= 0; --x) t.b[i][x + 1] = s.b[i][x];
        t.b[i][0] = (int16_t)tgt[i];
        t.l[i] = (int16_t)(endi + 2);
        t.d[i] = (int8_t)dirs[i];
        t.hp[i] = (int16_t)(grow[i] ? 100 : s.hp[i] - 1);
    }
    t.turn = (int16_t)(s.turn + 1);
    t.nf = 0;
    for (int j = 0; j < s.nf; ++j) {
        bool eaten = false;
        for (int i = 0; i < MAXK4; ++i) if (eidx[i] == j && !dead[i]) { eaten = true; break; }
        if (eaten) continue;
        t.fc[t.nf] = s.fc[j];
        t.fk[t.nf] = s.fk[j];
        ++t.nf;
    }
    return 0;
}

struct MMGContext {
    int N;
    std::chrono::steady_clock::time_point deadline;
    int nodes;
    bool aborted;
};

inline bool mmgTimeUp(MMGContext& ctx) {
    if ((++ctx.nodes & 15) == 0 && std::chrono::steady_clock::now() > ctx.deadline) ctx.aborted = true;
    return ctx.aborted;
}

void mmgOrder(const MSG& s, int who, int N, int out[3], int& n) {
    int h = s.b[who][0], sd = s.d[who];
    int tmpD[3]; double sc[3]; int cnt = 0;
    for (int d = 0; d < 4; ++d) {
        if (d == ((sd + 2) & 3)) continue;
        int tc = nbCell(h, d, N);
        double q = 0;
        if (tc >= 0) {
            for (int j = 0; j < s.nf; ++j) if (s.fc[j] == tc) { q += 60; break; }
            if (who != 0) {
                int myH = s.b[0][0];
                int tx = tc % N, ty = tc / N, hx = myH % N, hy = myH / N;
                int dm = (tx - hx >= 0 ? tx - hx : hx - tx) + (ty - hy >= 0 ? ty - hy : hy - ty);
                if (dm <= 1) q += 100;
            }
        }
        if (d == sd) q += 8;
        tmpD[cnt] = d; sc[cnt] = q; ++cnt;
    }
    for (int i = 0; i < cnt; ++i)
        for (int j = i + 1; j < cnt; ++j)
            if (sc[j] > sc[i]) { std::swap(sc[i], sc[j]); std::swap(tmpD[i], tmpD[j]); }
    n = cnt;
    for (int i = 0; i < cnt; ++i) out[i] = tmpD[i];
}

struct MoveSet { int m[MAXK4]; };

double mmgSearch(const MSG& s, int level, int pairs, int mover, MoveSet moves, double alpha, double beta, MMGContext& ctx) {
    const int N = ctx.N;
    int i = mover;
    while (i < MAXK4 && !(s.alive & (1 << i))) ++i;
    if (i >= MAXK4) {
        MSG& ch = gstk[level + 1];
        double termVal = 0.0;
        int term = msgStep(s, moves.m, N, ch, termVal);
        if (term) return termVal;
        if (pairs <= 1) return msgEval(ch, N);
        MoveSet next; for (int i = 0; i < MAXK4; ++i) next.m[i] = -1;
        return mmgSearch(ch, level + 1, pairs - 1, 0, next, alpha, beta, ctx);
    }
    if (mmgTimeUp(ctx)) return 0.0;
    int ord[3]; int n = 0;
    mmgOrder(s, i, N, ord, n);
    if (i == 0) {
        double best = -1e18;
        for (int oi = 0; oi < n; ++oi) {
            MoveSet nm = moves;
            nm.m[0] = ord[oi];
            double v = mmgSearch(s, level, pairs, 1, nm, alpha, beta, ctx);
            if (ctx.aborted) return 0.0;
            if (v > best) best = v;
            if (best > alpha) alpha = best;
            if (alpha >= beta) break;
        }
        return best;
    } else {
        double worst = 1e18;
        for (int oi = 0; oi < n; ++oi) {
            MoveSet nm = moves;
            nm.m[i] = ord[oi];
            double v = mmgSearch(s, level, pairs, i + 1, nm, alpha, std::min(beta, worst), ctx);
            if (ctx.aborted) return 0.0;
            if (v < worst) worst = v;
            if (worst <= alpha) break;
        }
        return worst;
    }
}

bool mmgChoose(const State& st, int N, double budgetMs, int& outDir, double& outVal) {
    outVal = -1e18;
    MSG& root = gstk[0];
    root.nf = 0;
    root.alive = 0;
    root.turn = (int16_t)st.turn;
    for (int i = 0; i < MAXK4; ++i) { root.l[i] = 0; root.hp[i] = 0; root.d[i] = 0; root.b[i][0] = 0; }
    int slot = 0;
    for (int q = 0; q < (int)st.players.size(); ++q) {
        const Player& Q = st.players[q];
        if (!Q.alive || Q.body.empty()) continue;
        int sl = (q == st.me) ? 0 : slot + 1;
        if (q != st.me) ++slot;
        if (sl >= MAXK4) return false;
        int len = (int)Q.body.size();
        if (len > MAXL) return false;
        root.l[sl] = (int16_t)len;
        root.hp[sl] = (int16_t)Q.hp;
        root.d[sl] = (int8_t)Q.dir;
        for (int i = 0; i < len; ++i) root.b[sl][i] = (int16_t)(Q.body[i].y * N + Q.body[i].x);
        root.alive = (uint8_t)(root.alive | (1 << sl));
    }
    if (!(root.alive & 1)) return false;
    for (const Pos& p : st.food) if (root.nf < 24) { root.fc[root.nf] = (int16_t)(p.y * N + p.x); root.fk[root.nf] = 0; ++root.nf; }
    for (const Pos& p : st.neutral) if (root.nf < 24) { root.fc[root.nf] = (int16_t)(p.y * N + p.x); root.fk[root.nf] = 1; ++root.nf; }
    gLimitTurn = st.limit;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds((long long)(budgetMs * 1000.0));
    int ord0[3]; int n0 = 0;
    mmgOrder(root, 0, N, ord0, n0);
    if (n0 == 0) return false;
    int bestDir = -1;
    for (int pairs = 1; pairs <= 3; ++pairs) {
        MMGContext ctx{N, deadline, 0, false};
        double alpha = -1e18, beta = 1e18;
        double best = -1e18;
        int iterBest = -1;
        int order[3]; int no = 0;
        if (bestDir >= 0) {
            order[no++] = bestDir;
            for (int i = 0; i < n0; ++i) if (ord0[i] != bestDir) order[no++] = ord0[i];
        } else {
            for (int i = 0; i < n0; ++i) order[no++] = ord0[i];
        }
        for (int i0 = 0; i0 < no; ++i0) {
            MoveSet moves; for (int i = 0; i < MAXK4; ++i) moves.m[i] = -1; moves.m[0] = order[i0];
            double v = mmgSearch(root, 1, pairs, 1, moves, alpha, beta, ctx);
#ifdef PROBE
            fprintf(stderr, "  mmg pairs=%d rootmove=%d v=%.1f\n", pairs, order[i0], v);
#endif
            if (ctx.aborted) break;
            if (v > best) { best = v; iterBest = order[i0]; }
            if (best > alpha) alpha = best;
        }
        if (ctx.aborted) break;
        if (iterBest >= 0) { bestDir = iterBest; outDir = bestDir; outVal = best; }
#ifdef PROBE
        fprintf(stderr, "mmg pairs=%d nodes=%d best=%d val=%.1f\n", pairs, ctx.nodes, iterBest, best);
#endif
    }
    return bestDir >= 0;
}
// ===================== end 3-4 player minimax =====================


} // namespace

Dir decide(const State& s) {
    const int me = s.me;
    const int nP = (int)s.players.size();
    if (me < 0 || me >= nP) return UP;
    const Player& P = s.players[me];
    if (P.body.empty()) return P.dir;
    const int N = s.size;
    const int total = N * N;

    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            int c = y * N + x;
            bool l = y < (int)s.land.size() && x < (int)s.land[y].size() && s.land[y][x] == '1';
            G.land[c] = l ? 1 : 0;
            G.wall[c] = 0;
            G.food[c] = 0;
            G.neutral[c] = 0;
        }
    }
    for (const Pos& p : s.walls)
        if (p.x >= 0 && p.y >= 0 && p.x < N && p.y < N) G.wall[p.y * N + p.x] = 1;
    for (const Pos& p : s.food)
        if (p.x >= 0 && p.y >= 0 && p.x < N && p.y < N) G.food[p.y * N + p.x] = 1;
    for (const Pos& p : s.neutral)
        if (p.x >= 0 && p.y >= 0 && p.x < N && p.y < N) G.neutral[p.y * N + p.x] = 1;

    // 2-player minimax (duel maps or late-game 2 survivors on small boards)
    {
        int aliveCnt = 0, oppId = -1;
        for (int q = 0; q < nP; ++q) {
            const Player& Q = s.players[q];
            if (Q.alive && !Q.body.empty()) {
                ++aliveCnt;
                if (q != me) oppId = q;
            }
        }
        double bl = budget_left();
        if (aliveCnt == 2 && oppId >= 0 && N <= 32) {
            double budgetMs = (bl > 100.0) ? 150.0 : 4.5;
            int mv = -1; double mvVal = -1e18;
            if (mmChoose(s, P, oppId, N, budgetMs, mv, mvVal) && mv >= 0 && mv != (int)opposite(P.dir) &&
                mvVal > -VAL_DEATH * 0.5) {
                return Dir(mv);
            }
        } else if (aliveCnt >= 3 && aliveCnt <= 5) {
            double budgetMs = (bl > 100.0) ? 150.0 : 4.6;
            int mv = -1; double mvVal = -1e18;
            if (mmgChoose(s, N, budgetMs, mv, mvVal) && mv >= 0 && mv != (int)opposite(P.dir) &&
                mvVal > -VAL_DEATH * 0.5) {
                return Dir(mv);
            }
        }
    }

    static const int DX[4] = {0, 1, 0, -1};
    static const int DY[4] = {-1, 0, 1, 0};

    // Openness: distance to nearest sea/wall cell (capped).
    {
        int qh = 0, qt = 0;
        for (int c = 0; c < total; ++c) {
            if (!G.land[c] || G.wall[c]) {
                G.openDist[c] = 0;
                G.queue[qt++] = c;
            } else {
                G.openDist[c] = 8;
            }
        }
        while (qh < qt) {
            int c = G.queue[qh++];
            int cd = G.openDist[c];
            if (cd >= 4) continue;
            int cx = c % N, cy = c / N;
            for (int dd = 0; dd < 4; ++dd) {
                int nx = cx + DX[dd], ny = cy + DY[dd];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int nc = ny * N + nx;
                if (G.openDist[nc] > cd + 1) {
                    G.openDist[nc] = cd + 1;
                    G.queue[qt++] = nc;
                }
            }
        }
    }

    const int myLen = (int)P.body.size();
    const int myHp = P.hp;
    const Pos myHead = P.head();

    // Opponent possible next-step head targets (statically legal, non-reverse).
    int qtargets[MAXP][3];
    int nqt[MAXP];
    bool qgrow[MAXP];
    for (int q = 0; q < nP; ++q) { nqt[q] = 0; qgrow[q] = false; }
    for (int q = 0; q < nP; ++q) {
        const Player& Q = s.players[q];
        if (q == me || !Q.alive || Q.body.empty()) continue;
        Pos qh = Q.head();
        for (int d = 0; d < 4; ++d) {
            if (d == (int)opposite(Q.dir)) continue;
            Pos t = move(qh, Dir(d));
            if (t.x < 0 || t.y < 0 || t.x >= N || t.y >= N) continue;
            int c = t.y * N + t.x;
            if (!G.land[c] || G.wall[c]) continue;
            if (nqt[q] < 3) qtargets[q][nqt[q]++] = c;
            if (G.food[c] || G.neutral[c]) qgrow[q] = true;
        }
    }

    // Opponent static distance map (ignores bodies, optimistic for them).
    {
        for (int c = 0; c < total; ++c) G.oppDist[c] = 60;
        int oqh = 0, oqt = 0;
        for (int q = 0; q < nP; ++q) {
            const Player& Q = s.players[q];
            if (q == me || !Q.alive || Q.body.empty()) continue;
            Pos hq = Q.head();
            if (hq.x < 0 || hq.y < 0 || hq.x >= N || hq.y >= N) continue;
            int c = hq.y * N + hq.x;
            if (G.oppDist[c] > 0) { G.oppDist[c] = 0; G.queue[oqt++] = c; }
        }
        while (oqh < oqt) {
            int c = G.queue[oqh++];
            if (G.oppDist[c] >= 40) continue;
            int cx = c % N, cy = c / N;
            for (int dd = 0; dd < 4; ++dd) {
                int nx = cx + DX[dd], ny = cy + DY[dd];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int nc = ny * N + nx;
                if (!G.land[nc] || G.wall[nc]) continue;
                if (G.oppDist[nc] > G.oppDist[c] + 1) {
                    G.oppDist[nc] = G.oppDist[c] + 1;
                    G.queue[oqt++] = nc;
                }
            }
        }
    }

    double best = -1e18;
    int bestd = (int)P.dir;

    for (int d = 0; d < 4; ++d) {
        if (d == (int)opposite(P.dir)) continue;
        Pos hpos = move(myHead, Dir(d));
        bool dead = false;
        bool grow = false;
        int h = -1;
        if (hpos.x < 0 || hpos.y < 0 || hpos.x >= N || hpos.y >= N) {
            dead = true;
        } else {
            h = hpos.y * N + hpos.x;
            if (!G.land[h] || G.wall[h]) {
                dead = true;
            } else {
                grow = (G.food[h] || G.neutral[h]);
                for (int i = 0; i < myLen; ++i) {
                    if (i == myLen - 1 && !grow) continue;
                    if (P.body[i] == hpos) { dead = true; break; }
                }
                if (!dead) {
                    for (int q = 0; q < nP && !dead; ++q) {
                        const Player& Q = s.players[q];
                        if (q == me || !Q.alive) continue;
                        int Lq = (int)Q.body.size();
                        for (int i = 0; i < Lq; ++i) {
                            if (i == Lq - 1 && !qgrow[q]) continue;
                            if (Q.body[i] == hpos) { dead = true; break; }
                        }
                    }
                }
                if (!dead && myHp <= 1 && !grow) dead = true;
            }
        }

        double score;
        int riskLong = 0, riskTie = 0, riskShort = 0;
        int visited = 0, dFood = -1, mob = 0, safeMob = 0, tailArr = INF_T, minCloseArea = 1000000;
        int newLen = myLen + (grow ? 1 : 0);
        if (dead) {
            score = -1e7;
        } else {
            for (int q = 0; q < nP; ++q) {
                const Player& Q = s.players[q];
                if (q == me || !Q.alive || Q.body.empty()) continue;
                bool tgt = false;
                for (int t = 0; t < nqt[q]; ++t)
                    if (qtargets[q][t] == h) { tgt = true; break; }
                if (tgt) {
                    int Lq = (int)Q.body.size();
                    if (Lq > myLen) ++riskLong;
                    else if (Lq == myLen) ++riskTie;
                    else ++riskShort;
                }
            }


            const int hpNew = grow ? 100 : myHp - 1;

            // Static flood fill for reachable free area (own body and opponent bodies block).
            for (int c = 0; c < total; ++c) {
                G.blocked[c] = (!G.land[c] || G.wall[c]) ? 1 : 0;
                G.reach[c] = -1;
            }
            for (int i = 0; i < myLen; ++i) {
                if (i == myLen - 1 && !grow) continue;
                Pos b = P.body[i];
                G.blocked[b.y * N + b.x] = 1;
            }
            G.blocked[h] = 1;
            Pos tailpos = (!grow) ? P.body[myLen - 2] : P.body[myLen - 1];
            int tailc = tailpos.y * N + tailpos.x;
            for (int q = 0; q < nP; ++q) {
                const Player& Q = s.players[q];
                if (q == me || !Q.alive) continue;
                int Lq = (int)Q.body.size();
                for (int i = 0; i < Lq; ++i) {
                    if (i == Lq - 1 && !qgrow[q]) continue;
                    Pos b = Q.body[i];
                    G.blocked[b.y * N + b.x] = 1;
                }
            }

            int qh = 0, qt = 0;
            G.reach[h] = 0;
            G.queue[qt++] = h;
            visited = 0;
            while (qh < qt) {
                int c = G.queue[qh++];
                int dist = G.reach[c];
                int cx = c % N, cy = c / N;
                for (int dd = 0; dd < 4; ++dd) {
                    int nx = cx + DX[dd], ny = cy + DY[dd];
                    if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                    int nc = ny * N + nx;
                    if (G.reach[nc] != -1) continue;
                    if (nc == tailc) {
                        G.reach[nc] = dist + 1;
                        continue;
                    }
                    if (G.blocked[nc]) continue;
                    G.reach[nc] = dist + 1;
                    G.queue[qt++] = nc;
                    ++visited;
                }
            }

            // Time-expanded search: own body cells open up as the tail advances.
            for (int c = 0; c < total; ++c) {
                if (!G.land[c] || G.wall[c]) { G.freeT[c] = INF_T; continue; }
                G.freeT[c] = 0;
                G.bestT[c] = INF_T;
            }
            for (int i = 0; i < myLen; ++i) {
                if (i == myLen - 1 && !grow) continue;
                Pos b = P.body[i];
                int c = b.y * N + b.x;
                int ft = newLen - i - 1;
                if (ft < G.freeT[c]) G.freeT[c] = (int16_t)ft;
            }
            G.freeT[h] = (int16_t)newLen;
            for (int q = 0; q < nP; ++q) {
                if (q == me) continue;
                const Player& Q = s.players[q];
                if (!Q.alive) continue;
                int Lq = (int)Q.body.size();
                for (int i = 0; i < Lq; ++i) {
                    if (i == Lq - 1 && !qgrow[q]) continue;
                    Pos b = Q.body[i];
                    G.freeT[b.y * N + b.x] = INF_T;
                }
            }
            for (int t = 0; t <= HORIZON + 1; ++t) G.buckets[t].clear();
            G.bestT[h] = 0;
            G.buckets[0].push_back(h);
            dFood = -1;
            const int HMAX = std::min(HORIZON, 2 * newLen + 30);
            int dFoodCost = -1, dFoodSteps = -1;
            for (int t = 0; t <= HMAX; ++t) {
                auto& bkt = G.buckets[t];
                for (size_t bi = 0; bi < bkt.size(); ++bi) {
                    int c = bkt[bi];
                    if (G.bestT[c] != t) continue;
                    int cx = c % N, cy = c / N;
                    for (int dd = 0; dd < 4; ++dd) {
                        int nx = cx + DX[dd], ny = cy + DY[dd];
                        if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                        int nc = ny * N + nx;
                        int ft = G.freeT[nc];
                        if (ft >= INF_T) continue;
                        int nt = t + 1;
                        if (nt < ft) nt = ft;
                        if (nt > HMAX) continue;
                        if (nt < G.bestT[nc]) {
                            G.bestT[nc] = (int16_t)nt;
                            G.buckets[nt].push_back(nc);
                            if (nc != h && (G.food[nc] || G.neutral[nc])) {
                                int od = G.oppDist[nc];
                                int pen = 0;
                                if (nt <= 10) {
                                    for (int q = 0; q < nP; ++q) {
                                        const Player& Q = s.players[q];
                                        if (q == me || !Q.alive || Q.body.empty()) continue;
                                        if (od < nt + 1) { if (pen < 4) pen = 4; }
                                        if (od == nt + 1 && (int)Q.body.size() >= myLen && pen < 20) pen = 20;
                                    }
                                }
                                int cost = nt + pen;
                                if (dFoodCost < 0 || cost < dFoodCost) { dFoodCost = cost; dFoodSteps = nt; }
#ifdef PROBE
                                fprintf(stderr, "   foodcell (%d,%d) nt=%d od=%d pen=%d cost=%d\n", nc % N, nc / N, nt, od, pen, cost);
#endif
                            }
                        }
                    }
                }
            }
            dFood = dFoodCost;
            tailArr = G.bestT[tailc];

            // Next-step mobility from h (static).
            mob = 0; safeMob = 0;
            for (int dd = 0; dd < 4; ++dd) {
                if (dd == ((d + 2) & 3)) continue;
                int nx = h % N + DX[dd], ny = h / N + DY[dd];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int nc = ny * N + nx;
                if (G.blocked[nc] && nc != tailc) continue;
                ++mob;
                bool risky = false;
                for (int q = 0; q < nP && !risky; ++q) {
                    const Player& Q = s.players[q];
                    if (q == me || !Q.alive || Q.body.empty()) continue;
                    if ((int)Q.body.size() < newLen) continue;
                    for (int t = 0; t < nqt[q]; ++t)
                        if (qtargets[q][t] == nc) { risky = true; break; }
                }
                if (!risky) ++safeMob;
            }

            // Enclosure check: can one opponent move seal our reachable area below body size?
            minCloseArea = 1000000;
            const int need = newLen + 3;
            for (int q = 0; q < nP; ++q) {
                const Player& Q = s.players[q];
                if (q == me || !Q.alive || Q.body.empty()) continue;
                for (int ti = 0; ti < nqt[q]; ++ti) {
                    int tc = qtargets[q][ti];
                    if (tc == h || tc == tailc || G.blocked[tc]) continue;
                    ++gGen;
                    if (gGen <= 0) {
                        for (int c = 0; c < total; ++c) G.stamp[c] = 0;
                        gGen = 1;
                    }
                    int q2h = 0, q2t = 0;
                    G.stamp[h] = gGen;
                    G.queue[q2t++] = h;
                    int cnt = 0;
                    while (q2h < q2t && cnt < need) {
                        int c = G.queue[q2h++];
                        int cx = c % N, cy = c / N;
                        for (int dd = 0; dd < 4; ++dd) {
                            int nx = cx + DX[dd], ny = cy + DY[dd];
                            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                            int nc = ny * N + nx;
                            if (G.stamp[nc] == gGen) continue;
                            if (nc == tc || G.blocked[nc]) continue;
                            G.stamp[nc] = gGen;
                            G.queue[q2t++] = nc;
                            ++cnt;
                        }
                    }
                    if (cnt < minCloseArea) minCloseArea = cnt;
                }
            }

            double sp = 0;
            double ftime = grow ? 0.0 : (dFood >= 0 ? (double)dFood : 25.0);
            sp -= 40.0 * ftime;
            if (grow) {
                int nf = (dFoodSteps >= 0 ? dFoodSteps : 30);
                sp -= 0.4 * std::min(nf, 40);
                sp += 5.0 * std::min(riskShort, 2);
            }
            if (dFoodSteps >= 0) {
                int slack = hpNew - dFoodSteps;
                if (slack < 0) sp -= 5000.0;
                else if (slack < 10) sp -= (10 - slack) * 30.0;
            } else if (!grow && hpNew < 20) {
                sp -= 5000.0;
            }
            sp += std::min(visited, 80) * 1.0;
            if (visited < newLen) sp -= (newLen - visited) * 80.0;
            else {
                int safeNeed = newLen * 2 + 10;
                if (visited < safeNeed) sp -= (safeNeed - visited) * 15.0;
            }
            if (tailArr < INF_T) sp += 10.0;
            if (tailArr >= INF_T && visited < newLen + 6)
                sp -= (newLen + 6 - visited) * 30.0;
            sp += 9.0 * std::min(safeMob, 2);
            if (mob == 0) sp -= 2500.0;
            else if (safeMob == 0) sp -= 900.0;
            else if (mob == 1) sp -= 20.0;
            sp += 0.8 * std::min((int)G.openDist[h], 4);
            if (minCloseArea < newLen) sp -= 900.0;
            else if (minCloseArea < newLen + 3) sp -= 200.0;
            int rlW = 420 + (grow ? 250 : 0);
            int rtW = 90 + (grow ? 160 : 0);
            sp -= riskLong * rlW;
            sp -= riskTie * rtW;
            if (d == (int)P.dir) sp += 0.5;
            score = sp;
        }

        if (score > best) {
            best = score;
            bestd = d;
        }
#ifdef PROBE
        if (dead) fprintf(stderr, "d=%d DEAD score=%.1f\n", d, score);
        else fprintf(stderr, "d=%d grow=%d riskL=%d riskT=%d riskS=%d vis=%d dF=%d tailA=%d mob=%d smob=%d open=%d close=%d newLen=%d score=%.1f\n",
                     d, (int)grow, riskLong, riskTie, riskShort, visited, dFood, (int)tailArr, mob, safeMob, (int)G.openDist[h], minCloseArea, newLen, score);
#endif
    }
    return Dir(bestd);
}
