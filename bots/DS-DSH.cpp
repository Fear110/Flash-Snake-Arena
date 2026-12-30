#include "snake.hpp"
#include <algorithm>
#include <chrono>
#include <vector>
using namespace snake;

namespace {
constexpr int MAXN = 10005;
constexpr int INF = 1000000;
constexpr double DEAD = -1.0e9;
int gOcc[MAXN], gTgt[MAXN], gVis[MAXN], gDist[MAXN], gQ[MAXN], gStaticDist[MAXN];
const int DX[4] = {0, 1, 0, -1};
const int DY[4] = {-1, 0, 1, 0};

bool base_dir(const State& s, const Player& p, Dir d) {
    if (!p.alive || p.body.empty() || d < UP || d > LEFT) return false;
    if (d == opposite(p.dir)) return false;
    Pos h = move(p.head(), d);
    return s.is_land(h) && !s.is_wall(h);
}

std::vector<Dir> legal_dirs(const State& s, const Player& p) {
    std::vector<Dir> v;
    for (Dir d : {UP, RIGHT, DOWN, LEFT}) if (base_dir(s, p, d)) v.push_back(d);
    return v;
}

bool is_target(const State& s, Pos z) {
    for (Pos q : s.food) if (q == z) return true;
    for (Pos q : s.neutral) if (q == z) return true;
    return false;
}

struct Metrics {
    int area = 0, near = 9999, targets = 0, mobility = 0;
};

Metrics measure(const State& t, int who) {
    Metrics m;
    const Player& p = t.players[who];
    if (!p.alive || p.body.empty()) return m;
    const int S = t.size, N = S * S;
    std::fill(gOcc, gOcc + N, -1);
    for (const Player& q : t.players) if (q.alive)
        for (Pos z : q.body) if (z.x >= 0 && z.y >= 0 && z.x < S && z.y < S)
            gOcc[z.y * S + z.x] = q.id;
    std::fill(gTgt, gTgt + N, 0);
    for (Pos z : t.food) if (z.x >= 0 && z.y >= 0 && z.x < S && z.y < S) gTgt[z.y * S + z.x] = 1;
    for (Pos z : t.neutral) if (z.x >= 0 && z.y >= 0 && z.x < S && z.y < S) gTgt[z.y * S + z.x] = 1;
    std::fill(gVis, gVis + N, 0);
    Pos h = p.head();
    int start = h.y * S + h.x, head = 0, tail = 0;
    gVis[start] = 1; gDist[start] = 0; gQ[tail++] = start;
    while (head < tail) {
        int at = gQ[head++], x = at % S, y = at / S;
        ++m.area;
        if (gTgt[at]) { ++m.targets; m.near = std::min(m.near, gDist[at]); }
        for (int k = 0; k < 4; ++k) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx < 0 || ny < 0 || nx >= S || ny >= S) continue;
            int ni = ny * S + nx;
            if (gVis[ni] || gOcc[ni] >= 0) continue;
            if (t.land[ny][nx] != '1' || t.is_wall({nx, ny})) continue;
            if (at == start) ++m.mobility;
            gVis[ni] = 1; gDist[ni] = gDist[at] + 1; gQ[tail++] = ni;
        }
    }
    return m;
}

double utility(const State& t, int who) {
    const Player& p = t.players[who];
    if (!p.alive || p.body.empty()) return DEAD + p.death * 10.0;
    Metrics m = measure(t, who);
    int len = p.length();
    double u;
    if (t.players.size() >= 5) {
        u = 220.0 * len + 0.9 * p.hp + 4.0 * std::min(m.area, 350)
          + 15.0 * m.mobility + 12.0 * std::min(m.targets, 4);
        if (m.near < 9999) u += 70.0 / (1.0 + m.near);
        if (p.hp <= 15 && m.near < 9999) u += 220.0 / (1.0 + m.near);
        if (m.area < len + 2) u -= 2000.0 + 120.0 * (len + 2 - m.area);
        else if (m.area < 2 * len) u -= 22.0 * (2 * len - m.area);
    } else {
        u = 220.0 * len + 0.9 * p.hp + 6.0 * std::min(m.area, 420)
          + 18.0 * m.mobility + 14.0 * std::min(m.targets, 4);
        if (m.near < 9999) u += 95.0 / (1.0 + m.near);
        if (p.hp <= 15 && m.near < 9999) u += 250.0 / (1.0 + m.near);
        int slack = m.area - len;
        if (slack < 1) u -= 3500.0 + 150.0 * (1 - slack);
        else if (m.area * 5 < len * 8) u -= 600.0 + 35.0 * (len * 1.6 - m.area);
        else if (m.area * 2 < len * 5) u -= 6.0 * (len * 2.5 - m.area);
    }
    int rivals = 0;
    for (int i = 0; i < (int)t.players.size(); ++i)
        if (i != who && t.players[i].alive) ++rivals;
    u -= (t.players.size() >= 5 ? 200.0 : 120.0) * rivals;
    if (t.done) u += 100000.0 + 600.0 * len;
    return u;
}

