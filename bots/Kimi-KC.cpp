#include "snake.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace snake;

namespace {

constexpr int MAXC = 10000;      // size <= 100 per referee contract
constexpr int MAXW = (MAXC + 63) / 64;
constexpr int MAXB = 1024;       // max length <= 3 + limit (400)
constexpr int NPLAY = 8;
constexpr uint8_t EMPTY = 255;
constexpr uint16_t INF16 = 65535;

inline bool getbit(const uint64_t* bits, int i) {
    return (bits[i >> 6] >> (i & 63)) & 1ULL;
}
inline void setbit(uint64_t* bits, int i) {
    bits[i >> 6] |= (1ULL << (i & 63));
}
inline void clearbit(uint64_t* bits, int i) {
    bits[i >> 6] &= ~(1ULL << (i & 63));
}

struct Terrain {
    int size = 0, ncells = 0, nwords = 0, limit = 400, nplayers = 0, me = 0;
    int nxt[MAXC][4];
    int16_t X[MAXC], Y[MAXC];
    uint8_t land[MAXC], wall[MAXC], pass[MAXC], sdeg[MAXC];
    bool has_dist = false;
    std::vector<uint16_t> dist;
    std::vector<std::string> cached_land;
    std::vector<Pos> cached_walls;
} T;

void build_terrain(const State& s) {
    T.size = s.size;
    T.ncells = s.size * s.size;
    T.nwords = (T.ncells + 63) / 64;
    T.limit = s.limit;
    T.nplayers = (int)s.players.size();
    T.cached_land = s.land;
    T.cached_walls = s.walls;
    static const int DX[4] = {0, 1, 0, -1};
    static const int DY[4] = {-1, 0, 1, 0};
    for (int i = 0; i < T.ncells; ++i) T.land[i] = T.wall[i] = 0;
    for (int y = 0; y < s.size; ++y)
        for (int x = 0; x < s.size; ++x)
            if (s.land[y][x] == '1') T.land[y * s.size + x] = 1;
    for (const auto& w : s.walls) {
        if (w.x >= 0 && w.y >= 0 && w.x < s.size && w.y < s.size) T.wall[w.y * s.size + w.x] = 1;
    }
    for (int y = 0; y < s.size; ++y) {
        for (int x = 0; x < s.size; ++x) {
            int c = y * s.size + x;
            T.X[c] = (int16_t)x;
            T.Y[c] = (int16_t)y;
            T.pass[c] = (T.land[c] && !T.wall[c]) ? 1 : 0;
            int deg = 0;
            for (int d = 0; d < 4; ++d) {
                int nx = x + DX[d], ny = y + DY[d];
                int nc = -1;
                if (nx >= 0 && ny >= 0 && nx < s.size && ny < s.size) nc = ny * s.size + nx;
                T.nxt[c][d] = nc;
                if (nc >= 0 && T.pass[nc]) ++deg;
            }
            T.sdeg[c] = (uint8_t)deg;
        }
    }
    T.has_dist = false;
    T.dist.clear();
}

void build_dist_table() {
    if (T.has_dist) return;
    if (T.ncells > 3600) return;
    T.dist.assign((size_t)T.ncells * T.ncells, INF16);
    std::vector<int> q(T.ncells);
    for (int src = 0; src < T.ncells; ++src) {
        uint16_t* row = &T.dist[(size_t)src * T.ncells];
        if (!T.pass[src]) continue;
        int qh = 0, qt = 0;
        q[qt++] = src;
        row[src] = 0;
        while (qh < qt) {
            int u = q[qh++];
            uint16_t nd = row[u] + 1;
            for (int d = 0; d < 4; ++d) {
                int v = T.nxt[u][d];
                if (v >= 0 && T.pass[v] && row[v] == INF16) {
                    row[v] = nd;
                    q[qt++] = v;
                }
            }
        }
    }
    T.has_dist = true;
}

struct PInfo {
    int16_t hp, dir, len, death;
    uint8_t alive;
};

struct GState {
    uint8_t occ[MAXC];
    uint64_t fb[MAXW], nb[MAXW];
    PInfo pi[NPLAY];
    int16_t body[NPLAY][MAXB];
    uint64_t rng;
    int16_t turn, alive_cnt, food_cnt;
    uint8_t done;

