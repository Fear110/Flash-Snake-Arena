#include "snake.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

namespace bot {

using snake::Dir;
using snake::Pos;
using snake::State;
using Clock = std::chrono::steady_clock;

static constexpr int MAX_W = 100;
static constexpr int MAX_CELLS = MAX_W * MAX_W;
static constexpr int MAX_P = 8;
static constexpr int BODY_MASK = 16383;
static constexpr int BODY_CAP = BODY_MASK + 1;
static constexpr int INF_DIST = 1000000;
static constexpr double WIN_SCORE = 1e6;
static constexpr double LOSS_SCORE = -1e6;
static constexpr int DX[4] = {0, 1, 0, -1};
static constexpr int DY[4] = {-1, 0, 1, 0};

static Clock::time_point g_t_start;
static double g_budget_ms = 5.8;
static int g_nodes = 0;
static bool g_timeout = false;

static inline double elapsed_ms() {
    return std::chrono::duration<double, std::milli>(Clock::now() - g_t_start).count();
}
static inline bool out_of_time() {
    if (g_timeout) return true;
    if ((++g_nodes & 7) == 0) {
        if (elapsed_ms() >= g_budget_ms) {
            g_timeout = true;
            return true;
        }
    }
    return false;
}

// -----------------------------------------------------------------------------
// Static terrain cache (safe across arbitrary start turns / timeout restarts)
// -----------------------------------------------------------------------------
struct Terrain {
    int W = 0;
    int ncells = 0;
    int land_count = 0;
    uint64_t sig = 0;
    uint8_t passable[MAX_CELLS];
    int16_t nbr[MAX_CELLS][4];
    uint8_t deg[MAX_CELLS];
    uint8_t dead_depth[MAX_CELLS];
    int16_t edge_dist[MAX_CELLS];
    int16_t comp_id[MAX_CELLS];
    int16_t comp_size[MAX_CELLS];

    uint64_t compute_sig(const State& s) const {
        uint64_t h = 1469598103934665603ULL;
        auto mix = [&](uint64_t v) { h ^= v; h *= 1099511628211ULL; };
        mix(uint64_t(s.size));
        mix(uint64_t(s.walls.size()));
        for (int y = 0; y < s.size && y < int(s.land.size()); ++y) {
            for (char ch : s.land[y]) mix(uint64_t(ch));
            mix(0xFFULL);
        }
        for (const Pos& w : s.walls) mix((uint64_t(w.y) << 16) | uint64_t(w.x));
        return h;
    }

    void ensure(const State& s) {
        uint64_t ns = compute_sig(s);
        if (ns == sig && W == s.size) return;
        sig = ns;
        W = s.size;
        ncells = W * W;
        land_count = 0;
        std::memset(passable, 0, ncells);
        for (int y = 0; y < W && y < int(s.land.size()); ++y) {
            const auto& row = s.land[y];
            for (int x = 0; x < W && x < int(row.size()); ++x) {
                if (row[x] == '1') passable[y * W + x] = 1;
            }
        }
        for (const Pos& w : s.walls) {
            if (w.x >= 0 && w.x < W && w.y >= 0 && w.y < W) passable[w.y * W + w.x] = 0;
        }
        for (int y = 0; y < W; ++y) {
            for (int x = 0; x < W; ++x) {
                int c = y * W + x;
                if (!passable[c]) {
                    deg[c] = 0;
                    for (int d = 0; d < 4; ++d) nbr[c][d] = -1;
                    continue;
                }
                ++land_count;
                int cnt = 0;
                for (int d = 0; d < 4; ++d) {
                    int nx = x + DX[d], ny = y + DY[d];
                    if (nx >= 0 && nx < W && ny >= 0 && ny < W && passable[ny * W + nx]) {
                        nbr[c][d] = int16_t(ny * W + nx);
                        ++cnt;
                    } else {
                        nbr[c][d] = -1;
                    }
                }
                deg[c] = uint8_t(cnt);
            }
        }
        static int16_t q[MAX_CELLS];
        int qh = 0, qt = 0;
        for (int c = 0; c < ncells; ++c) {
            if (!passable[c]) edge_dist[c] = 0;
            else if (deg[c] < 4) { edge_dist[c] = 1; q[qt++] = int16_t(c); }
            else edge_dist[c] = 10000;
        }
        while (qh < qt) {
            int u = q[qh++];
            int16_t nd = int16_t(edge_dist[u] + 1);
            for (int d = 0; d < 4; ++d) {
                int v = nbr[u][d];
                if (v >= 0 && edge_dist[v] > nd) { edge_dist[v] = nd; q[qt++] = int16_t(v); }
            }
        }
        static uint8_t rem_deg[MAX_CELLS];
        std::memset(dead_depth, 0, ncells);
        qh = 0; qt = 0;
        for (int c = 0; c < ncells; ++c) {
            rem_deg[c] = deg[c];
            if (passable[c] && rem_deg[c] <= 1) { dead_depth[c] = 1; q[qt++] = int16_t(c); }
        }
        while (qh < qt) {
            int u = q[qh++];
            for (int d = 0; d < 4; ++d) {
                int v = nbr[u][d];
                if (v >= 0 && dead_depth[v] == 0) {
                    if (rem_deg[v] > 0) --rem_deg[v];
                    if (rem_deg[v] <= 1) {
                        dead_depth[v] = uint8_t(std::min<int>(255, dead_depth[u] + 1));
                        q[qt++] = int16_t(v);
                    }
                }
            }
        }
        std::fill(comp_id, comp_id + ncells, int16_t(-1));
        std::memset(comp_size, 0, ncells * sizeof(int16_t));
        int cid = 0;
        for (int c = 0; c < ncells; ++c) {
            if (!passable[c] || comp_id[c] >= 0) continue;
            qh = 0; qt = 0;
            q[qt++] = int16_t(c);
            comp_id[c] = int16_t(cid);
            while (qh < qt) {
                int u = q[qh++];
                for (int d = 0; d < 4; ++d) {
                    int v = nbr[u][d];
                    if (v >= 0 && comp_id[v] < 0) { comp_id[v] = int16_t(cid); q[qt++] = int16_t(v); }
                }
            }
            comp_size[cid] = int16_t(qt);
            ++cid;
        }
    }
};

static Terrain T;

// -----------------------------------------------------------------------------
// Fast simulation engine with O(1) incremental apply / undo
// -----------------------------------------------------------------------------
struct FastSnake {
    int16_t head_pos = 0;
    int16_t len = 0;
    int16_t hp = 100;
    int16_t death = -1;
    int8_t dir = 0;
    uint8_t alive = 0;
    int16_t body[BODY_CAP];

    inline int16_t at(int k) const { return body[(head_pos + k) & BODY_MASK]; }
    inline int16_t head() const { return len > 0 ? body[head_pos] : int16_t(-1); }
    inline int16_t tail() const { return len > 0 ? body[(head_pos + len - 1) & BODY_MASK] : int16_t(-1); }
    inline void push_front(int16_t c) { head_pos = int16_t((head_pos - 1) & BODY_MASK); body[head_pos] = c; ++len; }
    inline void push_back(int16_t c) { body[(head_pos + len) & BODY_MASK] = c; ++len; }
    inline int16_t pop_back() { int16_t c = body[(head_pos + len - 1) & BODY_MASK]; --len; return c; }
};

struct StepUndo {
    int16_t old_turn;
    uint8_t old_done;
    int16_t old_hp[MAX_P];
    int16_t old_death[MAX_P];
    int16_t old_head_pos[MAX_P];
    int16_t old_len[MAX_P];
    int8_t old_dir[MAX_P];
    uint8_t old_alive[MAX_P];
    int16_t popped_tail[MAX_P];
    int16_t new_head[MAX_P];
    uint8_t grew[MAX_P];
    uint8_t old_edible[MAX_P];
    uint8_t died[MAX_P];
    uint8_t was_alive[MAX_P];
    int16_t eaten_cell[MAX_P];
};

struct FastState {
    int np = 0;
    int turn = 0;
    int limit = 400;
    int me = 0;
    uint8_t done = 0;
    int8_t occ[MAX_CELLS];
    uint8_t edible[MAX_CELLS];
    int16_t edible_list[MAX_CELLS];
    int edible_cnt = 0;
    FastSnake p[MAX_P];

    void init_from(const State& s) {
        T.ensure(s);
        np = int(s.players.size());
        turn = s.turn;
        limit = s.limit;
        me = s.me;
        done = s.done ? 1 : 0;
        std::fill(occ, occ + T.ncells, int8_t(-1));
        std::memset(edible, 0, T.ncells);
        edible_cnt = 0;
        for (const Pos& f : s.food) {
            if (f.x >= 0 && f.x < T.W && f.y >= 0 && f.y < T.W) {
                int16_t c = int16_t(f.y * T.W + f.x);
                if (!edible[c]) { edible[c] = 1; edible_list[edible_cnt++] = c; }
            }
        }
        for (const Pos& n : s.neutral) {
            if (n.x >= 0 && n.x < T.W && n.y >= 0 && n.y < T.W) {
                int16_t c = int16_t(n.y * T.W + n.x);
                if (!edible[c]) { edible[c] = 2; edible_list[edible_cnt++] = c; }
                else edible[c] = 2;
            }
        }
        for (int i = 0; i < np; ++i) {
            const auto& sp = s.players[i];
            FastSnake& fs = p[i];
            fs.head_pos = 0; fs.len = 0;
            fs.hp = int16_t(sp.hp); fs.death = int16_t(sp.death);
            fs.dir = int8_t(sp.dir); fs.alive = sp.alive ? 1 : 0;
            if (fs.alive) {
                for (const Pos& b : sp.body) {
                    int16_t c = int16_t(b.y * T.W + b.x);
                    fs.push_back(c);
                    occ[c] = int8_t(i);
                }
            }
        }
    }

    inline int alive_count() const {
        int c = 0;
        for (int i = 0; i < np; ++i) c += p[i].alive;
        return c;
    }

    inline bool accepts(int id, int d) const {
        const FastSnake& fs = p[id];
        if (!fs.alive || fs.len == 0 || d < 0 || d > 3) return false;
        if (fs.len >= 2) {
            int h = fs.head(), b1 = fs.at(1);
            int hx = h % T.W, hy = h / T.W;
            if (hx + DX[d] == b1 % T.W && hy + DY[d] == b1 / T.W) return false;
        }
        return true;
    }

