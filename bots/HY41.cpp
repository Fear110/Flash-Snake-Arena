#include "snake.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
using namespace snake;

namespace {
constexpr int MAXC = 10000;
static int W, SZ, stampCur = 0;
static int seen[MAXC], distA[MAXC], distB[MAXC], qarr[MAXC];
static unsigned char solidG[MAXC], softG[MAXC], foodG[MAXC], neutrG[MAXC];
static unsigned char reachLonger[MAXC], reachEqual[MAXC], reachShorter[MAXC];

static inline int ID(Pos p) { return p.y * W + p.x; }
static inline bool IN(Pos p) { return p.x >= 0 && p.y >= 0 && p.x < W && p.y < W; }

static int bfs(Pos start, const unsigned char* blocked, int stamp, int* outDist) {
    int h = 0, t = 0;
    int s = ID(start);
    seen[s] = stamp; outDist[s] = 0; qarr[t++] = s;
    int cnt = 1;
    while (h < t) {
        int v = qarr[h++];
        int nd = outDist[v] + 1;
        int y = v / W, x = v - y * W;
        int u;
        if (y > 0)      { u = v - W; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; outDist[u] = nd; qarr[t++] = u; ++cnt; } }
        if (x + 1 < W)  { u = v + 1; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; outDist[u] = nd; qarr[t++] = u; ++cnt; } }
        if (y + 1 < W)  { u = v + W; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; outDist[u] = nd; qarr[t++] = u; ++cnt; } }
        if (x > 0)      { u = v - 1; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; outDist[u] = nd; qarr[t++] = u; ++cnt; } }
    }
    return cnt;
}

static void enemyBfs(const State& s, const unsigned char* blocked, int stamp, int skip) {
    int h = 0, t = 0;
    for (const Player& q : s.players) {
        if (!q.alive || q.id == skip || q.body.empty()) continue;
        int v = ID(q.head());
        if (seen[v] != stamp) { seen[v] = stamp; distA[v] = 0; qarr[t++] = v; }
    }
    while (h < t) {
        int v = qarr[h++];
        int nd = distA[v] + 1;
        int y = v / W, x = v - y * W;
        int u;
        if (y > 0)      { u = v - W; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; distA[u] = nd; qarr[t++] = u; } }
        if (x + 1 < W)  { u = v + 1; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; distA[u] = nd; qarr[t++] = u; } }
        if (y + 1 < W)  { u = v + W; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; distA[u] = nd; qarr[t++] = u; } }
        if (x > 0)      { u = v - 1; if (seen[u] != stamp && !blocked[u]) { seen[u] = stamp; distA[u] = nd; qarr[t++] = u; } }
    }
}

struct Eval {
    double score = 0;
    bool fatal = false;
    int area = 0;
    int foodDist = 999;
};

static Eval evalPos(const State& s, Pos p, const std::vector<Pos>& b,
                    const unsigned char* baseBlocked, double urgency, double hunger,
                    int myLen, bool doVoronoi) {
    Eval r;
    unsigned char blk[MAXC];
    std::memcpy(blk, baseBlocked, SZ);
    blk[ID(p)] = 1;
    for (int i = 0; i < (int)b.size() - 1; ++i) if (IN(b[i])) blk[ID(b[i])] = 1;
    if (IN(b.back())) blk[ID(b.back())] = 0;

    int stamp = ++stampCur;
    r.area = bfs(p, blk, stamp, distA);

    int bestFood = 9999, foodCnt = 0;
    for (Pos f : s.food) {
        int fi = ID(f);
        if (seen[fi] == stamp) { ++foodCnt; if (distA[fi] < bestFood) bestFood = distA[fi]; }
    }
    for (Pos f : s.neutral) {
        int fi = ID(f);
        if (seen[fi] == stamp) { ++foodCnt; if (distA[fi] < bestFood) bestFood = distA[fi]; }
    }
    r.foodDist = bestFood;
    if (bestFood == 9999) {
        for (Pos f : s.food) {
            int md = std::abs(f.x - p.x) + std::abs(f.y - p.y);
            if (md < bestFood) bestFood = md + 8;
        }
        for (Pos f : s.neutral) {
            int md = std::abs(f.x - p.x) + std::abs(f.y - p.y);
            if (md < bestFood) bestFood = md + 8;
        }
        r.score -= 45.0 * urgency;
    } else {
        r.score += (38.0 * urgency) / (1.0 + bestFood);
        r.score += std::min(foodCnt, 6) * 2.5;
    }
    r.foodDist = bestFood;

    r.score += 13.0 * std::log1p((double)r.area);
    if (r.area <= 1) r.fatal = true;
    if (r.area < myLen + 3) r.score -= 700.0;
    else if (r.area < 14) r.score -= 260.0;
    else if (r.area < 26) r.score -= 75.0;

    int adjBlock = 0;
    for (Dir dd : {UP, RIGHT, DOWN, LEFT}) {
        Pos q = move(p, dd);
        if (!IN(q) || blk[ID(q)]) ++adjBlock;
    }
    r.score -= 7.0 * std::max(0, adjBlock - 1);

    if (doVoronoi) {
        int stamp3 = ++stampCur;
        bfs(p, blk, stamp3, distB);
        int stamp4 = ++stampCur;
        enemyBfs(s, blk, stamp4, s.me);
        int vor = 0;
        for (int i = 0; i < SZ; ++i) if (seen[i] == stamp3) {
            if (seen[i] != stamp4 || distB[i] < distA[i]) ++vor;
        }
        r.score += 0.16 * vor;
    }

    (void)hunger;
    return r;
}
}

