#include "snake.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <queue>
#include <vector>
#ifdef TRACE_DEV
#include <cstdio>
#include <chrono>
#endif
using namespace snake;

namespace {

constexpr int INF = 1000000000;

struct Analysis {
    int n = 0, cells = 0, me = 0;
    const State* s = nullptr;
    std::vector<unsigned char> land, wall, food, neutral;
    std::vector<int> itemDist;
    std::vector<int> occPermanent;
    std::vector<std::vector<int>> headDist;

    int id(Pos p) const { return p.y * n + p.x; }
    Pos at(int v) const { return Pos{v % n, v / n}; }
    bool item(Pos p) const {
        if (p.x < 0 || p.y < 0 || p.x >= n || p.y >= n) return false;
        return food[id(p)] || neutral[id(p)];
    }
    bool openStatic(Pos p) const {
        if (p.x < 0 || p.y < 0 || p.x >= n || p.y >= n) return false;
        int v = id(p);
        return land[v] && !wall[v];
    }
    bool canFor(const Player& q, Dir d) const {
        if (int(d) < 0 || int(d) > 3) return false;
        if (q.body.size() >= 2 && move(q.head(), d) == q.body[1]) return false;
        return openStatic(move(q.head(), d));
    }
    bool isItemCell(int v) const { return food[v] || neutral[v]; }
};

static Analysis buildAnalysis(const State& s) {
    Analysis a;
    a.s = &s;
    a.n = s.size;
    a.cells = a.n * a.n;
    a.me = s.me;
    a.land.assign(a.cells, 0);
    a.wall.assign(a.cells, 0);
    a.food.assign(a.cells, 0);
    a.neutral.assign(a.cells, 0);
    a.occPermanent.assign(a.cells, 0);
    for (int y = 0; y < s.size && y < int(s.land.size()); ++y)
        for (int x = 0; x < s.size && x < int(s.land[y].size()); ++x)
            a.land[y * s.size + x] = (s.land[y][x] == '1');
    for (Pos p : s.walls) if (p.x >= 0 && p.y >= 0 && p.x < a.n && p.y < a.n) a.wall[a.id(p)] = 1;
    for (Pos p : s.food) if (p.x >= 0 && p.y >= 0 && p.x < a.n && p.y < a.n) a.food[a.id(p)] = 1;
    for (Pos p : s.neutral) if (p.x >= 0 && p.y >= 0 && p.x < a.n && p.y < a.n) a.neutral[a.id(p)] = 1;

    // Permanent cells are everything except each living snake's old tail.  The
    // tail disappears unless its owner eats, so treating it as free is a useful
    // optimistic estimate for path/space planning.
    for (const Player& q : s.players) if (q.alive) {
        int cnt = int(q.body.size());
        for (int i = 0; i < cnt - 1; ++i) {
            Pos p = q.body[i];
            if (p.x >= 0 && p.y >= 0 && p.x < a.n && p.y < a.n) ++a.occPermanent[a.id(p)];
        }
    }

    // Static distance to the closest apple or neutral.  Bodies are ignored here;
    // this is used as a direction prior and as a fallback when bodies briefly
    // partition the island.
    a.itemDist.assign(a.cells, INF);
    std::queue<int> q;
    for (int v = 0; v < a.cells; ++v) {
        if (a.isItemCell(v)) { a.itemDist[v] = 0; q.push(v); }
    }
    static constexpr int DX[4] = {0, 1, 0, -1};
    static constexpr int DY[4] = {-1, 0, 1, 0};
    while (!q.empty()) {
        int v = q.front(); q.pop();
        int x = v % a.n, y = v / a.n;
        for (int d = 0; d < 4; ++d) {
            int nx = x + DX[d], ny = y + DY[d];
            if (nx < 0 || ny < 0 || nx >= a.n || ny >= a.n) continue;
            int u = ny * a.n + nx;
            if (!a.land[u] || a.wall[u]) continue;
            if (a.itemDist[u] > a.itemDist[v] + 1) {
                a.itemDist[u] = a.itemDist[v] + 1;
                q.push(u);
            }
        }
    }

    // Static travel distance from each living head.  Comparing these for a cell
    // gives a cheap territory/flank measure which is more stable than body
    // occupancy (bodies move every turn).
    int np = int(s.players.size());
    a.headDist.assign(np, std::vector<int>());
    for (int pi = 0; pi < np; ++pi) {
        const Player& p = s.players[pi];
        if (!p.alive || p.body.empty()) continue;
        std::vector<int>& dist = a.headDist[pi];
        dist.assign(a.cells, INF);
        int start = a.id(p.head());
        if (start < 0 || start >= a.cells) continue;
        dist[start] = 0;
        q.push(start);
        while (!q.empty()) {
            int v = q.front(); q.pop();
            int x = v % a.n, y = v / a.n;
            for (int d = 0; d < 4; ++d) {
                int nx = x + DX[d], ny = y + DY[d];
                if (nx < 0 || ny < 0 || nx >= a.n || ny >= a.n) continue;
                int u = ny * a.n + nx;
                if (!a.land[u] || a.wall[u] || dist[u] <= dist[v] + 1) continue;
                dist[u] = dist[v] + 1;
                q.push(u);
            }
        }
    }
    return a;
}

struct Candidate {
    Dir d = UP;
    Pos target{-1, -1};
    bool valid = false;
    bool grow = false;
    double survival = 0.0;
    double value = -1e100;
    int area = 0, nearest = -1, mobility = 0, territory = 0;
    int rawArea = 0;
};

static double actionWeight(const Analysis& a, const Player& q, Dir d) {
    Pos h = move(q.head(), d);
    bool legal = a.canFor(q, d);
    bool grow = a.item(h);
    bool certainBad = !legal;
    int len = int(q.body.size());
    if (q.hp <= 1 && !grow) certainBad = true;
    if (h.x >= 0 && h.y >= 0 && h.x < a.n && h.y < a.n) {
        int hv = a.id(h);
        // Any body cell except a tail (and our own old tail which is popped on
        // a non-growing move) is an immediate wall.
        for (int i = 0; i < len - 1; ++i) {
            Pos b = q.body[i];
            if (b == h) { certainBad = true; break; }
        }
        if (a.occPermanent[hv] > 0) {
            // It can also be q's own neck, already covered above.
            certainBad = true;
        }
    }
    double w = 0.14;
    if (d == q.dir) w += 0.95;
    if (grow) w += 1.15;
    int here = a.itemDist[a.id(q.head())];
    int there = (h.x >= 0 && h.y >= 0 && h.x < a.n && h.y < a.n) ? a.itemDist[a.id(h)] : INF;
    if (there < here) w += 0.42;
    if (there < INF) w += 0.62 / (1.0 + there);
    if (len >= 2 && h == q.body.back()) w += 0.14;
    if (certainBad) w *= 0.035;
    return w;
}

static Candidate evaluateCandidate(const Analysis& a, Dir d) {
    const State& s = *a.s;
    const Player& P = s.players[a.me];
    Candidate out;
    out.d = d;
    Pos t = move(P.head(), d);
    out.target = t;
    int L = int(P.body.size());
    if (L == 0 || !a.canFor(P, d)) return out;
    out.valid = true;
    out.grow = a.item(t);

    double ps = 1.0;
    if (P.hp <= 1 && !out.grow) ps = 0.0;

    // Check our old body after its simultaneous tail pop.  We use full old body
    // on a growing move, and everything except the old tail otherwise.
    for (int i = 0; i < L - (out.grow ? 0 : 1); ++i)
        if (P.body[i] == t) ps = 0.0;

    // Body blocks and ordinary one-step head contests against every living
    // opponent.  Each opponent has up to three actually executable directions
    // (the reverse direction is ignored by the referee and stays in its old
    // direction).  We weight plausible moves rather than pretending opponents
    // are uniform, but keep a meaningful chance for any legal action.
    for (const Player& q : s.players) {
        if (q.id == a.me || !q.alive || q.body.empty()) continue;
        int qlen = int(q.body.size());
        for (int i = 0; i < qlen - 1; ++i) if (q.body[i] == t) ps = 0.0;
        if (ps <= 0.0) break;

        bool tailCase = (q.body.back() == t);
        std::array<double, 4> w{};
        double total = 0.0;
        for (int di = 0; di < 4; ++di) {
            Dir qd = Dir(di);
            if (qd == opposite(q.dir)) continue;
            w[di] = actionWeight(a, q, qd);
            total += w[di];
        }
        if (total <= 0.0) continue;
        double badProb = 0.0;
        for (int di = 0; di < 4; ++di) {
            if (w[di] <= 0.0) continue;
            Dir qd = Dir(di);
            Pos h = move(q.head(), qd);
            bool bad = false;
            if (tailCase && h.x >= 0 && h.y >= 0 && h.x < a.n && h.y < a.n && a.item(h)) bad = true;
            if (h == t && qlen >= L) bad = true;
            if (bad) badProb += w[di] / total;
        }
        ps *= std::max(0.0, 1.0 - badProb);
    }
    out.survival = std::max(0.0, std::min(1.0, ps));

    // Construct our post-move body to estimate practical mobility.
    std::vector<Pos> post;
    post.reserve(L + 1);
    post.push_back(t);
    for (int i = 0; i < L; ++i) {
        if (!out.grow && i == L - 1) break;
        post.push_back(P.body[i]);
    }

    std::vector<unsigned char> blocked(a.cells, 0);
    // Our own head is not blocked for the flood fill.  Our neck/body through
    // current tail are blocked; the new tail cell is allowed as a tail-follow
    // destination on the following turn.
    for (int i = 1; i + 1 < int(post.size()); ++i) {
        Pos p = post[i];
        if (p.x >= 0 && p.y >= 0 && p.x < a.n && p.y < a.n) blocked[a.id(p)] = 1;
    }
    for (const Player& q : s.players) if (q.alive && q.id != a.me) {
        int qlen = int(q.body.size());
        for (int i = 0; i < qlen - 1; ++i) {
            Pos p = q.body[i];
            if (p.x >= 0 && p.y >= 0 && p.x < a.n && p.y < a.n) blocked[a.id(p)] = 1;
        }
        // Opponents will also move before our next decision.  A cell next to
        // an enemy head can become its neck/body on the very next turn and
        // close a corridor that is open right now.  Mark every plausible
        // accepted next-head cell as unavailable for our longer-term flood.
        // This is the crucial difference between "there is open space now"
        // and "there is open space I can still reach after the others move".
        std::array<double, 4> w{};
        double wt = 0.0;
        for (int di = 0; di < 4; ++di) {
            Dir qd = Dir(di);
            if (qd == opposite(q.dir)) continue;
            w[di] = actionWeight(a, q, qd);
            wt += w[di];
        }
        if (wt > 0.0) for (int di = 0; di < 4; ++di) {
            if (w[di] < 0.07 * wt) continue;
            Pos h = move(q.head(), Dir(di));
            if (a.openStatic(h) && h != t) blocked[a.id(h)] = 1;
        }
    }
    int start = a.id(t);
    if (start < 0 || start >= a.cells || !a.land[start] || a.wall[start]) return out;

    // Flood the region reachable from the new head.  Also collect nearest food,
    // mobility and a simple Voronoi territory balance.
    std::vector<int> dist(a.cells, -1);
    std::queue<int> q;
    dist[start] = 0;
    q.push(start);
    int rawArea = 0, area = 0, nearest = INF, reachableItems = 0;
    static constexpr int DX[4] = {0, 1, 0, -1};
    static constexpr int DY[4] = {-1, 0, 1, 0};
    while (!q.empty()) {
        int v = q.front(); q.pop();
        int x = v % a.n, y = v / a.n;
        ++rawArea;
        if (a.isItemCell(v)) {
            ++reachableItems;
            nearest = std::min(nearest, dist[v]);
        }
        // Territory after the opponents get their simultaneous move this turn:
        // old head distance minus one is a close estimate of their distance once
        // our new head exists.  A cell at equal distance belongs to whoever is
        // longer (or is a mutual kill), so it is not safe territory for us.
        int theirs = INF;
        for (int pi = 0; pi < int(s.players.size()); ++pi) {
            if (pi == a.me || !s.players[pi].alive) continue;
            if (!a.headDist[pi].empty()) theirs = std::min(theirs, a.headDist[pi][v]);
        }
        bool owned = (dist[v] + 1 < theirs);
        if (owned) ++area;
        for (int k = 0; k < 4; ++k) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx < 0 || ny < 0 || nx >= a.n || ny >= a.n) continue;
            int u = ny * a.n + nx;
            if (dist[u] != -1 || !a.land[u] || a.wall[u] || blocked[u]) continue;
            dist[u] = dist[v] + 1;
            q.push(u);
        }
    }

    int mobility = 0;
    {
        int x = t.x, y = t.y;
        for (int k = 0; k < 4; ++k) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx < 0 || ny < 0 || nx >= a.n || ny >= a.n) continue;
            int u = ny * a.n + nx;
            if (a.land[u] && !a.wall[u] && !blocked[u]) ++mobility;
        }
    }

    if (nearest >= INF) nearest = a.itemDist[start];
    out.area = area;
    out.rawArea = rawArea;
    out.nearest = nearest;
    out.mobility = mobility;
    out.territory = area;
    double v = 0.0;
    if (out.grow) v += (s.players.size() == 2 ? 24.0 : 32.0);
    if (s.players.size() == 2 && out.grow && P.hp < 60) v += 0.6 * double(60 - P.hp);
    v += 9.0 / (1.0 + std::min(nearest, 40));
    v -= 1.15 * std::min(nearest, 30);
    v += 0.075 * std::min(area, 220);
    v += 0.28 * mobility;
    v += 0.018 * std::min(area, 500);
    if (reachableItems == 0) v -= 12.0;

    int need = int(post.size()) + 5;
    if (area < int(post.size())) v -= 150.0;

    // If we do not eat now, make sure the remaining food is actually reachable
    // before starvation.  Distance is from the new head; at hp=1 the next move
    // itself must land on food.
    if (!out.grow) {
        int newHp = P.hp - 1;
        int maxSteps = std::max(0, newHp - 1);
        if (nearest >= INF) v -= 900.0;
        else if (nearest > maxSteps) v -= 180.0 * (nearest - maxSteps);
        else if (nearest + 2 >= newHp) v -= 4.0;
    }

    v += 0.10 * out.survival;
    // Both an immediate contest and a small future domain are hazards.  Treat
    // the "do I have enough room to live?" part as a steep barrier below the
    // length-based breathing threshold, then only a mild preference for extra
    // territory above it.  This keeps us from starving ourselves for space.
    double ratio = double(std::max(0, area)) / double(std::max(1, need));
    if (int(s.players.size()) == 2) {
        // Duels: survival and a broad continuing territory margin both matter;
        // a single multiplier keeps the balance conservative against the
        // long, fast-growing expert snakes.
        double security = double(std::max(0, area)) /
                          (double(std::max(0, area)) + 2.0 * double(need));
        double quality = std::max(out.survival * security, 1e-9);
        if (rawArea < int(post.size()) + 2) quality *= 0.02;
        out.value = v + 850.0 * std::log(quality);
    } else {
        // Crowded games: steep barrier only below the length-based breathing
        // threshold, then a small preference for extra room.  The barrier
        // prevents obvious suicide while leaving room for food competition.
        double room = 0.02 + 0.98 * std::min(1.0, ratio);
        double quality = std::max(out.survival * room, 1e-9);
        if (rawArea < int(post.size()) + 2) quality *= 0.03;
        double roomGain = (s.players.size() >= 8 ? 30.0 : 20.0);
        out.value = v + 500.0 * std::log(quality) + roomGain * std::log(std::max(1.0, ratio));
    }
    return out;
}

} // namespace

