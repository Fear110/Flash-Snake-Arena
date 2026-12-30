#include "snake.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace snake;

namespace {

static constexpr int INF = 1000000;

struct CandidateInfo {
    bool valid = false;
    bool growth = false;
    int area = 0;
    int foodDist = INF;
    int neutralDist = INF;
    int tailDist = INF;
    int junction = 0;
    int cycles = 0;
    int threat = 0;
    int survival = 0;
    int nearStrong = 0;
    int nearWeak = 0;
};

static inline int manhattan(Pos a, Pos b) {
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

struct SurvivalSearch {
    int W;
    const std::vector<uint8_t>& land;
    const std::vector<uint8_t>& food;
    const std::vector<uint8_t>& neutral;
    const std::vector<uint8_t>& otherCertain;
    const std::vector<int>& enemyHeads;
    int totalNodes = 0;
    int totalLimit = 520;
    int best = 0;
    static constexpr int horizon = 10;
    bool stopped = false;

    bool consumedAt(int k, const std::vector<int>& eaten) const {
        for (int e : eaten) if (e == k) return true;
        return false;
    }

    bool runImpl(const std::vector<Pos>& body, Dir dir, int hp, int depth,
                 std::vector<int>& eaten) {
        best = std::max(best, depth);
        if (depth >= horizon) return true;
        if (++totalNodes > totalLimit) { stopped = true; return false; }
        if ((totalNodes & 31) == 0 && budget_left() < 2.0) {
            stopped = true;
            return false;
        }
        const int L = static_cast<int>(body.size());
        for (int di = 0; di < 4; ++di) {
            Dir nd = static_cast<Dir>(di);
            if (L >= 2 && nd == opposite(dir)) continue;
            Pos h = move(body.front(), nd);
            if (h.x < 0 || h.y < 0 || h.x >= W || h.y >= W) continue;
            int k = h.y * W + h.x;
            if (!land[k] || otherCertain[k]) continue;
            if (depth < 2 && std::find(enemyHeads.begin(), enemyHeads.end(), k) != enemyHeads.end())
                continue;
            bool grow = (food[k] || neutral[k]) && !consumedAt(k, eaten);
            int blocked = L - (grow ? 0 : 1);
            bool hit = false;
            for (int i = 0; i < blocked; ++i)
                if (body[i] == h) { hit = true; break; }
            if (hit) continue;
            int nhp = grow ? 100 : hp - 1;
            if (nhp <= 0) continue;

            if (grow) eaten.push_back(k);
            std::vector<Pos> next;
            next.reserve(L + 1);
            next.push_back(h);
            if (grow) next.insert(next.end(), body.begin(), body.end());
            else next.insert(next.end(), body.begin(), body.end() - 1);
            if (runImpl(next, nd, nhp, depth + 1, eaten)) return true;
            if (grow) eaten.pop_back();
            if (stopped) break;
        }
        return false;
    }

    int run(const std::vector<Pos>& start, Dir dir, int hp, int initialFood) {
        best = 0;
        std::vector<int> eaten;
        if (initialFood >= 0) eaten.push_back(initialFood);
        return runImpl(start, dir, hp, 0, eaten) ? horizon : best;
    }
};

} // namespace

Dir decide(const State& s) {
    const int me = s.me;
    if (me < 0 || me >= static_cast<int>(s.players.size())) return RIGHT;
    const Player& self = s.players[me];
    if (!self.alive || self.body.empty()) return self.dir;

    const int W = s.size;
    const int N = W * W;
    auto id = [W](Pos p) { return p.y * W + p.x; };

    std::vector<uint8_t> land(N, 0), food(N, 0), neutral(N, 0);
    for (int y = 0; y < W; ++y) {
        for (int x = 0; x < W; ++x) {
            Pos p{x, y};
            if (s.is_land(p) && !s.is_wall(p)) land[id(p)] = 1;
        }
    }
    for (Pos p : s.food) {
        if (p.x >= 0 && p.y >= 0 && p.x < W && p.y < W) food[id(p)] = 1;
    }
    for (Pos p : s.neutral) {
        if (p.x >= 0 && p.y >= 0 && p.x < W && p.y < W) neutral[id(p)] = 1;
    }

    // Cells occupied after the coming tail removal. A tail is certain to be
    // vacated only when its owner cannot grow on this step.
    std::vector<uint8_t> baseSolid(N, 0);
    std::vector<uint8_t> otherSolid(N, 0);
    std::vector<int> threat(N, 0);
    std::vector<int> enemyHeadCells;
    std::vector<int> possibleGrow(s.players.size(), 0);

    for (const Player& q : s.players) {
        if (!q.alive || q.body.empty()) continue;
        const int L = q.length();
        bool canGrow = false;
        Dir ds[4] = {UP, RIGHT, DOWN, LEFT};
        for (Dir d : ds) {
            if (L >= 2 && d == opposite(q.dir)) continue;
            Pos h = move(q.head(), d);
            if (h.x >= 0 && h.y >= 0 && h.x < W && h.y < W) {
                int k = id(h);
                if (food[k] || neutral[k]) canGrow = true;
            }
            if (q.id != me && h.x >= 0 && h.y >= 0 && h.x < W && h.y < W) {
                int k = id(h);
                threat[k] = std::max(threat[k], L);
                enemyHeadCells.push_back(k);
            }
        }
        possibleGrow[q.id] = canGrow;

        int fixed = L - 1;
        for (int i = 0; i < fixed && i < L; ++i) {
            Pos p = q.body[i];
            if (p.x >= 0 && p.y >= 0 && p.x < W && p.y < W) {
                baseSolid[id(p)] = 1;
                if (q.id != me) otherSolid[id(p)] = 1;
            }
        }
        if (canGrow) {
            Pos p = q.body.back();
            if (p.x >= 0 && p.y >= 0 && p.x < W && p.y < W)
                baseSolid[id(p)] = 1;
        }
    }

    // Our own tail depends on the move currently being evaluated.
    if (self.length() >= 2) {
        Pos t = self.body.back();
        if (t.x >= 0 && t.y >= 0 && t.x < W && t.y < W)
            baseSolid[id(t)] = 0;
    }

    std::vector<uint8_t> solid(N);
    std::vector<int> dist(N);
    std::vector<int> queue(N);
    Dir bestDir = self.dir;
    double bestScore = -1e100;
    CandidateInfo bestInfo;

    const int myLen = self.length();
    const int turn = s.turn;
    const int playersAlive = [&] {
        int n = 0;
        for (const Player& q : s.players) n += q.alive ? 1 : 0;
        return n;
    }();

    for (int di = 0; di < 4; ++di) {
        Dir d = static_cast<Dir>(di);
        if (!s.can_move(d)) continue;
        Pos h = move(self.head(), d);
        if (h.x < 0 || h.y < 0 || h.x >= W || h.y >= W) continue;
        const int hk = id(h);
        if (!land[hk]) continue;

        const bool grows = food[hk] || neutral[hk];
        if (self.hp <= 1 && !grows) continue;

        solid = baseSolid;
        if (grows && !self.body.empty()) {
            Pos t = self.body.back();
            if (t.x >= 0 && t.y >= 0 && t.x < W && t.y < W)
                solid[id(t)] = 1;
        }
        if (solid[hk]) continue;

        CandidateInfo ci;
        ci.valid = true;
        ci.growth = grows;
        ci.threat = threat[hk];

        // Flood the reachable component after this move. Besides its area,
        // measure branches and cycle rank so a long blind corridor is not
        // mistaken for usable living space.
        std::fill(dist.begin(), dist.end(), -1);
        int qh = 0, qt = 0;
        queue[qt++] = hk;
        dist[hk] = 0;
        int area = 1;
        long long degrees = 0;
        int junction = 0;
        int fd = INF, nd = INF;

        int tailKey = -1;
        if (myLen >= 3) {
            Pos tail = self.body.back();
            if (tail.x >= 0 && tail.y >= 0 && tail.x < W && tail.y < W) tailKey = id(tail);
        }
        auto considerTarget = [&](int k, int dd) {
            if (food[k]) fd = std::min(fd, dd);
            if (neutral[k]) nd = std::min(nd, dd);
            if (k == tailKey) ci.tailDist = std::min(ci.tailDist, dd);
        };
        considerTarget(hk, 0);
        if (myLen >= 3) {
            Pos tail = self.body.back();
            if (tail.x >= 0 && tail.y >= 0 && tail.x < W && tail.y < W) {
                int tk = id(tail);
                if (tk == hk) ci.tailDist = 0;
            }
        }

        const int dx[4] = {0, 1, 0, -1};
        const int dy[4] = {-1, 0, 1, 0};

        while (qh < qt) {
            int k = queue[qh++];
            int x = k % W, y = k / W;
            int dd = dist[k];
            int deg = 0;
            for (int e = 0; e < 4; ++e) {
                int nx = x + dx[e], ny = y + dy[e];
                if (nx < 0 || ny < 0 || nx >= W || ny >= W) continue;
                int nk = ny * W + nx;
                if (!land[nk] || solid[nk]) continue;
                ++deg;
                if (dist[nk] < 0) {
                    dist[nk] = dd + 1;
                    ++area;
                    queue[qt++] = nk;
                    considerTarget(nk, dd + 1);
                }
            }
            degrees += deg;
            if (deg >= 3) ++junction;
        }

        int edges = static_cast<int>(degrees / 2);
        int cycles = std::max(0, edges - area + 1);
        ci.area = area;
        ci.foodDist = fd;
        ci.neutralDist = nd;
        ci.junction = junction;
        ci.cycles = cycles;

        if (myLen <= 70 && budget_left() > 3.0) {
            std::vector<Pos> nextBody;
            nextBody.reserve(self.body.size() + 1);
            nextBody.push_back(h);
            int kept = myLen - (grows ? 0 : 1);
            for (int i = 0; i < kept; ++i) nextBody.push_back(self.body[i]);
            SurvivalSearch search{W, land, food, neutral, otherSolid, enemyHeadCells};
            int startHp = grows ? 100 : self.hp - 1;
            ci.survival = search.run(nextBody, d, startHp, grows ? hk : -1);
        } else {
            ci.survival = 5;
        }

        for (const Player& q : s.players) {
            if (q.id == me || !q.alive || q.body.empty()) continue;
            int md = manhattan(h, q.head());
            if (q.length() >= myLen) {
                if (md <= 2) ++ci.nearStrong;
            } else if (md <= 2) {
                ++ci.nearWeak;
            }
        }

        double score = 0.0;
        if (ci.survival <= 0) score -= 250000.0;
        else if (ci.survival == 1) score -= 60000.0;
        else if (ci.survival == 2) score -= 12000.0;
        else if (ci.survival == 3) score -= 1800.0;
        else if (ci.survival < 10) score -= 80.0 * (10 - ci.survival);
        else score += 60.0;

        int usefulArea = std::min(area, 360);
        score += usefulArea * 0.42;
        score += std::min(junction, 60) * 1.15;
        score += std::min(cycles, 40) * 1.8;

        int needArea = myLen * 4 + 14;
        if (area < myLen * 2 + 8) score -= 45000.0;
        else if (area < needArea) score -= 9000.0 * double(needArea - area) / needArea;
        if (cycles == 0 && area < myLen * 8 + 24) score -= 900.0;
        if (junction == 0 && area < 90) score -= 120.0;
        if (s.players.size() >= 8 && myLen >= 8) {
            if (ci.tailDist < INF) score += 18.0 + std::max(0, 12 - ci.tailDist) * 4.0;
            else if (area < myLen * 5) score -= 160.0;
        } else if (myLen >= 16 && area < myLen * 10 + 30) {
            if (ci.tailDist < INF) score += 5.0 + std::max(0, 8 - ci.tailDist) * 1.5;
            else if (area < myLen * 4) score -= 80.0;
        }

        int targetDist = INF;
        bool toNeutral = false;
        if (fd < INF) targetDist = fd;
        if (nd < INF) {
            int ndWeighted = nd + (playersAlive > 2 ? 0 : 1);
            if (ndWeighted < targetDist) {
                targetDist = ndWeighted;
                toNeutral = true;
            }
        }

        if (targetDist < INF) {
            double spaceFactor = area < needArea ? std::max(0.18, double(area) / needArea) : 1.0;
            double hungerWeight = (5.2 + std::max(0, 82 - self.hp) * 0.20) * spaceFactor;
            if (self.hp <= 25) hungerWeight *= 1.35;
            score -= hungerWeight * targetDist;
            if (self.hp < 55 && targetDist > self.hp - 1) {
                score -= 7000.0 + 500.0 * (targetDist - self.hp + 1);
            }
            if (toNeutral) score += playersAlive >= 4 ? 5.0 : -1.5;
        } else {
            score -= 900.0;
        }

        if (grows) score += 34.0 + (self.hp < 45 ? 22.0 : 0.0);
        if (grows && neutral[hk] && playersAlive >= 4) score += 20.0;

        if (ci.threat >= myLen) {
            // Any equally long or longer possible contender makes this cell
            // potentially fatal. Keep it as a fallback when every route is
            // dangerous, but strongly prefer an uncontested move.
            score -= 16000.0 + 1200.0 * (ci.threat - myLen + 1);
        } else if (ci.threat > 0) {
            score += 16.0; // We are the unique longest possible contender.
        }

        if (ci.nearStrong) score -= 18.0 * ci.nearStrong;
        if (ci.nearWeak && myLen > 4) score += 3.0 * ci.nearWeak;

        // Late game: surviving to the limit and retaining followers matters
        // more than taking a risky fight.
        if (turn > 330) {
            score += std::min(myLen, 80) * 0.08;
            if (ci.threat >= myLen) score -= 5000.0;
            if (self.hp < 40) score += grows ? 35.0 : 0.0;
        }

        if (d == self.dir) score += 0.8;
        // Stable, seat-specific tie breaking without assuming a map or seed.
        score += ((di * 17 + me * 7 + turn * 3) % 11) * 0.035;

        if (score > bestScore) {
            bestScore = score;
            bestDir = d;
            bestInfo = ci;
        }
    }

    if (bestScore > -1e90) return bestDir;

    // Every candidate intersected a certainly retained body. In a truly
    // enclosed position all choices may fail; if only a possibly-vacated tail
    // blocks us, prefer that over blindly keeping the current direction.
    Dir fallback = self.dir;
    double fallbackScore = 1e100;
    for (int di = 0; di < 4; ++di) {
        Dir d = static_cast<Dir>(di);
        if (!s.can_move(d)) continue;
        Pos h = move(self.head(), d);
        double value = d == self.dir ? 0.0 : 2.0;
        int owner = s.occupant(h);
        if (owner >= 0) {
            const Player& q = s.players[owner];
            int index = -1;
            for (int i = 0; i < q.length(); ++i) {
                if (q.body[i] == h) { index = i; break; }
            }
            if (owner == me) value += index == q.length() - 1 ? 100.0 : 100000.0;
            else value += index == q.length() - 1 ? 500.0 : 100000.0;
        }
        if (food[id(h)] || neutral[id(h)]) value -= 40.0;
        if (threat[id(h)] >= myLen) value += 10000.0;
        if (value < fallbackScore) {
            fallbackScore = value;
            fallback = d;
        }
    }
    return fallback;
}
