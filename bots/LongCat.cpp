// Mini Legion player: safety-first heuristic with iterative-deepening search.
#include "snake.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <vector>

using namespace snake;

namespace {

constexpr int kMaxN = 100;
constexpr int kMaxC = kMaxN * kMaxN;
constexpr int kMaxP = 8;
constexpr double kGamma = 0.85;
constexpr double kDoneBonus = 1500.0;

#ifndef W_GROW
#define W_GROW 300.0
#endif
#ifndef W_LEN
#define W_LEN 2.0
#endif
#ifndef W_HP
#define W_HP 0.3
#endif
#ifndef W_SPACE
#define W_SPACE 1.0
#endif
#ifndef W_TERR
#define W_TERR 2.5
#endif
#ifndef W_FDIST
#define W_FDIST 2.5
#endif
#ifndef NEED_EXTRA
#define NEED_EXTRA 3
#endif
#ifndef W_SPACE_PEN
#define W_SPACE_PEN 600.0
#endif
#ifndef W_TAIL
#define W_TAIL 0.3
#endif
#ifndef W_TAIL2
#define W_TAIL2 1.2
#endif
#ifndef W_ADJ
#define W_ADJ 1.0
#endif
#ifndef W_ADJ2
#define W_ADJ2 6.0
#endif
#ifndef W_KILL
#define W_KILL 300.0
#endif
#ifndef W_DANGER
#define W_DANGER 40.0
#endif
#ifndef W_GROW2
#define W_GROW2 W_GROW
#endif
#ifndef W_FDIST2
#define W_FDIST2 W_FDIST
#endif
#ifndef W_TERR2
#define W_TERR2 0.5
#endif
#ifndef DEPTH2
#define DEPTH2 2
#endif
#ifndef NODES2
#define NODES2 100
#endif
#ifndef DEPTH48
#define DEPTH48 2
#endif
#ifndef NODES48
#define NODES48 100
#endif

int N_ = 0;
int ME_ = 0;
int NP_ = 0;

signed char OCC[kMaxC];    // -2 sea, -1 wall, 0 empty, 1..8 player id + 1
signed char FGRID[kMaxC];  // 0 none, 1 food, 2 neutral
signed char LAND[kMaxC];   // 0 land, -2 sea
signed char WALLC[kMaxC];  // 1 wall
bool ALIVE[kMaxP];
int HP_[kMaxP];
int LEN_[kMaxP];
Dir DIR_[kMaxP];
Pos HEAD_[kMaxP];
std::vector<Pos> BODY_[kMaxP];

int DIST_[kMaxC];
int DISTE_[kMaxC];
int QUE_[kMaxC];

bool g_stop = false;
long long g_nodes = 0;
long long g_nodeLimit = 20000;

inline int IX(int x, int y) { return y * N_ + x; }
inline bool InB(int x, int y) { return x >= 0 && y >= 0 && x < N_ && y < N_; }

void BuildLand(const State& s) {
  N_ = s.size;
  for (int y = 0; y < N_; ++y)
    for (int x = 0; x < N_; ++x) {
      char c = (y < (int)s.land.size() && x < (int)s.land[y].size()) ? s.land[y][x] : '0';
      LAND[IX(x, y)] = (c == '1') ? 0 : -2;
      WALLC[IX(x, y)] = 0;
    }
  for (const Pos& p : s.walls)
    if (InB(p.x, p.y)) WALLC[IX(p.x, p.y)] = 1;
}

void Build(const State& s) {
  ME_ = s.me;
  NP_ = (int)s.players.size();
  int total = N_ * N_;
  for (int i = 0; i < total; ++i) {
    OCC[i] = WALLC[i] ? (signed char)-1 : LAND[i];
    FGRID[i] = 0;
  }
  for (const Pos& p : s.food)
    if (InB(p.x, p.y)) FGRID[IX(p.x, p.y)] = 1;
  for (const Pos& p : s.neutral)
    if (InB(p.x, p.y)) FGRID[IX(p.x, p.y)] = 2;
  for (int i = 0; i < NP_; ++i) {
    const Player& q = s.players[i];
    ALIVE[i] = q.alive;
    HP_[i] = q.hp;
    LEN_[i] = q.length();
    DIR_[i] = q.dir;
    HEAD_[i] = q.head();
    BODY_[i].assign(q.body.begin(), q.body.end());
    if (q.alive)
      for (const Pos& p : q.body)
        if (InB(p.x, p.y)) OCC[IX(p.x, p.y)] = (signed char)(i + 1);
  }
}

void BuildOcc(const State& st, signed char* occ) {
  int n = st.size;
  int total = n * n;
  for (int i = 0; i < total; ++i) occ[i] = WALLC[i] ? (signed char)-1 : LAND[i];
  for (int i = 0; i < (int)st.players.size(); ++i)
    if (st.players[i].alive)
      for (const Pos& p : st.players[i].body)
        if (p.x >= 0 && p.y >= 0 && p.x < n && p.y < n)
          occ[p.y * n + p.x] = (signed char)(i + 1);
}

void BfsInfo(const signed char* occ, const signed char* fg, int n, Pos src, int& space,
             int& fdist) {
  int total = n * n;
  std::memset(DIST_, -1, sizeof(int) * (size_t)total);
  int h = 0, t = 0;
  space = 0;
  fdist = INT_MAX;
  static const int dx[4] = {0, 1, 0, -1};
  static const int dy[4] = {-1, 0, 1, 0};
  for (int k = 0; k < 4; ++k) {
    int x = src.x + dx[k], y = src.y + dy[k];
    if (x < 0 || y < 0 || x >= n || y >= n) continue;
    int i = y * n + x;
    if (occ[i] != 0 || DIST_[i] >= 0) continue;
    DIST_[i] = 0;
    QUE_[t++] = i;
  }
  while (h < t) {
    int i = QUE_[h++];
    int d = DIST_[i];
    ++space;
    if (fg[i]) fdist = std::min(fdist, d + 1);
    int x = i % n, y = i / n;
    for (int k = 0; k < 4; ++k) {
      int nx = x + dx[k], ny = y + dy[k];
      if (nx < 0 || ny < 0 || nx >= n || ny >= n) continue;
      int j = ny * n + nx;
      if (occ[j] != 0 || DIST_[j] >= 0) continue;
      DIST_[j] = d + 1;
      QUE_[t++] = j;
    }
  }
  if (fdist == INT_MAX) fdist = 1000;
}

void BfsDist(const signed char* occ, int n, const Pos* srcs, int cnt, int* dist) {
  std::memset(dist, -1, sizeof(int) * (size_t)(n * n));
  int h = 0, t = 0;
  static const int dx[4] = {0, 1, 0, -1};
  static const int dy[4] = {-1, 0, 1, 0};
  for (int s = 0; s < cnt; ++s) {
    for (int k = 0; k < 4; ++k) {
      int x = srcs[s].x + dx[k], y = srcs[s].y + dy[k];
      if (x < 0 || y < 0 || x >= n || y >= n) continue;
      int i = y * n + x;
      if (occ[i] != 0 || dist[i] >= 0) continue;
      dist[i] = 0;
      QUE_[t++] = i;
    }
  }
  while (h < t) {
    int i = QUE_[h++];
    int d = dist[i];
    int x = i % n, y = i / n;
    for (int k = 0; k < 4; ++k) {
      int nx = x + dx[k], ny = y + dy[k];
      if (nx < 0 || ny < 0 || nx >= n || ny >= n) continue;
      int j = ny * n + nx;
      if (occ[j] != 0 || dist[j] >= 0) continue;
      dist[j] = d + 1;
      QUE_[t++] = j;
    }
  }
}

struct Eval {
  bool alive = false;
  bool grows = false;
  int len = 0;
  int hp = 100;
  int space = 0;
  int fdist = 1000;
  int mobility = 0;
  int kills = 0;
  int territory = 0;
  int tailDist = 1000;
  int selfAdj = 0;
  int danger = 0;
};

// Exact immediate-death test, conservative about enemies turning.
bool ImmediateDeath(Dir d, bool& grows) {
  grows = false;
  Pos t = move(HEAD_[ME_], d);
  if (!InB(t.x, t.y)) return true;
  int ti = IX(t.x, t.y);
  if (OCC[ti] == -1 || OCC[ti] == -2) return true;
  grows = (FGRID[ti] == 1 || FGRID[ti] == 2);

  const std::vector<Pos>& mb = BODY_[ME_];
  int mlen = (int)mb.size();
  for (int i = 0; i < mlen; ++i) {
    if (mb[i] == t) {
      if (!grows && i == mlen - 1) break;
      return true;
    }
  }
  if (HP_[ME_] <= 1 && !grows) return true;

  for (int e = 0; e < NP_; ++e) {
    if (e == ME_ || !ALIVE[e]) continue;
    const std::vector<Pos>& eb = BODY_[e];
    if (eb.empty()) continue;
    bool mightGrow = false;
    for (int k = 0; k < 4; ++k) {
      if (k == opposite(DIR_[e])) continue;
      Pos p = move(HEAD_[e], (Dir)k);
      if (!InB(p.x, p.y)) continue;
      int i = IX(p.x, p.y);
      if (OCC[i] == -1 || OCC[i] == -2) continue;
      if (FGRID[i] == 1 || FGRID[i] == 2) {
        mightGrow = true;
        break;
      }
    }
    int elen = (int)eb.size();
    for (int i = 0; i < elen; ++i) {
      if (eb[i] == t) {
        if (!mightGrow && i == elen - 1) break;
        return true;
      }
    }
    if (LEN_[ME_] <= LEN_[e]) {
      for (int k = 0; k < 4; ++k) {
        if (k == opposite(DIR_[e])) continue;
        if (move(HEAD_[e], (Dir)k) == t) return true;
      }
    }
  }
  return false;
}

bool LegalTargets(Dir d, Pos& t) {
  t = move(HEAD_[ME_], d);
  if (!InB(t.x, t.y)) return false;
  signed char o = OCC[IX(t.x, t.y)];
  return o != -1 && o != -2;
}

// Evaluate one move from the currently built state. Returns false if we die.
bool EvalMoveState(const State& s, Dir d, Eval& ev, State* out) {
  ev = Eval();
  bool grows = false;
  if (ImmediateDeath(d, grows)) return false;
  ev.grows = grows;

  std::vector<Dir> orders((size_t)NP_);
  for (int i = 0; i < NP_; ++i) orders[i] = (i == ME_) ? d : DIR_[i];
  State ns = simulate(s, orders);

  if (ME_ < 0 || ME_ >= (int)ns.players.size()) return false;
  const Player& me = ns.players[ME_];
  if (!me.alive) return false;
  ev.alive = true;
  ev.len = me.length();
  ev.hp = me.hp;

  int n = ns.size;
  static signed char occ[kMaxC];
  static signed char fg[kMaxC];
  BuildOcc(ns, occ);
  std::memset(fg, 0, sizeof(signed char) * (size_t)n * n);
  for (const Pos& p : ns.food)
    if (p.x >= 0 && p.y >= 0 && p.x < n && p.y < n) fg[p.y * n + p.x] = 1;
  for (const Pos& p : ns.neutral)
    if (p.x >= 0 && p.y >= 0 && p.x < n && p.y < n) fg[p.y * n + p.x] = 2;

  BfsInfo(occ, fg, n, me.head(), ev.space, ev.fdist);

  {
    Pos srcs[kMaxP];
    int cnt = 0;
    for (int i = 0; i < (int)ns.players.size(); ++i)
      if (i != ME_ && ns.players[i].alive) srcs[cnt++] = ns.players[i].head();
    if (cnt > 0) {
      BfsDist(occ, n, srcs, cnt, DISTE_);
      int terr = 0;
      for (int i = 0; i < n * n; ++i)
        if (DIST_[i] >= 0 && (DISTE_[i] < 0 || DIST_[i] < DISTE_[i])) ++terr;
      ev.territory = terr;
    } else {
      ev.territory = ev.space;
    }
  }

  Pos mh = me.head();
  static const int dx[4] = {0, 1, 0, -1};
  static const int dy[4] = {-1, 0, 1, 0};
  for (int k = 0; k < 4; ++k) {
    if (k == opposite(d)) continue;
    Pos p = move(mh, (Dir)k);
    if (p.x < 0 || p.y < 0 || p.x >= n || p.y >= n) continue;
    if (occ[p.y * n + p.x] != 0) continue;
    ++ev.mobility;
  }

  {
    static int distT[kMaxC];
    std::memset(distT, -1, sizeof(int) * (size_t)n * n);
    int h = 0, t = 0;
    Pos tail = me.body.empty() ? mh : me.body.back();
    distT[tail.y * n + tail.x] = 0;
    QUE_[t++] = tail.y * n + tail.x;
    while (h < t) {
      int i = QUE_[h++];
      int dd = distT[i];
      int x = i % n, y = i / n;
      for (int k = 0; k < 4; ++k) {
        int nx = x + dx[k], ny = y + dy[k];
        if (nx < 0 || ny < 0 || nx >= n || ny >= n) continue;
        int j = ny * n + nx;
        if (occ[j] != 0 || distT[j] >= 0) continue;
        distT[j] = dd + 1;
        QUE_[t++] = j;
      }
    }
    int td = 1000;
    for (int k = 0; k < 4; ++k) {
      int x = mh.x + dx[k], y = mh.y + dy[k];
      if (x < 0 || y < 0 || x >= n || y >= n) continue;
      int j = y * n + x;
      if (distT[j] >= 0 && distT[j] + 1 < td) td = distT[j] + 1;
    }
    ev.tailDist = td;
    int adj = 0;
    for (int k = 0; k < 4; ++k) {
      int x = mh.x + dx[k], y = mh.y + dy[k];
      if (x < 0 || y < 0 || x >= n || y >= n) continue;
      if (occ[y * n + x] == (signed char)(ME_ + 1)) ++adj;
    }
    ev.selfAdj = adj;
  }

  for (int i = 0; i < (int)ns.players.size(); ++i) {
    if (i == ME_ || !ns.players[i].alive) continue;
    Pos eh = ns.players[i].head();
    int md = std::abs(eh.x - mh.x) + std::abs(eh.y - mh.y);
    if (md <= 2 && ev.len <= ns.players[i].length()) ev.danger += (3 - md);
    if (ALIVE[i] && !ns.players[i].alive) ++ev.kills;
  }

  if (out) *out = ns;
  return true;
}

double Score(const Eval& ev) {
  if (!ev.alive) return -1e15 + 500.0 * ev.kills;
  double sc = 0.0;
  if (ev.grows) sc += (NP_ == 2) ? W_GROW2 : W_GROW;
  sc += W_LEN * ev.len;
  sc += W_HP * ev.hp;
  sc += W_SPACE * (double)std::min(ev.space, 500);
  sc += ((NP_ >= 4) ? W_TERR : W_TERR2) * (double)std::min(ev.territory, 500);
  sc -= ((NP_ == 2) ? W_FDIST2 : W_FDIST) * (double)std::min(ev.fdist, 100);
  int need = ev.len + NEED_EXTRA;
  if (ev.space < need) sc -= W_SPACE_PEN * (need - ev.space);
  sc -= ((NP_ == 2) ? W_TAIL2 : W_TAIL) * (double)std::min(ev.tailDist, 80);
  sc -= ((NP_ == 2) ? W_ADJ2 : W_ADJ) * (double)ev.selfAdj;
  if (ev.mobility == 0) sc -= 1e6;
  sc -= ((NP_ >= 4) ? W_DANGER : 0.0) * (double)ev.danger;
  sc += W_KILL * ev.kills;
  return sc;
}

inline bool OutOfTime() {
  if (g_stop) return true;
  ++g_nodes;
  if (budget_left() < 3.0) {
    g_stop = true;
    return true;
  }
  if (g_nodes > g_nodeLimit) {
    g_stop = true;
    return true;
  }
  return false;
}

double SearchState(const State& s, int depth);

double RootScore(const State& s, Dir d, int depth) {
  Build(s);
  Eval ev;
  State ns;
  bool alive = EvalMoveState(s, d, ev, &ns);
  if (!alive) return Score(ev);
  double base = Score(ev);
  if (ns.done) return base + kDoneBonus;
  if (depth <= 1) return base;
  double sub = SearchState(ns, depth - 1);
  if (g_stop) return base;
  return base + kGamma * sub;
}

double SearchState(const State& s, int depth) {
  if (OutOfTime()) return 0.0;
  Build(s);
  if (ME_ < 0 || ME_ >= NP_ || !ALIVE[ME_] || BODY_[ME_].empty()) return -1e14;
  double best = -1e17;
  bool any = false;
  for (int dd = 0; dd < 4; ++dd) {
    Dir d = (Dir)dd;
    if (d == opposite(DIR_[ME_])) continue;
    Pos t;
    if (!LegalTargets(d, t)) continue;
    any = true;
    Eval ev;
    State ns;
    bool alive = EvalMoveState(s, d, ev, &ns);
    double sc;
    if (!alive) {
      sc = Score(ev);
    } else {
      double base = Score(ev);
      if (ns.done) {
        sc = base + kDoneBonus;
      } else if (depth <= 1) {
        sc = base;
      } else {
        double sub = SearchState(ns, depth - 1);
        sc = base + kGamma * sub;
      }
    }
    if (sc > best) best = sc;
    if (g_stop) return best;
    Build(s);  // restore globals for the next sibling
  }
  if (!any) return -1e13;
  return best;
}

}  // namespace

