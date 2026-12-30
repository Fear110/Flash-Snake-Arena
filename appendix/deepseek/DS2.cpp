#include "snake.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <vector>
using namespace snake;

namespace {
constexpr int MAXN = 100;
constexpr int MAXC = MAXN * MAXN;
constexpr int INF = 1000000000;
int N;
bool landCell[MAXC];
bool wallCell[MAXC];
int occ[MAXC];
int foodKind[MAXC]; // 0 none, 1 apple, 2 neutral
int distB[MAXC];
bool blockB[MAXC];
bool blockBase[MAXC];
bool predThreat[MAXC];
int queB[MAXC];
int predDist[MAXC];
int predParent[MAXC];
int pathBuf[MAXC];
int predNext[8];
int dx[4] = {0, 1, 0, -1};
int dy[4] = {-1, 0, 1, 0};

inline int cell(int x, int y) { return y * N + x; }
inline int cellOf(Pos p) { return p.y * N + p.x; }
inline int manhattan(Pos a, Pos b) { return std::abs(a.x - b.x) + std::abs(a.y - b.y); }

bool dirTo(Pos from, Pos to, int &d) {
    for (int i = 0; i < 4; ++i) {
        if (from.x + dx[i] == to.x && from.y + dy[i] == to.y) { d = i; return true; }
    }
    return false;
}

bool acceptsDir(const Player &p, int d) {
    if (!p.alive || p.body.empty() || d < 0 || d > 3) return false;
    if (p.length() >= 2 && move(p.head(), (Dir)d) == p.body[1]) return false;
    return true;
}

struct Candidate {
    int d = 0;
    int newLen = 0;
    int newHp = 0;
    int space = 0;
    int foodDist = INF;
    int neutralDist = INF;
    int mobility = 0;
    int futureSpace = -2;
    bool grow = false;
    bool neutralGrow = false;
    double risk = 0.0;
    double score = -1e30;
};

void prepareState(const State &s) {
    N = s.size;
    int C = N * N;
    for (int i = 0; i < C; ++i) {
        landCell[i] = false;
        wallCell[i] = false;
        occ[i] = -1;
        foodKind[i] = 0;
    }
    for (int y = 0; y < N && y < (int)s.land.size(); ++y) {
        for (int x = 0; x < N && x < (int)s.land[y].size(); ++x) {
            landCell[cell(x, y)] = (s.land[y][x] == '1');
        }
    }
    for (Pos p : s.walls) if (p.x >= 0 && p.y >= 0 && p.x < N && p.y < N) wallCell[cellOf(p)] = true;
    for (Pos p : s.food) if (p.x >= 0 && p.y >= 0 && p.x < N && p.y < N) foodKind[cellOf(p)] = 1;
    for (Pos p : s.neutral) if (p.x >= 0 && p.y >= 0 && p.x < N && p.y < N) foodKind[cellOf(p)] = 2;
    for (const Player &p : s.players) if (p.alive) {
        for (Pos b : p.body) if (b.x >= 0 && b.y >= 0 && b.x < N && b.y < N) occ[cellOf(b)] = p.id;
    }
}

// Predict each enemy's next few head cells by following its current shortest
// path to food, continuing through food it reaches along the way.
void predictEnemies(const State &s, int me) {
    int C = N * N;
    for (int i = 0; i < C; ++i) predThreat[i] = false;
    for (int i = 0; i < 8; ++i) predNext[i] = -1;
    const int PREDICT_H = 4;
    for (const Player &ep : s.players) {
        if (!ep.alive || ep.id == me || ep.body.empty()) continue;
        for (int i = 0; i < C; ++i) { predDist[i] = INF; predParent[i] = -1; }
        int ph = 0, pt = 0;
        int start = cellOf(ep.head());
        predDist[start] = 0;
        queB[pt++] = start;
        int goal = -1;
        while (ph < pt && goal < 0) {
            int cur = queB[ph++];
            if (cur != start && foodKind[cur] != 0) { goal = cur; break; }
            int cx = cur % N, cy = cur / N;
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dx[k], ny = cy + dy[k];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int ni = cell(nx, ny);
                if (predDist[ni] != INF || !landCell[ni] || wallCell[ni]) continue;
                int ow = occ[ni];
                if (ow >= 0) {
                    bool ownTail = (ow == ep.id && ni == cellOf(ep.body.back()) && ep.length() >= 3);
                    if (!ownTail) continue;
                }
                if (ep.length() >= 2 && ni == cellOf(ep.body[1])) continue;
                predDist[ni] = predDist[cur] + 1;
                predParent[ni] = cur;
                queB[pt++] = ni;
            }
        }
        if (goal >= 0) {
            int n = 0, cur = goal;
            while (cur != start && cur >= 0 && n < MAXC) {
                pathBuf[n++] = cur;
                cur = predParent[cur];
            }
            for (int k = 0; k < PREDICT_H && k < n; ++k) predThreat[pathBuf[n - 1 - k]] = true;
            if (n > 0) predNext[ep.id] = pathBuf[n - 1];
        } else {
            for (int od = 0; od < 4; ++od) {
                if (od == (int)opposite(ep.dir) || !acceptsDir(ep, od)) continue;
                Pos t = move(ep.head(), (Dir)od);
                if (!s.is_land(t) || s.is_wall(t)) continue;
                int ti = cellOf(t);
                int ow = occ[ti];
                if (ow >= 0) {
                    bool ownTail = (ow == ep.id && ti == cellOf(ep.body.back()) && ep.length() >= 3);
                    if (!ownTail) continue;
                }
                predThreat[ti] = true;
            }
            if (acceptsDir(ep, (int)ep.dir)) {
                Pos st = move(ep.head(), ep.dir);
                if (s.is_land(st) && !s.is_wall(st)) {
                    int si = cellOf(st);
                    int ow = occ[si];
                    if (ow < 0 || (ow == ep.id && si == cellOf(ep.body.back()) && ep.length() >= 3))
                        predNext[ep.id] = si;
                }
            }
        }
    }
}

