#include "snake.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>

namespace mini {

static constexpr int MAXN = 100;
static constexpr int MAXC = MAXN * MAXN;
static constexpr int MAXP = 8;
static constexpr int MAXL = 420;

static int W = 29, C = 841, NPLAY = 8, ME = 0, LIMIT = 400, FOOD_TARGET = 17;
static uint8_t walk_c[MAXC];
static int nb_raw[MAXC][4];
static int nb_ok[MAXC][4];
static uint8_t col_c[MAXC], row_c[MAXC];
static int16_t free_tmp[MAXL];

static inline uint64_t prng_next(uint64_t& s) {
    uint64_t x = s;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    s = x;
    return x * 2685821657736338717ULL;
}
static inline float prng_unit(uint64_t& s) {
    return float(prng_next(s) >> 40) * (1.0f / 16777216.0f);
}

struct Sim {
    int turn;
    bool done;
    int alive_cnt;
    int food_cnt;
    uint8_t alive[MAXP];
    int hp[MAXP];
    int dir[MAXP];
    int blen[MAXP];
    int death_turn[MAXP];
    int16_t body[MAXP][MAXL];
    uint8_t item[MAXC];   // 0 none, 1 food, 2 neutral
    int16_t occ[MAXC];    // owner slot + 1 for alive bodies
};

static Sim base_sim, cur_sim;

static void copy_sim(Sim& dst, const Sim& src) {
    std::memcpy(&dst, &src, offsetof(Sim, item));
    std::memcpy(dst.item, src.item, MAXC);
    std::memcpy(dst.occ, src.occ, MAXC * sizeof(int16_t));
}

static inline bool accepts_dir(const Sim& s, int p, int d) {
    if (d < 0 || d > 3) return false;
    if (s.blen[p] < 2) return true;
    return nb_raw[s.body[p][0]][d] != s.body[p][1];
}

static void sim_step(Sim& s, const int* orders, uint64_t& rng, bool random_events) {
    if (s.done) return;
    ++s.turn;
    int target[MAXP];
    bool grows[MAXP];
    bool was_alive[MAXP];
    bool dead[MAXP];
    int old_len[MAXP];

    for (int p = 0; p < NPLAY; ++p) {
        was_alive[p] = s.alive[p] != 0;
        old_len[p] = s.blen[p];
        if (!was_alive[p]) { target[p] = -2; grows[p] = false; dead[p] = false; continue; }
        int d = orders[p];
        if (accepts_dir(s, p, d)) s.dir[p] = d;
        int h = nb_raw[s.body[p][0]][s.dir[p]];
        target[p] = h;
        grows[p] = (h >= 0 && s.item[h] != 0);
    }

    for (int p = 0; p < NPLAY; ++p) {
        if (!was_alive[p]) continue;
        int h = target[p];
        bool d = false;
        if (h < 0 || !walk_c[h]) d = true;
        else {
            int own = s.occ[h] - 1;
            if (own >= 0) {
                bool tail_vac = (h == s.body[own][s.blen[own] - 1] && !grows[own]);
                if (!tail_vac) d = true;
            }
            if (!d) {
                int longest = -1, winner = -1;
                for (int q = 0; q < NPLAY; ++q) if (was_alive[q] && target[q] == h) {
                    int Lq = s.blen[q];
                    if (Lq > longest) { longest = Lq; winner = q; }
                    else if (Lq == longest) winner = -1;
                }
                if (winner != p) d = true;
                else if (s.hp[p] <= 1 && !grows[p]) d = true;
            }
        }
        dead[p] = d;
    }

    for (int p = 0; p < NPLAY; ++p) if (was_alive[p]) {
        for (int j = 0; j < old_len[p]; ++j) s.occ[s.body[p][j]] = 0;
    }

    int survivors = 0;
    for (int p = 0; p < NPLAY; ++p) {
        if (!was_alive[p]) continue;
        if (dead[p]) {
            s.alive[p] = 0;
            s.hp[p] = 0;
            s.blen[p] = 0;
            s.death_turn[p] = s.turn;
        } else {
            ++survivors;
            int L = old_len[p];
            int h = target[p];
            std::memmove(&s.body[p][1], &s.body[p][0], L * sizeof(int16_t));
            s.body[p][0] = (int16_t)h;
            if (grows[p]) {
                s.blen[p] = L + 1;
                s.hp[p] = 100;
                if (s.item[h] == 1) --s.food_cnt;
                s.item[h] = 0;
            } else {
                --s.hp[p];
            }
            for (int j = 0; j < s.blen[p]; ++j) s.occ[s.body[p][j]] = (int16_t)(p + 1);
        }
    }
    s.alive_cnt = survivors;
    s.done = (survivors <= 1 || s.turn >= LIMIT);

    if (random_events) {
        for (int p = 0; p < NPLAY; ++p) {
            if (was_alive[p] && !s.alive[p]) {
                int nf = 0, L = old_len[p];
                for (int j = 1; j < L; ++j) {
                    int cell = s.body[p][j];
                    if (walk_c[cell] && s.item[cell] == 0 && s.occ[cell] == 0) free_tmp[nf++] = (int16_t)cell;
                }
                int cnt = (nf + 1) / 2;
                for (int i = 0; i < cnt; ++i) {
                    int j = i + (int)(prng_next(rng) % (uint64_t)(nf - i));
                    int16_t t = free_tmp[i]; free_tmp[i] = free_tmp[j]; free_tmp[j] = t;
                    s.item[free_tmp[i]] = 2;
                }
            }
        }
        if (!s.done) {
            int missing = FOOD_TARGET - s.food_cnt;
            if (missing > 0) {
                int probes = missing * 40 + 100;
                while (missing > 0 && probes-- > 0) {
                    int cell = (int)(prng_next(rng) % (uint64_t)C);
                    if (walk_c[cell] && s.item[cell] == 0 && s.occ[cell] == 0) {
                        s.item[cell] = 1;
                        ++s.food_cnt;
                        --missing;
                    }
                }
            }
        }
    }
}

struct Params {
    float greed, caution, aggro, foodw, noise, huntw;
};

struct BoardView {
    uint8_t blk[MAXC];
    int8_t head_slot[MAXC];
    int16_t icell[MAXC];
    int nitems;
};

static BoardView bview;

static void build_bview(const Sim& s) {
    for (int c = 0; c < C; ++c) bview.blk[c] = s.occ[c] ? 1 : 0;
    std::memset(bview.head_slot, 0, MAXC);
    bview.nitems = 0;
    for (int p = 0; p < NPLAY; ++p) if (s.alive[p]) {
        int L = s.blen[p];
        bview.head_slot[s.body[p][0]] = (int8_t)(p + 1);
        bview.blk[s.body[p][L - 1]] = 0;
    }
    for (int c = 0; c < C; ++c) if (s.item[c]) bview.icell[bview.nitems++] = (int16_t)c;
}

static void policy_scores(const Sim& s, const BoardView& bv, int p, const Params& par, float* sc_out, bool* ok_out) {
    int h = s.body[p][0];
    int L = s.blen[p];
    int hp = s.hp[p];
    int cur_d = s.dir[p];
    for (int d = 0; d < 4; ++d) {
        int t = nb_raw[h][d];
        bool ok = (t >= 0 && walk_c[t] && (L < 2 || t != s.body[p][1]) && !bv.blk[t]);
        ok_out[d] = ok;
        if (!ok) { sc_out[d] = -20000.0f; continue; }
        float sc = 0.0f;
        bool grow = s.item[t] != 0;
        if (hp <= 1 && !grow) sc -= 60000.0f;
        if (grow) sc += 48.0f * par.greed + (hp < 50 ? 45.0f : (hp < 75 ? 15.0f : 0.0f));

        // stepping on someone's tail (blk excludes tails): risk depends on owner growing
        if (s.occ[t] != 0) {
            int owner = s.occ[t] - 1;
            if (owner != p) {
                bool tf = false;
                int th = s.body[owner][0];
                for (int k = 0; k < 4; ++k) { int u = nb_raw[th][k]; if (u >= 0 && s.item[u]) { tf = true; break; } }
                sc -= tf ? 34.0f : 8.0f;
            }
        }

        int tx = col_c[t], ty = row_c[t];
        for (int q = 0; q < NPLAY; ++q) {
            if (q == p || !s.alive[q]) continue;
            int qh = s.body[q][0];
            int Lq = s.blen[q];
            int qx = col_c[qh], qy = row_c[qh];
            int dx = tx - qx; if (dx < 0) dx = -dx;
            int dy = ty - qy; if (dy < 0) dy = -dy;
            int md = dx + dy;
            if (md == 1 && t != s.body[q][1]) {
                if (Lq > L) sc -= 95.0f * par.caution;
                else if (Lq == L) sc -= 52.0f * par.caution;
                else sc += 28.0f * par.aggro;
            } else if (md == 2 && Lq > L) {
                sc -= 18.0f * par.caution;
            }
            // interception/hunting pull toward shorter or similar prey
            if (par.huntw > 0.0f && Lq <= L + 1 && md <= 10) {
                float hunt_scale = (Lq < L) ? 1.0f : 0.45f;
                sc += par.huntw * hunt_scale * (10 - md) * 1.5f;
            }
        }

        int exits = 0;
        for (int k = 0; k < 4; ++k) {
            int u = nb_ok[t][k];
            if (u >= 0 && !bv.blk[u] && u != h && u != s.body[p][1]) ++exits;
        }
        if (exits == 0) sc -= 600.0f;
        else if (exits == 1) sc -= 55.0f;
        else sc += 4.0f * exits;

        // food: monotonic distance to nearest item + mild contest adjustment (strictly increasing in d0)
        int d0 = 100000, d1 = 100000;
        int c0 = -1, c1 = -1;
        for (int i = 0; i < bv.nitems; ++i) {
            int c = bv.icell[i];
            int dx = tx - col_c[c]; if (dx < 0) dx = -dx;
            int dy = ty - row_c[c]; if (dy < 0) dy = -dy;
            int dd = dx + dy;
            if (dd < d0) { d1 = d0; c1 = c0; d0 = dd; c0 = c; }
            else if (dd < d1) { d1 = dd; c1 = c; }
        }
        if (c0 >= 0) {
            int ex = col_c[c0], ey = row_c[c0];
            int de = 100000;
            for (int q = 0; q < NPLAY; ++q) if (q != p && s.alive[q]) {
                int qh = s.body[q][0];
                int a = ex - col_c[qh]; if (a < 0) a = -a;
                int b = ey - row_c[qh]; if (b < 0) b = -b;
                int dq = a + b;
                if (dq < de) de = dq;
            }
            float e0 = (float)d0 + (de < d0 ? 0.35f * (d0 - de) : 0.0f);
            float hunger = 1.0f + (100 - hp) * 0.014f;
            float fw = par.foodw * hunger;
            sc -= fw * e0;
            (void)c1; (void)d1;
        }
        if (d == cur_d) sc += 4.0f; // anti-dithering hysteresis
        sc_out[d] = sc;
    }
}

static int choose_policy(const Sim& s, const BoardView& bv, int p, const Params& par, uint64_t& rng) {
    float sc[4];
    bool ok[4];
    policy_scores(s, bv, p, par, sc, ok);
    int best_d = s.dir[p];
    float best_sc = -1e30f;
    float u[4];
    for (int d = 0; d < 4; ++d) u[d] = prng_unit(rng);
    for (int d = 0; d < 4; ++d) {
        float v = sc[d] + par.noise * (u[d] - 0.5f) * 2.0f;
        if (ok[d] && v > best_sc) { best_sc = v; best_d = d; }
    }
    if (best_sc < -15000.0f) {
        for (int d = 0; d < 4; ++d) {
            if (d == ((s.dir[p] + 2) & 3)) continue;
            int t = nb_raw[s.body[p][0]][d];
            if (t >= 0 && walk_c[t]) return d;
        }
        return s.dir[p];
    }
    return best_d;
}

static uint8_t eval_blk[MAXC];
static int bfs_mark[MAXC];
static int bfs_q[MAXC];
static int bfs_stamp = 0;

static float eval_sim_raw(const Sim& s, const Params& self_par) {
    (void)self_par;
    float val = 0.0f;
    bool me_alive = s.alive[ME] != 0;
    int me_key_a = me_alive ? 1 : 0;
    int me_key_b = me_alive ? s.blen[ME] : s.death_turn[ME];

    if (s.done) {
        for (int q = 0; q < NPLAY; ++q) if (q != ME) {
            int qa = s.alive[q] ? 1 : 0;
            int qb = s.alive[q] ? s.blen[q] : s.death_turn[q];
            if (me_key_a != qa) val += (me_key_a > qa) ? 1.0f : -1.0f;
            else if (me_key_b != qb) val += (me_key_b > qb) ? 1.0f : -1.0f;
        }
        return val;
    }

    uint8_t* local_blk = eval_blk;
    for (int c = 0; c < C; ++c) local_blk[c] = s.occ[c] ? 1 : 0;
    for (int p = 0; p < NPLAY; ++p) if (s.alive[p]) local_blk[s.body[p][s.blen[p] - 1]] = 0;

    float vit[MAXP];
    for (int p = 0; p < NPLAY; ++p) {
        vit[p] = 0.0f;
        if (!s.alive[p]) continue;
        int h = s.body[p][0];
        int L = s.blen[p];
        int ex = 0;
        for (int k = 0; k < 4; ++k) {
            int u = nb_ok[h][k];
            if (u >= 0 && !local_blk[u] && !(L >= 2 && u == s.body[p][1])) ++ex;
        }
        float ef = ex == 0 ? 0.0f : (ex == 1 ? 0.45f : 1.0f);
        ++bfs_stamp;
        int qh = 0, qt = 0;
        bfs_q[qt++] = h;
        bfs_mark[h] = bfs_stamp;
        int cap = L + 16;
        if (cap > 80) cap = 80;
        int space = 0;
        int food_d = 99;
        int depth = 0, layer_end = qt;
        while (qh < qt && space < cap) {
            if (qh == layer_end) { ++depth; layer_end = qt; }
            int c = bfs_q[qh++];
            ++space;
            if (s.item[c]) { food_d = depth; break; }
            for (int k = 0; k < 4; ++k) {
                int u = nb_ok[c][k];
                if (u >= 0 && !local_blk[u] && bfs_mark[u] != bfs_stamp) {
                    bfs_mark[u] = bfs_stamp;
                    bfs_q[qt++] = u;
                }
            }
        }
        float sr = space / float(L + 14);
        if (sr > 1.0f) sr = 1.0f;
        float ff = 1.0f;
        if (food_d > 12) {
            ff = s.hp[p] > 35 ? 0.85f : 0.35f;
            if (s.hp[p] < 20) ff -= 0.2f;
        }
        float v = 0.45f * sr + 0.35f * ef + 0.20f * ff;
        if (ex == 0) v = 0.02f;
        vit[p] = v;
    }

    for (int q = 0; q < NPLAY; ++q) if (q != ME) {
        if (!me_alive) {
            if (!s.alive[q]) {
                int d_me = s.death_turn[ME], d_q = s.death_turn[q];
                val += (d_me > d_q) ? 1.0f : (d_me < d_q ? -1.0f : 0.0f);
            } else {
                val -= 1.0f;
            }
        } else {
            if (!s.alive[q]) {
                val += 0.35f + 0.65f * vit[ME];
            } else {
                float x = 0.22f * (s.blen[ME] - s.blen[q]) + 1.30f * (vit[ME] - vit[q]);
                val += x / (1.0f + std::fabs(x));
            }
        }
    }
    return val;
}

static uint8_t vblk[MAXC];
static uint8_t vdist[MAXC];
static int vbfs_q[MAXC];
static int8_t vowner[MAXC];

static float eval_sim(const Sim& s, const Params& self_par) {
    (void)self_par;
    bool me_alive = s.alive[ME] != 0;
    int me_key_a = me_alive ? 1 : 0;
    int me_key_b = me_alive ? s.blen[ME] : s.death_turn[ME];

    if (s.done) {
        float val = 0.0f;
        for (int q = 0; q < NPLAY; ++q) if (q != ME) {
            int qa = s.alive[q] ? 1 : 0;
            int qb = s.alive[q] ? s.blen[q] : s.death_turn[q];
            if (me_key_a != qa) val += (me_key_a > qa) ? 1.0f : -1.0f;
            else if (me_key_b != qb) val += (me_key_b > qb) ? 1.0f : -1.0f;
        }
        return val / float(NPLAY > 1 ? NPLAY - 1 : 1);
    }

    // Multi-source BFS Voronoi over free cells (all bodies & walls & sea blocked)
    for (int c = 0; c < C; ++c) {
        vblk[c] = s.occ[c] ? 1 : 0;
        vdist[c] = 255;
        vowner[c] = -1;
    }
    int qh = 0, qt = 0;
    for (int p = 0; p < NPLAY; ++p) if (s.alive[p]) {
        int h = s.body[p][0];
        if (vdist[h] != 0) {
            vdist[h] = 0; vowner[h] = (int8_t)p;
            vbfs_q[qt++] = h;
        }
    }
    while (qh < qt) {
        int c = vbfs_q[qh++];
        uint8_t nd = (uint8_t)(vdist[c] + 1);
        int ow = vowner[c];
        for (int k = 0; k < 4; ++k) {
            int u = nb_ok[c][k];
            if (u < 0 || vblk[u]) continue;
            if (vdist[u] == 255) {
                vdist[u] = nd;
                vowner[u] = (int8_t)ow;
                vbfs_q[qt++] = u;
            } else if (vdist[u] == nd && vowner[u] != ow) {
                vowner[u] = -2; // contested tie cell (not exclusively owned)
            }
        }
    }

    int terr[MAXP] = {0};
    int food_in_terr[MAXP] = {0};
    int nearest_food[MAXP];
    for (int p = 0; p < NPLAY; ++p) nearest_food[p] = 60;
    for (int c = 0; c < C; ++c) {
        if (vowner[c] >= 0) terr[vowner[c]]++;
        if (s.item[c]) {
            if (vowner[c] >= 0) food_in_terr[vowner[c]]++;
            // attribute nearest food depth to all alive? cheap: credit owner zone
            if (vowner[c] >= 0 && vdist[c] < nearest_food[vowner[c]]) nearest_food[vowner[c]] = vdist[c];
        }
    }

    float vit[MAXP];
    for (int p = 0; p < NPLAY; ++p) {
        vit[p] = 0.0f;
        if (!s.alive[p]) continue;
        int h = s.body[p][0];
        int L = s.blen[p];
        int ex = 0;
        for (int k = 0; k < 4; ++k) {
            int u = nb_ok[h][k];
            if (u >= 0 && !vblk[u] && !(L >= 2 && u == s.body[p][1])) ++ex;
        }
        float ef = ex == 0 ? 0.0f : (ex == 1 ? 0.4f : 1.0f);
        float tr = terr[p] / float(L + 16);
        if (tr > 1.0f) tr = 1.0f;
        float ff;
        if (food_in_terr[p] > 0 && nearest_food[p] <= 16) {
            ff = 1.0f - 0.02f * nearest_food[p];
        } else {
            ff = s.hp[p] > 45 ? 0.55f : (s.hp[p] > 20 ? 0.25f : 0.05f);
        }
        float hpf = s.hp[p] / 100.0f;
        float v = 0.30f * tr + 0.25f * ef + 0.25f * ff + 0.20f * hpf;
        if (ex == 0) v = 0.01f;
        vit[p] = v;
    }

    float val = 0.0f;
    for (int q = 0; q < NPLAY; ++q) if (q != ME) {
        if (!me_alive) {
            if (!s.alive[q]) {
                int d_me = s.death_turn[ME], d_q = s.death_turn[q];
                val += (d_me > d_q) ? 1.0f : (d_me < d_q ? -1.0f : 0.0f);
            } else {
                val -= 1.0f;
            }
        } else {
            if (!s.alive[q]) {
                val += 0.4f + 0.6f * vit[ME];
            } else {
                float x = 0.20f * (s.blen[ME] - s.blen[q]) + 1.6f * (vit[ME] - vit[q]);
                val += x / (1.0f + std::fabs(x));
            }
        }
    }
    return val / float(NPLAY > 1 ? NPLAY - 1 : 1);
}

static Params make_enemy_params(uint64_t& rng) {
    float u = prng_unit(rng);
    Params p;
    if (u < 0.35f) { // hunter (elite/hard-like): eats and pressures prey
        p.greed = 1.2f + 0.4f * prng_unit(rng);
        p.caution = 1.0f + 0.3f * prng_unit(rng);
        p.aggro = 1.2f + 0.5f * prng_unit(rng);
        p.foodw = 2.4f + 0.8f * prng_unit(rng);
        p.noise = 4.0f + 6.0f * prng_unit(rng);
        p.huntw = 1.2f + 0.8f * prng_unit(rng);
    } else if (u < 0.7f) { // food-focused farmer
        p.greed = 1.4f + 0.5f * prng_unit(rng);
        p.caution = 0.9f + 0.3f * prng_unit(rng);
        p.aggro = 0.8f + 0.4f * prng_unit(rng);
        p.foodw = 2.8f + 0.8f * prng_unit(rng);
        p.noise = 5.0f + 7.0f * prng_unit(rng);
        p.huntw = 0.3f + 0.4f * prng_unit(rng);
    } else { // balanced mid-strength bot
        p.greed = 1.1f + 0.4f * prng_unit(rng);
        p.caution = 0.85f + 0.3f * prng_unit(rng);
        p.aggro = 0.8f + 0.4f * prng_unit(rng);
        p.foodw = 2.0f + 0.8f * prng_unit(rng);
        p.noise = 8.0f + 8.0f * prng_unit(rng);
        p.huntw = 0.5f + 0.5f * prng_unit(rng);
    }
    return p;
}

static const Params SELF_ROLL_PARAMS = {1.3f, 1.05f, 1.1f, 2.6f, 0.0f, 0.9f};

static void root_step1_stats(const Sim& s, float* p_die1, float* e_kills1, int root_d) {
    int h = nb_raw[s.body[ME][0]][root_d];
    bool grow_me = (h >= 0 && s.item[h] != 0);
    if (h < 0 || !walk_c[h] || (s.hp[ME] <= 1 && !grow_me)) {
        p_die1[0] = 1.0f; e_kills1[0] = 0.0f; return;
    }
    int rel[MAXP], K = 0;
    for (int q = 0; q < NPLAY; ++q) if (q != ME && s.alive[q]) {
        bool relq = (s.occ[h] == q + 1);
        if (!relq) {
            for (int k = 0; k < 4; ++k) {
                int u = nb_raw[h][k];
                if (u >= 0 && s.body[q][0] == u) { relq = true; break; }
            }
        }
        if (relq) rel[K++] = q;
    }

    bool self_blk = false;
    int keep_me0 = s.blen[ME] - (grow_me ? 0 : 1);
    for (int j = 0; j < keep_me0; ++j) if (s.body[ME][j] == h) self_blk = true;
    if (self_blk) { p_die1[0] = 1.0f; e_kills1[0] = 0.0f; return; }
    if (K == 0) { p_die1[0] = 0.0f; e_kills1[0] = 0.0f; return; }

    float prob[MAXP][4];
    int qtarget[MAXP][4];
    bool qgrows[MAXP][4];
    build_bview(s);
    const Params arche[3] = {
        {1.2f, 1.2f, 1.3f, 2.4f, 0.0f, 1.6f},
        {1.4f, 1.0f, 0.8f, 2.8f, 0.0f, 0.3f},
        {1.1f, 0.85f, 0.9f, 2.1f, 0.0f, 0.7f}
    };
    for (int i = 0; i < K; ++i) {
        int q = rel[i];
        for (int d = 0; d < 4; ++d) { prob[q][d] = 0.0f; qtarget[q][d] = -99; qgrows[q][d] = false; }
        for (int d = 0; d < 4; ++d) {
            int t = nb_raw[s.body[q][0]][d];
            bool ok = (t >= 0 && walk_c[t] && (s.blen[q] < 2 || t != s.body[q][1]));
            if (ok) { qtarget[q][d] = t; qgrows[q][d] = (s.item[t] != 0); }
        }
        for (int a = 0; a < 3; ++a) {
            float sc[4]; bool ok[4];
            policy_scores(s, bview, q, arche[a], sc, ok);
            float mx = -1e30f;
            for (int d = 0; d < 4; ++d) if (ok[d] && sc[d] > mx) mx = sc[d];
            float sum = 0.0f, tmp[4];
            for (int d = 0; d < 4; ++d) {
                tmp[d] = ok[d] ? std::exp((sc[d] - mx) / 14.0f) : 1e-7f;
                sum += tmp[d];
            }
            for (int d = 0; d < 4; ++d) prob[q][d] += tmp[d] / (sum * 3.0f);
        }
    }

    float pdie = 0.0f, pk = 0.0f;
    int chosen[MAXP];
    struct Frame { int i; int d; float p; };
    Frame st[MAXP + 2];
    int sp = 0;
    st[sp++] = {0, 0, 1.0f};
    int max_nodes = 20000;
    int nodes = 0;
    while (sp > 0 && nodes++ < max_nodes) {
        Frame& f = st[sp - 1];
        if (f.i >= K || f.d >= 4) { --sp; continue; }
        int dcur = f.d++;
        float w = f.p * prob[rel[f.i]][dcur];
        if (w < 1e-7f) continue;
        chosen[f.i] = dcur;
        if (f.i + 1 < K) {
            st[sp++] = {f.i + 1, 0, w};
            continue;
        }
        bool blocked_h = false;
        for (int i = 0; i < K; ++i) {
            int q = rel[i];
            int keep = s.blen[q] - (qgrows[q][chosen[i]] ? 0 : 1);
            for (int j = 0; j < keep; ++j) {
                if (s.body[q][j] == h) { blocked_h = true; break; }
            }
            if (blocked_h) break;
        }
        bool dies = blocked_h;
        int kills = 0;
        if (!dies) {
            int longest = s.blen[ME], winner = ME;
            for (int i = 0; i < K; ++i) {
                int q = rel[i];
                if (qtarget[q][chosen[i]] == h) {
                    int Lq = s.blen[q];
                    if (Lq > longest) { longest = Lq; winner = q; }
                    else if (Lq == longest) { winner = -1; }
                }
            }
            if (winner != ME) dies = true;
            else {
                for (int i = 0; i < K; ++i) {
                    int q = rel[i];
                    if (qtarget[q][chosen[i]] == h) ++kills;
                }
            }
        }
        if (dies) pdie += w;
        else pk += w * kills;
    }
    p_die1[0] = pdie;
    e_kills1[0] = pk;
}

} // namespace mini