Dir decide(const State& s) {
  if (s.done) return s.players[s.me].dir;
  BuildLand(s);
  Build(s);
  if (ME_ < 0 || ME_ >= NP_ || !ALIVE[ME_] || BODY_[ME_].empty()) return DIR_[ME_];

  std::vector<Dir> moves;
  for (int dd = 0; dd < 4; ++dd) {
    Dir d = (Dir)dd;
    if (d == opposite(DIR_[ME_])) continue;
    Pos t;
    if (!LegalTargets(d, t)) continue;
    moves.push_back(d);
  }
  if (moves.empty()) return DIR_[ME_];
  if (moves.size() == 1) return moves[0];

  g_nodeLimit = (NP_ == 2) ? NODES2 : NODES48;
  int maxDepth = (NP_ == 2) ? DEPTH2 : DEPTH48;

  Dir best = moves[0];
  for (int depth = 1; depth <= maxDepth; ++depth) {
    g_stop = false;
    g_nodes = 0;
    double bestSc = -1e18;
    Dir bestD = best;
    bool aborted = false;
    for (Dir d : moves) {
      double sc = RootScore(s, d, depth);
      if (g_stop) {
        aborted = true;
        break;
      }
      if (sc > bestSc) {
        bestSc = sc;
        bestD = d;
      }
    }
    if (aborted) break;
    best = bestD;
    if (budget_left() < 4.0) break;
  }
  return best;
}