Dir decide(const State& s) {
#ifdef TRACE_DEV
    auto traceStart = std::chrono::steady_clock::now();
#endif
    if (s.me < 0 || s.me >= int(s.players.size())) return UP;
    const Player& P = s.players[s.me];
    if (!P.alive || P.body.empty()) return P.dir;
    Analysis a = buildAnalysis(s);
    Candidate best;
    Candidate second;
    best.value = -1e200;
    second.value = -1e200;
    for (int di = 0; di < 4; ++di) {
        Dir d = Dir(di);
        Candidate c = evaluateCandidate(a, d);
        if (!c.valid) continue;
        if (c.value > best.value) { second = best; best = c; }
        else if (c.value > second.value) second = c;
    }
#ifdef TRACE_DEV
    {
        double elapsedMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - traceStart).count();
        static FILE* trace = nullptr;
        if (!trace) trace = std::fopen("dev/trace.log", "a");
        if (trace) {
            std::fprintf(trace, "turn=%d me=%d pos=%d,%d dir=%d len=%d hp=%d pick=%d remain=%.2f elapsed=%.2f\n",
                s.turn, s.me, P.head().x, P.head().y, int(P.dir), int(P.body.size()), P.hp, int(best.d), budget_left(), elapsedMs);
            for (int di = 0; di < 4; ++di) {
                Dir d = Dir(di);
                Candidate c = evaluateCandidate(a, d);
                std::fprintf(trace, "  d=%d valid=%d tgt=%d,%d grow=%d p=%.3f area=%d raw=%d near=%d mob=%d terr=%d val=%.1f\n",
                    di, int(c.valid), c.target.x, c.target.y, int(c.grow), c.survival,
                    c.area, c.rawArea, c.nearest, c.mobility, c.territory, c.value);
            }
            std::fflush(trace);
        }
    }
#endif
    if (best.value > -1e190) return best.d;

    // If every candidate was statically invalid, fall back to a legal direction
    // selected by simple immediate occupancy.  This also handles malformed or
    // terminal states defensively.
    for (Dir d : {UP, RIGHT, DOWN, LEFT}) {
        if (a.canFor(P, d) && !a.occPermanent[a.id(move(P.head(), d))]) return d;
    }
    return P.dir;
}
