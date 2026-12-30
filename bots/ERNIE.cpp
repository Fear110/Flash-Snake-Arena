#include "snake.hpp"
#include <vector>
#include <algorithm>
#include <cmath>

using namespace snake;

namespace {

constexpr int DX[4] = {0, 1, 0, -1};
constexpr int DY[4] = {-1, 0, 1, 0};

inline int cid(int x, int y, int N) { return y * N + x; }

struct Fields {
    std::vector<int> distFood;
    std::vector<int> distNeutral;
};

void bfsField(const State& s, const std::vector<Pos>& targets,
              std::vector<int>& dist, int maxd) {
    int N = s.size;
    dist.assign(N * N, maxd);
    std::vector<int> q;
    q.reserve(N * N);
    for (const auto& t : targets) {
        int c = cid(t.x, t.y, N);
        if (dist[c] == maxd) { dist[c] = 0; q.push_back(c); }
    }
    size_t head = 0;
    while (head < q.size()) {
        int c = q[head++];
        int cx = c % N, cy = c / N;
        int nd = dist[c] + 1;
        if (nd > maxd) continue;
        for (int k = 0; k < 4; k++) {
            int nx = cx + DX[k], ny = cy + DY[k];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            int nc = cid(nx, ny, N);
            if (dist[nc] != maxd) continue;
            if (!s.is_land({nx, ny}) || s.is_wall({nx, ny})) continue;
            dist[nc] = nd;
            q.push_back(nc);
        }
    }
}

int floodArea(const State& s, Pos start, Pos tail, int cap, bool& tailOk) {
    int N = s.size;
    tailOk = false;
    std::vector<char> occ(N * N, 0);
    for (const auto& p : s.players)
        if (p.alive)
            for (const auto& c : p.body) occ[cid(c.x, c.y, N)] = 1;
    std::vector<char> vis(N * N, 0);
    std::vector<int> st;
    int sc = cid(start.x, start.y, N);
    if (sc < 0 || sc >= N * N) return 0;
    vis[sc] = 1;
    st.push_back(sc);
    int tcell = cid(tail.x, tail.y, N);
    int cnt = 0;
    while (!st.empty() && cnt < cap) {
        int c = st.back(); st.pop_back(); cnt++;
        if (c == tcell) { tailOk = true; }
        int cx = c % N, cy = c / N;
        for (int k = 0; k < 4; k++) {
            int nx = cx + DX[k], ny = cy + DY[k];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            int nc = cid(nx, ny, N);
            if (vis[nc]) continue;
            if (!s.is_land({nx, ny}) || s.is_wall({nx, ny})) continue;
            if (occ[nc] && nc != tcell) continue;
            vis[nc] = 1;
            st.push_back(nc);
        }
    }
    return cnt;
}

// Max length among enemies that could move into cell t next resolution.
int threatAt(const State& s, int me, Pos t) {
    int maxLen = -1;
    for (const auto& e : s.players) {
        if (e.id == me || !e.alive || e.body.empty()) continue;
        Pos eh = e.head();
        int dx = t.x - eh.x, dy = t.y - eh.y;
        if (std::abs(dx) + std::abs(dy) != 1) continue;
        Dir d = (dx == 1) ? RIGHT : (dx == -1) ? LEFT : (dy == 1) ? DOWN : UP;
        if (d == opposite(e.dir)) continue;
        if (e.length() >= 2 && move(eh, d) == e.body[1]) continue;
        if (e.length() > maxLen) maxLen = e.length();
    }
    return maxLen;
}

struct Ctx {
    Fields F;
    int me = 0;
    long nodes = 0;
    bool timeUp = false;
    double margin = 2.0;
};

// Approximate an opponent's move: head toward the nearest food, else straight.
Dir greedyDir(const State& s, const Player& e, const Fields& F,
              const std::vector<char>& occ) {
    int N = s.size;
    Pos h = e.head();
    Dir bestDir = e.dir;
    int bestVal = 1 << 30;
    for (Dir d : {UP, RIGHT, DOWN, LEFT}) {
        if (d == opposite(e.dir)) continue;
        Pos t = move(h, d);
        if (!s.is_land(t) || s.is_wall(t)) continue;
        if (occ[cid(t.x, t.y, N)]) continue;
        int v = F.distFood[cid(t.x, t.y, N)];
        if (v < bestVal) { bestVal = v; bestDir = d; }
    }
    return bestDir;
}

void buildOrders(const State& s, int me, Dir myDir, const Fields& F,
                 std::vector<Dir>& orders) {
    orders.resize(s.players.size());
    bool adversarial = s.players.size() <= 4;
    Pos myT = move(s.players[me].head(), myDir);
    int N = s.size;
    std::vector<char> occ(N * N, 0);
    for (const auto& p : s.players)
        if (p.alive && !p.body.empty())
            for (const auto& c : p.body) occ[cid(c.x, c.y, N)] = 1;
    for (size_t i = 0; i < orders.size(); ++i) {
        const Player& p = s.players[i];
        if ((int)i == me) { orders[i] = myDir; continue; }
        if (!p.alive || p.body.empty()) { orders[i] = p.dir; continue; }
        if (adversarial) {
            Pos eh = p.head();
            int dx = myT.x - eh.x, dy = myT.y - eh.y;
            if (std::abs(dx) + std::abs(dy) == 1) {
                Dir d = (dx == 1) ? RIGHT : (dx == -1) ? LEFT : (dy == 1) ? DOWN : UP;
                if (d != opposite(p.dir)) { orders[i] = d; continue; } // contest
            }
        }
        orders[i] = greedyDir(s, p, F, occ);
    }
}

double evalState(const State& s, int me, const Fields& F) {
    const Player& m = s.players[me];
    if (!m.alive) return -1e9;
    Pos h = m.head();
    int N = s.size;
    if (h.x < 0 || h.x >= N || h.y < 0 || h.y >= N) return -1e9;
    double sc = 0.0;
    double crowd = (double)s.players.size();
    double proxScale = std::max(0.0, std::min(1.0, (crowd - 2.0) / 6.0));
    sc += m.length() * 15.0;
    sc += m.hp * 1.0;
    int df = F.distFood[cid(h.x, h.y, N)];
    double foodW = (m.hp < 50) ? 5.5 : 4.0;
    sc -= std::min(df, 40) * foodW;
    int dn = F.distNeutral[cid(h.x, h.y, N)];
    if (dn < 20) sc -= dn * 1.5;
    bool tailOk = false;
    int area = floodArea(s, h, m.body.back(), 90, tailOk);
    sc += std::min(area, 60) * 1.3;
    if (!tailOk && area < 90) sc -= 80.0;
    for (const auto& q : s.players) {
        if (q.id == me || !q.alive) continue;
        Pos qh = q.head();
        int d = std::abs(qh.x - h.x) + std::abs(qh.y - h.y);
        bool longer = q.length() >= m.length();
        if (d <= 1) sc -= longer ? 70.0 : 25.0 * proxScale;
        else if (d <= 2) sc -= longer ? 30.0 : 12.0 * proxScale;
        else if (d <= 3) sc -= (longer ? 8.0 : 3.0) * proxScale;
    }
    return sc;
}

void genCandidates(const State& s, int me, std::vector<Dir>& out, bool avoidContest,
                   bool allowEnemyTail) {
    const Player& m = s.players[me];
    int N = s.size;
    std::vector<char> occ(N * N, 0), isTail(N * N, 0), tailOwner(N * N, -1);
    for (const auto& p : s.players) {
        if (!p.alive || p.body.empty()) continue;
        for (const auto& c : p.body) occ[cid(c.x, c.y, N)] = 1;
        int tc = cid(p.body.back().x, p.body.back().y, N);
        isTail[tc] = 1;
        tailOwner[tc] = (char)p.id;
    }
    out.clear();
    Pos h = m.head();
    if (h.x < 0) return;
    for (Dir d : {UP, RIGHT, DOWN, LEFT}) {
        if (!s.can_move(d)) continue;
        Pos t = move(h, d);
        int c = cid(t.x, t.y, N);
        if (occ[c]) {
            if (!isTail[c]) continue;
            if (!allowEnemyTail && tailOwner[c] != me) continue; // enemy tail may not vacate
        }
        out.push_back(d);
    }
    if (avoidContest && !out.empty()) {
        std::vector<Dir> filtered;
        for (Dir d : out) {
            Pos t = move(m.head(), d);
            if (threatAt(s, me, t) >= m.length()) continue;
            filtered.push_back(d);
        }
        if (!filtered.empty()) out.swap(filtered);
    }
}

double search(const State& s, int depth, Ctx& ctx) {
    if (depth <= 0 || ctx.timeUp) return evalState(s, ctx.me, ctx.F);
    if ((++ctx.nodes & 7) == 0 && budget_left() < ctx.margin) { ctx.timeUp = true; return evalState(s, ctx.me, ctx.F); }
    std::vector<Dir> cands;
    genCandidates(s, ctx.me, cands, true, false);
    if (cands.empty()) return evalState(s, ctx.me, ctx.F);
    double best = -1e18;
    std::vector<Dir> orders;
    for (Dir d : cands) {
        buildOrders(s, ctx.me, d, ctx.F, orders);
        State ns = simulate(s, orders);
        double v = search(ns, depth - 1, ctx);
        if (v > best) best = v;
        if (ctx.timeUp) break;
    }
    return best;
}

} // namespace