    void step(const int8_t orders[MAX_P], StepUndo& u) {
        u.old_turn = int16_t(turn);
        u.old_done = done;
        if (done) {
            for (int i = 0; i < np; ++i) u.was_alive[i] = 0;
            return;
        }
        ++turn;
        int16_t pre_len[MAX_P];
        for (int i = 0; i < np; ++i) {
            FastSnake& fs = p[i];
            u.was_alive[i] = fs.alive;
            u.old_hp[i] = fs.hp; u.old_death[i] = fs.death;
            u.old_head_pos[i] = fs.head_pos; u.old_len[i] = fs.len;
            u.old_dir[i] = fs.dir; u.old_alive[i] = fs.alive;
            u.grew[i] = 0; u.died[i] = 0;
            u.popped_tail[i] = -1; u.new_head[i] = -1;
            u.eaten_cell[i] = -1; u.old_edible[i] = 0;
            pre_len[i] = fs.len;
        }
        for (int i = 0; i < np; ++i) {
            if (!u.was_alive[i]) continue;
            FastSnake& fs = p[i];
            if (accepts(i, orders[i])) fs.dir = orders[i];
            int nh = T.nbr[fs.head()][fs.dir];
            u.new_head[i] = int16_t(nh);
            uint8_t g = (nh >= 0 && edible[nh] != 0) ? 1 : 0;
            u.grew[i] = g;
            if (!g) {
                int16_t tl = fs.pop_back();
                u.popped_tail[i] = tl;
                occ[tl] = -1;
            }
        }
        for (int i = 0; i < np; ++i) {
            if (!u.was_alive[i]) continue;
            int nh = u.new_head[i];
            if (nh < 0 || occ[nh] >= 0) { u.died[i] = 1; continue; }
            int longest = -1, winner = -1;
            for (int j = 0; j < np; ++j) {
                if (!u.was_alive[j] || u.new_head[j] != nh) continue;
                if (pre_len[j] > longest) { longest = pre_len[j]; winner = j; }
                else if (pre_len[j] == longest) winner = -1;
            }
            if (winner != i || (p[i].hp <= 1 && !u.grew[i])) u.died[i] = 1;
        }
        int survivors = 0;
        for (int i = 0; i < np; ++i) {
            if (!u.was_alive[i]) continue;
            FastSnake& fs = p[i];
            if (u.died[i]) {
                for (int k = 0; k < fs.len; ++k) occ[fs.at(k)] = -1;
                fs.alive = 0; fs.hp = 0; fs.death = int16_t(turn);
            } else {
                ++survivors;
                int16_t nh = u.new_head[i];
                fs.push_front(nh);
                occ[nh] = int8_t(i);
                if (!u.grew[i]) --fs.hp;
                else {
                    fs.hp = 100;
                    u.eaten_cell[i] = nh;
                    u.old_edible[i] = edible[nh];
                    edible[nh] = 0;
                }
            }
        }
        done = (survivors <= 1 || turn >= limit) ? 1 : 0;
    }