// Build the blocked grid for our hypothetical move (static terrain, opponent
// bodies, and our new body except the tail that vacates next turn).
bool prepareCandidateBlock(const State &s, int me, int d, int &newLen, int &newTailCell, bool &grow, Pos &q) {
    const Player &mp = s.players[me];
    if (!mp.alive || mp.body.empty()) return false;
    if (d == (int)opposite(mp.dir)) return false;
    Pos h = mp.head();
    q = move(h, (Dir)d);
    if (!s.is_land(q) || s.is_wall(q)) return false;
    int qi = cellOf(q);
    grow = foodKind[qi] != 0;
    int myLen = mp.length();
    int myTailCell = cellOf(mp.body.back());
    if (occ[qi] >= 0) {
        if (!(occ[qi] == me && !grow && qi == myTailCell && myLen >= 3)) return false;
    }
    if (!grow && mp.hp <= 1) return false; // certain starvation
    newLen = myLen + (grow ? 1 : 0);
    int nhead = qi;
    if (grow) newTailCell = myTailCell;
    else newTailCell = (myLen >= 2 ? cellOf(mp.body[myLen - 2]) : myTailCell);
    int C = N * N;
    for (int i = 0; i < C; ++i) blockB[i] = false;
    for (int i = 0; i < C; ++i) if (!landCell[i] || wallCell[i] || occ[i] >= 0) blockB[i] = true;
    blockB[nhead] = true;
    blockB[cellOf(mp.body[0])] = true;
    for (int k = 1; k < myLen - (grow ? 0 : 1); ++k) blockB[cellOf(mp.body[k])] = true;
    if (!grow) blockB[myTailCell] = false;
    blockB[newTailCell] = false;
    blockB[nhead] = true;
    return true;
}

// Add predicted enemy paths and local worst-case next cells to blockB.
void applyThreats(const State &s, int me, Pos q) {
    int C = N * N;
    for (int i = 0; i < C; ++i) if (predThreat[i]) blockB[i] = true;
    int localRadius = s.players.size() >= 5 ? 0 : 3;
    for (const Player &ep : s.players) {
        if (!ep.alive || ep.id == me || ep.body.empty()) continue;
        if (manhattan(ep.head(), q) > localRadius) continue;
        for (int od = 0; od < 4; ++od) {
            if (od == (int)opposite(ep.dir) || !acceptsDir(ep, od)) continue;
            Pos t = move(ep.head(), (Dir)od);
            if (s.is_land(t) && !s.is_wall(t)) blockB[cellOf(t)] = true;
        }
    }
    blockB[cellOf(q)] = true;
}

int runBfs(const bool blocked[], int start) {
    int C = N * N;
    for (int i = 0; i < C; ++i) distB[i] = INF;
    int qh = 0, qt = 0;
    queB[qt++] = start;
    distB[start] = 0;
    while (qh < qt) {
        int cur = queB[qh++];
        int cx = cur % N, cy = cur / N;
        for (int k = 0; k < 4; ++k) {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            int ni = cell(nx, ny);
            if (distB[ni] != INF || blocked[ni]) continue;
            distB[ni] = distB[cur] + 1;
            queB[qt++] = ni;
        }
    }
    return qt;
}

