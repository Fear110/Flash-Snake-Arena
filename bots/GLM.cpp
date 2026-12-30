#include "snake.hpp"
#include <cstring>
#include <cstdlib>

using namespace snake;

// ---------------------------------------------------------------------------
// Survival-first battle snake, rebuilt from scratch every call so the program
// recovers cleanly after any mid-game restart.
//
// Board model per turn:
//   * Every body cell of every snake carries a "free time": segment i of a
//     snake of length L vacates on that snake's move L-i (one growth shifts
//     this by one, so we add a safety margin). This makes tail-following
//     loops measure as survivable instead of walled-in.
//   * Cells next to any opponent head are treated as risk zones in the flood
//     fill: opponent bodies advance head-first, so corridors that rely on
//     squeezing past a head tend to seal shut.
//   * An opponent tail cell is exactly free when that opponent cannot grow
//     this turn (no apple / neutral next to its head); if it can grow the
//     cell stays reserved, so entering it is only a discounted gamble.
//
// Each candidate direction gets: an exact legality check (terrain, reverse,
// standing bodies, starvation), a time-aware flood (area reachable at some
// feasible arrival time, distance to nearest apple/recruit, safe branching),
// a static conservative flood (everything blocked: dead-end detector), and a
// contest analysis (adjacent heads that could enter the same cell). All moves
// then compete in one scored pool; certain-death moves sink to the bottom.
// ---------------------------------------------------------------------------

namespace {

constexpr int MAXSIDE = 100;
constexpr int MAXCELLS = MAXSIDE * MAXSIDE;
constexpr int INF = 1 << 28;
constexpr int BLOCKED = INF - 1;
constexpr int NEG = -1000000000;
constexpr int QCAP = 8 * MAXCELLS;

int g_n = 0;

unsigned char g_pass[MAXCELLS];    // land and not wall
unsigned char g_target[MAXCELLS];  // apple or neutral recruit
unsigned char g_danger[MAXCELLS];  // next to some opponent head (flood risk zone)
unsigned char g_riskyTail[MAXCELLS];  // opponent tail that may stay reserved
int g_block[MAXCELLS];             // earliest BFS distance at which cell is free
short g_owner[MAXCELLS];           // body owner id or -1
int g_distA[MAXCELLS];             // time-aware flood scratch
int g_distB[MAXCELLS];             // static flood scratch
unsigned char g_inq[MAXCELLS];
int g_que[QCAP];

const int DX[4] = {0, 1, 0, -1};
const int DY[4] = {-1, 0, 1, 0};

inline int ci(int x, int y) { return y * g_n + x; }
inline bool inb(int x, int y) { return x >= 0 && y >= 0 && x < g_n && y < g_n; }

// Time-aware flood: a cell is enterable at distance d when d >= g_block[cell].
// Re-relaxation (SPFA) lets later arrivals open cells that earlier ones
// couldn't, which is what makes tail-following loops count as survivable.
// On very large boards the re-relaxation degrades to a plain BFS and the work
// counter stops pathological cases, keeping the 10 ms per-turn budget safe.
int floodTime(int sx, int sy, int& foodDist, int& contSafe) {
    const int cells = g_n * g_n;
    const bool lite = cells > 3600;
    int work = 0;
    const int workCap = 14 * cells;
    for (int i = 0; i < cells; ++i) { g_distA[i] = INF; g_inq[i] = 0; }
    int head = 0, tail = 0;
    const int start = ci(sx, sy);
    g_distA[start] = 0;
    g_que[tail++] = start;
    g_inq[start] = 1;
    int area = 0;
    foodDist = INF;
    contSafe = 0;
    while (head != tail) {
        const int cur = g_que[head++];
        if (head == QCAP) head = 0;
        g_inq[cur] = 0;
        const int d = g_distA[cur];
        const int cx = cur % g_n, cy = cur / g_n;
        if (g_target[cur] && d < foodDist) foodDist = d;
        const int nd = d + 1;
        for (int k = 0; k < 4; ++k) {
            const int nx = cx + DX[k], ny = cy + DY[k];
            if (!inb(nx, ny)) continue;
            const int nc = ci(nx, ny);
            if (!g_pass[nc] || g_danger[nc]) continue;   // terrain / risk zones
            if (nd >= g_block[nc] && nd < g_distA[nc]) {
                if (lite && g_distA[nc] != INF) continue;  // visited once on huge boards
                g_distA[nc] = nd;
                if (!g_inq[nc]) {
                    g_inq[nc] = 1;
                    g_que[tail++] = nc;
                    if (tail == QCAP) tail = 0;
                }
            }
        }
        if (++work > workCap) break;
    }
    for (int i = 0; i < cells; ++i) if (g_distA[i] < INF) ++area;
    for (int k = 0; k < 4; ++k) {
        const int nx = sx + DX[k], ny = sy + DY[k];
        if (inb(nx, ny) && g_distA[ci(nx, ny)] == 1) ++contSafe;
    }
    return area;
}

// Static flood: everything currently blocked stays blocked. Catches pure
// dead-end corridors whose time-aware area looks deceptively large because
// the trail behind would only open after the snake has already crashed.
int floodStatic(int sx, int sy, int& contSafe) {
    const int cells = g_n * g_n;
    for (int i = 0; i < cells; ++i) g_distB[i] = INF;
    int head = 0, tail = 0;
    const int start = ci(sx, sy);
    g_distB[start] = 0;
    g_que[tail++] = start;
    int area = 0;
    contSafe = 0;
    while (head < tail) {
        const int cur = g_que[head++];
        const int cx = cur % g_n, cy = cur / g_n;
        ++area;
        for (int k = 0; k < 4; ++k) {
            const int nx = cx + DX[k], ny = cy + DY[k];
            if (!inb(nx, ny)) continue;
            const int nc = ci(nx, ny);
            if (g_distB[nc] != INF) continue;
            if (g_owner[nc] >= 0 || g_danger[nc] || g_riskyTail[nc] || !g_pass[nc]) continue;
            g_distB[nc] = g_distB[cur] + 1;
            g_que[tail++] = nc;
        }
    }
    for (int k = 0; k < 4; ++k) {
        const int nx = sx + DX[k], ny = sy + DY[k];
        if (inb(nx, ny) && g_distB[ci(nx, ny)] == 1) ++contSafe;
    }
    return area;
}

} // namespace

