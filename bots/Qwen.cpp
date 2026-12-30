// 迷你军团 V4 · 生存优先启发式：一步精确判定 + 空间/威胁/觅食评分
#include "snake.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
using namespace snake;

// ============================ 可调参数 ============================
#ifndef W_GD
#define W_GD 3.2f          // 到最近补给的步数罚 (主目标)
#endif
#ifndef W_SPACE
#define W_SPACE 0.05f      // 富余空间的少量奖励
#endif
#ifndef W_SPACE2
#define W_SPACE2 0.03f     // 含对手身体时的保守空间奖励
#endif
#ifndef P_TIGHT
#define P_TIGHT 120.f      // 空间不足
#endif
#ifndef P_TIGHT2
#define P_TIGHT2 6.f
#endif
#ifndef W_EDGE1
#define W_EDGE1 6.f
#endif
#ifndef W_EDGE2
#define W_EDGE2 1.5f
#endif
#ifndef W_SOFT
#define W_SOFT 30.f        // 借用对手即将腾空的尾格
#endif
#ifndef W_STRAIGHT
#define W_STRAIGHT 0.8f
#endif
#ifndef W_KILL
#define W_KILL 120.f       // 争抢吃掉短对手 (减员直接提升名次)
#endif
#ifndef W_HUNT
#define W_HUNT 5.f         // 追击：贴近更长对手的必经格
#endif
#ifndef W_WEAK
#define W_WEAK 12.f        // 处于短对手一步圈内 = 可撞杀
#endif
#ifndef W_REACH
#define W_REACH 26.f       // 落在长对手一步圈内
#endif
#ifndef G_FOOD
#define G_FOOD 14.f        // 吃到苹果
#endif
#ifndef G_NEU
#define G_NEU 17.f         // 招募中立队员
#endif
#ifndef DEAD_PEN
#define DEAD_PEN 4000.f
#endif
#ifndef SPACE_CAP
#define SPACE_CAP 150
#endif
#ifndef FILL_STOP
#define FILL_STOP 420
#endif
#ifndef NEED_MUL
#define NEED_MUL 2         // 需要 space >= nl*NEED_MUL
#endif
#ifndef NEED_ADD
#define NEED_ADD 3
#endif
#ifndef RMASK_HARD
#define RMASK_HARD 1       // 长对手一步圈内直接放弃该格
#endif
#ifndef TAIL_MIN
#define TAIL_MIN 3         // 身体达到该长度后强制“能追回尾巴”
#endif
#ifndef SOFT_HARD
#define SOFT_HARD 0        // 对手可能转向进食的尾格是否直接封锁
#endif
#ifndef STRICT_DUEL
#define STRICT_DUEL 0      // 单挑 (始终两队) 是否保持严格空间约束
#endif
#ifndef CROWD_AT
#define CROWD_AT 9         // 存活队伍达到该数时才收紧空间约束 (8 队上限 -> 常规即宽松)
#endif
#ifndef HARD_SPACE
#define HARD_SPACE 1       // 空间/追尾不足是否在严格轮直接封锁
#endif
#ifndef S2_FLOOR
#define S2_FLOOR 1         // 含对手身体的保守空间是否设为硬门槛
#endif
#ifndef S2_MARGIN
#define S2_MARGIN 0
#endif
#ifndef ROLL_DEPTH
#define ROLL_DEPTH 6       // 自身贪心推演层数
#endif