// Risk-adjusted safe space we could have after one more of our own moves.
// Used as a short lookahead warning against pockets or forced contests.
int maxNextSafeSpace(const State &s, int me) {
    prepareState(s);
    predictEnemies(s, me);
    if (!s.players[me].alive || s.players[me].body.empty()) return -1;
    const Player &mp = s.players[me];
    int myLen = mp.length();
    int best = -1000000;
    for (int d = 0; d < 4; ++d) {
        int newLen, newTail; bool grow; Pos q;
        if (!prepareCandidateBlock(s, me, d, newLen, newTail, grow, q)) continue;
        applyThreats(s, me, q);
        int qt = runBfs(blockB, cellOf(q));
        int val = qt - 1;
        int mob = 0;
        for (int nd = 0; nd < 4; ++nd) {
            if (nd == (int)opposite((Dir)d)) continue;
            int nx = q.x + dx[nd], ny = q.y + dy[nd];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            int ni = cell(nx, ny);
            if (blockB[ni] && ni != newTail) continue;
            ++mob;
        }
        val += mob * 10;
        if (mob <= 1) val -= 250;
        else if (mob == 2) val -= 20;
        for (const Player &ep : s.players) {
            if (!ep.alive || ep.id == me || ep.body.empty()) continue;
            int ed;
            if (!dirTo(ep.head(), q, ed) || !acceptsDir(ep, ed)) continue;
            if (ep.length() >= myLen) {
                bool likely = predNext[ep.id] == cellOf(q);
                val -= likely ? 1400 : 320;
                if (grow) val -= likely ? 500 : 150;
            }
        }
        best = std::max(best, val);
    }
    return best;
}

void restoreRoot(const State &s, int me) {
    prepareState(s);
    predictEnemies(s, me);
}
} // namespace

