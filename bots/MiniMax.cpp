#include "snake.hpp"
#include <vector>
#include <algorithm>

using namespace snake;

// ---------------------------------------------------------------------------
// Mini Legion (V4).  One program, three team sizes.
//
// Game facts that drive the design (from RULES.md / the referee):
//   * every team is one snake: head = captain, body = followers;
//   * a normal move costs 1 hp, eating an apple or recruiting a neutral
//     member restores hp to 100 and appends one member;
//   * a head-on cell is won by the strictly longest team, equal lengths
//     destroy both;
//   * ranking: alive teams first (by member count), then dead teams by
//     death turn.
//   => Never die, and keep eating: members decide the ranking.
// ---------------------------------------------------------------------------

namespace {

int g_n = 0;
std::vector<unsigned char> g_land, g_wall, g_food, g_neutral;
std::vector<int> g_occ;          // owner team of a cell, -1 = empty
std::vector<int> g_comp;         // component id of the free space
std::vector<int> g_compSize;     // size of each free component
std::vector<int> g_distHead;     // distance from our head (path space)
std::vector<int> g_distGoal;     // distance to the chosen goal
std::vector<int> g_distTail;     // distance to our own tail (escape route)
std::vector<int> g_queue;
int g_tailCell = -1;
int g_lastGoal = -1;

inline bool freeStrict(int c) { return g_land[c] && !g_wall[c] && g_occ[c] < 0; }
inline bool freePath(int c) { return g_land[c] && !g_wall[c] && (g_occ[c] < 0 || c == g_tailCell); }

void ensureBuffers(int n) {
    if (g_n == n && (int)g_occ.size() == n * n) return;
    g_n = n;
    const int total = n * n;
    g_land.assign(total, 0);
    g_wall.assign(total, 0);
    g_food.assign(total, 0);
    g_neutral.assign(total, 0);
    g_occ.assign(total, -1);
    g_comp.assign(total, -1);
    g_compSize.clear();
    g_distHead.assign(total, -1);
    g_distGoal.assign(total, -1);
    g_distTail.assign(total, -1);
    g_queue.assign(total + 4, 0);
}

inline void pushNb(int nb, int c, int& qt) {
    if (g_comp[nb] >= 0 || !freeStrict(nb)) return;
    g_comp[nb] = g_comp[c];
    g_queue[qt++] = nb;
}

// Label the free space into connected components (our body included as
// obstacle) so we know how much room each pocket really holds.
void labelComponents() {
    std::fill(g_comp.begin(), g_comp.end(), -1);
    g_compSize.clear();
    const int total = g_n * g_n;
    for (int c = 0; c < total; ++c) {
        if (g_comp[c] >= 0 || !freeStrict(c)) continue;
        const int id = (int)g_compSize.size();
        int qh = 0, qt = 0, size = 0;
        g_comp[c] = id; g_queue[qt++] = c; ++size;
        while (qh < qt) {
            const int cur = g_queue[qh++];
            const int x = cur % g_n, y = cur / g_n;
            if (x > 0) pushNb(cur - 1, cur, qt);
            if (x + 1 < g_n) pushNb(cur + 1, cur, qt);
            if (y > 0) pushNb(cur - g_n, cur, qt);
            if (y + 1 < g_n) pushNb(cur + g_n, cur, qt);
        }
        g_compSize.push_back(size);
    }
}

// BFS over path space (our own tail cell counts as free: it vacates).
int bfsPath(int src, std::vector<int>& out) {
    std::fill(out.begin(), out.end(), -1);
    if (src < 0 || src >= (int)out.size()) return 0;
    int qh = 0, qt = 0;
    out[src] = 0; g_queue[qt++] = src;
    int count = 0;
    while (qh < qt) {
        const int cur = g_queue[qh++];
        ++count;
        const int nd = out[cur] + 1;
        const int x = cur % g_n, y = cur / g_n;
        if (x > 0) { const int nb = cur - 1; if (out[nb] < 0 && freePath(nb)) { out[nb] = nd; g_queue[qt++] = nb; } }
        if (x + 1 < g_n) { const int nb = cur + 1; if (out[nb] < 0 && freePath(nb)) { out[nb] = nd; g_queue[qt++] = nb; } }
        if (y > 0) { const int nb = cur - g_n; if (out[nb] < 0 && freePath(nb)) { out[nb] = nd; g_queue[qt++] = nb; } }
        if (y + 1 < g_n) { const int nb = cur + g_n; if (out[nb] < 0 && freePath(nb)) { out[nb] = nd; g_queue[qt++] = nb; } }
    }
    return count;
}

// Distance from the tail cell outwards: how far we must travel around our
// own body to meet the tail again (the classic escape route).
void bfsFromTail() {
    std::fill(g_distTail.begin(), g_distTail.end(), -1);
    if (g_tailCell < 0) return;
    int qh = 0, qt = 0;
    g_distTail[g_tailCell] = 0; g_queue[qt++] = g_tailCell;
    while (qh < qt) {
        const int cur = g_queue[qh++];
        const int nd = g_distTail[cur] + 1;
        const int x = cur % g_n, y = cur / g_n;
        if (x > 0) { const int nb = cur - 1; if (g_distTail[nb] < 0 && freeStrict(nb)) { g_distTail[nb] = nd; g_queue[qt++] = nb; } }
        if (x + 1 < g_n) { const int nb = cur + 1; if (g_distTail[nb] < 0 && freeStrict(nb)) { g_distTail[nb] = nd; g_queue[qt++] = nb; } }
        if (y > 0) { const int nb = cur - g_n; if (g_distTail[nb] < 0 && freeStrict(nb)) { g_distTail[nb] = nd; g_queue[qt++] = nb; } }
        if (y + 1 < g_n) { const int nb = cur + g_n; if (g_distTail[nb] < 0 && freeStrict(nb)) { g_distTail[nb] = nd; g_queue[qt++] = nb; } }
    }
}

inline bool adjacent(Pos a, Pos b) {
    const int dx = a.x - b.x, dy = a.y - b.y;
    return (dx == 0 && (dy == 1 || dy == -1)) || (dy == 0 && (dx == 1 || dx == -1));
}

} // namespace