namespace {

constexpr int STR = 104;            // 网格步长 (size <= 100, 外圈视为海)
constexpr int NC = STR * STR;
constexpr int MAXP = 8;
constexpr int MAXB = 620;
constexpr int OFFS[4] = {-STR, 1, STR, -1};

inline int cl(int x, int y) { return y * STR + x; }
inline bool inside(int x, int y, int sz) { return x >= 0 && y >= 0 && x < sz && y < sz; }
inline int gc(Pos p) { return cl(p.x + 1, p.y + 1); }

struct Grid {
    uint8_t blocked[NC];   // 1 = 海 / 障碍 / 越界
    int16_t sd[NC];        // 到最近禁走格的距离
    int16_t gd[NC];        // 到最近补给(苹果或中立)的距离
    int16_t gn[NC];        // 到最近中立队员的距离
    int8_t occ[NC];        // 身体所属编号, -1 空
    uint8_t goal[NC];      // 1 苹果, 2 中立
    uint8_t rmask[NC];     // 下一回合能踏上该格的对手位掩码
    int tag[NC];           // 洪水填充的临时障碍
    int mark[NC];
    int stamp = 0;
    int que[NC];
};

Grid G;
int gSz = -1;
uint64_t gLandKey = 0;
bool gSdReady = false;

struct Opp {
    int id = 0, len = 0;
    int head = 0, tail = 0, target = 0;
    Dir dir = RIGHT;
    bool grows = false;    // 直行即吃
    bool canGrow = false;  // 任一转向可能吃 -> 尾格未必腾空
};

Opp opps[MAXP];
int nOpp = 0;
int8_t oidx[MAXP];
int myBody[MAXB];
int mbn = 0;
int nb[MAXB + 2];

// ---------- 静态地形与离岸距离场 ----------
void buildTerrain(const State& s) {
    int sz = s.size;
    if (sz < 1) sz = 1;
    if (sz > 100) sz = 100;
    gSz = sz;
    uint64_t key = 1469598103934665603ull;
    auto mix = [&key](uint64_t v) { key = (key ^ v) * 1099511628211ull; };
    mix(uint64_t(sz));
    int gw = sz + 2;
    for (int y = 0; y < gw; ++y)
        for (int x = 0; x < gw; ++x) {
            int b = 1;
            if (x >= 1 && y >= 1 && x <= sz && y <= sz) {
                int ry = y - 1, rx = x - 1;
                if (ry < (int)s.land.size() && rx < (int)s.land[ry].size() &&
                    s.land[ry][rx] == '1')
                    b = 0;
            }
            G.blocked[cl(x, y)] = (uint8_t)b;
            mix(uint64_t(b));
        }
    for (const Pos& w : s.walls) {
        if (w.x < -1 || w.y < -1 || w.x > sz + 1 || w.y > sz + 1) continue;
        G.blocked[gc(w)] = 1;
        mix(7);
    }
    mix(uint64_t(s.walls.size()) * 1315423911u);
    if (key == gLandKey && gSdReady) return;
    gLandKey = key;
    gSdReady = true;
    int hd = 0, tl = 0;
    for (int y = 0; y < gw; ++y)
        for (int x = 0; x < gw; ++x) {
            int c = cl(x, y);
            if (G.blocked[c]) {
                G.sd[c] = 0;
                G.que[tl++] = c;
            } else
                G.sd[c] = 3000;
        }
    while (hd < tl) {
        int c = G.que[hd++];
        int v = G.sd[c] + 1;
        if (v > 60) continue;
        for (int k = 0; k < 4; ++k) {
            int n = c + OFFS[k];
            if (n < 0 || n >= NC) continue;
            if (G.sd[n] > v) {
                G.sd[n] = int16_t(v);
                G.que[tl++] = n;
            }
        }
    }
}

// ---------- 每回合的占用、目标与威胁圈 ----------
void buildAgents(const State& s, int me) {
    int sz = gSz, gw = sz + 2;
    for (int y = 0; y < gw; ++y)
        for (int x = 0; x < gw; ++x) {
            int c = cl(x, y);
            G.occ[c] = -1;
            G.goal[c] = 0;
            G.rmask[c] = 0;
        }
    for (const Pos& q : s.food)
        if (inside(q.x, q.y, sz)) G.goal[gc(q)] |= 1;
    for (const Pos& q : s.neutral)
        if (inside(q.x, q.y, sz)) G.goal[gc(q)] |= 2;
    for (const Player& p : s.players) {
        if (p.id < 0 || p.id >= MAXP || !p.alive || p.body.empty()) continue;
        for (const Pos& q : p.body)
            if (inside(q.x, q.y, sz)) G.occ[gc(q)] = int8_t(p.id);
    }
    nOpp = 0;
    for (int i = 0; i < MAXP; ++i) oidx[i] = -1;
    for (const Player& p : s.players) {
        if (p.id < 0 || p.id >= MAXP || p.id == me) continue;
        if (!p.alive || p.body.empty()) continue;
        if (nOpp >= MAXP - 1) continue;
        Opp& o = opps[nOpp++];
        o.id = p.id;
        o.len = p.length();
        o.head = gc(p.body.front());
        o.tail = gc(p.body.back());
        o.dir = p.dir;
        o.target = gc(move(p.head(), p.dir));
        o.grows = o.target >= 0 && o.target < NC && G.goal[o.target] != 0;
        int hx0 = p.body.front().x, hy0 = p.body.front().y;
        o.canGrow = false;
        for (int k = 0; k < 4; ++k) {
            if (Dir(k) == opposite(p.dir)) continue;
            Pos t = move(Pos{hx0, hy0}, Dir(k));
            if (!inside(t.x, t.y, sz)) continue;
            int cc = gc(t);
            if (G.blocked[cc]) continue;
            if (G.goal[cc]) {
                o.canGrow = true;
                break;
            }
            if (G.occ[cc] == p.id && cc != o.tail) continue;  // 自身身体挡住该向
        }
        oidx[p.id] = int8_t(nOpp - 1);
    }
    for (int i = 0; i < nOpp; ++i) {
        const Opp& o = opps[i];
        int bit = 1 << i;
        int hx = o.head % STR - 1, hy = o.head / STR - 1;
        for (int k = 0; k < 4; ++k) {
            if (Dir(k) == opposite(o.dir)) continue;
            Pos np = move(Pos{hx, hy}, Dir(k));
            if (np.x < -1 || np.y < -1 || np.x > sz + 1 || np.y > sz + 1) continue;
            int n = gc(np);
            if (n < 0 || n >= NC || G.blocked[n] || G.occ[n] >= 0) continue;
            G.rmask[n] |= bit;
        }
    }
}

// 距离场: 海/石阻挡, 自身身体阻挡 (尾格可穿), 对手身体视为可通过
// out[0]=gd (任意补给), out[1]=gn (仅中立)
void buildGoalField(int16_t* out, int want) {
    int sz = gSz, gw = sz + 2;
    int hd = 0, tl = 0;
    int tail = mbn ? myBody[mbn - 1] : -1;
    for (int y = 0; y < gw; ++y)
        for (int x = 0; x < gw; ++x) {
            int c = cl(x, y);
            out[c] = 3000;
            if (G.blocked[c]) {
                out[c] = -1;
                continue;
            }
            if (want == 0 ? (G.goal[c] != 0) : (G.goal[c] & 2)) {
                out[c] = 0;
                G.que[tl++] = c;
            }
        }
    while (hd < tl) {
        int c = G.que[hd++];
        int v = out[c] + 1;
        if (v > 90) continue;
        for (int k = 0; k < 4; ++k) {
            int n = c + OFFS[k];
            if (n < 0 || n >= NC || out[n] != 3000) continue;
            if (G.occ[n] >= 0 && n != tail) continue;
            out[n] = int16_t(v);
            G.que[tl++] = n;
        }
    }
}

// 以 G.tag==tv 为临时障碍, 从 start 洪水填充; 若到达 target 置 gHit
int gHit = 0;
int flood(int start, int tv, int stopAt, int target = -1) {
    int st = ++G.stamp;
    int hd = 0, tl = 0, cnt = 0;
    G.mark[start] = st;
    G.que[tl++] = start;
    gHit = (start == target);
    while (hd < tl) {
        int c = G.que[hd++];
        ++cnt;
        if (cnt >= stopAt) return cnt;
        for (int k = 0; k < 4; ++k) {
            int n = c + OFFS[k];
            if (n < 0 || n >= NC || G.mark[n] == st) continue;
            if (G.blocked[n] || G.tag[n] == tv) continue;
            if (n == target) gHit = 1;
            G.mark[n] = st;
            G.que[tl++] = n;
        }
    }
    return cnt;
}

// 新身体的可达空间, 并把新尾格作为“可追回的活路”检测
int gTail = 0;
int bodySpace(int c, int nl, int tv) {
    for (int i = 1; i + 1 < nl; ++i) G.tag[nb[i]] = tv;
    int sp = flood(c, tv, FILL_STOP, nl > 1 ? nb[nl - 1] : -1);
    gTail = gHit;
    for (int i = 1; i + 1 < nl; ++i) G.tag[nb[i]] = 0;
    return sp;
}

void markOpponents(const State& s, int me, int tv, bool clear) {
    for (int i = 0; i < (int)s.players.size(); ++i) {
        if (i == me) continue;
        const Player& p = s.players[i];
        if (!p.alive || p.body.empty()) continue;
        int last = (int)p.body.size() - 1;
        for (int j = 0; j < (int)p.body.size(); ++j) {
            if (j == last) {
                int oi = (p.id >= 0 && p.id < MAXP) ? oidx[p.id] : -1;
                if (oi >= 0 && !opps[oi].canGrow) continue;  // 确定会腾出的尾格
            }
            Pos q = p.body[j];
            if (!inside(q.x, q.y, gSz)) continue;
            int cc = gc(q);
            G.tag[cc] = clear ? 0 : tv;
        }
    }
}

}  // namespace

