#include "snake.hpp"
#include <cstdlib>
using namespace snake;

// Stateless-per-call heuristic: everything is recomputed from the given State,
// so the process can be restarted at any turn without losing correctness.

namespace {

constexpr int MAXS = 104;
constexpr int INF = 1000000000;

int H = 0;
int rowLen[MAXS];
int occG[MAXS][MAXS];      // -1 free, else owner team id
int myIdxG[MAXS][MAXS];    // index of the cell in my body, -1 otherwise
bool growG[MAXS][MAXS];    // apple or neutral member (captain grows here)
int distG[MAXS][MAXS];     // BFS steps to nearest grow cell
bool sblkG[MAXS][MAXS];    // sea or wall
int qx[MAXS * MAXS], qy[MAXS * MAXS];
int sd[MAXS * MAXS];
int stampG[MAXS][MAXS];
int stampC = 0;
const int DX[4] = {0, 1, 0, -1};
const int DY[4] = {-1, 0, 1, 0};

inline bool inb(int x, int y) { return x >= 0 && y >= 0 && y < H && x < rowLen[y]; }

// Reachable area from (sx,sy). My own body cell at index j (0=head) counts as
// free only for the last SOFT segments and only after it could have vacated
// (dist >= L-j+1); everything else blocks. Enemy bodies stay blocked.
int flood(int sx, int sy, int cap, int tx, int ty, bool tailFree, int L, int myId) {
    constexpr int SOFT = 3;
    ++stampC;
    int head = 0, tail = 1, cnt = 1;
    qx[0] = sx; qy[0] = sy;
    stampG[sy][sx] = stampC;
    sd[0] = 1;
    if (cnt >= cap) return cnt;
    while (head < tail) {
        int x = qx[head], y = qy[head];
        int cd = sd[head];
        ++head;
        for (int d = 0; d < 4; ++d) {
            int nx = x + DX[d], ny = y + DY[d];
            if (!inb(nx, ny) || stampG[ny][nx] == stampC || sblkG[ny][nx]) continue;
            if (occG[ny][nx] >= 0) {
                bool free = (tailFree && nx == tx && ny == ty);
                if (!free && occG[ny][nx] == myId) {
                    int j = myIdxG[ny][nx];
                    if (j >= 0 && L - j <= SOFT && cd + 1 >= L - j + 1) free = true;
                }
                if (!free) continue;
            }
            stampG[ny][nx] = stampC;
            ++cnt;
            if (cnt >= cap) return cnt;
            qx[tail] = nx; qy[tail] = ny;
            sd[tail] = cd + 1;
            ++tail;
        }
    }
    return cnt;
}

} // namespace