    void copy_to(GState& d) const {
        memcpy(d.occ, occ, T.ncells);
        memcpy(d.fb, fb, T.nwords * sizeof(uint64_t));
        memcpy(d.nb, nb, T.nwords * sizeof(uint64_t));
        memcpy(d.pi, pi, sizeof(pi));
        for (int i = 0; i < T.nplayers; ++i) {
            int L = pi[i].len;
            if (L > 0) memcpy(d.body[i], body[i], L * sizeof(int16_t));
        }
        d.rng = rng;
        d.turn = turn;
        d.alive_cnt = alive_cnt;
        d.food_cnt = food_cnt;
        d.done = done;
    }
};

inline uint32_t xrnd(GState& s) {
    uint64_t x = s.rng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    s.rng = x;
    return (uint32_t)((x * 2685821657736338717ULL) >> 32);
}

inline int dir_between(Pos a, Pos b, int size) {
    int dx = b.x - a.x, dy = b.y - a.y;
    if (dx == 0 && dy == -1) return UP;
    if (dx == 1 && dy == 0) return RIGHT;
    if (dx == 0 && dy == 1) return DOWN;
    if (dx == -1 && dy == 0) return LEFT;
    return -1;
}

void init_gstate(const State& s, GState& g) {
    T.me = s.me;
    memset(g.occ, EMPTY, T.ncells);
    memset(g.fb, 0, T.nwords * sizeof(uint64_t));
    memset(g.nb, 0, T.nwords * sizeof(uint64_t));
    g.turn = (int16_t)s.turn;
    g.food_cnt = (int)s.food.size();
    g.alive_cnt = 0;
    g.done = s.done ? 1 : 0;
    g.rng = 88172645463325252ULL ^ (uint64_t)(s.turn * 1315423911 + s.me * 2654435761 + s.size);
    for (const auto& f : s.food) {
        if (f.x >= 0 && f.y >= 0 && f.x < s.size && f.y < s.size) setbit(g.fb, f.y * s.size + f.x);
    }
    for (const auto& f : s.neutral) {
        if (f.x >= 0 && f.y >= 0 && f.x < s.size && f.y < s.size) setbit(g.nb, f.y * s.size + f.x);
    }
    for (int i = 0; i < NPLAY; ++i) {
        g.pi[i] = PInfo{0, (int16_t)RIGHT, 0, -1, 0};
    }
    for (const Player& p : s.players) {
        int i = p.id;
        if (i < 0 || i >= NPLAY) continue;
        g.pi[i].hp = (int16_t)p.hp;
        g.pi[i].dir = (int16_t)p.dir;
        g.pi[i].len = (int16_t)p.body.size();
        g.pi[i].death = (int16_t)p.death;
        g.pi[i].alive = p.alive ? 1 : 0;
        if (p.alive) {
            g.alive_cnt++;
            int L = std::min((int)p.body.size(), MAXB);
            for (int k = 0; k < L; ++k) {
                Pos b = p.body[k];
                int c = b.y * T.size + b.x;
                g.body[i][k] = (int16_t)c;
                g.occ[c] = (uint8_t)i;
            }
        }
    }
}

inline bool accepts_dir(const GState& s, int p, int d) {
    if (d < 0 || d > 3 || !s.pi[p].alive || s.pi[p].len <= 0) return false;
    if (s.pi[p].len < 2) return true;
    int h = s.body[p][0];
    int b1 = s.body[p][1];
    return T.nxt[h][d] != b1;
}

// Exact simulation of one joint step (with local PRNG for drops and refills).
void sim_step(GState& s, const uint8_t* orders) {
    if (s.done) return;
    s.turn++;
    int n = T.nplayers;
    int olen[NPLAY], plan_h[NPLAY];
    bool grows[NPLAY], was_alive[NPLAY], die[NPLAY];
    for (int i = 0; i < n; ++i) {
        was_alive[i] = s.pi[i].alive != 0;
        if (!was_alive[i]) { plan_h[i] = -1; grows[i] = false; olen[i] = 0; continue; }
        int d = orders[i];
        if (!accepts_dir(s, i, d)) d = s.pi[i].dir;
        s.pi[i].dir = (int16_t)d;
        int h = T.nxt[s.body[i][0]][d];
        plan_h[i] = h;
        bool gr = (h >= 0) && (getbit(s.fb, h) || getbit(s.nb, h));
        grows[i] = gr;
        int L = s.pi[i].len;
        olen[i] = L;
        if (!gr) {
            int tail = s.body[i][L - 1];
            s.occ[tail] = EMPTY;
            s.pi[i].len = (int16_t)(L - 1);
        }
    }
    for (int i = 0; i < n; ++i) {
        if (!was_alive[i]) continue;
        int h = plan_h[i];
        bool d = false;
        if (h < 0 || !T.land[h] || T.wall[h]) d = true;
        else {
            int owner = s.occ[h];
            if (owner != EMPTY) d = true;
            else {
                int longest = -1, winner = -1;
                for (int q = 0; q < n; ++q) {
                    if (was_alive[q] && plan_h[q] == h) {
                        if (olen[q] > longest) { longest = olen[q]; winner = q; }
                        else if (olen[q] == longest) winner = -1;
                    }
                }
                if (winner != i) d = true;
                else if (s.pi[i].hp <= 1 && !grows[i]) d = true;
            }
        }
        die[i] = d;
    }
    int ndead = 0;
    int dead_list[NPLAY];
    for (int i = 0; i < n; ++i) {
        if (!was_alive[i]) continue;
        if (die[i]) {
            int L = s.pi[i].len;
            for (int k = 0; k < L; ++k) s.occ[s.body[i][k]] = EMPTY;
            s.pi[i].alive = 0;
            s.pi[i].hp = 0;
            s.pi[i].death = s.turn;
            s.pi[i].len = 0;
            s.alive_cnt--;
            dead_list[ndead++] = i;
        } else {
            int L = s.pi[i].len;
            memmove(s.body[i] + 1, s.body[i], L * sizeof(int16_t));
            int h = plan_h[i];
            s.body[i][0] = (int16_t)h;
            s.pi[i].len = (int16_t)(L + 1);
            s.occ[h] = (uint8_t)i;
            if (grows[i]) {
                s.pi[i].hp = 100;
                if (getbit(s.nb, h)) clearbit(s.nb, h);
                else { clearbit(s.fb, h); s.food_cnt--; }
            } else {
                s.pi[i].hp--;
            }
        }
    }
    // Neutral drops from original followers of newly dead players
    for (int di = 0; di < ndead; ++di) {
        int i = dead_list[di];
        int L = olen[i];
        int fre[MAXB];
        int nf = 0;
        for (int k = 1; k < L; ++k) {
            int c = s.body[i][k];
            if (T.pass[c] && s.occ[c] == EMPTY && !getbit(s.fb, c) && !getbit(s.nb, c)) fre[nf++] = c;
        }
        int count = (nf + 1) / 2;
        for (int j = 0; j < count; ++j) {
            int r = j + (int)(xrnd(s) % (uint32_t)(nf - j));
            int tmp = fre[j]; fre[j] = fre[r]; fre[r] = tmp;
            setbit(s.nb, fre[j]);
        }
    }
    s.done = (s.alive_cnt <= 1 || s.turn >= T.limit) ? 1 : 0;
    if (!s.done) {
        int missing = 2 * n + 1 - s.food_cnt;
        if (missing > 0) {
            int tries = 0, maxtries = missing * 25 + 40;
            while (missing > 0 && tries < maxtries) {
                ++tries;
                int c = (int)(xrnd(s) % (uint32_t)T.ncells);
                if (T.pass[c] && s.occ[c] == EMPTY && !getbit(s.fb, c) && !getbit(s.nb, c)) {
                    setbit(s.fb, c);
                    s.food_cnt++;
                    missing--;
                }
            }
        }
    }
}

// Per-enemy info useful for both policy and safety checks
struct EnemyInfo {
    bool alive[NPLAY];
    int head[NPLAY];
    int len[NPLAY];
    bool can_grow[NPLAY];      // has a non-reverse target with food or neutral
    int grow_dir[NPLAY];       // one such direction or -1
    int ntarget[NPLAY];        // count of non-reverse dirs (targets)
};

void compute_enemy_info(const GState& s, EnemyInfo& ei) {
    for (int q = 0; q < NPLAY; ++q) {
        ei.alive[q] = (q < T.nplayers && s.pi[q].alive);
        if (!ei.alive[q]) { ei.can_grow[q] = false; ei.grow_dir[q] = -1; ei.ntarget[q] = 0; ei.head[q] = -1; ei.len[q] = 0; continue; }
        int h = s.body[q][0];
        ei.head[q] = h;
        ei.len[q] = s.pi[q].len;
        ei.can_grow[q] = false;
        ei.grow_dir[q] = -1;
        ei.ntarget[q] = 0;
        for (int d = 0; d < 4; ++d) {
            if (!accepts_dir(s, q, d)) continue;
            ei.ntarget[q]++;
            int t = T.nxt[h][d];
            if (t >= 0 && (getbit(s.fb, t) || getbit(s.nb, t))) {
                ei.can_grow[q] = true;
                ei.grow_dir[q] = d;
            }
        }
    }
}
double terminal_pairwise(const GState& s) {
    int me = T.me;
    int n = T.nplayers;
    double cred = 0.0;
    if (!s.pi[me].alive) {
        if (s.alive_cnt == 0) {
            // all dead: if our death equals others' death we tie; players already dead earlier we beat
            int t = s.pi[me].death;
            for (int q = 0; q < n; ++q) {
                if (q == me) continue;
                if (s.pi[q].death < t) cred += 1.0;
                else if (s.pi[q].death == t) cred += 0.5;
            }
            return cred / (n - 1);
        }
        int t = s.pi[me].death;
        for (int q = 0; q < n; ++q) {
            if (q == me) continue;
            if (!s.pi[q].alive) {
                if (s.pi[q].death < t) cred += 1.0;
                else if (s.pi[q].death == t) cred += 0.5;
            }
        }
        return cred / (n - 1);
    }
    int L = s.pi[me].len;
    for (int q = 0; q < n; ++q) {
        if (q == me) continue;
        if (!s.pi[q].alive) cred += 1.0;
        else if (s.pi[q].len < L) cred += 1.0;
        else if (s.pi[q].len == L) cred += 0.5;
    }
    return cred / (n - 1);
}

#ifndef H_NORM
#define H_NORM 28
#endif
#ifndef H_BIG
#define H_BIG 60
#endif
#ifndef GAMMA
#define GAMMA 0.94
#endif
#ifndef W_NOW
#define W_NOW 0.5
#endif
#ifndef SIG_SCALE
#define SIG_SCALE 2.5
#endif
#ifndef PI_CONTEST
#define PI_CONTEST 16000.0
#endif
#ifndef PI_TAIL
#define PI_TAIL 25000.0
#endif
#ifndef PI_FOOD
#define PI_FOOD 370.0
#endif
#ifndef PI_NEUT
#define PI_NEUT 430.0
#endif
#ifndef PI_FD
#define PI_FD 11.0
#endif
#ifndef PI_MOB
#define PI_MOB 30.0
#endif
#ifndef PI_THREAT
#define PI_THREAT 85.0
#endif
#ifndef SOFT_T
#define SOFT_T 90.0
#endif
#ifndef SAFE_B
#define SAFE_B 0.002
#endif
#ifndef DEAD_PEN
#define DEAD_PEN 0.0
#endif
#ifndef ME_FUTURE_SAMPLE
#define ME_FUTURE_SAMPLE 0
#endif

#ifndef PC2
#define PC2 10000.0
#endif
#ifndef PC48
#define PC48 12000.0
#endif
#ifndef MES2
#define MES2 1
#endif
#ifndef MES48
#define MES48 0
#endif
double g_pc = 10000.0;
int g_mes = 0;

inline int manh(int a, int b) {
    return abs(T.X[a] - T.X[b]) + abs(T.Y[a] - T.Y[b]);
}

inline void extract_lists(const GState& st, int* fl, int& nf, int* nl, int& nn) {
    nf = 0; nn = 0;
    for (int i = 0; i < T.nwords; ++i) {
        uint64_t w = st.fb[i];
        while (w) { int b = __builtin_ctzll(w); if (nf < 64) fl[nf++] = i * 64 + b; w &= w - 1; }
        w = st.nb[i];
        while (w) { int b = __builtin_ctzll(w); if (nn < 512) nl[nn++] = i * 64 + b; w &= w - 1; }
    }
}

inline int can_reach_in_1(const GState& s, int q, int t, const EnemyInfo& ei) {
    int uh = ei.head[q];
    if (uh < 0 || t < 0) return 0;
    int dx = T.X[t] - T.X[uh], dy = T.Y[t] - T.Y[uh];
    if (dx == 0 && dy == -1) return accepts_dir(s, q, UP);
    if (dx == 1 && dy == 0) return accepts_dir(s, q, RIGHT);
    if (dx == 0 && dy == 1) return accepts_dir(s, q, DOWN);
    if (dx == -1 && dy == 0) return accepts_dir(s, q, LEFT);
    return 0;
}

double pi_base_score(const GState& s, const EnemyInfo& ei, int q, int d, const int* fl, int nf, const int* nl, int nn) {
    int h = ei.head[q];
    int t = T.nxt[h][d];
    if (t < 0 || !T.land[t] || T.wall[t]) return -1e7;
    int L = ei.len[q];
    int hp = s.pi[q].hp;
    bool gr = getbit(s.fb, t) || getbit(s.nb, t);
    double sc = 0.0;
    if (hp <= 1 && !gr) sc -= 1e7;

    int owner = s.occ[t];
    if (owner != EMPTY) {
        int Lo = s.pi[owner].len;
        bool is_tail = (t == s.body[owner][Lo - 1]);
        if (owner == q) {
            if (!(is_tail && !gr)) sc -= 1e7;
        } else {
            if (!is_tail) sc -= 1e7;
            else if (!ei.can_grow[owner]) { }
            else sc -= PI_TAIL;
        }
    }

    for (int u = 0; u < T.nplayers; ++u) {
        if (u == q || !ei.alive[u] || ei.len[u] < L) continue;
        if (can_reach_in_1(s, u, t, ei)) sc -= g_pc;
    }

    if (gr) {
        bool isn = getbit(s.nb, t);
        sc += isn ? PI_NEUT : PI_FOOD;
        sc += (100 - hp) * 1.8;
    }

    int tx = T.X[t], ty = T.Y[t];
    int df = 999, dn = 999, fnear = 0;
    for (int i = 0; i < nf; ++i) {
        int f = fl[i];
        int dd = abs(T.X[f] - tx) + abs(T.Y[f] - ty);
        if (dd < df) df = dd;
        if (dd <= 6) fnear++;
    }
    for (int i = 0; i < nn; ++i) {
        int f = nl[i];
        int dd = abs(T.X[f] - tx) + abs(T.Y[f] - ty);
        if (dd < dn) dn = dd;
    }
    double db = std::min((double)df, dn * 0.85);
    if (db > 40.0) db = 40.0;
    sc -= db * PI_FD;
    sc += fnear * 3.0;

    int adj = 0, adj2 = 0;
    int mytail = s.body[q][L - 1];
    for (int k = 0; k < 4; ++k) {
        int a = T.nxt[t][k];
        if (a >= 0 && T.pass[a] && (s.occ[a] == EMPTY || a == mytail)) {
            adj++;
            for (int k2 = 0; k2 < 4; ++k2) {
                int b = T.nxt[a][k2];
                if (b >= 0 && T.pass[b] && (s.occ[b] == EMPTY || b == mytail)) adj2++;
            }
        }
    }
    sc += adj * PI_MOB + adj2 * (PI_MOB * 0.1);
    if (adj == 0) sc -= 2500.0;
    else if (adj == 1) sc -= 150.0;

    for (int u = 0; u < T.nplayers; ++u) {
        if (u == q || !ei.alive[u]) continue;
        int md = abs(T.X[ei.head[u]] - tx) + abs(T.Y[ei.head[u]] - ty);
        if (md <= 3) {
            if (ei.len[u] >= L) sc -= (4 - md) * (ei.len[u] > L ? PI_THREAT : PI_THREAT * 0.65);
            else if (L - ei.len[u] >= 2) sc += (4 - md) * 32.0;
        }
    }
    return sc;
}

int pi_base_choose(GState& s, const EnemyInfo& ei, int q, const int* fl, int nf, const int* nl, int nn, bool sample, uint64_t& prng) {
    double sc[4];
    double best_sc = -1e18;
    int best_d = s.pi[q].dir;
    for (int d = 0; d < 4; ++d) {
        if (!accepts_dir(s, q, d)) { sc[d] = -1e12; continue; }
        sc[d] = pi_base_score(s, ei, q, d, fl, nf, nl, nn);
        if (sc[d] > best_sc) { best_sc = sc[d]; best_d = d; }
    }
    if (!sample || best_sc < -5e6) return best_d;
    double w[4], sumw = 0.0;
    for (int d = 0; d < 4; ++d) {
        if (sc[d] < -5e6) { w[d] = 0.0; continue; }
        double diff = best_sc - sc[d];
        w[d] = 1.0 / (1.0 + diff / SOFT_T);
        sumw += w[d];
    }
    if (sumw <= 0) return best_d;
    uint64_t x = prng;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    prng = x;
    double u = ((double)((x * 2685821657736338717ULL) >> 11) * (1.0 / 9007199254740992.0)) * sumw;
    for (int d = 0; d < 4; ++d) {
        if (w[d] <= 0) continue;
        u -= w[d];
        if (u <= 0) return d;
    }
    return best_d;
}

#ifndef U_MODE
#define U_MODE 2
#endif

int bfs_qa[1024], bfs_stamp_a[10000];
int bfs_stamp_g = 0;

int our_move_class_fast(const GState& s, const EnemyInfo& ei, int d) {
    int me = T.me;
    if (!accepts_dir(s, me, d)) return -1;
    int h = T.nxt[s.body[me][0]][d];
    if (h < 0 || !T.land[h] || T.wall[h]) return 0;
    bool gr_me = getbit(s.fb, h) || getbit(s.nb, h);
    if (s.pi[me].hp <= 1 && !gr_me) return 0;
    int owner0 = s.occ[h];
    int Lme = s.pi[me].len;
    if (owner0 != EMPTY) {
        bool is_tail = (owner0 == me) ? (h == s.body[me][Lme - 1]) : (h == s.body[owner0][s.pi[owner0].len - 1]);
        if (!is_tail) return 0;
        if (owner0 != me && ei.can_grow[owner0]) return 1;
    }
    for (int q = 0; q < T.nplayers; ++q) {
        if (q == me || !ei.alive[q] || ei.len[q] < Lme) continue;
        if (can_reach_in_1(s, q, h, ei)) return 1;
    }
    return 2;
}

inline double rollout_u(const GState& s) {
    int me = T.me;
    if (!s.pi[me].alive) return terminal_pairwise(s);
    if (s.done || s.alive_cnt <= 1 || s.turn >= T.limit) return terminal_pairwise(s);
    double sig_sum = 0.0, beaten = 0.0;
    int ao = 0;
    for (int q = 0; q < T.nplayers; ++q) {
        if (q == me || !s.pi[q].alive) continue;
        ao++;
        double diff = (double)(s.pi[me].len - s.pi[q].len);
        if (s.pi[q].len < s.pi[me].len) beaten += 1.0;
        else if (s.pi[q].len == s.pi[me].len) beaten += 0.5;
        double z = diff / SIG_SCALE;
        sig_sum += 1.0 / (1.0 + exp(-z));
    }
    double nd = T.nplayers - s.alive_cnt;
#if U_MODE == 2
    EnemyInfo ei;
    compute_enemy_info(s, ei);
    int nsafe = 0;
    for (int d = 0; d < 4; ++d) if (our_move_class_fast(s, ei, d) == 2) nsafe++;
    int myh = s.body[me][0], myL = s.pi[me].len;
    int R = 0;
    {
        int qh = 0, qt = 0;
        bfs_stamp_g++;
        bfs_stamp_a[myh] = bfs_stamp_g;
        bfs_qa[qt++] = myh;
        while (qh < qt && R < 200) {
            int c = bfs_qa[qh++];
            R++;
            for (int k = 0; k < 4; ++k) {
                int nb2 = T.nxt[c][k];
                if (nb2 >= 0 && T.pass[nb2] && s.occ[nb2] == EMPTY && bfs_stamp_a[nb2] != bfs_stamp_g) {
                    bfs_stamp_a[nb2] = bfs_stamp_g;
                    if (qt < 1024) bfs_qa[qt++] = nb2;
                }
            }
        }
    }
    double safe_s = nsafe >= 2 ? 1.0 : (nsafe == 1 ? 0.3 : 0.0);
    double sp_s = std::min(1.0, R / std::max(24.0, (double)myL + 12.0));
    double pos_u = 0.6 * safe_s + 0.4 * sp_s;
    double st_u = (nd + sig_sum) / (T.nplayers - 1);
    return 0.55 * st_u + 0.45 * pos_u;
#elif U_MODE == 1
    return (nd + sig_sum) / (T.nplayers - 1);
#else
    double s_now = (nd + beaten) / (T.nplayers - 1);
    double s_sm = (nd + (ao > 0 ? sig_sum : 0.0)) / (T.nplayers - 1);
    return W_NOW * s_now + (1.0 - W_NOW) * s_sm;
#endif
}

struct RolloutCtx {
    int H;
    double pow_g[80], cum_w[80], W_TOTAL;
    GState tmp;
};

double run_one_rollout(const GState& root, int root_d, RolloutCtx& ctx, uint64_t seed) {
    GState& gs = ctx.tmp;
    root.copy_to(gs);
    gs.rng = seed ? seed : 1;
    uint64_t prng = seed ^ 0x9e3779b97f4a7c15ULL;
    if (!prng) prng = 12345;

    int me = T.me;
    double disc = 0.0;
    int died_step = 0;
    for (int t = 1; t <= ctx.H; ++t) {
        uint8_t orders[NPLAY];
        EnemyInfo ei;
        compute_enemy_info(gs, ei);
        int fl[64], nl[512], nf = 0, nn = 0;
        extract_lists(gs, fl, nf, nl, nn);
        for (int q = 0; q < T.nplayers; ++q) {
            if (!ei.alive[q]) orders[q] = (uint8_t)gs.pi[q].dir;
            else if (q == me && t == 1) orders[q] = (uint8_t)root_d;
            else orders[q] = (uint8_t)pi_base_choose(gs, ei, q, fl, nf, nl, nn,
                                                    (q == me ? (g_mes != 0) : true),
                                                    prng);
        }
        sim_step(gs, orders);
        double u = rollout_u(gs);
        disc += ctx.pow_g[t - 1] * u;
        if (!gs.pi[me].alive || gs.done) {
            died_step = (!gs.pi[me].alive) ? 1 : 0;
            disc += (ctx.W_TOTAL - ctx.cum_w[t]) * u;
            if (died_step && DEAD_PEN != 0.0) disc -= DEAD_PEN * ctx.pow_g[t - 1];
            return disc / ctx.W_TOTAL;
        }
    }
    return disc / ctx.W_TOTAL;
}

int our_move_class(const GState& s, const EnemyInfo& ei, int d) {
    int me = T.me;
    if (!accepts_dir(s, me, d)) return -1;
    int h = T.nxt[s.body[me][0]][d];
    if (h < 0 || !T.land[h] || T.wall[h]) return 0;
    bool gr_me = getbit(s.fb, h) || getbit(s.nb, h);
    if (s.pi[me].hp <= 1 && !gr_me) return 0;
    int owner0 = s.occ[h];
    int Lme = s.pi[me].len;
    if (owner0 != EMPTY) {
        bool is_tail = (owner0 == me) ? (h == s.body[me][Lme - 1]) : (h == s.body[owner0][s.pi[owner0].len - 1]);
        if (!is_tail) return 0;
        if (owner0 != me && ei.can_grow[owner0]) return 1;
    }
    for (int q = 0; q < T.nplayers; ++q) {
        if (q == me || !ei.alive[q] || ei.len[q] < Lme) continue;
        if (can_reach_in_1(s, q, h, ei)) return 1;
    }
    return 2;
}

Dir run_rollout_search(const State& s, const GState& root, double wall_budget_ms, double cpu_reserve_ms, std::chrono::steady_clock::time_point t0) {
    int me = T.me;
    auto elapsed_ms = [&]() {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    int dirs[4], NROOT = 0;
    for (int d = 0; d < 4; ++d) if (accepts_dir(root, me, d)) dirs[NROOT++] = d;
    if (NROOT == 0) return (Dir)root.pi[me].dir;

    RolloutCtx ctx;
    bool big = (wall_budget_ms > 100.0);
    ctx.H = std::max(1, std::min(big ? H_BIG : H_NORM, T.limit - s.turn));
    double gamma = GAMMA;
    ctx.pow_g[0] = 1.0;
    ctx.cum_w[0] = 0.0;
    for (int k = 1; k <= ctx.H; ++k) {
        ctx.pow_g[k] = ctx.pow_g[k - 1] * gamma;
        ctx.cum_w[k] = ctx.cum_w[k - 1] + ctx.pow_g[k - 1];
    }
    ctx.W_TOTAL = ctx.cum_w[ctx.H];

    double sumR[4] = {0};
    int cnt[4] = {0};

    EnemyInfo rei;
    compute_enemy_info(root, rei);
    double safe_bonus[4] = {0};
    for (int r = 0; r < NROOT; ++r) {
        if (our_move_class(root, rei, dirs[r]) == 2) safe_bonus[r] = SAFE_B;
    }

    for (int m = 0; m < 2000; ++m) {
        if (m > 0) {
            if (elapsed_ms() >= wall_budget_ms) break;
            if (budget_left() < cpu_reserve_ms) break;
        }
        uint64_t seed = 0x123456789abcdef0ULL ^ ((uint64_t)(m + 1) * 0x9e3779b97f4a7c15ULL);
        for (int r = 0; r < NROOT; ++r) {
            if (m > 0 && elapsed_ms() >= wall_budget_ms + 0.15) break;
            double sc = run_one_rollout(root, dirs[r], ctx, seed + (uint64_t)m * 1315423911ULL + (uint64_t)m * 17);
            sumR[r] += sc;
            cnt[r]++;
        }
    }

    int best_r = 0;
    double best_v = -1e18;
    for (int r = 0; r < NROOT; ++r) {
        double mean = cnt[r] > 0 ? sumR[r] / cnt[r] : 0.0;
        double v = mean + safe_bonus[r];
        if (v > best_v) { best_v = v; best_r = r; }
    }
    return (Dir)dirs[best_r];
}

} // namespace

snake::Dir decide(const snake::State& s) {
    using Clock = std::chrono::steady_clock;
    auto t0 = Clock::now();
    if (T.size != s.size || T.cached_land != s.land || T.cached_walls != s.walls) {
        build_terrain(s);
    }
    T.me = s.me;
    g_pc = (s.players.size() == 2) ? PC2 : PC48;
    g_mes = (s.players.size() == 2) ? MES2 : MES48;
    const Player& mep = s.players[s.me];
    if (s.done || !mep.alive) {
        for (Dir d : {UP, RIGHT, DOWN, LEFT}) if (s.can_move(d)) return d;
        return mep.dir;
    }
    GState root;
    init_gstate(s, root);
    double b0 = budget_left();
    bool big = (b0 > 300.0);
    double wall_budget = big ? std::min(700.0, b0 * 0.35) : 4.8;
    double cpu_reserve = big ? 60.0 : 2.5;
    return run_rollout_search(s, root, wall_budget, cpu_reserve, t0);
}
