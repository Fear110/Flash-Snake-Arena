#include "snake.hpp"
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
using namespace snake;

// Mini-legion snake controller (stateless, safe to be restarted any turn).
//
// One-step move scoring over a local board model that mirrors the referee's
// order of checks (terrain, retained bodies, contested head cells, starvation).
// Two BFS fields guide the snake: distance to food/neutral cells, and distance
// to enemy bodies (danger).  A flood fill measures the free room reachable from
// the candidate cell, and a BFS from our own tail tells whether the escape
// route (tail chasing) stays open.

#ifdef SNK_DEBUG
#define DBG(...) std::fprintf(stderr, __VA_ARGS__)
#else
#define DBG(...) ((void)0)
#endif

namespace {
inline int mdist(Pos a, Pos b) { return std::abs(a.x - b.x) + std::abs(a.y - b.y); }
inline Dir dir_to(Pos from, Pos to) {
    if (to.x > from.x) return RIGHT;
    if (to.x < from.x) return LEFT;
    if (to.y > from.y) return DOWN;
    return UP;
}
} // namespace

Dir decide(const State& s) {
    const int me = s.me;
    if (me < 0 || me >= (int)s.players.size()) return RIGHT;
    const Player& self = s.players[me];
    if (!self.alive || self.body.empty()) return self.dir;

    const int N = s.size;
    if (N <= 0) return self.dir;
    const int n2 = N * N;

    auto inb = [&](Pos p) { return p.x >= 0 && p.y >= 0 && p.x < N && p.y < N; };
    auto ix  = [&](Pos p) { return p.y * N + p.x; };

    std::vector<char> land(n2, 0), wall(n2, 0), food(n2, 0);
    std::vector<int>  tailOwner(n2, 0), occ(n2, -1);

    for (int y = 0; y < N && y < (int)s.land.size(); ++y) {
        const std::string& row = s.land[y];
        for (int x = 0; x < N && x < (int)row.size(); ++x)
            if (row[x] == '1') land[y * N + x] = 1;
    }
    for (Pos w : s.walls)   if (inb(w)) wall[ix(w)] = 1;
    for (Pos f : s.food)    if (inb(f)) food[ix(f)] = 1;
    for (Pos f : s.neutral) if (inb(f)) food[ix(f)] = 1;

    for (const Player& p : s.players) {
        if (!p.alive || p.body.empty()) continue;
        for (const Pos& q : p.body) if (inb(q)) occ[ix(q)] = p.id;
    }
    for (const Player& p : s.players) {
        if (!p.alive || p.body.size() < 2) continue;
        Pos t = p.body.back();
        if (inb(t)) tailOwner[ix(t)] = p.id + 1;
    }

    auto freeCell = [&](int i) {
        return land[i] && !wall[i] && (occ[i] < 0 || tailOwner[i] == occ[i] + 1);
    };

    static const int dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};

    // Distance field from the coastline / walls: small values mean narrow tips
    // and corners, where snakes get sealed in.
    std::vector<int> dCoast(n2, 999);
    {
        std::vector<int> q;
        for (int i = 0; i < n2; ++i) if (!land[i] || wall[i]) { dCoast[i] = 0; q.push_back(i); }
        for (size_t h = 0; h < q.size(); ++h) {
            int i = q[h], x = i % N, y = i / N;
            for (int d = 0; d < 4; ++d) {
                int nx = x + dx[d], ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int j = ny * N + nx;
                if (land[j] && dCoast[j] > dCoast[i] + 1) { dCoast[j] = dCoast[i] + 1; q.push_back(j); }
            }
        }
    }

    // Distance field toward the nearest apple / neutral recruit.
    std::vector<int> dFood(n2, -1);
    std::vector<int> rootFood(n2, -1);
    {
        std::vector<int> q;
        q.reserve(n2);
        for (int i = 0; i < n2; ++i)
            if (food[i] && freeCell(i)) { dFood[i] = 0; rootFood[i] = i; q.push_back(i); }
        for (size_t h = 0; h < q.size(); ++h) {
            int i = q[h], x = i % N, y = i / N;
            for (int d = 0; d < 4; ++d) {
                int nx = x + dx[d], ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int j = ny * N + nx;
                if (dFood[j] < 0 && freeCell(j)) {
                    dFood[j] = dFood[i] + 1;
                    rootFood[j] = rootFood[i];
                    q.push_back(j);
                }
            }
        }
    }

    // Distance from my head and from the nearest enemy head (food races).
    std::vector<int> dMe(n2, -1), dEnemyHead(n2, -1), rootEnemy(n2, -1);
    {
        std::vector<int> q;
        int h0 = ix(self.head());
        if (freeCell(h0)) { dMe[h0] = 0; q.push_back(h0); }
        for (size_t h = 0; h < q.size(); ++h) {
            int i = q[h], x = i % N, y = i / N;
            for (int d = 0; d < 4; ++d) {
                int nx = x + dx[d], ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int j = ny * N + nx;
                if (dMe[j] < 0 && freeCell(j)) { dMe[j] = dMe[i] + 1; q.push_back(j); }
            }
        }
        q.clear();
        for (const Player& e : s.players) {
            if (!e.alive || e.id == me || e.body.empty()) continue;
            Pos eh = e.body.front();
            if (!inb(eh)) continue;
            int i = ix(eh);
            if (dEnemyHead[i] < 0) { dEnemyHead[i] = 0; rootEnemy[i] = e.id; q.push_back(i); }
        }
        for (size_t h = 0; h < q.size(); ++h) {
            int i = q[h], x = i % N, y = i / N;
            for (int d = 0; d < 4; ++d) {
                int nx = x + dx[d], ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int j = ny * N + nx;
                if (dEnemyHead[j] < 0 && freeCell(j)) {
                    dEnemyHead[j] = dEnemyHead[i] + 1;
                    rootEnemy[j] = rootEnemy[i];
                    q.push_back(j);
                }
            }
        }
    }

    // Distance field toward enemy bodies (danger map).
    std::vector<int> dEnemy(n2, 999);
    {
        std::vector<int> q;
        for (const Player& p : s.players) {
            if (!p.alive || p.id == me) continue;
            for (const Pos& c : p.body) if (inb(c)) {
                int i = ix(c);
                if (dEnemy[i] > 0) { dEnemy[i] = 0; q.push_back(i); }
            }
        }
        for (size_t h = 0; h < q.size(); ++h) {
            int i = q[h], x = i % N, y = i / N;
            for (int d = 0; d < 4; ++d) {
                int nx = x + dx[d], ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int j = ny * N + nx;
                if (land[j] && dEnemy[j] > dEnemy[i] + 1) {
                    dEnemy[j] = dEnemy[i] + 1; q.push_back(j);
                }
            }
        }
    }

    // Distance field from our own tail (escape route while tail chasing).
    std::vector<int> dTail(n2, -1);
    const int myTail = (self.body.size() >= 2) ? ix(self.body.back()) : -1;
    if (myTail >= 0 && myTail < n2) {
        std::vector<int> q;
        dTail[myTail] = 0;
        q.push_back(myTail);
        for (size_t h = 0; h < q.size(); ++h) {
            int i = q[h], x = i % N, y = i / N;
            for (int d = 0; d < 4; ++d) {
                int nx = x + dx[d], ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int j = ny * N + nx;
                if (dTail[j] < 0 && freeCell(j)) { dTail[j] = dTail[i] + 1; q.push_back(j); }
            }
        }
    }

    std::vector<char> mark(n2, 0);
    std::vector<int> stackBuf;
    stackBuf.reserve(n2);
    auto flood = [&](int start, bool avoidDanger) {
        std::fill(mark.begin(), mark.end(), 0);
        stackBuf.clear();
        if (!freeCell(start)) return 0;
        mark[start] = 1;
        stackBuf.push_back(start);
        int cnt = 0;
        while (!stackBuf.empty()) {
            int i = stackBuf.back();
            stackBuf.pop_back();
            ++cnt;
            int x = i % N, y = i / N;
            for (int d = 0; d < 4; ++d) {
                int nx = x + dx[d], ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
                int j = ny * N + nx;
                if (mark[j] || !freeCell(j)) continue;
                // Conservative room estimate: cells touching an enemy body can
                // be plugged by that body on the very next turn.
                if (avoidDanger && dEnemy[j] <= 1) continue;
                mark[j] = 1;
                stackBuf.push_back(j);
            }
        }
        return cnt;
    };

    const int hp    = self.hp;
    const int myLen = self.length();
    const Pos head  = self.head();
    const Dir cur   = self.dir;

    // Local openness: number of free cells within Manhattan radius 2.  A narrow
    // corridor scores low, an open field high; corridors next to a longer enemy
    // are where snakes get sealed in.
    std::vector<int> open2(n2, 0);
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
        int i = y * N + x;
        if (!freeCell(i)) continue;
        int c = 0;
        for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) {
            if (std::abs(dx) + std::abs(dy) > 2) continue;
            int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            if (freeCell(ny * N + nx)) ++c;
        }
        open2[i] = c;
    }

    double wFood = (hp <= 6) ? 9.0 : (hp <= 20) ? 5.0 : (hp <= 40) ? 3.0 : 1.5;

    double bestScore = -1e18;
    Dir bestDir = cur;
    bool haveBest = false;

    DBG("turn %d hp %d len %d head %d,%d dir %d\n", s.turn, hp, myLen, head.x, head.y, int(cur));

    for (int dd = 0; dd < 4; ++dd) {
        Dir d = Dir(dd);
        Pos t = move(head, d);
        if (!inb(t)) continue;
        int ti = ix(t);
        if (!land[ti] || wall[ti]) continue;
        if (myLen >= 2 && t == self.body[1]) continue;

        bool grows = food[ti] != 0;

        if (occ[ti] >= 0) {
            bool isTail = (tailOwner[ti] == occ[ti] + 1);
            if (occ[ti] == me) {
                if (!(ti == myTail && !grows)) continue;   // own body blocks
            } else {
                if (!isTail) continue;                     // enemy body blocks
            }
        }

        bool starve = (hp <= 1 && !grows);
        int  danger = 0;   // shorter enemies we could beat in a contest
        int  risk   = 0;   // equal/longer enemies that might also enter t
        bool lethal = false;
        bool longNear = false;
        for (const Player& e : s.players) {
            if (!e.alive || e.id == me || e.body.empty()) continue;
            Pos eh = e.body.front();
            int md = mdist(eh, t);
            if (md <= 5 && e.length() > myLen) longNear = true;
            if (md != 1) continue;
            Dir ed = dir_to(eh, t);
            if (e.length() >= 2 && move(eh, ed) == e.body[1]) continue; // cannot reverse
            if (e.length() < myLen) { ++danger; continue; }             // we win the cell
            // Equal or longer enemy: how likely is it to actually take t?
            int eFree = 0;
            for (int q = 0; q < 4; ++q) {
                Dir qd = Dir(q);
                Pos qt = move(eh, qd);
                if (!inb(qt)) continue;
                int qi = ix(qt);
                if (!land[qi] || wall[qi]) continue;
                if (e.length() >= 2 && qt == e.body[1]) continue;
                if (occ[qi] >= 0 && tailOwner[qi] != occ[qi] + 1) continue;
                ++eFree;
            }
            if (grows || eFree <= 1) lethal = true;  // food or a cornered enemy
            else ++risk;
        }

        int space    = flood(ti, false);
        int spaceSafe = flood(ti, true);
        int lenAfter = myLen + (grows ? 1 : 0);
        int room     = space - lenAfter;
        int roomSafe = spaceSafe - lenAfter;

        double sc = 0.0;
        if (starve) sc -= 4000.0;
        if (lethal) sc -= 3000.0;
        sc -= risk * 120.0;
        sc += danger * 8.0;
        if (room < 2) sc -= 2500.0;
        else sc += std::min(room, 50) * 0.8;
        if (roomSafe < 2) sc -= 1500.0;
        else sc += std::min(roomSafe, 30) * 0.6;
        if (dTail[ti] < 0) sc -= 700.0;             // tail not reachable from there
        int dn = dEnemy[ti];
        if (dn <= 1) sc -= 30.0; else if (dn == 2) sc -= 14.0; else if (dn == 3) sc -= 5.0;
        double openW = longNear ? 3.0 : 1.5;
        sc += (open2[ti] - 6) * openW;
        int dc = dCoast[ti];
        if (dc <= 1) sc -= 4.0;
        if (dFood[ti] >= 0) sc -= dFood[ti] * wFood;
        else sc -= 25.0 * wFood;
        if (dFood[ti] > 0 && rootFood[ti] >= 0) {
            int f = rootFood[ti];
            int myDist = (dMe[ti] >= 0 ? dMe[ti] : 99) + dFood[ti];
            int eDist = dEnemyHead[f];
            int e = rootEnemy[f];
            bool eLonger = (e >= 0 && e < (int)s.players.size() && s.players[e].length() > myLen + 1);
            if (eLonger && eDist >= 0 && eDist + 1 < myDist) sc += dFood[ti] * wFood * 0.35;
        }
        if (d == cur) sc += 1.0;

        DBG("  d=%d t=%d,%d grow=%d space=%d safe=%d room=%d roomSafe=%d open=%d tail=%d danger=%d dn=%d dfood=%d longNear=%d -> %.1f\n",
            int(d), t.x, t.y, int(grows), space, spaceSafe, room, roomSafe, open2[ti], dTail[ti], danger, dn, dFood[ti], int(longNear), sc);

        if (!haveBest || sc > bestScore) { bestScore = sc; bestDir = d; haveBest = true; }
    }

    if (!haveBest) {
        // Every direction looked fatal; still pick the roomiest legal cell.
        Dir fb = cur;
        int bestSpace = -1;
        for (int dd = 0; dd < 4; ++dd) {
            Dir d = Dir(dd);
            Pos t = move(head, d);
            if (!inb(t) || !land[ix(t)] || wall[ix(t)]) continue;
            if (myLen >= 2 && t == self.body[1]) continue;
            int sp = flood(ix(t), false);
            if (sp > bestSpace) { bestSpace = sp; fb = d; }
        }
        DBG("  fallback d=%d space=%d\n", int(fb), bestSpace);
        return fb;
    }
    return bestDir;
}