    void undo(const StepUndo& u) {
        turn = u.old_turn;
        done = u.old_done;
        if (done) {
            bool any = false;
            for (int i = 0; i < np; ++i) if (u.was_alive[i]) { any = true; break; }
            if (!any) return;
        }
        for (int i = 0; i < np; ++i) {
            if (!u.was_alive[i] || u.died[i]) continue;
            occ[u.new_head[i]] = -1;
            if (u.eaten_cell[i] >= 0) edible[u.eaten_cell[i]] = u.old_edible[i];
        }
        for (int i = 0; i < np; ++i) {
            if (!u.was_alive[i]) continue;
            FastSnake& fs = p[i];
            if (u.died[i]) {
                for (int k = 0; k < fs.len; ++k) occ[fs.at(k)] = int8_t(i);
            }
            if (!u.grew[i] && u.popped_tail[i] >= 0) occ[u.popped_tail[i]] = int8_t(i);
            fs.head_pos = u.old_head_pos[i];
            fs.len = u.old_len[i];
            fs.hp = u.old_hp[i];
            fs.death = u.old_death[i];
            fs.dir = u.old_dir[i];
            fs.alive = u.old_alive[i];
        }
    }
};

static FastState FS;

// -----------------------------------------------------------------------------
// Sparse stamp-based buffers + Global Root Food Distance Map (handles 100x100!)
// -----------------------------------------------------------------------------
static int16_t g_expire[MAX_CELLS];
static uint32_t g_exp_stamp[MAX_CELLS];
static uint32_t g_cur_exp_stamp = 1;
static uint32_t g_stamp[MAX_CELLS];
static uint32_t g_cur_stamp = 1;
static int16_t g_dist[MAX_CELLS];
static int8_t g_owner[MAX_CELLS];
static int16_t g_olen[MAX_CELLS];
static int16_t g_q[MAX_CELLS * 2];
static int16_t g_q_next[MAX_CELLS * 2];
static uint8_t g_can_grow[MAX_P];
static uint8_t g_dfs_vis[MAX_CELLS];

// Root reverse-BFS distance from ALL edible cells across the ENTIRE map (walls/bodies aware!)
static int16_t g_food_d[MAX_CELLS];
static int16_t g_food_src[MAX_CELLS];
static bool g_food_map_ready = false;

static inline uint32_t next_stamp() {
    if (++g_cur_stamp == 0) { std::memset(g_stamp, 0, sizeof(g_stamp)); g_cur_stamp = 1; }
    return g_cur_stamp;
}
static inline uint32_t next_exp_stamp() {
    if (++g_cur_exp_stamp == 0) { std::memset(g_exp_stamp, 0, sizeof(g_exp_stamp)); g_cur_exp_stamp = 1; }
    return g_cur_exp_stamp;
}
static inline int get_expire(int c) {
    return (g_exp_stamp[c] == g_cur_exp_stamp) ? g_expire[c] : 0;
}

static inline void build_expire(const FastState& st, int me_id, int enemy_grow_pad = 1) {
    for (int i = 0; i < st.np; ++i) {
        g_can_grow[i] = 0;
        if (!st.p[i].alive) continue;
        int h = st.p[i].head();
        for (int d = 0; d < 4; ++d) {
            if (!st.accepts(i, d)) continue;
            int nh = T.nbr[h][d];
            if (nh >= 0 && st.edible[nh] && st.occ[nh] < 0) { g_can_grow[i] = 1; break; }
        }
    }
    uint32_t es = next_exp_stamp();
    for (int i = 0; i < st.np; ++i) {
        if (!st.p[i].alive) continue;
        const FastSnake& fs = st.p[i];
        int pad = (enemy_grow_pad && i != me_id && g_can_grow[i]) ? enemy_grow_pad : 0;
        for (int k = 0; k < fs.len; ++k) {
            int16_t c = fs.at(k);
            g_expire[c] = int16_t(fs.len - k + pad);
            g_exp_stamp[c] = es;
        }
    }
}

static void build_root_food_map(const FastState& st) {
    g_food_map_ready = false;
    if (st.edible_cnt == 0) return;
    std::fill(g_food_d, g_food_d + T.ncells, int16_t(30000));
    std::fill(g_food_src, g_food_src + T.ncells, int16_t(-1));
    int qh = 0, qt = 0;
    for (int i = 0; i < st.edible_cnt; ++i) {
        int16_t ec = st.edible_list[i];
        if (!st.edible[ec] || !T.passable[ec]) continue;
        g_food_d[ec] = 0;
        g_food_src[ec] = ec;
        g_q[qt++] = ec;
    }
    while (qh < qt) {
        int u = g_q[qh++];
        int16_t nd = int16_t(g_food_d[u] + 1);
        int16_t src = g_food_src[u];
        for (int d = 0; d < 4; ++d) {
            int v = T.nbr[u][d];
            if (v < 0 || g_food_d[v] <= nd) continue;
            // Allow entering occupied heads/tails on distance query only via empty cells
            if (st.occ[v] >= 0 && v != st.p[st.me].head()) continue;
            g_food_d[v] = nd;
            g_food_src[v] = src;
            g_q[qt++] = int16_t(v);
        }
    }
    g_food_map_ready = true;
}

static int fallback_food_dist(const FastState& st, int cell) {
    if (g_food_map_ready && g_food_src[cell] >= 0 && st.edible[g_food_src[cell]] != 0 && g_food_d[cell] < 30000) {
        return g_food_d[cell];
    }
    // Fallback Manhattan to any un-eaten edible in same static component
    int cx = cell % T.W, cy = cell / T.W, cid = T.comp_id[cell];
    int best = INF_DIST;
    for (int i = 0; i < st.edible_cnt; ++i) {
        int ec = st.edible_list[i];
        if (!st.edible[ec] || T.comp_id[ec] != cid) continue;
        int md = std::abs((ec % T.W) - cx) + std::abs((ec / T.W) - cy);
        if (md < best) best = md;
    }
    return best;
}

// -----------------------------------------------------------------------------
// Strict DFS Survival / Longest-Path Verifier
// -----------------------------------------------------------------------------
struct DfsResult {
    int max_steps = 0;
    int escaped = 0;
    int nodes = 0;
};

static int g_dfs_target = 0;
static int g_dfs_node_cap = 0;
static DfsResult g_dfs_res;

static void dfs_survive_rec(const FastState& st, int u, int step, int grow_shift, int pid, int prev_u) {
    if (g_dfs_res.escaped || g_dfs_res.nodes >= g_dfs_node_cap) return;
    ++g_dfs_res.nodes;
    if (step > g_dfs_res.max_steps) g_dfs_res.max_steps = step;
    if (step >= g_dfs_target) { g_dfs_res.escaped = 1; return; }

    int ord[4], score[4], cnt = 0;
    for (int d = 0; d < 4; ++d) {
        int v = T.nbr[u][d];
        if (v < 0 || v == prev_u || g_dfs_vis[v]) continue;
        int ex = get_expire(v);
        if (ex > 0) {
            int eff_ex = (st.occ[v] == pid) ? (ex + grow_shift) : ex;
            if (eff_ex <= step + 1) {
                // Require 1-step safety margin before claiming sustainable tail-loop escape
                if (st.occ[v] == pid && step >= 3 && eff_ex + 1 <= step + 1) {
                    g_dfs_res.escaped = 1;
                    g_dfs_res.max_steps = std::max(g_dfs_res.max_steps, g_dfs_target);
                    return;
                }
            } else {
                continue;
            }
        }
        int fd = 0;
        for (int k = 0; k < 4; ++k) {
            int w = T.nbr[v][k];
            if (w < 0 || w == u || g_dfs_vis[w]) continue;
            int wex = get_expire(w);
            if (wex == 0 || wex + (st.occ[w] == pid ? grow_shift : 0) <= step + 2) ++fd;
        }
        ord[cnt] = v;
        score[cnt] = (fd == 0 ? 100 : fd) + (st.edible[v] ? 3 : 0);
        ++cnt;
    }
    for (int i = 1; i < cnt; ++i) {
        int ov = ord[i], sv = score[i], j = i - 1;
        while (j >= 0 && score[j] > sv) { ord[j + 1] = ord[j]; score[j + 1] = score[j]; --j; }
        ord[j + 1] = ov; score[j + 1] = sv;
    }
    for (int i = 0; i < cnt; ++i) {
        int v = ord[i];
        int ngs = grow_shift + (st.edible[v] ? 1 : 0);
        g_dfs_vis[v] = 1;
        dfs_survive_rec(st, v, step + 1, ngs, pid, u);
        g_dfs_vis[v] = 0;
        if (g_dfs_res.escaped || g_dfs_res.nodes >= g_dfs_node_cap) return;
    }
}

static DfsResult verify_survival_dfs(const FastState& st, int pid, int target_steps, int node_cap) {
    g_dfs_res = {};
    const FastSnake& fs = st.p[pid];
    if (!fs.alive || fs.len == 0) return g_dfs_res;
    g_dfs_target = target_steps;
    g_dfs_node_cap = node_cap;
    int h = fs.head();
    int prev = fs.len >= 2 ? fs.at(1) : -1;
    g_dfs_vis[h] = 1;
    dfs_survive_rec(st, h, 0, 0, pid, prev);
    g_dfs_vis[h] = 0;
    return g_dfs_res;
}

// -----------------------------------------------------------------------------
// Reachability + Static Chamber Count
// -----------------------------------------------------------------------------
struct ReachInfo {
    int count = 0;
    int static_count = 0;
    int even = 0;
    int odd = 0;
    int ham_cap = 0;
    int can_reach_tail = 0;
    int min_food_dist = INF_DIST;
    int sec_food_dist = INF_DIST;
};

static ReachInfo compute_reach(const FastState& st, int pid, int max_nodes, bool also_static) {
    ReachInfo r;
    const FastSnake& fs = st.p[pid];
    if (!fs.alive || fs.len == 0) return r;
    int h = fs.head(), tail_cell = fs.tail();
    int hp_par = ((h % T.W) + (h / T.W)) & 1;

    uint32_t sp = next_stamp();
    int qh = 0, qt = 0;
    g_stamp[h] = sp; g_dist[h] = 0; g_q[qt++] = int16_t(h);
    while (qh < qt && r.count < max_nodes) {
        int u = g_q[qh++];
        int ud = g_dist[u], nd = ud + 1;
        for (int d = 0; d < 4; ++d) {
            int v = T.nbr[u][d];
            if (v < 0 || g_stamp[v] == sp) continue;
            if (ud == 0 && fs.len >= 2 && v == fs.at(1)) continue;
            int ex = get_expire(v);
            if (v == tail_cell && ud >= 1 && nd >= ex) r.can_reach_tail = 1;
            if (ex > nd) continue;
            g_stamp[v] = sp; g_dist[v] = int16_t(nd); g_q[qt++] = int16_t(v);
            ++r.count;
            if ((((v % T.W) + (v / T.W)) & 1) == 0) ++r.even; else ++r.odd;
            if (v == tail_cell) r.can_reach_tail = 1;
            if (st.edible[v]) {
                if (nd < r.min_food_dist) { r.sec_food_dist = r.min_food_dist; r.min_food_dist = nd; }
                else if (nd < r.sec_food_dist) r.sec_food_dist = nd;
            }
        }
    }
    int mn = std::min(r.even, r.odd), mx = std::max(r.even, r.odd);
    if (mn == mx) r.ham_cap = mn + mx;
    else {
        int maj_par = (r.even > r.odd) ? 0 : 1;
        r.ham_cap = std::min(r.count, 2 * mn + (hp_par != maj_par ? 1 : 0));
    }

    if (also_static) {
        uint32_t sp2 = next_stamp();
        qh = 0; qt = 0;
        g_stamp[h] = sp2; g_dist[h] = 0; g_q[qt++] = int16_t(h);
        int sc = 0, sc_cap = std::min(max_nodes, 110);
        while (qh < qt && sc < sc_cap) {
            int u = g_q[qh++];
            int ud = g_dist[u];
            for (int d = 0; d < 4; ++d) {
                int v = T.nbr[u][d];
                if (v < 0 || g_stamp[v] == sp2) continue;
                if (ud == 0 && fs.len >= 2 && v == fs.at(1)) continue;
                if (st.occ[v] >= 0 && get_expire(v) > 1) continue;
                g_stamp[v] = sp2; g_dist[v] = int16_t(ud + 1); g_q[qt++] = int16_t(v);
                ++sc;
            }
        }
        r.static_count = sc;
    } else {
        r.static_count = r.count;
    }
    return r;
}

static int compute_static_reach(const FastState& st, int pid, int max_nodes) {
    const FastSnake& fs = st.p[pid];
    if (!fs.alive || fs.len == 0) return 0;
    int h = fs.head();
    uint32_t sp = next_stamp();
    int qh = 0, qt = 0, sc = 0;
    g_stamp[h] = sp; g_dist[h] = 0; g_q[qt++] = int16_t(h);
    while (qh < qt && sc < max_nodes) {
        int u = g_q[qh++];
        int ud = g_dist[u];
        for (int d = 0; d < 4; ++d) {
            int v = T.nbr[u][d];
            if (v < 0 || g_stamp[v] == sp) continue;
            if (ud == 0 && fs.len >= 2 && v == fs.at(1)) continue;
            if (st.occ[v] >= 0 && get_expire(v) > 1) continue;
            g_stamp[v] = sp; g_dist[v] = int16_t(ud + 1); g_q[qt++] = int16_t(v);
            ++sc;
        }
    }
    return sc;
}

// -----------------------------------------------------------------------------
// Competitive Voronoi (with center-food weighting for 1v1 dominance!)
// -----------------------------------------------------------------------------
struct VoronoiInfo {
    int area[MAX_P]{};
    int even[MAX_P]{};
    int odd[MAX_P]{};
    int neutral_won[MAX_P]{};
    int min_won_food[MAX_P]{};
    int sec_won_food[MAX_P]{};
    int min_won_neutral[MAX_P]{};
    double food_score[MAX_P]{};
    int min_contested_food = INF_DIST;
    int border_enemy = 0;
    int ham_cap[MAX_P]{};
    int closest_enemy_dist = INF_DIST;
    int closest_enemy_id = -1;
};

static VoronoiInfo compute_voronoi(const FastState& st, int me, int max_dist, bool duel_mode) {
    VoronoiInfo vi;
    for (int i = 0; i < MAX_P; ++i) {
        vi.min_won_food[i] = INF_DIST;
        vi.sec_won_food[i] = INF_DIST;
        vi.min_won_neutral[i] = INF_DIST;
    }
    uint32_t sp = next_stamp();
    int qt = 0;
    for (int i = 0; i < st.np; ++i) {
        if (!st.p[i].alive || st.p[i].len == 0) continue;
        int16_t h = st.p[i].head();
        g_stamp[h] = sp; g_dist[h] = 0; g_owner[h] = int8_t(i); g_olen[h] = st.p[i].len;
        g_q[qt++] = h;
    }

    int d = 0;
    while (qt > 0 && d < max_dist) {
        int nt = 0, nd = d + 1;
        for (int idx = 0; idx < qt; ++idx) {
            int u = g_q[idx];
            int8_t o = g_owner[u];
            int16_t ol = g_olen[u];
            for (int dir = 0; dir < 4; ++dir) {
                int v = T.nbr[u][dir];
                if (v < 0) continue;
                if (d == 0 && o >= 0 && st.p[o].len >= 2 && v == st.p[o].at(1)) continue;
                if (get_expire(v) > nd) continue;

                if (g_stamp[v] != sp) {
                    g_stamp[v] = sp; g_dist[v] = int16_t(nd);
                    g_owner[v] = o; g_olen[v] = ol;
                    g_q_next[nt++] = int16_t(v);
                } else if (g_dist[v] == nd) {
                    int8_t vo = g_owner[v];
                    if (vo != o) {
                        if (o >= 0) {
                            if (ol > g_olen[v]) { g_owner[v] = o; g_olen[v] = ol; }
                            else if (ol == g_olen[v]) g_owner[v] = -2;
                        } else {
                            if (vo >= 0 && ol >= g_olen[v]) {
                                g_owner[v] = -2;
                                if (ol > g_olen[v]) g_olen[v] = ol;
                            } else if (vo == -2 && ol > g_olen[v]) {
                                g_olen[v] = ol;
                            }
                        }
                    }
                } else {
                    if (o == me && g_owner[v] >= 0 && g_owner[v] != me) vi.border_enemy = 1;
                    else if (o >= 0 && o != me && g_owner[v] == me) vi.border_enemy = 1;
                }
            }
        }
        for (int idx = 0; idx < nt; ++idx) {
            int v = g_q_next[idx];
            int8_t o = g_owner[v];
            uint8_t ed = st.edible[v];
            if (o >= 0) {
                ++vi.area[o];
                if ((((v % T.W) + (v / T.W)) & 1) == 0) ++vi.even[o]; else ++vi.odd[o];
                if (ed) {
                    if (ed == 2) {
                        ++vi.neutral_won[o];
                        if (nd < vi.min_won_neutral[o]) vi.min_won_neutral[o] = nd;
                    }
                    if (nd < vi.min_won_food[o]) {
                        vi.sec_won_food[o] = vi.min_won_food[o];
                        vi.min_won_food[o] = nd;
                    } else if (nd < vi.sec_won_food[o]) vi.sec_won_food[o] = nd;
                    double w = 1.0 / (1.0 + 0.09 * nd);
                    if (ed == 2) w *= 1.20;
                    if (duel_mode) w *= (1.0 + 0.05 * std::min(3, std::max(0, int(T.edge_dist[v]) - 1)));
                    vi.food_score[o] += w;
                }
            } else if (ed && nd < vi.min_contested_food) {
                vi.min_contested_food = nd;
            }
        }
        std::memcpy(g_q, g_q_next, nt * sizeof(int16_t));
        qt = nt;
        ++d;
    }

    int mh = st.p[me].head();
    int mx = mh % T.W, my = mh / T.W;
    for (int i = 0; i < st.np; ++i) {
        if (!st.p[i].alive) continue;
        int ih = st.p[i].head();
        int ip = ((ih % T.W) + (ih / T.W)) & 1;
        int mn = std::min(vi.even[i], vi.odd[i]), mm = std::max(vi.even[i], vi.odd[i]);
        vi.ham_cap[i] = (mn == mm) ? (mn + mm) : std::min(vi.area[i], 2 * mn + (ip != (vi.even[i] > vi.odd[i] ? 0 : 1) ? 1 : 0));
        if (i != me) {
            int md = std::abs((ih % T.W) - mx) + std::abs((ih / T.W) - my);
            if (md < vi.closest_enemy_dist) { vi.closest_enemy_dist = md; vi.closest_enemy_id = i; }
        }
    }
    return vi;
}

static inline double space_value(double x, bool duel) {
    if (x <= 0.0) return 0.0;
    if (duel) {
        if (x < 26.0) return x * 56.0;
        if (x < 56.0) return 26.0 * 56.0 + (x - 26.0) * 12.0;
        return 26.0 * 56.0 + 30.0 * 12.0 + (x - 56.0) * 1.2;
    }
    if (x < 28.0) return x * 50.0;
    if (x < 60.0) return 28.0 * 50.0 + (x - 28.0) * 7.0;
    return 28.0 * 50.0 + 32.0 * 7.0 + (x - 60.0) * 0.9;
}

static inline double food_pull(int d, bool duel) {
    if (d >= INF_DIST) return 0.0;
    int cd = std::min(80, d);
    if (duel) return 460.0 / (1.0 + 0.14 * cd) - 9.5 * cd;
    return 420.0 / (1.0 + 0.14 * cd) - 9.0 * cd;
}

// -----------------------------------------------------------------------------
// Evaluation (concave space + positive-eat-invariant food pull + anti-funnel!)
// -----------------------------------------------------------------------------
static double eval_state_for(const FastState& st, int me, int init_alive, bool rich) {
    const FastSnake& ms = st.p[me];
    if (!ms.alive) return LOSS_SCORE + double(ms.death) * 200.0;
    int alive = st.alive_count();
    if (alive == 1) return WIN_SCORE + double(ms.len) * 150.0 - double(st.turn) * 0.5;
    int turns_left = std::max(0, st.limit - st.turn);
    if (st.turn >= st.limit) {
        int better = 0, equal = 0;
        for (int i = 0; i < st.np; ++i) {
            if (!st.p[i].alive || i == me) continue;
            if (st.p[i].len > ms.len) ++better;
            else if (st.p[i].len == ms.len) ++equal;
        }
        if (better == 0 && equal == 0) return WIN_SCORE + double(ms.len) * 150.0;
        if (better == 0) return 150000.0 + double(ms.len) * 150.0;
        return -150000.0 + double(ms.len) * 150.0 - double(better) * 80000.0;
    }

    build_expire(st, me, 1);

    bool duel = (alive == 2);
    // Full-map Voronoi for duel <= 35x35 (no clipping on lakes/bridges!)
    int max_vdist = duel ? ((T.W <= 35) ? 1000 : 32)
                         : (rich ? ((T.W > 45) ? 34 : 1000) : ((T.W > 45) ? 24 : 26));
    VoronoiInfo vi = compute_voronoi(st, me, max_vdist, duel);

    int my_len = ms.len;
    int safe_need = std::min(turns_left, std::max(my_len + 8, 22));
    int h = ms.head(), hx = h % T.W, hy = h / T.W;

    // Immediate 1-step & 2-step exit freedom (catches forced tunnels & instant deaths!)
    int exits = 0, exit_dirs[4];
    int open2 = 0;
    for (int d = 0; d < 4; ++d) {
        int v = T.nbr[h][d];
        if (v < 0 || (ms.len >= 2 && v == ms.at(1))) continue;
        if (get_expire(v) <= 1) {
            exit_dirs[exits++] = d;
            int vex = 0;
            for (int k = 0; k < 4; ++k) {
                int w = T.nbr[v][k];
                if (w >= 0 && w != h && get_expire(w) <= 2) ++vex;
            }
            if (vex >= 2) open2 += 2;
            else if (vex == 1) open2 += 1;
        }
    }
    if (exits == 0) return LOSS_SCORE + double(st.turn + 1) * 200.0;
    if (open2 == 0) return LOSS_SCORE + double(st.turn + 2) * 200.0;

    // Reachability (keep full duel check when tight/low HP/no food/disjoint!)
    bool need_reach = rich || vi.ham_cap[me] < std::max(safe_need + 16, 48) ||
                      vi.min_won_food[me] == INF_DIST || ms.hp <= 42 || (!vi.border_enemy && duel);
    ReachInfo ri;
    int static_sc = 100;
    if (need_reach) {
        int max_rn = (duel && T.W <= 35) ? T.ncells : (rich ? ((T.W > 45) ? 160 : T.ncells) : std::min(100, std::max(safe_need + 20, 65)));
        ri = compute_reach(st, me, max_rn, true);
        if (ri.count == 0) return LOSS_SCORE + double(st.turn + 1) * 200.0;
        static_sc = ri.static_count;
    } else {
        ri.ham_cap = vi.ham_cap[me];
        ri.count = vi.area[me];
        ri.min_food_dist = vi.min_won_food[me];
        ri.sec_food_dist = vi.sec_won_food[me];
        if (vi.area[me] < 95 || duel) {
            static_sc = compute_static_reach(st, me, std::max(46, safe_need + 12));
        }
    }

    // Global fallback food distance (solves 60x60 / 100x100 / huge mazes ZERO starvation!)
    int global_fd = ri.min_food_dist;
    if (global_fd >= INF_DIST) {
        global_fd = fallback_food_dist(st, h);
    }
    if (global_fd > ms.hp && ri.min_food_dist < INF_DIST) {
        // Truly unreachable within HP inside bounded/full map
        return -480000.0 + double(ms.hp) * 600.0 + double(ri.ham_cap) * 25.0;
    }
    if (global_fd > ms.hp && global_fd < INF_DIST && T.W <= 45) {
        return -420000.0 + double(ms.hp) * 600.0 + double(ri.ham_cap) * 25.0;
    }

    int opp_id = -1, max_opp_len = 0, opp_cnt = 0;
    double opp_area_sum = 0.0;
    for (int i = 0; i < st.np; ++i) {
        if (i == me || !st.p[i].alive) continue;
        opp_id = i; ++opp_cnt;
        if (st.p[i].len > max_opp_len) max_opp_len = st.p[i].len;
        opp_area_sum += vi.area[i];
    }

    double score = 0.0;

    if (duel && opp_id >= 0) {
        const FastSnake& os = st.p[opp_id];
        int ldiff = my_len - os.len;
        // Disjoint 1v1 endgame!
        if (!vi.border_enemy && vi.area[me] > 0 && vi.area[opp_id] > 0 && T.W <= 45) {
            ReachInfo ori = compute_reach(st, opp_id, rich ? T.ncells : 100, false);
            bool me_loop = (ri.can_reach_tail || ri.ham_cap > turns_left + 3);
            bool op_loop = (ori.can_reach_tail || ori.ham_cap > turns_left + 3);
            if (!me_loop && !op_loop) {
                int diff = ri.ham_cap - ori.ham_cap;
                score += diff * 2200.0;
                if (diff > 0) score += 70000.0;
                else if (diff < 0) score -= 70000.0;
            } else if (!me_loop && op_loop) {
                score -= 280000.0 - double(ri.ham_cap) * 900.0;
            } else if (me_loop && !op_loop) {
                score += 280000.0 - double(ori.ham_cap) * 900.0;
            } else {
                int fd_me = (vi.min_won_food[me] < INF_DIST) ? vi.min_won_food[me] : global_fd;
                score += 1700.0 * ldiff;
                score += 240.0 * (vi.food_score[me] - vi.food_score[opp_id]);
                score += food_pull(fd_me, true);
                if (vi.min_won_food[opp_id] < INF_DIST) score -= 0.25 * food_pull(vi.min_won_food[opp_id], true);
                score += space_value(vi.ham_cap[me], true) - space_value(vi.ham_cap[opp_id], true);
                return score;
            }
        }

        // Connected 1v1! Positive-eat-invariant length reward + concave space!
        double len_w = 1550.0;
        if (turns_left < 110) len_w += (110.0 - turns_left) * 16.0;
        score += len_w * double(ldiff);
        if (ldiff > 0) score += 680.0;
        else if (ldiff < 0) score -= 680.0;

        // Concave Voronoi value: fierce when tight, calm when open so food races win!
        score += (space_value(vi.ham_cap[me], true) - space_value(vi.ham_cap[opp_id], true)) * 1.15;
        score += (space_value(vi.area[me], true) - space_value(vi.area[opp_id], true)) * 0.45;
        if (vi.ham_cap[opp_id] < 24) score += (24 - vi.ham_cap[opp_id]) * 950.0;
        if (vi.ham_cap[me] < 26) score -= (26 - vi.ham_cap[me]) * 1850.0;

        // Guaranteed positive-gain eating + smooth distance gradient!
        score += 230.0 * (vi.food_score[me] - vi.food_score[opp_id]);
        int fd_me = (vi.min_won_food[me] < INF_DIST) ? vi.min_won_food[me] : global_fd;
        score += food_pull(fd_me, true);
        if (vi.sec_won_food[me] < INF_DIST) score += 0.14 * food_pull(vi.sec_won_food[me], true);
        if (vi.min_contested_food < INF_DIST && vi.min_contested_food <= 12) {
            if (ldiff > 0) score += 260.0 / (1.0 + 0.22 * vi.min_contested_food);
            else if (ldiff == 0) score += 90.0 / (1.0 + 0.28 * vi.min_contested_food);
            else if (turns_left < 120) score += 140.0 / (1.0 + 0.25 * vi.min_contested_food);
        }

        int oh = os.head();
        int md_opp = std::abs((oh % T.W) - hx) + std::abs((oh / T.W) - hy);
        int edg = std::min(5, int(T.edge_dist[h]));
        if (ldiff > 0) {
            if (md_opp <= 8) score += (9 - md_opp) * 38.0;
            score -= std::min(5, int(T.edge_dist[oh])) * 32.0;
            score += edg * 16.0;
            int oex = 0;
            for (int d = 0; d < 4; ++d) {
                int v = T.nbr[oh][d];
                if (v >= 0 && (os.len < 2 || v != os.at(1)) && get_expire(v) <= 1) ++oex;
            }
            if (oex == 0) score += 160000.0;
            else if (oex == 1) score += 650.0;
        } else if (ldiff < 0) {
            double run_scale = (turns_left < 80) ? (turns_left / 80.0) : 1.0;
            if (md_opp <= 4) score -= (5 - md_opp) * 110.0 * run_scale;
            score += edg * (md_opp <= 4 ? 65.0 * run_scale + 12.0 : 18.0);
        } else {
            score += edg * (md_opp <= 4 ? 38.0 : 14.0);
        }
    } else {
        // 4p / 8p Battle Royale! Concave space + guaranteed-positive food snowball!
        bool crowded = (alive >= 5);
        double avg_opp = opp_area_sum / std::max(1, opp_cnt);
        score += space_value(vi.ham_cap[me], false) * (crowded ? 1.25 : 1.05)
               + space_value(vi.area[me], false) * 0.25
               - space_value(avg_opp, false) * 0.12;

        // Positive-eat-invariant length reward (eating an apple ALWAYS increases score!)
        double len_w = crowded ? 1280.0 : 1420.0;
        if (turns_left < 120) len_w += (120.0 - turns_left) * 12.0;
        score += len_w * double(my_len);
        int ldiff = my_len - max_opp_len;
        if (ldiff > 0) score += 520.0;
        else if (ldiff == 0) score += 120.0;

        double fs_w = crowded ? 165.0 : 185.0;
        score += fs_w * vi.food_score[me];
        int fd_me = (vi.min_won_food[me] < INF_DIST) ? vi.min_won_food[me] : global_fd;
        score += food_pull(fd_me, false);
        if (vi.sec_won_food[me] < INF_DIST) score += 0.15 * food_pull(vi.sec_won_food[me], false);
        if (vi.min_won_neutral[me] < INF_DIST && vi.min_won_neutral[me] <= 12) {
            score += (crowded ? 150.0 : 210.0) / (1.0 + 0.20 * vi.min_won_neutral[me]);
            if (vi.neutral_won[me] >= 2) score += std::min(6, vi.neutral_won[me]) * 65.0;
        }

        if (vi.closest_enemy_id >= 0) {
            int elen = st.p[vi.closest_enemy_id].len;
            int ed = vi.closest_enemy_dist;
            if (elen > my_len && ed <= 5) {
                score -= (6 - ed) * (crowded ? 175.0 : 145.0);
                // Extra penalty if pinned into <= 2 exits beside a strictly longer snake!
                if (ed <= 3 && exits <= 2) score -= 750.0;
            } else if (elen == my_len && ed <= 3) score -= (4 - ed) * 85.0;
        }
        int edg = std::min(5, int(T.edge_dist[h]));
        score += edg * ((vi.closest_enemy_dist <= 5) ? 45.0 : (crowded ? 16.0 : 8.0));
        if (exits == 2 && (exit_dirs[0] ^ exit_dirs[1]) == 2) {
            if (vi.closest_enemy_dist <= 6 || my_len >= 12) score -= 140.0;
        }
        if (my_len >= 8 && (vi.closest_enemy_dist <= 6 || vi.area[me] < 80)) {
            int free_r2 = 0;
            for (int dy = -2; dy <= 2; ++dy) {
                int ny = hy + dy;
                if (ny < 0 || ny >= T.W) continue;
                int row = ny * T.W;
                for (int dx = -2; dx <= 2; ++dx) {
                    if (std::abs(dx) + std::abs(dy) > 2 || (dx == 0 && dy == 0)) continue;
                    int nx = hx + dx;
                    if (nx < 0 || nx >= T.W) continue;
                    int c = row + nx;
                    if (T.passable[c] && get_expire(c) <= 2) ++free_r2;
                }
            }
            if (free_r2 <= 3) score -= (4 - free_r2) * 440.0;
            else if (free_r2 <= 5) score -= (6 - free_r2) * 95.0;
        }
    }

    // Hard Chamber / Self-trap Safety (ALL modes!)
    if (!ri.can_reach_tail) {
        if (ri.ham_cap < safe_need) {
            double def = double(safe_need - ri.ham_cap);
            score -= 6500.0 + def * 3000.0;
            if (ri.ham_cap <= 3) score -= 350000.0;
            else if (ri.ham_cap <= 6) score -= 150000.0;
            else if (ri.ham_cap <= 12) score -= 50000.0;
        } else if (ri.ham_cap < std::min(turns_left, 45)) {
            score -= double(std::min(turns_left, 45) - ri.ham_cap) * 180.0;
        }
    } else if (ri.count < 55 || vi.area[me] < 45) {
        score += 1300.0;
    }

    // Static reach guard in BOTH duel AND 4p/8p (strictly overpowers +1550 bait apples!)
    int static_need = std::min(turns_left, std::max(26, std::min(my_len + 8, 42)));
    if (static_sc < static_need) {
        double sdef = double(static_need - static_sc);
        double mult = ri.can_reach_tail ? (static_sc < 18 ? 1650.0 : 750.0) : (duel ? 2600.0 : 3500.0);
        score -= mult * sdef;
        if (static_sc <= 5 && !ri.can_reach_tail) score -= 280000.0;
        else if (static_sc <= 10 && !ri.can_reach_tail) score -= 110000.0;
    }

    // Anti-coil compactness check when long in tight space (stops V5 brick-coiling!)
    if (my_len >= 14 && static_sc < 40) {
        int self_adj = 0;
        for (int d = 0; d < 4; ++d) {
            int v = T.nbr[h][d];
            if (v >= 0 && st.occ[v] == me && v != ms.at(1)) ++self_adj;
        }
        if (self_adj >= 2 && exits == 1 && !ri.can_reach_tail) score -= 4500.0;
        else if (self_adj >= 2 && static_sc < 20) score -= 1800.0;
    }

    // Starvation safety using global_fd
    int best_fd = std::min(vi.min_won_food[me], global_fd);
    int slack = ms.hp - best_fd;
    if (ms.hp <= 42 || slack <= 22) {
        if (slack <= 0) score -= 220000.0;
        else if (slack <= 3) score -= 75000.0 / (slack + 0.5);
        else if (slack <= 9) score -= 11000.0 / (slack * 0.5);
        else if (slack <= 22) score -= 380.0 * (22.0 - slack);
        if (global_fd < INF_DIST) score -= global_fd * (ms.hp <= 24 ? 360.0 : 120.0);
        if (vi.min_won_food[me] > ms.hp - 2 && ri.sec_food_dist > ms.hp) score -= 5000.0;
    } else {
        score += ms.hp * 0.8;
    }

    // Exit freedom & 2-step corridor guard
    if (exits == 1) score -= (duel ? 460.0 : 680.0);
    else if (exits >= 3) score += 48.0;
    if (open2 == 1) score -= (duel ? 620.0 : 780.0);

    if (T.dead_depth[h] > 0) score -= 580.0 + T.dead_depth[h] * 260.0;

    return score;
}

static double quick_move_score(const FastState& st, int q, int d) {
    const FastSnake& qs = st.p[q];
    int h = qs.head(), nh = T.nbr[h][d];
    if (nh < 0) return -1e9;
    int8_t o = st.occ[nh];
    if (o >= 0 && nh != st.p[o].tail()) return -1e9;
    if (o >= 0 && nh == st.p[o].tail() && g_can_grow[o]) return -600.0;
    bool grows = st.edible[nh] != 0;
    if (qs.hp <= 1 && !grows) return -1e8;

    double s = grows ? (st.edible[nh] == 2 ? 220.0 : 190.0) : 0.0;
    if (qs.hp <= 22 && grows) s += 400.0;
    int nx = nh % T.W, ny = nh / T.W;
    for (int j = 0; j < st.np; ++j) {
        if (j == q || !st.p[j].alive) continue;
        int jh = st.p[j].head();
        if (std::abs((jh % T.W) - nx) + std::abs((jh / T.W) - ny) == 1) {
            if (st.p[j].len > qs.len) s -= 1200.0;
            else if (st.p[j].len == qs.len) s -= 320.0;
            else s += 260.0;
        }
    }
    int exits = 0;
    for (int k = 0; k < 4; ++k) {
        int v = T.nbr[nh][k];
        if (v < 0 || v == h) continue;
        if (st.occ[v] < 0 || v == qs.tail()) ++exits;
    }
    if (exits == 0) s -= 2000.0;
    else s += exits * 22.0;
    s += std::min(4, int(T.edge_dist[nh])) * 6.0;
    if (T.dead_depth[nh] > 0 && !grows) s -= 50.0;
    if (!grows && st.edible_cnt > 0) {
        int best = INF_DIST;
        for (int idx = 0; idx < st.edible_cnt; ++idx) {
            int ec = st.edible_list[idx];
            if (!st.edible[ec]) continue;
            int md = std::abs((ec % T.W) - nx) + std::abs((ec / T.W) - ny);
            if (md < best) best = md;
        }
        if (best < INF_DIST) s -= best * (qs.hp <= 25 ? 14.0 : 5.0);
    }
    return s;
}

static int predict_enemy_move(const FastState& st, int q) {
    const FastSnake& qs = st.p[q];
    if (!qs.alive) return 0;
    int bd = qs.dir;
    double bs = -1e18;
    for (int d = 0; d < 4; ++d) {
        if (!st.accepts(q, d)) continue;
        double sc = quick_move_score(st, q, d);
        if (sc > bs) { bs = sc; bd = d; }
    }
    return bd;
}

// -----------------------------------------------------------------------------
// Exact 1-ply multi-enemy safety & threat scan
// -----------------------------------------------------------------------------
struct ThreatInfo {
    double lethal_risk = 0.0;
    double kill_bonus = 0.0;
    bool hard_dead = false;
};

static ThreatInfo analyze_move_threats(const FastState& st, int me, int d, int alive_cnt) {
    ThreatInfo ti;
    const FastSnake& ms = st.p[me];
    int h = ms.head(), nh = T.nbr[h][d];
    if (nh < 0) { ti.hard_dead = true; return ti; }
    bool grows = st.edible[nh] != 0;
    if (ms.hp <= 1 && !grows) { ti.hard_dead = true; return ti; }
    int8_t o = st.occ[nh];
    if (o >= 0) {
        if (o == me) {
            if (nh != ms.tail() || grows) { ti.hard_dead = true; return ti; }
        } else {
            const FastSnake& os = st.p[o];
            if (nh != os.tail()) { ti.hard_dead = true; return ti; }
            int o_non_grow = 0, o_grow = 0;
            for (int od = 0; od < 4; ++od) {
                if (!st.accepts(o, od)) continue;
                int oh = T.nbr[os.head()][od];
                if (oh < 0) continue;
                if (st.occ[oh] >= 0 && oh != st.p[st.occ[oh]].tail()) continue;
                if (st.edible[oh]) ++o_grow;
                else if (os.hp > 1) ++o_non_grow;
            }
            if (o_grow > 0) {
                if (o_non_grow == 0) { ti.hard_dead = true; return ti; }
                double pg = (os.hp <= 20) ? 0.92 : 0.72;
                if (o_grow >= 2) pg = std::min(0.96, pg + 0.14);
                ti.lethal_risk = std::max(ti.lethal_risk, pg);
            }
        }
    }
    bool duel = (alive_cnt == 2);
    int nx = nh % T.W, ny = nh / T.W;
    for (int q = 0; q < st.np; ++q) {
        if (q == me || !st.p[q].alive) continue;
        const FastSnake& qs = st.p[q];
        int qh = qs.head();
        if (std::abs((qh % T.W) - nx) + std::abs((qh / T.W) - ny) != 1) continue;
        int qd = -1;
        for (int k = 0; k < 4; ++k) if (T.nbr[qh][k] == nh) { qd = k; break; }
        if (qd < 0 || !st.accepts(q, qd)) continue;
        int q_other_safe = 0;
        for (int k = 0; k < 4; ++k) {
            if (k == qd || !st.accepts(q, k)) continue;
            int v = T.nbr[qh][k];
            if (v >= 0 && (st.occ[v] < 0 || v == qs.tail())) ++q_other_safe;
        }
        if (qs.len > ms.len) {
            double pe = grows ? 0.97 : 0.92;
            if (q_other_safe == 0) pe = 1.0;
            ti.lethal_risk = std::max(ti.lethal_risk, pe);
        } else if (qs.len == ms.len) {
            double pe = grows ? (duel ? 0.45 : 0.62) : (duel ? 0.25 : 0.30);
            if (q_other_safe == 0 || (qs.hp <= 1 && grows)) pe = 0.98;
            else if (qs.hp <= 5 && grows) pe = std::max(pe, 0.85);
            ti.lethal_risk = std::max(ti.lethal_risk, pe);
        } else {
            ti.kill_bonus += grows ? 400.0 : 120.0;
        }
    }
    return ti;
}

// -----------------------------------------------------------------------------
// Zero-sum matrix equilibrium solver (M, K <= 3)
// -----------------------------------------------------------------------------
static double solve_matrix_nash(const double M[3][3], int nr, int nc, double row_p[3], double col_q[3]) {
    if (nr == 1) {
        row_p[0] = 1.0;
        double mn = M[0][0]; int bi = 0;
        for (int j = 1; j < nc; ++j) if (M[0][j] < mn) { mn = M[0][j]; bi = j; }
        for (int j = 0; j < nc; ++j) col_q[j] = (j == bi) ? 1.0 : 0.0;
        return mn;
    }
    if (nc == 1) {
        col_q[0] = 1.0;
        double mx = M[0][0]; int bi = 0;
        for (int i = 1; i < nr; ++i) if (M[i][0] > mx) { mx = M[i][0]; bi = i; }
        for (int i = 0; i < nr; ++i) row_p[i] = (i == bi) ? 1.0 : 0.0;
        return mx;
    }
    double row_min[3], col_max[3];
    int br = 0, bc = 0;
    for (int i = 0; i < nr; ++i) {
        row_min[i] = M[i][0];
        for (int j = 1; j < nc; ++j) if (M[i][j] < row_min[i]) row_min[i] = M[i][j];
        if (row_min[i] > row_min[br]) br = i;
    }
    for (int j = 0; j < nc; ++j) {
        col_max[j] = M[0][j];
        for (int i = 1; i < nr; ++i) if (M[i][j] > col_max[j]) col_max[j] = M[i][j];
        if (col_max[j] < col_max[bc]) bc = j;
    }
    if (row_min[br] >= col_max[bc] - 1e-6) {
        for (int i = 0; i < nr; ++i) row_p[i] = (i == br) ? 1.0 : 0.0;
        for (int j = 0; j < nc; ++j) col_q[j] = (j == bc) ? 1.0 : 0.0;
        return row_min[br];
    }
    if (nr == 2 && nc == 2) {
        double denom = (M[0][0] - M[0][1] - M[1][0] + M[1][1]);
        if (std::fabs(denom) > 1e-9) {
            double p0 = (M[1][1] - M[1][0]) / denom;
            double q0 = (M[1][1] - M[0][1]) / denom;
            if (p0 >= 0.0 && p0 <= 1.0 && q0 >= 0.0 && q0 <= 1.0) {
                row_p[0] = p0; row_p[1] = 1.0 - p0;
                col_q[0] = q0; col_q[1] = 1.0 - q0;
                return p0 * (M[0][0] * q0 + M[0][1] * (1.0 - q0)) + (1.0 - p0) * (M[1][0] * q0 + M[1][1] * (1.0 - q0));
            }
        }
    }
    double r_reg[3]{}, c_reg[3]{}, r_sum[3]{}, c_sum[3]{};
    double rp[3], cq[3];
    for (int it = 0; it < 48; ++it) {
        double sr = 0, sc = 0;
        for (int i = 0; i < nr; ++i) { rp[i] = r_reg[i] > 0 ? r_reg[i] : 0; sr += rp[i]; }
        for (int i = 0; i < nr; ++i) rp[i] = (sr > 1e-9) ? (rp[i] / sr) : (1.0 / nr);
        for (int j = 0; j < nc; ++j) { cq[j] = c_reg[j] > 0 ? c_reg[j] : 0; sc += cq[j]; }
        for (int j = 0; j < nc; ++j) cq[j] = (sc > 1e-9) ? (cq[j] / sc) : (1.0 / nc);
        double ev = 0, rv[3]{}, cv[3]{};
        for (int i = 0; i < nr; ++i) {
            for (int j = 0; j < nc; ++j) { rv[i] += M[i][j] * cq[j]; cv[j] += M[i][j] * rp[i]; }
            ev += rp[i] * rv[i];
        }
        for (int i = 0; i < nr; ++i) { r_reg[i] += rv[i] - ev; r_sum[i] += rp[i]; }
        for (int j = 0; j < nc; ++j) { c_reg[j] += ev - cv[j]; c_sum[j] += cq[j]; }
    }
    double sr = 0, sc = 0;
    for (int i = 0; i < nr; ++i) sr += r_sum[i];
    for (int j = 0; j < nc; ++j) sc += c_sum[j];
    for (int i = 0; i < nr; ++i) row_p[i] = r_sum[i] / sr;
    for (int j = 0; j < nc; ++j) col_q[j] = c_sum[j] / sc;
    double val = 0;
    for (int i = 0; i < nr; ++i) for (int j = 0; j < nc; ++j) val += row_p[i] * M[i][j] * col_q[j];
    return val;
}

static int gather_safe_dirs(const FastState& st, int id, int out[3]) {
    int cnt = 0;
    const FastSnake& fs = st.p[id];
    if (!fs.alive) return 0;
    int h = fs.head();
    for (int d = 0; d < 4; ++d) {
        if (!st.accepts(id, d)) continue;
        int nh = T.nbr[h][d];
        if (nh < 0) continue;
        int8_t o = st.occ[nh];
        if (o >= 0) {
            if (o == id && (nh != fs.tail() || st.edible[nh])) continue;
            if (o != id && nh != st.p[o].tail()) continue;
        }
        if (fs.hp <= 1 && !st.edible[nh]) continue;
        out[cnt++] = d;
        if (cnt == 3) break;
    }
    if (cnt == 0) {
        for (int d = 0; d < 4; ++d) if (st.accepts(id, d)) { out[cnt++] = d; break; }
    }
    return cnt;
}

// -----------------------------------------------------------------------------
// Search A: Simultaneous 1v1 Search (exact Nash/Maximin blend!)
// -----------------------------------------------------------------------------
static double search_duel(FastState& st, int me, int opp, int depth, int init_alive) {
    if (st.done || !st.p[me].alive || !st.p[opp].alive) return eval_state_for(st, me, init_alive, false);
    if (depth <= 0 || out_of_time()) return eval_state_for(st, me, init_alive, false);
    int md[3], od[3];
    int nm = gather_safe_dirs(st, me, md);
    int no = gather_safe_dirs(st, opp, od);
    if (nm == 0 || no == 0) return eval_state_for(st, me, init_alive, false);

    int8_t ord[MAX_P];
    for (int i = 0; i < st.np; ++i) ord[i] = st.p[i].dir;

    double mat[3][3];
    for (int i = 0; i < nm; ++i) {
        for (int j = 0; j < no; ++j) {
            ord[me] = int8_t(md[i]);
            ord[opp] = int8_t(od[j]);
            StepUndo u;
            st.step(ord, u);
            double v;
            if (!st.p[me].alive && !st.p[opp].alive) v = 0.0;
            else if (!st.p[me].alive) v = LOSS_SCORE + double(st.p[me].death) * 200.0;
            else if (!st.p[opp].alive) v = WIN_SCORE - double(st.turn) * 10.0;
            else if (depth == 1 || out_of_time()) v = eval_state_for(st, me, init_alive, false);
            else v = search_duel(st, me, opp, depth - 1, init_alive);
            st.undo(u);
            mat[i][j] = v;
            if (out_of_time()) return eval_state_for(st, me, init_alive, false);
        }
    }
    double rp[3], cq[3];
    double nash = solve_matrix_nash(mat, nm, no, rp, cq);
    double best_mm = -1e18;
    for (int i = 0; i < nm; ++i) {
        double rm = mat[i][0];
        for (int j = 1; j < no; ++j) if (mat[i][j] < rm) rm = mat[i][j];
        if (rm > best_mm) best_mm = rm;
    }
    return 0.55 * nash + 0.45 * best_mm;
}

// -----------------------------------------------------------------------------
// Search B: 4p/8p Local-Rival Multi-Ply Search (Selfish Rival!)
// -----------------------------------------------------------------------------
static double search_br_local(FastState& st, int me, int opp, int depth, int init_alive) {
    if (st.done || !st.p[me].alive) return eval_state_for(st, me, init_alive, false);
    if (depth <= 0 || out_of_time()) return eval_state_for(st, me, init_alive, false);

    int md[3], nm = gather_safe_dirs(st, me, md);
    if (nm == 0) return eval_state_for(st, me, init_alive, false);

    int8_t base_ord[MAX_P];
    build_expire(st, me, 0);
    for (int i = 0; i < st.np; ++i) {
        if (i == me || !st.p[i].alive) base_ord[i] = st.p[i].dir;
        else base_ord[i] = int8_t(predict_enemy_move(st, i));
    }

    bool model_opp = false;
    int od[3], no = 0;
    if (opp >= 0 && st.p[opp].alive) {
        int mh = st.p[me].head(), oh = st.p[opp].head();
        int mdist = std::abs((mh % T.W) - (oh % T.W)) + std::abs((mh / T.W) - (oh / T.W));
        if (mdist <= (depth >= 2 ? 5 : 4)) {
            no = gather_safe_dirs(st, opp, od);
            model_opp = (no > 0);
        }
    }

    double best_me = -1e18;
    for (int i = 0; i < nm; ++i) {
        base_ord[me] = int8_t(md[i]);
        double val = 0.0;
        if (!model_opp) {
            StepUndo u;
            st.step(base_ord, u);
            if (!st.p[me].alive) val = LOSS_SCORE + double(st.p[me].death) * 200.0;
            else if (depth == 1 || out_of_time()) val = eval_state_for(st, me, init_alive, false);
            else val = search_br_local(st, me, opp, depth - 1, init_alive);
            st.undo(u);
        } else {
            int mlen = st.p[me].len, olen = st.p[opp].len;
            double min_v = 1e18, w_sum = 0.0, v_sum = 0.0;
            for (int j = 0; j < no; ++j) {
                base_ord[opp] = int8_t(od[j]);
                StepUndo u;
                st.step(base_ord, u);
                double vj;
                bool both_dead = (!st.p[me].alive && !st.p[opp].alive);
                if (!st.p[me].alive) vj = LOSS_SCORE + double(st.p[me].death) * 200.0;
                else if (depth == 1 || out_of_time()) vj = eval_state_for(st, me, init_alive, false);
                else vj = search_br_local(st, me, opp, depth - 1, init_alive);
                st.undo(u);

                double w = (both_dead && olen == mlen && no >= 2) ? 0.30 : 1.0;
                v_sum += w * vj; w_sum += w;
                double cmp_v = (both_dead && olen == mlen && no >= 2) ? (vj * 0.45) : vj;
                if (cmp_v < min_v) min_v = cmp_v;
                if (out_of_time()) break;
            }
            double avg_v = w_sum > 0 ? (v_sum / w_sum) : min_v;
            if (olen > mlen) val = 0.72 * min_v + 0.28 * avg_v;
            else if (olen == mlen) val = 0.42 * min_v + 0.58 * avg_v;
            else val = 0.18 * min_v + 0.82 * avg_v;
        }
        if (val > best_me) best_me = val;
        if (out_of_time()) break;
    }
    return best_me;
}

// -----------------------------------------------------------------------------
// Root decision maker (V4)
// -----------------------------------------------------------------------------
static Dir choose_move_v4(const State& s) {
    g_nodes = 0;
    g_timeout = false;
    FS.init_from(s);
    int me = FS.me;
    const FastSnake& ms = FS.p[me];
    if (!ms.alive || FS.done) return ms.alive ? Dir(ms.dir) : snake::UP;

    int alive = FS.alive_count();
    build_expire(FS, me, 1);
    // Always compute global reverse-BFS food map once at root (cheap even at 100x100!)
    build_root_food_map(FS);

    int cands[4], ncand = 0;
    for (int d = 0; d < 4; ++d) if (FS.accepts(me, d)) cands[ncand++] = d;
    if (ncand == 0) return Dir(ms.dir);
    if (ncand == 1) return Dir(cands[0]);

    int opp = -1, opp_md = INF_DIST;
    int opp2 = -1, opp2_md = INF_DIST;
    int mh = ms.head(), mx = mh % T.W, my = mh / T.W;
    for (int q = 0; q < FS.np; ++q) {
        if (q == me || !FS.p[q].alive) continue;
        int qh = FS.p[q].head();
        int md = std::abs((qh % T.W) - mx) + std::abs((qh / T.W) - my);
        if (md < opp_md) { opp2 = opp; opp2_md = opp_md; opp = q; opp_md = md; }
        else if (md < opp2_md) { opp2 = q; opp2_md = md; }
    }

    int8_t pred_ord[MAX_P];
    for (int i = 0; i < FS.np; ++i) {
        pred_ord[i] = (!FS.p[i].alive || i == me) ? FS.p[i].dir : int8_t(predict_enemy_move(FS, i));
    }

    ThreatInfo ti[4];
    int safe_cands[4], nsafe = 0;
    for (int i = 0; i < ncand; ++i) {
        ti[i] = analyze_move_threats(FS, me, cands[i], alive);
        if (!ti[i].hard_dead) safe_cands[nsafe++] = i;
    }
    if (nsafe == 0) return Dir(cands[0]);

    bool duel = (alive == 2 && opp >= 0);

    // Disjoint 1v1 survival solver
    if (duel) {
        VoronoiInfo rvi = compute_voronoi(FS, me, T.W <= 35 ? 1000 : 40, true);
        if (!rvi.border_enemy && T.W <= 45) {
            ReachInfo mri = compute_reach(FS, me, T.ncells, false);
            ReachInfo ori = compute_reach(FS, opp, T.ncells, false);
            int turns_left = std::max(0, FS.limit - FS.turn);
            if (!mri.can_reach_tail && mri.ham_cap < std::min(turns_left, 65) && mri.ham_cap <= ori.ham_cap + 12) {
                int best_ci = safe_cands[0], best_len = -1;
                for (int si = 0; si < nsafe; ++si) {
                    int ci = safe_cands[si];
                    int8_t ord[MAX_P];
                    std::memcpy(ord, pred_ord, FS.np);
                    ord[me] = int8_t(cands[ci]);
                    StepUndo u;
                    FS.step(ord, u);
                    if (FS.p[me].alive) {
                        build_expire(FS, me, 1);
                        auto dr = verify_survival_dfs(FS, me, std::min(turns_left, 65), 2200);
                        int val = dr.escaped ? (100000 + dr.max_steps) : dr.max_steps;
                        if (val > best_len) { best_len = val; best_ci = ci; }
                    }
                    FS.undo(u);
                }
                if (best_len >= 0) {
                    Dir ret = Dir(cands[best_ci]);
                    if (s.can_move(ret)) return ret;
                }
            }
        }
    }

    // -------------------------------------------------------------------------
    // Branch A: 1v1 Iterative-Deepening Simultaneous Search
    // -------------------------------------------------------------------------
    if (duel) {
        int od[3], no = gather_safe_dirs(FS, opp, od);
        int best_dir = cands[safe_cands[0]];
        double root_scores[4];
        for (int i = 0; i < ncand; ++i) root_scores[i] = LOSS_SCORE - 10000.0;

        int max_depth = (T.W <= 17) ? 6 : (T.W <= 30 ? 5 : 2);
        if (s.turn == 0 && T.W <= 20) max_depth = 7;

        for (int depth = 1; depth <= max_depth; ++depth) {
            double mat[3][3];
            int row_ci[3];
            bool completed = true;
            for (int si = 0; si < nsafe; ++si) {
                int ci = safe_cands[si];
                row_ci[si] = ci;
                int md = cands[ci];
                for (int j = 0; j < no; ++j) {
                    int8_t ord[MAX_P];
                    std::memcpy(ord, pred_ord, FS.np);
                    ord[me] = int8_t(md);
                    ord[opp] = int8_t(od[j]);
                    StepUndo u;
                    FS.step(ord, u);
                    double v;
                    if (!FS.p[me].alive && !FS.p[opp].alive) v = 0.0;
                    else if (!FS.p[me].alive) v = LOSS_SCORE + double(FS.p[me].death) * 200.0;
                    else if (!FS.p[opp].alive) v = WIN_SCORE - double(FS.turn) * 10.0;
                    else if (depth == 1) v = eval_state_for(FS, me, alive, true);
                    else v = search_duel(FS, me, opp, depth - 1, alive);
                    FS.undo(u);
                    mat[si][j] = v;
                    if (depth >= 2 && out_of_time()) { completed = false; break; }
                }
                if (!completed) break;
            }
            if (!completed) break;

            double rp[3], cq[3];
            solve_matrix_nash(mat, nsafe, no, rp, cq);
            int cur_best_ci = row_ci[0];
            double cur_best_val = -1e18;
            for (int si = 0; si < nsafe; ++si) {
                double mm = mat[si][0], ex = 0.0, avg = 0.0;
                for (int j = 0; j < no; ++j) {
                    if (mat[si][j] < mm) mm = mat[si][j];
                    ex += mat[si][j] * cq[j];
                    avg += mat[si][j];
                }
                avg /= no;
                double val = 0.62 * mm + 0.30 * ex + 0.08 * avg;
                root_scores[row_ci[si]] = val;
                if (val > cur_best_val) { cur_best_val = val; cur_best_ci = row_ci[si]; }
            }
            best_dir = cands[cur_best_ci];
            if (elapsed_ms() >= g_budget_ms * 0.72) break;
        }

        // Strict DFS guard against coastal/coil self-traps in 1v1
        if (elapsed_ms() < g_budget_ms * 0.88 && T.W <= 45) {
            int order[3];
            for (int i = 0; i < nsafe; ++i) order[i] = safe_cands[i];
            std::sort(order, order + nsafe, [&](int a, int b) { return root_scores[a] > root_scores[b]; });
            int top_ci = order[0];
            int8_t ord[MAX_P];
            std::memcpy(ord, pred_ord, FS.np);
            ord[me] = int8_t(cands[top_ci]);
            StepUndo u;
            FS.step(ord, u);
            if (FS.p[me].alive) {
                build_expire(FS, me, 1);
                int target = std::min(34, FS.limit - FS.turn);
                int sc = compute_static_reach(FS, me, target + 16);
                if (sc < target + 14) {
                    auto d_top = verify_survival_dfs(FS, me, target, 1200);
                    FS.undo(u);
                    if (!d_top.escaped && d_top.max_steps < target - 4) {
                        int best_alt = -1, best_alt_val = d_top.max_steps;
                        for (int k = 1; k < nsafe; ++k) {
                            int alt = order[k];
                            if (root_scores[alt] < -350000.0) continue;
                            ord[me] = int8_t(cands[alt]);
                            StepUndo ua;
                            FS.step(ord, ua);
                            if (FS.p[me].alive) {
                                build_expire(FS, me, 1);
                                int sc_a = compute_static_reach(FS, me, target + 14);
                                if (sc_a >= target + 12) {
                                    best_alt = alt; best_alt_val = 100000 + sc_a;
                                    FS.undo(ua);
                                    break;
                                }
                                auto d_alt = verify_survival_dfs(FS, me, target, 900);
                                int aval = d_alt.escaped ? (100000 + d_alt.max_steps) : d_alt.max_steps;
                                if (aval >= 100000 || aval >= best_alt_val + 5) {
                                    best_alt = alt; best_alt_val = aval;
                                }
                            }
                            FS.undo(ua);
                            if (best_alt_val >= 100000) break;
                        }
                        if (best_alt >= 0) best_dir = cands[best_alt];
                    }
                } else {
                    FS.undo(u);
                }
            } else {
                FS.undo(u);
            }
        }

        Dir ret = Dir(best_dir);
        if (!s.can_move(ret)) {
            for (Dir d : {snake::UP, snake::RIGHT, snake::DOWN, snake::LEFT}) if (s.can_move(d)) return d;
            return s.players[s.me].dir;
        }
        return ret;
    }

    // -------------------------------------------------------------------------
    // Branch B: 4p / 8p Battle Royale!
    // Exact turn-1 rival branching + Iterative-deepening local search + 3-way pinch + strict DFS!
    // -------------------------------------------------------------------------
    double cand_score[4];
    for (int i = 0; i < ncand; ++i) cand_score[i] = LOSS_SCORE - 10000.0;

    for (int si = 0; si < nsafe; ++si) {
        int ci = safe_cands[si];
        int d = cands[ci];
        int8_t ord[MAX_P];
        std::memcpy(ord, pred_ord, FS.np);
        ord[me] = int8_t(d);
        int nh = T.nbr[ms.head()][d];
        StepUndo u1;
        FS.step(ord, u1);
        double ev1 = 0.0;
        if (!FS.p[me].alive) {
            FS.undo(u1);
            int8_t safe_ord[MAX_P];
            std::memcpy(safe_ord, pred_ord, FS.np);
            safe_ord[me] = int8_t(d);
            for (int q = 0; q < FS.np; ++q) {
                if (q == me || !FS.p[q].alive) continue;
                int qh = FS.p[q].head();
                if (T.nbr[qh][safe_ord[q]] == nh) {
                    for (int alt = 0; alt < 4; ++alt) {
                        if (alt != safe_ord[q] && FS.accepts(q, alt) && T.nbr[qh][alt] >= 0 && T.nbr[qh][alt] != nh) {
                            safe_ord[q] = int8_t(alt);
                            break;
                        }
                    }
                }
            }
            FS.step(safe_ord, u1);
            ev1 = eval_state_for(FS, me, alive, true);
            FS.undo(u1);
        } else {
            ev1 = eval_state_for(FS, me, alive, true);
            FS.undo(u1);
        }
        double risk = ti[ci].lethal_risk;
        double pen = (risk >= 0.85) ? (risk * 850000.0) : (risk * 310000.0);
        cand_score[ci] = ev1 - pen + ti[ci].kill_bonus;
    }

    // Step 2: Iterative-deepening multi-ply search WITH explicit turn-1 rival branching when opp_md <= 5!
    int max_br_depth = (T.W <= 35) ? 4 : 2;
    if (opp_md > 6) max_br_depth = (T.W <= 35) ? 5 : 2;
    double search_scores[4];
    std::memcpy(search_scores, cand_score, sizeof(cand_score));

    bool branch_t1_opp = (opp >= 0 && opp_md <= 5);
    int t1_od[3], t1_no = 0;
    if (branch_t1_opp) t1_no = gather_safe_dirs(FS, opp, t1_od);

    for (int depth = 2; depth <= max_br_depth; ++depth) {
        double next_scores[4];
        std::memcpy(next_scores, search_scores, sizeof(search_scores));
        bool completed = true;
        for (int si = 0; si < nsafe; ++si) {
            int ci = safe_cands[si];
            if (ti[ci].lethal_risk >= 0.85) continue;
            int8_t ord[MAX_P];
            std::memcpy(ord, pred_ord, FS.np);
            ord[me] = int8_t(cands[ci]);
            double v = 0.0;

            if (!branch_t1_opp || t1_no == 0) {
                StepUndo u1;
                FS.step(ord, u1);
                if (!FS.p[me].alive) { FS.undo(u1); continue; }
                v = search_br_local(FS, me, opp, depth - 1, alive);
                FS.undo(u1);
            } else {
                // Explicitly branch over opp's turn-1 moves too (catches immediate coastal cutoffs!)
                int mlen = ms.len, olen = FS.p[opp].len;
                double min_v = 1e18, w_sum = 0.0, v_sum = 0.0;
                int ok_cnt = 0;
                for (int j = 0; j < t1_no; ++j) {
                    ord[opp] = int8_t(t1_od[j]);
                    StepUndo u1;
                    FS.step(ord, u1);
                    double vj;
                    bool both_dead = (!FS.p[me].alive && !FS.p[opp].alive);
                    if (!FS.p[me].alive) {
                        if (both_dead && olen == mlen) { FS.undo(u1); continue; } // handled cleanly by ti.lethal_risk!
                        vj = LOSS_SCORE + double(FS.p[me].death) * 200.0;
                    } else {
                        vj = search_br_local(FS, me, opp, depth - 1, alive);
                    }
                    FS.undo(u1);
                    if (out_of_time()) { completed = false; break; }
                    ++ok_cnt;
                    v_sum += vj; w_sum += 1.0;
                    if (vj < min_v) min_v = vj;
                }
                if (!completed) break;
                if (ok_cnt == 0) continue;
                double avg_v = v_sum / w_sum;
                if (olen > mlen) v = 0.72 * min_v + 0.28 * avg_v;
                else if (olen == mlen) v = 0.42 * min_v + 0.58 * avg_v;
                else v = 0.18 * min_v + 0.82 * avg_v;
            }

            if (out_of_time()) { completed = false; break; }
            double risk = ti[ci].lethal_risk;
            double pen = (risk >= 0.85) ? (risk * 850000.0) : (risk * 310000.0);
            next_scores[ci] = 0.22 * cand_score[ci] + 0.78 * (v - pen + ti[ci].kill_bonus);
        }
        if (!completed) break;
        std::memcpy(search_scores, next_scores, sizeof(search_scores));
        if (elapsed_ms() >= g_budget_ms * 0.68) break;
    }
    std::memcpy(cand_score, search_scores, sizeof(cand_score));

    // Step 3: Explicit 2-enemy (3-way) pinch guard at root when two rivals within md <= 5
    if (opp >= 0 && opp2 >= 0 && opp2_md <= 5 && elapsed_ms() < g_budget_ms * 0.78) {
        int od1[3], no1 = gather_safe_dirs(FS, opp, od1);
        int od2[3], no2 = gather_safe_dirs(FS, opp2, od2);
        if (FS.p[opp].len >= ms.len || FS.p[opp2].len >= ms.len) {
            for (int si = 0; si < nsafe; ++si) {
                int ci = safe_cands[si];
                if (ti[ci].lethal_risk >= 0.85) continue;
                int8_t ord[MAX_P];
                std::memcpy(ord, pred_ord, FS.np);
                ord[me] = int8_t(cands[ci]);
                int trapped_cnt = 0, total_cnt = 0;
                for (int j1 = 0; j1 < no1; ++j1) {
                    for (int j2 = 0; j2 < no2; ++j2) {
                        ord[opp] = int8_t(od1[j1]);
                        ord[opp2] = int8_t(od2[j2]);
                        StepUndo u;
                        FS.step(ord, u);
                        ++total_cnt;
                        if (!FS.p[me].alive) ++trapped_cnt;
                        else {
                            build_expire(FS, me, 0);
                            int mh2 = FS.p[me].head(), ok2 = 0;
                            for (int d2 = 0; d2 < 4; ++d2) {
                                if (!FS.accepts(me, d2)) continue;
                                int v = T.nbr[mh2][d2];
                                if (v >= 0 && get_expire(v) <= 1) {
                                    bool beaten = false;
                                    for (int q : {opp, opp2}) {
                                        if (!FS.p[q].alive || FS.p[q].len < FS.p[me].len) continue;
                                        int qh = FS.p[q].head();
                                        if (std::abs((qh % T.W) - (v % T.W)) + std::abs((qh / T.W) - (v / T.W)) == 1) {
                                            beaten = true; break;
                                        }
                                    }
                                    if (!beaten) ++ok2;
                                }
                            }
                            if (ok2 == 0) ++trapped_cnt;
                        }
                        FS.undo(u);
                        if (elapsed_ms() >= g_budget_ms * 0.84) break;
                    }
                    if (elapsed_ms() >= g_budget_ms * 0.84) break;
                }
                if (total_cnt > 0 && trapped_cnt > 0) {
                    cand_score[ci] -= (double(trapped_cnt) / total_cnt) * 220000.0;
                }
            }
        }
    }

    // Step 4: Strict DFS anti-self-trap guard
    int order[3];
    for (int i = 0; i < nsafe; ++i) order[i] = safe_cands[i];
    std::sort(order, order + nsafe, [&](int a, int b) { return cand_score[a] > cand_score[b]; });

    int best_ci = order[0];
    if (elapsed_ms() < g_budget_ms * 0.90 && T.W <= 50) {
        int turns_left = std::max(0, FS.limit - FS.turn);
        int target_steps = std::min(turns_left, std::max(28, std::min(ms.len + 6, 48)));
        int8_t ord[MAX_P];
        std::memcpy(ord, pred_ord, FS.np);
        int dfs_vals[3] = {0, 0, 0};
        bool need_rerank = false;

        for (int k = 0; k < nsafe; ++k) {
            int ci = order[k];
            if (ti[ci].lethal_risk >= 0.85) { dfs_vals[k] = -100; continue; }
            ord[me] = int8_t(cands[ci]);
            StepUndo u;
            FS.step(ord, u);
            if (!FS.p[me].alive) { FS.undo(u); dfs_vals[k] = -50; continue; }
            build_expire(FS, me, 1);
            int sc = compute_static_reach(FS, me, target_steps + 20);
            if (sc >= target_steps + 16) {
                dfs_vals[k] = 100000 + sc;
            } else {
                auto dr = verify_survival_dfs(FS, me, target_steps, 1400);
                dfs_vals[k] = dr.escaped ? (100000 + dr.max_steps) : dr.max_steps;
                if (k == 0 && !dr.escaped && dr.max_steps < target_steps - 4) need_rerank = true;
            }
            FS.undo(u);
            if (elapsed_ms() >= g_budget_ms * 0.95) break;
        }
        if (need_rerank) {
            int top_d = dfs_vals[0];
            for (int k = 1; k < nsafe; ++k) {
                int ci = order[k];
                if (ti[ci].lethal_risk >= 0.85) continue;
                if (dfs_vals[k] >= 100000 || dfs_vals[k] > top_d + 4) {
                    if (cand_score[ci] > -350000.0) {
                        best_ci = ci;
                        top_d = dfs_vals[k];
                        if (dfs_vals[k] >= 100000) break;
                    }
                }
            }
        }
    }

    Dir ret = Dir(cands[best_ci]);
    if (!s.can_move(ret)) {
        for (Dir d : {snake::UP, snake::RIGHT, snake::DOWN, snake::LEFT}) if (s.can_move(d)) return d;
        return s.players[s.me].dir;
    }
    return ret;
}

} // namespace bot

snake::Dir decide(const snake::State& s) {
    bot::g_t_start = bot::Clock::now();
    bot::g_budget_ms = (s.turn == 0) ? 180.0 : (s.size >= 50 ? 4.2 : 5.8);
    return bot::choose_move_v4(s);
}