void init_static_dist(const State& s) {
    const int S = s.size, N = S * S;
    std::fill(gStaticDist, gStaticDist + N, INF);
    int qh = 0, qt = 0;
    for (Pos z : s.food) if (z.x >= 0 && z.y >= 0 && z.x < S && z.y < S) {
        int i = z.y * S + z.x; if (gStaticDist[i]) { gStaticDist[i] = 0; gQ[qt++] = i; }
    }
    for (Pos z : s.neutral) if (z.x >= 0 && z.y >= 0 && z.x < S && z.y < S) {
        int i = z.y * S + z.x; if (gStaticDist[i]) { gStaticDist[i] = 0; gQ[qt++] = i; }
    }
    while (qh < qt) {
        int at = gQ[qh++], x = at % S, y = at / S;
        int d = gStaticDist[at] + 1;
        for (int k = 0; k < 4; ++k) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx < 0 || ny < 0 || nx >= S || ny >= S) continue;
            int ni = ny * S + nx;
            if (gStaticDist[ni] <= d || s.land[ny][nx] != '1' || s.is_wall({nx, ny})) continue;
            gStaticDist[ni] = d; gQ[qt++] = ni;
        }
    }
}

Dir predict(const State& s, int q, const std::vector<Dir>& common) {
    const Player& p = s.players[q];
    if (!p.alive) return p.dir;
    std::vector<Dir> ds = legal_dirs(s, p);
    if (ds.empty()) return p.dir;
    Dir best = ds[0];
    double bestU = -1e100;
    for (Dir d : ds) {
        std::vector<Dir> ord = common;
        ord[q] = d;
        State t = simulate(s, ord);
        double u = utility(t, q);
        if (u > bestU || (u == bestU && d == p.dir && s.players.size() <= 4)) { bestU = u; best = d; }
    }
    return best;
}

std::vector<Dir> fast_orders(const State& s, int me) {
    const int n = (int)s.players.size(), S = s.size, N = S * S;
    std::vector<Dir> ord(n);
    std::fill(gOcc, gOcc + N, -1);
    for (int i = 0; i < n; ++i) {
        ord[i] = s.players[i].dir;
        if (!s.players[i].alive) continue;
        for (Pos z : s.players[i].body)
            if (z.x >= 0 && z.y >= 0 && z.x < S && z.y < S) gOcc[z.y * S + z.x] = i;
    }
    for (int q = 0; q < n; ++q) if (q != me && s.players[q].alive) {
        const Player& p = s.players[q];
        std::vector<Dir> ds = legal_dirs(s, p);
        if (ds.empty()) continue;
        Dir best = ds[0];
        double bestScore = -1e100;
        for (Dir d : ds) {
            Pos z = move(p.head(), d);
            int zi = z.y * S + z.x;
            double sc = 0.0;
            int own = gOcc[zi];
            if (own >= 0) {
                if (own == q && !p.body.empty() && p.body.back() == z) {
                    sc -= 2.0; // own tail normally vacates
                } else if (own >= 0 && !s.players[own].body.empty() && s.players[own].body.back() == z) {
                    sc -= 35.0; // another snake may or may not vacate its tail
                } else {
                    sc -= 100000.0;
                }
            }
            if (is_target(s, z)) sc += 900.0;
            int sd = gStaticDist[zi];
            if (sd < INF) sc -= 9.0 * sd; else sc -= 80.0;
            int deg = 0, adjOcc = 0;
            for (int k = 0; k < 4; ++k) {
                Pos nz = {z.x + DX[k], z.y + DY[k]};
                if (!s.is_land(nz) || s.is_wall(nz)) continue;
                ++deg;
                if (gOcc[nz.y * S + nz.x] >= 0) ++adjOcc;
            }
            sc += 3.0 * deg - 4.0 * adjOcc;
            if (d == p.dir) sc += 8.0;
            if (sc > bestScore) { bestScore = sc; best = d; }
        }
        ord[q] = best;
    }
    return ord;
}