Dir decide(const State& s) {
    if (s.me < 0 || s.me >= (int)s.players.size()) return UP;
    const Player& me = s.players[s.me];
    if (s.done || !me.alive || (int)me.body.size() < 2) return me.dir;

    const int n = s.size;
    g_n = n;
    const Pos myHead = me.head();
    const int myLen = me.length();
    const int myHp = me.hp;
    const int myId = s.me;
    const int cells = n * n;

    // ---- static grids -------------------------------------------------------
    for (int y = 0; y < n; ++y) {
        const std::string& row = s.land[y];
        const int rl = (int)row.size();
        unsigned char* base = g_pass + y * n;
        for (int x = 0; x < n; ++x)
            base[x] = (x < rl && row[x] == '1') ? 1 : 0;
    }
    for (Pos w : s.walls)
        if (inb(w.x, w.y)) g_pass[w.y * n + w.x] = 0;

    memset(g_owner, 0xFF, sizeof(short) * cells);
    memset(g_target, 0, (size_t)cells);
    for (Pos f : s.food)
        if (inb(f.x, f.y)) g_target[f.y * n + f.x] = 1;
    for (Pos f : s.neutral)
        if (inb(f.x, f.y)) g_target[f.y * n + f.x] = 1;

    // Bodies with free times, opponent head danger zones, grow ability.
    const int NP = (int)s.players.size();
    bool oppCanGrow[8] = {false};
    Pos oppHead[8];
    int oppLen[8];
    int oppTail[8];
    for (int i = 0; i < cells; ++i) g_block[i] = 0;
    memset(g_danger, 0, (size_t)cells);
    memset(g_riskyTail, 0, (size_t)cells);
    for (const Player& p : s.players) {
        if (!p.alive) continue;
        const int L = p.length();
        oppLen[p.id] = L;
        oppHead[p.id] = p.head();
        oppTail[p.id] = p.body.back().y * n + p.body.back().x;
        for (int i = 0; i < L; ++i) {
            const Pos b = p.body[i];
            if (!inb(b.x, b.y)) continue;
            const int c = ci(b.x, b.y);
            g_owner[c] = (short)p.id;
            // segment i vacates on that snake's move L-i; +1 margin for growth
            const int t = L - i;
            if (t > g_block[c]) g_block[c] = t;
        }
        if (p.id == myId) continue;
        // can this opponent grow next move?
        const Pos h = p.head();
        bool grow = false;
        for (int k = 0; k < 4 && !grow; ++k) {
            const int nx = h.x + DX[k], ny = h.y + DY[k];
            if (!inb(nx, ny)) continue;
            if (p.body[1] == Pos{nx, ny}) continue;   // reverse refused
            const int nc = ci(nx, ny);
            if (g_pass[nc] && g_target[nc]) grow = true;
        }
        oppCanGrow[p.id] = grow;
        if (grow) {
            g_block[oppTail[p.id]] = BLOCKED;          // may keep its tail: never count on it
            g_riskyTail[oppTail[p.id]] = 1;
        }
        // Risk zone around the heads of strictly longer snakes only: equal
        // rivals are handled by the per-move contest penalty, otherwise the
        // flood refuses every apple near a same-size opponent and we starve
        // ourselves into a corner.
        if (oppLen[p.id] >= myLen) {
            for (int k = 0; k < 4; ++k) {
                const int nx = h.x + DX[k], ny = h.y + DY[k];
                if (inb(nx, ny)) g_danger[ny * n + nx] = 1;
            }
        }
    }
    // cells near my own head stay reserved one extra step (I may grow too)
    {
        const Pos h = myHead;
        for (int k = 0; k < 4; ++k) {
            const int nx = h.x + DX[k], ny = h.y + DY[k];
            if (!inb(nx, ny)) continue;
            const int nc = ci(nx, ny);
            if (g_owner[nc] == myId && g_block[nc] < 2) g_block[nc] = 2;
        }
    }

    // ---- candidates ----------------------------------------------------------
    int bestScore = NEG;
    int bestDir = -1;
    for (int d = 0; d < 4; ++d) {
        const int nx = myHead.x + DX[d], ny = myHead.y + DY[d];
        if (!inb(nx, ny)) continue;
        const int cell = ci(nx, ny);
        if (!g_pass[cell]) continue;
        if (me.body[1] == Pos{nx, ny}) continue;          // reverse: refused
        const bool food = g_target[cell] != 0;
        const int owner = g_owner[cell];
        bool risky = false;
        if (owner == myId) {
            if (!(cell == oppTail[myId] && !food)) continue;  // only my vacating tail
        } else if (owner >= 0) {
            if (cell == oppTail[owner] && !oppCanGrow[owner]) {
                // tail certainly vacates: free, no modifier
            } else if (cell == oppTail[owner]) {
                risky = true;                              // may stay reserved
            } else {
                continue;                                  // standing body kills me
            }
        }

        // Contest: opponents adjacent to this cell can enter it the same turn.
        // An opponent already heading straight into the cell is the most
        // likely to actually contest it; crowds of bigger snakes nearby make
        // the whole neighborhood unstable.
        int danger = 0, kills = 0, aimed = 0, crowd = 0;
        for (const Player& p : s.players) {
            if (!p.alive || p.id == myId) continue;
            const Pos h = p.head();
            const int md = abs(h.x - nx) + abs(h.y - ny);
            if (md == 1) {
                if (oppLen[p.id] >= myLen) {
                    ++danger;
                    if (move(h, p.dir) == Pos{nx, ny}) ++aimed;
                } else ++kills;
            } else if (md == 2 && oppLen[p.id] >= myLen) {
                ++crowd;
            }
        }

        const bool grows = food;
        const bool hungerDeath = (myHp <= 1 && !grows);

        int fd, contA, contB;
        const int areaT = floodTime(nx, ny, fd, contA);
        const int areaS = floodStatic(nx, ny, contB);
        const int cont = contA > contB ? contA : contB;

        int sc = 6 * (areaT < 150 ? areaT : 150);
        if (areaT < myLen) sc -= 2600;
        else if (areaT < 2 * myLen) sc -= 70 * (2 * myLen - areaT);
        else if (areaT < 4 * myLen) sc -= 8 * (4 * myLen - areaT);
        if (areaS < myLen) sc -= 800;
        else if (areaS < 2 * myLen) sc -= 25 * (2 * myLen - areaS);
        else if (areaS < 4 * myLen) sc -= 6 * (4 * myLen - areaS);

        if (fd < INF) {
            sc += 100 - 10 * fd;
            if (myHp <= 30) sc += 300 - 10 * fd;
            if (myHp <= 12) sc += 500 - 10 * fd;
        } else {
            sc += myHp > 40 ? -80 : (myHp > 15 ? -350 : -900);
        }
        sc += 16 * cont;
        if (cont == 0) sc -= 600;

        if (danger == 0) sc += 10 * kills;                 // shorter rivals may crash in
        else sc -= 1500 * danger;                          // risk being out-competed
        sc -= 120 * crowd;                                 // unstable neighborhoods
        if (risky) sc -= 700;                              // opponent may keep its tail
        if (hungerDeath) sc -= 1000000;                    // certain death this turn

#ifdef PLAYER_DEBUG
        fprintf(stderr, "[dbg]   d%d cell=(%d,%d) areaT=%d areaS=%d fd=%d cont=%d danger=%d kills=%d risky=%d grows=%d hunger=%d sc=%d\n",
                d, nx, ny, areaT, areaS, fd, cont, danger, kills, (int)risky, (int)grows, (int)hungerDeath, sc);
#endif
        if (sc > bestScore) { bestScore = sc; bestDir = d; }
    }

    if (bestDir < 0) return me.dir;  // nothing legal: keep current heading
    return (Dir)bestDir;
}