using namespace snake;
using namespace mini;

Dir decide(const State& s) {
    auto t_start = std::chrono::steady_clock::now();
    clock_t cpu_start = clock();
    if (s.done || s.me < 0 || s.me >= (int)s.players.size()) return s.players[s.me].dir;
    const Player& me_p = s.players[s.me];
    if (!me_p.alive) return me_p.dir;

    W = s.size; ME = s.me; LIMIT = s.limit;
    if (W < 1 || W > MAXN) W = 29;
    C = W * W;
    NPLAY = (int)s.players.size();
    if (NPLAY > MAXP) NPLAY = MAXP;
    FOOD_TARGET = 2 * (int)s.players.size() + 1;

    std::memset(walk_c, 0, MAXC);
    for (int y = 0; y < W; ++y) {
        for (int x = 0; x < W; ++x) {
            int c = y * W + x;
            col_c[c] = (uint8_t)x; row_c[c] = (uint8_t)y;
            if (s.land[y][x] == '1') walk_c[c] = 1;
        }
    }
    for (size_t i = 0; i < s.walls.size(); ++i) {
        int wx = s.walls[i].x, wy = s.walls[i].y;
        if (wx >= 0 && wx < W && wy >= 0 && wy < W) walk_c[wy * W + wx] = 0;
    }
    static const int dx[4] = {0, 1, 0, -1};
    static const int dy[4] = {-1, 0, 1, 0};
    for (int y = 0; y < W; ++y) for (int x = 0; x < W; ++x) {
        int c = y * W + x;
        for (int d = 0; d < 4; ++d) {
            int nx = x + dx[d], ny = y + dy[d];
            if (nx < 0 || nx >= W || ny < 0 || ny >= W) { nb_raw[c][d] = -1; nb_ok[c][d] = -1; }
            else {
                int nc = ny * W + nx;
                nb_raw[c][d] = nc;
                nb_ok[c][d] = walk_c[nc] ? nc : -1;
            }
        }
    }

    std::memset(base_sim.item, 0, MAXC);
    base_sim.food_cnt = 0;
    for (size_t i = 0; i < s.food.size(); ++i) {
        Pos p = s.food[i];
        if (p.x >= 0 && p.x < W && p.y >= 0 && p.y < W) { int c = p.y * W + p.x; if (base_sim.item[c] != 1) { base_sim.item[c] = 1; ++base_sim.food_cnt; } }
    }
    for (size_t i = 0; i < s.neutral.size(); ++i) {
        Pos p = s.neutral[i];
        if (p.x >= 0 && p.x < W && p.y >= 0 && p.y < W) base_sim.item[p.y * W + p.x] = 2;
    }
    std::memset(base_sim.occ, 0, MAXC * sizeof(int16_t));
    base_sim.turn = s.turn;
    base_sim.done = s.done;
    base_sim.alive_cnt = 0;
    for (int i = 0; i < NPLAY; ++i) {
        const Player& p = s.players[i];
        base_sim.alive[i] = p.alive ? 1 : 0;
        base_sim.hp[i] = p.hp;
        base_sim.dir[i] = (int)p.dir;
        base_sim.death_turn[i] = p.death;
        int L = (int)p.body.size();
        if (L > MAXL - 2) L = MAXL - 2;
        base_sim.blen[i] = p.alive ? L : 0;
        for (int j = 0; j < L; ++j) {
            int c = p.body[j].y * W + p.body[j].x;
            base_sim.body[i][j] = (int16_t)c;
            if (p.alive && c >= 0 && c < C) base_sim.occ[c] = (int16_t)(i + 1);
        }
        if (p.alive) base_sim.alive_cnt++;
    }

    int cur_dir = (int)me_p.dir;
    int cand[4], ncand_all = 0;
    for (int d = 0; d < 4; ++d) {
        if (d == ((cur_dir + 2) & 3)) continue;
        if (accepts_dir(base_sim, ME, d)) cand[ncand_all++] = d;
    }
    if (ncand_all == 0) return me_p.dir;

    float p_die1_all[4] = {0, 0, 0, 0}, e_kills_all[4] = {0, 0, 0, 0};
    for (int i = 0; i < ncand_all; ++i) {
        root_step1_stats(base_sim, &p_die1_all[i], &e_kills_all[i], cand[i]);
    }
    int raw_cand[4];
    for (int i = 0; i < ncand_all; ++i) raw_cand[i] = cand[i];
    int ncand = 0;
    float p_die1[4], e_kills[4];
    for (int i = 0; i < ncand_all; ++i) {
        if (p_die1_all[i] < 0.999f) {
            p_die1[ncand] = p_die1_all[i];
            e_kills[ncand] = e_kills_all[i];
            cand[ncand] = raw_cand[i];
            ++ncand;
        }
    }
    if (ncand == 0) {
        int bi = 0;
        for (int i = 1; i < ncand_all; ++i) {
            if (p_die1_all[i] < p_die1_all[bi]) bi = i;
        }
        return Dir(raw_cand[bi]);
    }
    if (ncand == 1) return Dir(cand[0]);

    double budget_ms = s.turn == 0 ? 25.0 : 3.4;
    double cpu_budget_ms = s.turn == 0 ? 40.0 : 3.6;

    double sum_val[4] = {0, 0, 0, 0};
    int surv_cnt[4] = {0, 0, 0, 0};
    int seeds_done = 0;
    const int H = 28;
    int k = 0;
    while (true) {
        for (int b = 0; b < 4; ++b, ++k) {
            uint64_t seed_base = 0x9E3779B97F4A7C15ULL * (uint64_t)(k + 1) ^ (uint64_t)(s.turn * 1315423911u + 0x1234567u);
            uint64_t rng_pre = seed_base;
            Params ep[8];
            for (int q = 0; q < NPLAY; ++q) ep[q] = make_enemy_params(rng_pre);
            build_bview(base_sim);
            int enemy_first[MAXP];
            for (int q = 0; q < NPLAY; ++q) {
                if (q == ME || !base_sim.alive[q]) { enemy_first[q] = -1; continue; }
                enemy_first[q] = choose_policy(base_sim, bview, q, ep[q], rng_pre);
            }
            uint64_t roll_rng_init = prng_next(rng_pre) ^ seed_base;

            for (int m = 0; m < ncand; ++m) {
                copy_sim(cur_sim, base_sim);
                uint64_t rr = roll_rng_init;
                int orders[MAXP];
                for (int q = 0; q < NPLAY; ++q) orders[q] = (q == ME) ? cand[m] : enemy_first[q];
                sim_step(cur_sim, orders, rr, true);
                for (int step = 1; step < H && !cur_sim.done; ++step) {
                    build_bview(cur_sim);
                    for (int q = 0; q < NPLAY; ++q) {
                        if (!cur_sim.alive[q]) { orders[q] = -1; continue; }
                        orders[q] = choose_policy(cur_sim, bview, q, q == ME ? SELF_ROLL_PARAMS : ep[q], rr);
                    }
                    sim_step(cur_sim, orders, rr, true);
                }
                sum_val[m] += eval_sim(cur_sim, SELF_ROLL_PARAMS);
                if (cur_sim.alive[ME]) surv_cnt[m]++;
            }
        }
        seeds_done += 4;
        if (seeds_done >= 8) {
            auto now = std::chrono::steady_clock::now();
            double ms = std::chrono::duration<double, std::milli>(now - t_start).count();
            double cpu_ms = double(clock() - cpu_start) * (1000.0 / CLOCKS_PER_SEC);
            double left_sdk = budget_left();
            if (ms >= budget_ms || cpu_ms >= cpu_budget_ms || left_sdk < 2.0) break;
        }
    }

    double best_score = -1e100;
    int best_idx = 0;
    for (int m = 0; m < ncand; ++m) {
        double avg = sum_val[m] / seeds_done;
        double sr = double(surv_cnt[m]) / seeds_done;
        double score = 0.7 * avg + 1.2 * sr - 5.0 * p_die1[m] + 0.05 * e_kills[m];
        if (score > best_score) { best_score = score; best_idx = m; }
    }
    return Dir(cand[best_idx]);
}