std::vector<Dir> heavy_orders(const State& s, int me) {
    int n = (int)s.players.size();
    std::vector<Dir> common(n);
    for (int i = 0; i < n; ++i) common[i] = s.players[i].dir;
    std::vector<Dir> ord = common;
    for (int q = 0; q < n; ++q)
        if (q != me && s.players[q].alive) ord[q] = predict(s, q, common);
    return ord;
}

bool relevant(const State& s, int q, Pos h) {
    const Player& p = s.players[q];
    if (!p.alive) return false;
    for (Dir d : legal_dirs(s, p)) if (move(p.head(), d) == h) return true;
    if (!p.body.empty() && p.body.back() == h) return true;
    return false;
}

struct Node {
    State st;
    Dir root = UP;
    double adj = 0.0;
    double score = DEAD;
    int bad = 0;
    bool alive_pred = false;
    int responses_alive = 0;
};
}

Dir decide(const State& s) {
    const auto started = std::chrono::steady_clock::now();
    auto elapsed_ms = [&]() {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    };
    // Keep the normal public-size maps on the full planned search; larger maps
    // use conservative wall-clock cutoffs so one decision never approaches 10 ms.
    const double risk_limit_ms = s.size > 40 ? 5.5 : (s.size > 30 ? 6.5 : 1.0e100);
    const int n = (int)s.players.size(), me = s.me;
    const Player& self = s.players[me];
    std::vector<Dir> common(n);
    for (int i = 0; i < n; ++i) common[i] = s.players[i].dir;
    std::vector<Dir> cand = legal_dirs(s, self);
    if (cand.empty()) return self.dir;
    init_static_dist(s);
    std::vector<Dir> pred = common;
    if (s.size > 40) {
        pred = fast_orders(s, me);
        pred[me] = common[me];
    } else {
        for (int q = 0; q < n; ++q) if (q != me && s.players[q].alive) {
            if (s.size > 30 && elapsed_ms() > 6.0) {
                std::vector<Dir> fp = fast_orders(s, me);
                for (int r = q; r < n; ++r) if (r != me && s.players[r].alive) pred[r] = fp[r];
                break;
            }
            pred[q] = predict(s, q, common);
        }
    }

    std::vector<Node> roots;
    roots.reserve(cand.size());
    for (Dir d : cand) {
        std::vector<Dir> ord = pred;
        ord[me] = d;
        State t = simulate(s, ord);
        double score = utility(t, me);
        int badLose = 0, badTie = 0;
        int respAlive = 0;
        if (n == 2) {
            int q = 1 - me;
            if (s.players[q].alive) {
                for (Dir od : legal_dirs(s, s.players[q])) {
                    if (s.size > 30 && elapsed_ms() > risk_limit_ms) break;
                    std::vector<Dir> o2 = pred;
                    o2[me] = d; o2[q] = od;
                    State t2 = simulate(s, o2);
                    if (t2.players[me].alive) ++respAlive;
                    else if (t2.players[q].alive) ++badLose; else ++badTie;
                }
            } else ++respAlive;
        } else if (t.players[me].alive) {
            respAlive = 1;
            Pos h = move(self.head(), d);
            for (int q = 0; q < n; ++q) if (q != me && relevant(s, q, h)) {
                if (s.size > 30 && elapsed_ms() > risk_limit_ms) break;
                for (Dir od : legal_dirs(s, s.players[q])) {
                    if (s.size > 30 && elapsed_ms() > risk_limit_ms) break;
                    std::vector<Dir> o2 = pred;
                    o2[me] = d; o2[q] = od;
                    State t2 = simulate(s, o2);
                    if (!t2.players[me].alive) {
                        if (t2.players[q].alive) ++badLose; else ++badTie;
                    }
                }
            }
        }
        double adj = n >= 5 ? -90000.0 * (badLose + badTie)
                            : -100000.0 * badLose - 40000.0 * badTie;
        roots.push_back(Node{t, d, adj, score + adj, badLose + badTie, t.players[me].alive, respAlive});
    }
    std::sort(roots.begin(), roots.end(), [](const Node& a, const Node& b) { return a.score > b.score; });
    Dir best = roots.front().root;
    double bestScore = roots.front().score;
    if (n == 2) {
        bool safeGood = false;
        for (const Node& r : roots) if (r.alive_pred && r.bad == 0) {
            Metrics mm = measure(r.st, me);
            if (mm.area >= r.st.players[me].length() + 3) { safeGood = true; break; }
        }
        if (!safeGood) {
            int mx = -1;
            for (const Node& r : roots) mx = std::max(mx, r.responses_alive);
            std::vector<Dir> pool;
            if (mx > 0) {
                for (const Node& r : roots) if (r.responses_alive == mx) pool.push_back(r.root);
            } else {
                for (const Node& r : roots) pool.push_back(r.root);
            }
            unsigned long long h = 1469598103934665603ULL;
            auto mix = [&](int v) { h ^= (unsigned)(v + 1000003); h *= 1099511628211ULL; };
            mix(s.turn); mix(me); mix(self.head().x); mix(self.head().y); mix(self.hp); mix(self.length());
            for (Pos z : s.food) { mix(z.x); mix(z.y); }
            for (const Player& q : s.players) { mix(q.head().x); mix(q.head().y); mix(q.length()); }
            std::mt19937_64 rng(h);
            Dir pick = pool[rng() % pool.size()];
            return pick;
        }
    }
    if (n == 4) {
        bool safeGood = false;
        for (const Node& r : roots) if (r.alive_pred && r.bad == 0) {
            Metrics mm = measure(r.st, me);
            if (mm.area >= r.st.players[me].length() + 3) { safeGood = true; break; }
        }
        if (!safeGood) {
            Dir gamble = best;
            double bestRaw = -1e100;
            for (const Node& r : roots) if (r.alive_pred) {
                Metrics mm = measure(r.st, me);
                if (mm.area >= r.st.players[me].length() + 3 && r.score - r.adj > bestRaw) {
                    bestRaw = r.score - r.adj; gamble = r.root;
                }
            }
            if (bestRaw > -1e50) return gamble;
        }
    }
    if (n >= 5) {
        bool safeGood = false;
        for (const Node& r : roots) if (r.alive_pred && r.bad == 0) {
            Metrics mm = measure(r.st, me);
            if (mm.area >= r.st.players[me].length() + 3) { safeGood = true; break; }
        }
        if (safeGood) return best;
        Dir gamble = best;
        double bestRaw = -1e100;
        for (const Node& r : roots) if (r.alive_pred) {
            Metrics mm = measure(r.st, me);
            if (mm.area >= r.st.players[me].length() + 3 && r.score - r.adj > bestRaw) {
                bestRaw = r.score - r.adj;
                gamble = r.root;
            }
        }
        if (bestRaw > -1e50) return gamble;
        return best;
    }

    std::vector<Node> beam = roots;
    const auto deadline = started + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double, std::milli>(4.7));
    const int W = n == 2 ? (s.size <= 20 ? 24 : 14) : (s.size <= 20 ? 10 : 7);
    const int H = n == 2 ? (s.size <= 20 ? 12 : 8) : (s.size <= 20 ? 6 : 5);
    for (int depth = 1; depth < H; ++depth) {
        if (std::chrono::steady_clock::now() >= deadline) break;
        std::vector<Node> next;
        next.reserve(beam.size() * 3);
        bool complete = true;
        for (const Node& nd : beam) {
            if (std::chrono::steady_clock::now() >= deadline) { complete = false; break; }
            std::vector<Dir> opp = n == 2 ? heavy_orders(nd.st, me) : fast_orders(nd.st, me);
            std::vector<Dir> ds = legal_dirs(nd.st, nd.st.players[me]);
            for (Dir d : ds) {
                std::vector<Dir> ord = opp;
                ord[me] = d;
                State ch = simulate(nd.st, ord);
                if (!ch.players[me].alive) continue;
                double sc = utility(ch, me) + nd.adj;
                next.push_back(Node{std::move(ch), nd.root, nd.adj, sc});
            }
        }
        if (!complete || next.empty()) break;
        std::sort(next.begin(), next.end(), [](const Node& a, const Node& b) { return a.score > b.score; });
        if ((int)next.size() > W) next.resize(W);
        beam.swap(next);
        if (beam.front().score > bestScore) {
            bestScore = beam.front().score;
            best = beam.front().root;
        }
    }
    return best;
}