Dir decide(const State& s) {
    const int me = s.me;
    if (me < 0 || me >= (int)s.players.size()) return RIGHT;
    const Player& mp = s.players[me];
    if (!mp.alive || mp.body.empty()) return mp.dir;

    buildTerrain(s);
    mbn = 0;
    for (int i = 0; i < mp.length() && mbn < MAXB; ++i) {
        if (!inside(mp.body[i].x, mp.body[i].y, gSz)) break;
        myBody[mbn++] = gc(mp.body[i]);
    }
    if (mbn == 0) return mp.dir;
    buildAgents(s, me);
    buildGoalField(G.gd, 0);
    buildGoalField(G.gn, 1);

    const int tailCell = myBody[mbn - 1];
    const int myLen = mbn;
    int aliveN = 0;
    for (const Player& p : s.players) if (p.alive && !p.body.empty()) ++aliveN;
    const bool crowd = aliveN >= CROWD_AT || (STRICT_DUEL && (int)s.players.size() <= 2);
    const int spFloor = crowd ? 2 : 1;
    const int tailAt = crowd ? TAIL_MIN : 99999;
    const int s2Floor = crowd ? 0 : -3;
    Dir bestDir = mp.dir;
    bool outTime = false;

    for (int pass = 0; pass < 2; ++pass) {
        float best = -1e18f;
        bool any = false;
        for (int k = 0; k < 4; ++k) {
            if (outTime) break;
            if (budget_left() < 1.5f && any) outTime = true;
            Dir d = Dir(k);
            if (d == opposite(mp.dir)) continue;
            Pos np = move(mp.head(), d);
            if (!inside(np.x, np.y, gSz)) continue;
            int c = gc(np);
            if (G.blocked[c]) continue;

            float sc = 0.f;
            bool dead = false;
            const bool grow = G.goal[c] != 0;

            // --- 撞身：腾尾后才判，旧头仍保留为障碍 ---
            if (G.occ[c] == me) {
                if (c != tailCell) dead = true;
            } else if (G.occ[c] >= 0) {
                int oi = (G.occ[c] < MAXP) ? oidx[G.occ[c]] : -1;
                if (oi < 0) dead = true;
                else if (c == opps[oi].tail) {
                    if (opps[oi].grows) dead = true;          // 直行必吃, 尾格保留
                    else if (opps[oi].canGrow) {
                        if (SOFT_HARD && pass == 0) dead = true;
                        else sc -= W_SOFT;                    // 可能转向吃 -> 尾格未必腾空
                    }
                } else
                    dead = true;
            }

            // --- 同格争抢：按移动前长度，唯一最长者存活 ---
            for (int i = 0; i < nOpp && !dead; ++i) {
                const Opp& o = opps[i];
                if (o.target < 0) continue;
                if (o.target == c) {
                    if (o.len >= myLen) dead = true;
                    else sc += W_KILL;
                    continue;
                }
                if (myLen > o.len + 1) {
                    int dd = abs((c % STR) - (o.target % STR)) +
                             abs((c / STR) - (o.target / STR));
                    if (dd <= 5) sc += W_HUNT * float(6 - dd);
                }
            }
            // --- 对手一步威胁圈（含未公开的转向） ---
            if (!dead && G.rmask[c]) {
                int bits = G.rmask[c], threat = 0, weak = 0;
                for (int i = 0; i < nOpp; ++i)
                    if (bits & (1 << i)) {
                        if (opps[i].len >= myLen) ++threat;
                        else ++weak;
                    }
                if (threat) {
                    if (RMASK_HARD && pass == 0) dead = true;
                    else sc -= W_REACH * float(threat);
                } else
                    sc += W_WEAK * float(weak);
            }
            if (dead) {
                if (pass == 1) sc -= DEAD_PEN;
                else continue;
            }

            // --- 移动后的新身体 ---
            int nl = 0;
            nb[nl++] = c;
            for (int i = 0; i < mbn && nl < MAXB; ++i) {
                if (i == mbn - 1 && !grow) continue;
                nb[nl++] = myBody[i];
            }
            int space = bodySpace(c, nl, 100 + pass);
            const int tailOk = gTail;
            int tv = 200 + pass;
            markOpponents(s, me, tv, false);
            int space2 = bodySpace(c, nl, tv);
            markOpponents(s, me, tv, true);

            // 硬约束: 不能把身体封死; 中长躯体必须仍能追到自己的尾巴
            if (space < nl + spFloor) {
                if (pass == 0 && HARD_SPACE) continue;
                sc -= 700.f;
            }
            if (S2_FLOOR && space2 < nl + S2_MARGIN + s2Floor) {
                if (pass == 0 && HARD_SPACE) continue;
                sc -= 400.f;
            }
            if (!tailOk && nl >= tailAt) {
                if (pass == 0 && HARD_SPACE) continue;
                sc -= 350.f;
            }
            int need = nl * NEED_MUL + NEED_ADD;
            if (space < need) sc -= P_TIGHT + P_TIGHT2 * float(need - space);
            sc += W_SPACE * float(space < SPACE_CAP ? space : SPACE_CAP);
            sc += W_SPACE2 * float(space2 < 90 ? space2 : 90);

            // --- 离岸 / 离石 ---
            int dv = G.sd[c] < 0 ? 0 : G.sd[c];
            if (dv <= 1) sc -= W_EDGE1;
            else if (dv == 2) sc -= W_EDGE2;

            // --- 补给冲刺 (名次按总人数结算, 成长是第一目标) ---
            int gdist = G.gd[c];
            if (gdist < 0 || gdist > 90) gdist = 90;
            sc -= W_GD * float(gdist);
            if (mp.hp <= 25) sc -= 2.0f * float(gdist);
            if (grow)
                sc += (G.goal[c] & 2) ? G_NEU : G_FOOD;
            else {
                int nd = G.gn[c];
                if (nd >= 0 && nd <= 14) sc -= 0.9f * float(nd);
            }

            if (s.turn > s.limit - 30) sc += 0.3f * float(space < SPACE_CAP ? space : SPACE_CAP);
            if (d == mp.dir) sc += W_STRAIGHT;

            if (!any || sc > best) { best = sc; bestDir = d; any = true; }
        }
        if (any && (pass == 0 || outTime)) break;
        if (outTime) break;
    }
    return bestDir;
}