Dir decide(const State& s) {
    int me = s.me;
    if (me < 0 || me >= (int)s.players.size()) return RIGHT;
    const Player& m = s.players[me];
    if (!m.alive || m.body.empty()) return m.dir;

    Ctx ctx;
    ctx.me = me;
    bfsField(s, s.food, ctx.F.distFood, 40);
    bfsField(s, s.neutral, ctx.F.distNeutral, 25);

    std::vector<Dir> cands;
    genCandidates(s, me, cands, true, false);
    if (cands.empty()) genCandidates(s, me, cands, false, false);
    if (cands.empty()) genCandidates(s, me, cands, false, true);
    if (cands.empty()) return m.dir;

    double margin = (s.turn == 0) ? 150.0 : 2.5;
    int maxDepth;
    bool many = s.players.size() > 4;
    if (s.turn == 0) maxDepth = 14;
    else if (s.turn < 4) maxDepth = 5;
    else maxDepth = many ? 6 : 7;
    ctx.margin = margin;
    Dir bestDir = cands[0];
    double bestVal = -1e18;

    for (int depth = 1; depth <= maxDepth; ++depth) {
        ctx.timeUp = false;
        double localBest = -1e18;
        Dir localDir = bestDir;
        std::vector<Dir> orders;
        for (Dir d : cands) {
            buildOrders(s, me, d, ctx.F, orders);
            State ns = simulate(s, orders);
            double v = search(ns, depth - 1, ctx);
            if (v > localBest) { localBest = v; localDir = d; }
            if (ctx.timeUp) break;
        }
        if (ctx.timeUp) break;
        bestVal = localBest;
        bestDir = localDir;
        if (bestVal > 5e8) break;
        if (budget_left() < margin) break;
    }
    return bestDir;
}