Dir decide(const State &s) {
    N = s.size;
    int C = N * N;
    const int me = s.me;
    const Player &mp = s.players[me];
    if (!mp.alive || mp.body.empty()) return mp.dir;
    Pos h = mp.head();
    int myLen = mp.length();

    Candidate cand[4];
    int candCount = 0;
    for (int d = 0; d < 4; ++d) {
        if (d == (int)opposite(mp.dir)) continue;
        restoreRoot(s, me);
        int newLen, newTailCell; bool grow; Pos q;
        if (!prepareCandidateBlock(s, me, d, newLen, newTailCell, grow, q)) continue;
        int qi = cellOf(q);
        for (int i = 0; i < C; ++i) blockBase[i] = blockB[i];
        applyThreats(s, me, q);

        int qt = runBfs(blockB, cellOf(q));
        int safeSpace = qt - 1;
        int mobility = 0;
        for (int nd = 0; nd < 4; ++nd) {
            if (nd == (int)opposite((Dir)d)) continue;
            int nx = q.x + dx[nd], ny = q.y + dy[nd];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            int ni = cell(nx, ny);
            if (blockB[ni] && ni != newTailCell) continue;
            ++mobility;
        }

        // BFS on the plain body grid gives smoother food distance estimates.
        runBfs(blockBase, cellOf(q));
        int nearFood = INF, nearNeutral = INF;
        for (const Pos &fp : s.food) {
            int fi = cellOf(fp);
            if (fi == qi) continue;
            if (distB[fi] < nearFood) nearFood = distB[fi];
        }
        for (const Pos &np : s.neutral) {
            int ni = cellOf(np);
            if (ni == qi) continue;
            if (distB[ni] < nearNeutral) nearNeutral = distB[ni];
        }

        Candidate &c = cand[candCount++];
        c = Candidate();
        c.d = d;
        c.newLen = newLen;
        c.newHp = grow ? 100 : mp.hp - 1;
        c.space = safeSpace;
        c.foodDist = nearFood;
        c.neutralDist = nearNeutral;
        c.mobility = mobility;
        c.grow = grow;
        c.neutralGrow = grow && foodKind[qi] == 2;
        c.risk = 0.0;

        double sc = 0.0;
        if (grow) sc += 62.0;
        if (grow && c.neutralGrow) sc += 8.0;

        int bestFood = std::min(nearFood, nearNeutral);
        int targetDist = grow ? 0 : bestFood;
        int effectiveHp = grow ? 100 : c.newHp;
        double foodW = 9.0;
        if (effectiveHp < 30) foodW = 34.0;
        else if (effectiveHp < 55) foodW = 20.0;
        else if (effectiveHp < 80) foodW = 12.0;
        if (targetDist >= INF) {
            sc -= 250.0;
            if (effectiveHp < 70) sc -= (70 - effectiveHp) * 20.0;
        } else {
            sc -= foodW * targetDist;
            if (targetDist > effectiveHp) sc -= 400.0 + 40.0 * (targetDist - effectiveHp);
            else if (targetDist + 8 >= effectiveHp) sc -= 80.0 + 20.0 * (targetDist + 8 - effectiveHp);
        }
        if (nearNeutral < INF && nearNeutral <= nearFood && nearNeutral <= 10) sc += 2.0;

        int comfort = (s.players.size() >= 5 ? 3 : 2) * newLen + 8;
        if (safeSpace < newLen) sc -= (newLen - safeSpace) * 120.0;
        else if (safeSpace < comfort) sc -= (comfort - safeSpace) * 5.0;
        sc += std::min(safeSpace, 80) * 0.35;
        sc += mobility * 5.0;

        // Enemy head contest risk for our destination q.
        for (const Player &p : s.players) {
            if (!p.alive || p.id == me || p.body.empty()) continue;
            int ed;
            if (!dirTo(p.head(), q, ed)) continue;
            if (!acceptsDir(p, ed)) continue;
            int pLen = p.length();
            if (pLen >= myLen) {
                bool likely = predNext[p.id] == qi;
                double penalty;
                if (grow) {
                    if (likely) penalty = pLen > myLen ? 1700.0 : 2100.0;
                    else penalty = pLen > myLen ? 350.0 : 450.0;
                } else {
                    if (likely) penalty = pLen > myLen ? 1000.0 : 800.0;
                    else penalty = pLen > myLen ? 120.0 : 80.0;
                }
                sc -= penalty;
                c.risk += penalty;
            } else if (grow) {
                sc += 3.0;
            }
        }
        for (const Player &p : s.players) {
            if (!p.alive || p.id == me) continue;
            int md = manhattan(p.head(), q);
            if (md == 1 && p.length() >= newLen) sc -= (p.length() > newLen ? 8.0 : 5.0);
        }
        if (d == (int)mp.dir) sc += 0.25;

        // One-turn lookahead: simulate the candidate with predicted opponent
        // orders, then measure our best safe space on the resulting board.
        int fb = -2;
        std::vector<Dir> orders(s.players.size());
        for (const Player &p : s.players) orders[p.id] = p.dir;
        orders[me] = (Dir)d;
        for (const Player &ep : s.players) {
            if (!ep.alive || ep.id == me || ep.body.empty()) continue;
            int ni = predNext[ep.id];
            if (ni >= 0) {
                Pos target{ni % N, ni / N};
                int od;
                if (dirTo(ep.head(), target, od) && acceptsDir(ep, od)) orders[ep.id] = (Dir)od;
            }
        }
        State ns = simulate(s, orders);
        if (!ns.players[me].alive) {
            fb = -1;
            sc -= 200000.0;
        } else {
            fb = maxNextSafeSpace(ns, me);
            int flen = ns.players[me].length();
            int fcomfort = 2 * flen + 8;
            if (fb < 0) sc -= 50000.0;
            else {
                if (fb < flen) sc -= (flen - fb) * 160.0;
                if (fb < fcomfort) sc -= (fcomfort - fb) * 8.0;
            }
        }
        c.futureSpace = fb;
        c.score = sc;
    }

    int best = -1;
    for (int i = 0; i < candCount; ++i) {
        if (best < 0 || cand[i].score > cand[best].score) best = i;
    }
    if (best >= 0) return (Dir)cand[best].d;

    restoreRoot(s, me);
    // No conservatively safe candidate: try an opponent tail, then any free
    // non-reverse static-legal cell, and only then a body cell.
    for (int d = 0; d < 4; ++d) {
        if (d == (int)opposite(mp.dir)) continue;
        Pos q = move(h, (Dir)d);
        if (!s.is_land(q) || s.is_wall(q)) continue;
        int qi = cellOf(q);
        bool grow = foodKind[qi] != 0;
        if (occ[qi] < 0 && !grow && mp.hp > 1) return (Dir)d;
        if (occ[qi] > -1 && occ[qi] != me && !grow) {
            int ow = occ[qi];
            if (s.players[ow].alive && s.players[ow].body.back() == q) return (Dir)d;
        }
    }
    for (int d = 0; d < 4; ++d) {
        if (d == (int)opposite(mp.dir)) continue;
        if (s.can_move((Dir)d)) return (Dir)d;
    }
    return mp.dir;
}