Dir decide(const State& s) {
    const Player& me = s.players[s.me];
    if (s.me < 0 || s.me >= (int)s.players.size() || !me.alive || me.body.empty())
        return me.dir;
    try {
        H = (int)s.land.size();
        if (H > MAXS) H = MAXS;
        int SZ = s.size;
        if (SZ > MAXS) SZ = MAXS;
        if (SZ < 1) SZ = 1;
        for (int y = 0; y < H; ++y) {
            int rl = (int)s.land[y].size();
            if (rl > SZ) rl = SZ;
            if (rl > MAXS) rl = MAXS;
            rowLen[y] = rl;
            for (int x = 0; x < rl; ++x) {
                occG[y][x] = -1;
                myIdxG[y][x] = -1;
                growG[y][x] = false;
                sblkG[y][x] = (s.land[y][x] != '1');
                distG[y][x] = INF;
            }
        }
        for (const Pos& w : s.walls) if (inb(w.x, w.y)) sblkG[w.y][w.x] = true;
        for (const Pos& f : s.food) if (inb(f.x, f.y)) growG[f.y][f.x] = true;
        for (const Pos& n : s.neutral) if (inb(n.x, n.y)) growG[n.y][n.x] = true;
        for (const Player& p : s.players) if (p.alive)
            for (const Pos& b : p.body) if (inb(b.x, b.y)) occG[b.y][b.x] = p.id;
        {
            int idx = 0;
            for (const Pos& b : me.body) {
                if (inb(b.x, b.y)) myIdxG[b.y][b.x] = idx;
                ++idx;
            }
        }

        struct En { Pos h, neck; int len; };
        En en[8];
        int ne = 0;
        for (const Player& p : s.players)
            if (p.alive && p.id != s.me && !p.body.empty()) {
                en[ne].h = p.head();
                en[ne].len = p.length();
                en[ne].neck = p.body.size() >= 2 ? p.body[1] : Pos{-9999, -9999};
                ++ne;
            }

        // Multi-source BFS: steps from every free cell to nearest grow cell.
        int qh = 0, qt = 0;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < rowLen[y]; ++x)
                if (growG[y][x] && !sblkG[y][x] && occG[y][x] < 0) {
                    distG[y][x] = 0;
                    qx[qt] = x; qy[qt] = y; ++qt;
                }
        while (qh < qt) {
            int x = qx[qh], y = qy[qh];
            ++qh;
            for (int d = 0; d < 4; ++d) {
                int nx = x + DX[d], ny = y + DY[d];
                if (!inb(nx, ny) || sblkG[ny][nx] || occG[ny][nx] >= 0) continue;
                if (distG[ny][nx] > distG[y][x] + 1) {
                    distG[ny][nx] = distG[y][x] + 1;
                    qx[qt] = nx; qy[qt] = ny; ++qt;
                }
            }
        }

        Pos h = me.head();
        int L = me.length();
        Pos myTail = me.body.back();
        bool duel = ((int)s.players.size() == 2);
        int left = s.limit - s.turn;

        Dir bestD = me.dir;
        double bestScore = -1e18;
        // Panic mode: when my current room is already tight, escape space
        // matters far more than food.
        int spMe = flood(h.x, h.y, 2 * (int)me.length() + 40, -1, -1, false, (int)me.length(), s.me);
        bool panic = (spMe < 2 * (int)me.length());
        for (int d = 0; d < 4; ++d) {
            if (!s.can_move((Dir)d)) continue;
            Pos t = move(h, (Dir)d);
            if (!inb(t.x, t.y)) continue;
            double score = 0.0;
            bool deadly = false;
            bool huntKill = false;  // a shorter enemy could contest and die
            bool iGrow = growG[t.y][t.x];

            // Static body collisions (tails that pop this turn are free).
            int o = occG[t.y][t.x];
            if (o >= 0) {
                if (o == s.me) {
                    if (iGrow || !(t == myTail)) deadly = true;
                } else {
                    const Player& q = s.players[o];
                    bool tailFree = false;
                    if (!iGrow && q.body.size() >= 2 && t == q.body.back()) {
                        tailFree = true;
                        for (int dd = 0; dd < 4; ++dd) {
                            Pos nn = move(q.head(), (Dir)dd);
                            if (inb(nn.x, nn.y) && growG[nn.y][nn.x] && !(nn == q.body[1])) {
                                tailFree = false;
                                break;
                            }
                        }
                    }
                    if (!tailFree) deadly = true;
                }
            }
            // Head-on contests at the target cell.
            for (int i = 0; i < ne; ++i) {
                int md = std::abs(t.x - en[i].h.x) + std::abs(t.y - en[i].h.y);
                if (md == 1 && !(t == en[i].neck)) {
                    if (en[i].len > L) score -= (left < 60 ? 90000.0 : 30000.0);
                    else if (en[i].len == L) score -= (left < 60 ? 60000.0 : 20000.0);
                    else huntKill = true;
                } else if (md == 2 && en[i].len > L) {
                    score -= (left < 60 ? 300.0 : 100.0);
                }
                if (en[i].len > L && md <= 6 && md >= 3) {
                    score -= (left < 60 ? 160.0 : 40.0) * (7 - md);  // flee bigger heads
                }
            }
            // Hunger: hp<=1 must eat now.
            if (me.hp <= 1 && !iGrow) deadly = true;

            if (deadly) {
                score -= 1e9;
            } else {
                if (snake::budget_left() > 1.5) {
                    int sp = flood(t.x, t.y, 3 * L + 60, myTail.x, myTail.y, !iGrow, L, s.me);
                    int need = L + (iGrow ? 1 : 0);
                    double sw = panic ? 6.0 : 2.0;
                    if (sp < need) score -= 50000.0 * (need - sp);
                    else {
                        score += sw * std::min(sp, 2 * L + 40);
                        if (sp + 2 < (3 * L) / 2) score -= 400.0 * ((3 * L) / 2 - sp);
                        else if (sp < 2 * L) score -= 40.0 * (2 * L - sp);
                        else if (sp < (5 * L) / 2) score -= 4.0 * ((5 * L) / 2 - sp);
                    }
                    // Hugging my own mid-body means coiling tightly.
                    int hug = 0;
                    for (int dd = 0; dd < 4; ++dd) {
                        int nx = t.x + DX[dd], ny = t.y + DY[dd];
                        if (inb(nx, ny) && occG[ny][nx] == s.me) {
                            int j = myIdxG[ny][nx];
                            if (j >= 0 && L - j > 3) ++hug;
                        }
                    }
                    if (hug >= 2) score -= 250.0 * (hug - 1);
                }
                int fd = distG[t.y][t.x];
                if (fd > 50) fd = 50;
                double fw = 8.0;
                if (me.hp < 15) fw = 80.0;
                else if (me.hp < 40) fw = 35.0;
                else if (me.hp < 70) fw = 12.0;
                if (panic && me.hp >= 40) fw = 0.0;
                if (left < 30 && fw < 12.0) fw = 12.0;
                score -= fw * fd;
                if (iGrow) score += (me.hp < 40 ? 30.0 : 15.0);
                if (huntKill) score += (duel ? 25.0 : 8.0) * (left < 40 ? 0.2 : 1.0);
                if (duel && ne == 1 && L > en[0].len + 3 && left > 60 && me.hp > 50) {
                    int md = std::abs(t.x - en[0].h.x) + std::abs(t.y - en[0].h.y);
                    score -= 1.5 * md;
                }
                if (d == (int)me.dir) score += 0.5;
                score += 0.01 * ((s.turn * 131 + d * 37) % 7);
            }
            if (score > bestScore) { bestScore = score; bestD = (Dir)d; }
        }
        return bestD;
    } catch (...) {
        return me.dir;
    }
}