Dir decide(const State& s) {
    const Player& me = s.players[s.me];
    if (!me.alive || me.body.empty() || s.done) return me.dir;

    const int n = s.size;
    if (n <= 0) return me.dir;
    ensureBuffers(n);

    // ---- board ----
    for (int y = 0; y < n; ++y) {
        const std::string* row = (y < (int)s.land.size()) ? &s.land[y] : nullptr;
        const int len = row ? (int)row->size() : 0;
        for (int x = 0; x < n; ++x)
            g_land[y * n + x] = (row && x < len && (*row)[x] == '1') ? 1 : 0;
    }
    std::fill(g_wall.begin(), g_wall.end(), 0);
    std::fill(g_food.begin(), g_food.end(), 0);
    std::fill(g_neutral.begin(), g_neutral.end(), 0);
    std::fill(g_occ.begin(), g_occ.end(), -1);
    auto mark = [&](std::vector<unsigned char>& arr, Pos p) {
        if (p.x >= 0 && p.y >= 0 && p.x < n && p.y < n) arr[p.y * n + p.x] = 1;
    };
    for (Pos p : s.walls) mark(g_wall, p);
    for (Pos p : s.food) mark(g_food, p);
    for (Pos p : s.neutral) mark(g_neutral, p);
    for (const Player& p : s.players) {
        if (!p.alive || p.body.empty()) continue;
        for (Pos c : p.body)
            if (c.x >= 0 && c.y >= 0 && c.x < n && c.y < n) g_occ[c.y * n + c.x] = p.id;
    }

    const Pos head = me.head();
    const int headIdx = head.y * n + head.x;
    const int myLen = (int)me.body.size();
    g_tailCell = (myLen >= 2) ? (me.body.back().y * n + me.body.back().x) : -1;
    const int tailIdx = g_tailCell;

    struct Opp { Pos head; int len; };
    std::vector<Opp> opp;
    opp.reserve(s.players.size());
    for (const Player& p : s.players) {
        if (p.id == s.me || !p.alive || p.body.empty()) continue;
        opp.push_back({p.head(), (int)p.body.size()});
    }

    // ---- directions (a reverse order is logged as a fault, never send it) --
    Dir cand[4];
    int ncand = 0;
    for (int d = 0; d < 4; ++d)
        if (d != (int)opposite(me.dir)) cand[ncand++] = Dir(d);

    // ---- free space analysis ----
    labelComponents();
    bfsFromTail();
    const int regionHead = bfsPath(headIdx, g_distHead);

    // pocket we are in right now: the room our head can still reach
    int areaHead = 0;
    for (int i = 0; i < 4; ++i) {
        const Pos nb = move(head, Dir(i));
        if (nb.x < 0 || nb.y < 0 || nb.x >= n || nb.y >= n) continue;
        const int c = nb.y * n + nb.x;
        if (g_comp[c] >= 0) areaHead = std::max(areaHead, g_compSize[g_comp[c]]);
    }
    const bool cramped = areaHead < myLen + 8;

    // ---- goal selection (apple or neutral recruit) ----
    double urg = 0.0;
    if (me.hp <= 15) urg = 2.0;
    else if (me.hp <= 40) urg = 1.0;
    const double distW = 3.0 + 2.0 * urg;
    const double dangerPenalty = (me.hp <= 12) ? 45.0 : 120.0;

    int goal = -1;
    double bestGoalScore = -1e18;
    for (int c = 0; c < n * n; ++c) {
        if (!g_food[c] && !g_neutral[c]) continue;
        const int d = g_distHead[c];
        if (d < 0) continue;
        const int comp = g_comp[c];
        const int area = (comp >= 0) ? g_compSize[comp] : 0;
        if (area < myLen && !cramped) continue;          // food in a dead pocket
        double sc = -distW * d;
        if (area < myLen + 8) sc -= 2.0 * (myLen + 8 - area);
        int strongest = 0;
        const Pos gp{c % n, c / n};
        for (const Opp& o : opp)
            if (adjacent(o.head, gp) && o.len > strongest) strongest = o.len;
        if (strongest >= myLen) sc -= dangerPenalty;
        else if (strongest > 0) sc += 60.0;
        if (c == g_lastGoal) sc += 10.0;
        if (sc > bestGoalScore) { bestGoalScore = sc; goal = c; }
    }
    if (goal >= 0) g_lastGoal = goal;
    if (goal >= 0) bfsPath(goal, g_distGoal);

    // ---- score the moves ----
    double bestScore = -1e18;
    Dir bestDir = me.dir;
    int bestTier = 99;
    int fallbackTier = 99;
    double fallbackScore = -1e18;
    Dir fallbackDir = me.dir;

    for (int i = 0; i < ncand; ++i) {
        const Dir d = cand[i];
        const Pos tp = move(head, d);
        if (tp.x < 0 || tp.y < 0 || tp.x >= n || tp.y >= n) continue;
        const int t = tp.y * n + tp.x;

        int tier = 0;
        bool safe = true;
        if (!g_land[t] || g_wall[t]) { safe = false; tier = 3; }
        else {
            const int owner = g_occ[t];
            if (owner >= 0) {
                if (!(owner == s.me && t == tailIdx)) { safe = false; tier = 2; }
                // our own tail vacates when we do not eat: legal
            }
            if (safe) {
                int strongest = 0;
                for (const Opp& o : opp)
                    if (adjacent(o.head, tp) && o.len > strongest) strongest = o.len;
                if (strongest >= myLen) { safe = false; tier = 1; }
            }
        }

        // room we would have after the move
        const int comp = g_comp[t];
        const int area = (comp >= 0) ? g_compSize[comp] : 0;

        double sc = 0.0;
        if (g_food[t]) sc += 210.0;
        if (g_neutral[t]) sc += 195.0;

        int kills = 0;
        for (const Opp& o : opp)
            if (adjacent(o.head, tp) && o.len < myLen) ++kills;
        sc += 60.0 * kills;

        if (goal >= 0) {
            const int dg = g_distGoal[t];
            if (dg < 0) sc -= 400.0;
            else sc += distW * (g_distHead[goal] - dg);
        }

        if (cramped) {
            // trapped: open the pocket and meet the tail again
            sc += 2.2 * area;
            const int dt = g_distTail[t];
            if (dt >= 0) sc -= 1.6 * dt;
        } else {
            sc += 0.22 * (area - areaHead);
            if (area < myLen + 8) sc -= 2.0 * (myLen + 8 - area);
        }

        if (safe) {
            if (sc > bestScore) { bestScore = sc; bestDir = d; bestTier = 0; }
        } else if (tier < fallbackTier || (tier == fallbackTier && sc > fallbackScore)) {
            fallbackTier = tier; fallbackScore = sc; fallbackDir = d;
        }
    }

    if (bestTier == 0) return bestDir;
    if (fallbackTier < 99) return fallbackDir;
    return me.dir;
}