Dir decide(const State& s) {
    W = s.size; SZ = W * W;
    int me = s.me;
    if (me < 0 || me >= (int)s.players.size()) return UP;
    const Player& M = s.players[me];
    if (!M.alive || M.body.empty()) return M.dir;
    Pos myHead = M.head();
    int myLen = M.length();

    std::memset(solidG, 0, SZ);
    std::memset(softG, 0, SZ);
    std::memset(foodG, 0, SZ);
    std::memset(neutrG, 0, SZ);
    std::memset(reachLonger, 0, SZ);
    std::memset(reachEqual, 0, SZ);
    std::memset(reachShorter, 0, SZ);

    for (Pos p : s.food)    if (IN(p)) foodG[ID(p)] = 1;
    for (Pos p : s.neutral) if (IN(p)) neutrG[ID(p)] = 1;
    for (Pos p : s.walls)   if (IN(p)) solidG[ID(p)] = 1;
    for (int y = 0; y < W; ++y)
        for (int x = 0; x < W; ++x)
            if (y >= (int)s.land.size() || x >= (int)s.land[y].size() || s.land[y][x] != '1')
                solidG[y * W + x] = 1;

    for (const Player& q : s.players) {
        if (!q.alive || q.body.empty()) continue;
        for (int i = 0; i < q.length() - 1; ++i) {
            Pos p = q.body[i];
            if (IN(p)) solidG[ID(p)] = 1;
        }
        Pos tail = q.body.back();
        if (IN(tail) && q.id != me) {
            Pos ahead = move(q.head(), q.dir);
            if (IN(ahead) && (foodG[ID(ahead)] || neutrG[ID(ahead)])) softG[ID(tail)] = 1;
        }
        if (q.id == me) continue;
        Pos h = q.head();
        for (Dir d : {UP, RIGHT, DOWN, LEFT}) {
            if (q.length() >= 2 && move(h, d) == q.body[1]) continue;
            Pos t = move(h, d);
            if (!IN(t) || solidG[ID(t)]) continue;
            int c = ID(t);
            if (q.length() > myLen) reachLonger[c] = 1;
            else if (q.length() == myLen) reachEqual[c] = 1;
            else reachShorter[c] = 1;
        }
    }

    const double hunger = std::max(0.0, 80.0 - M.hp);
    const double urgency = 1.0 + hunger / 16.0;

    std::vector<Pos> curBody = M.body;
    Eval baseEval = evalPos(s, myHead, curBody, solidG, urgency, hunger, myLen, false);

    double bestScore = -1e18;
    Dir bestDir = M.dir;

    for (Dir d1 : {UP, RIGHT, DOWN, LEFT}) {
        if (d1 == opposite(M.dir)) continue;
        Pos p1 = move(myHead, d1);
        if (!IN(p1)) continue;
        int c1 = ID(p1);
        if (solidG[c1]) continue;
        bool grows1 = (foodG[c1] || neutrG[c1]) != 0;
        if (p1 == M.body.back() && grows1) continue;

        double sc = 0.0;
        if (grows1) sc += 55.0 + 3.5 * hunger;
        if (reachLonger[c1]) sc -= 800.0 + 2.0 * hunger;
        else if (reachEqual[c1]) sc -= 420.0;
        else if (reachShorter[c1]) sc += grows1 ? 70.0 : 22.0;
        if (softG[c1]) sc -= 160.0;

        // Enemy pressure from heads one or two steps away.
        double pressure = 0.0;
        for (const Player& q : s.players) {
            if (!q.alive || q.id == me || q.body.empty()) continue;
            if (q.length() < myLen) continue;
            int md = std::abs(q.head().x - p1.x) + std::abs(q.head().y - p1.y);
            if (md == 1) pressure += 9.0;
            else if (md == 2) pressure += 4.5;
            else if (md == 3) pressure += 1.5;
        }
        sc -= pressure;

        std::vector<Pos> body1;
        body1.reserve(myLen + 1);
        body1.push_back(p1);
        for (Pos bp : M.body) body1.push_back(bp);
        if (!grows1) body1.pop_back();

        Eval e1 = evalPos(s, p1, body1, solidG, urgency, hunger, body1.size(), true);
        if (e1.fatal) continue;
        sc += e1.score;
        sc -= 0.35 * std::max(0, baseEval.area - e1.area);

        double bestFuture = -1e18;
        bool anyFuture = false;
        for (Dir d2 : {UP, RIGHT, DOWN, LEFT}) {
            if (d2 == opposite(d1)) continue;
            Pos p2 = move(p1, d2);
            if (!IN(p2)) continue;
            int c2 = ID(p2);
            bool grows2 = (foodG[c2] || neutrG[c2]) != 0;
            bool selfHit = false;
            int limit = (int)body1.size() - (grows2 ? 0 : 1);
            for (int i = 0; i < limit; ++i) if (body1[i] == p2) { selfHit = true; break; }
            if (selfHit || solidG[c2]) continue;
            std::vector<Pos> body2;
            body2.reserve(body1.size() + 1);
            body2.push_back(p2);
            for (Pos bp : body1) body2.push_back(bp);
            if (!grows2) body2.pop_back();
            Eval e2 = evalPos(s, p2, body2, solidG, urgency, hunger, body2.size(), false);
            if (e2.fatal) continue;
            double f2 = 0.65 * e2.score + (grows2 ? 25.0 + 1.5 * hunger : 0.0);
            if (reachLonger[c2]) f2 -= 250.0;
            else if (reachEqual[c2]) f2 -= 130.0;
            if (softG[c2]) f2 -= 60.0;
            anyFuture = true;
            if (f2 > bestFuture) bestFuture = f2;
        }
        if (!anyFuture) sc -= 3000.0;
        else sc += 0.55 * bestFuture;

        if (sc > bestScore) { bestScore = sc; bestDir = d1; }
    }
    return bestDir;
}
