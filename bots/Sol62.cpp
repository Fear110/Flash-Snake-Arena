#include "snake.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace {
using snake::Dir;
using snake::Pos;
using snake::State;
using Clock = std::chrono::steady_clock;

constexpr int MaxCells = 102 * 102;
constexpr int MaxTeams = 8;
constexpr int MaxDepth = 10;
constexpr int Width = 19;
constexpr int MaxTargets = 16;
constexpr int Infinity = 30000;
constexpr float MinusInfinity = -1.0e6f;

struct Team {
    int head = 0, neck = 0, tail = 0, length = 0, hp = 0, dir = 0;
};

struct Choice {
    int pos = 0;
    float weight = 0.0f;
    bool possible = false, grows = false;
};

struct Forecast {
    int pos = 0, length = 0;
    float chance = 0.0f;
};

struct Target {
    int pos = 0;
    float priority = 0.0f;
};

struct Plan {
    std::array<uint16_t, MaxDepth + 1> path{};
    uint32_t eaten = 0;
    float gain = 0.0f, value = 0.0f;
    uint8_t grew = 0, hp = 100, dir = 0;
};

struct Lane {
    Plan first;
    std::array<Plan, Width> beam;
    int count = 0, lastDepth = 0, dir = 0, room = 0;
    float base = 0.0f, best = MinusInfinity;
};

// A reversible two-player simulation for local interactions. Other teams'
// current bodies remain obstacles until their earliest tail release.
class Combat {
    static constexpr int SearchDepth = 11;
    static constexpr int MaxWords = 18;

    struct Unit {
        uint16_t body[MaxCells + SearchDepth + 2]{};
        int begin = 0, end = 0, hp = 0, dir = 0;
        int head() const { return body[begin]; }
        int tail() const { return body[end - 1]; }
        int length() const { return end - begin; }
    };

    struct Action {
        int pos = 0, dir = 0;
        bool grow = false;
        float order = 0.0f;
    };

    struct Actions {
        std::array<Action, 3> moves{};
        int size = 0;
    };

    struct Undo {
        int hp[2], dir[2];
    };

    using Bits = std::array<uint64_t, MaxWords>;
    Unit units[2];
    int8_t occupied[MaxCells]{};
    uint8_t fodder[MaxCells]{};
    const uint8_t* land = nullptr;
    const uint8_t* degrees = nullptr;
    const uint16_t* nearestFood = nullptr;
    const int8_t* owners = nullptr;
    const uint16_t* releases = nullptr;
    int delta[4]{}, pair[2]{}, original[2]{};
    int stride = 0, words = 0, turns = 0, nodes = 0;
    bool duel = false, aborted = false;
    Bits groundBits{}, bodyBits{}, foodBits{};
    Clock::time_point until;

    static int weight(uint64_t v) {
        v -= (v >> 1) & 0x5555555555555555ull;
        v = (v & 0x3333333333333333ull) + ((v >> 2) & 0x3333333333333333ull);
        v = (v + (v >> 4)) & 0x0f0f0f0f0f0f0f0full;
        return int((v * 0x0101010101010101ull) >> 56);
    }

    static uint64_t bit(int pos) { return 1ull << (pos & 63); }

    uint64_t neighbors(const Bits& b, int i) const {
        const uint64_t here = b[i];
        const uint64_t before = i ? b[i - 1] : 0;
        const uint64_t after = i + 1 < words ? b[i + 1] : 0;
        return (here << 1) | (here >> 1) | (before >> 63) | (after << 63) |
               (here << stride) | (here >> stride) |
               (before >> (64 - stride)) | (after << (64 - stride));
    }

    std::array<float, 2> territory() const {
        Bits free{}, reach[2]{};
        for (int w = 0; w < words; ++w) free[w] = groundBits[w] & ~bodyBits[w];
        for (int i = 0; i < 2; ++i) {
            const int p = units[i].head();
            reach[i][p >> 6] = bit(p);
        }
        const int pref = units[0].length() - units[1].length();
        int count[2]{}, food[2]{}, shared = 0;
        for (int time = 1; time <= 8; ++time) {
            const int releaseBy = (time + 1) / 2;
            if (time % 2) for (const Unit& unit : units) if (unit.length() > releaseBy) {
                const int t = unit.body[unit.end - releaseBy];
                free[t >> 6] |= bit(t);
            }
            Bits next[2]{};
            uint64_t any = 0;
            for (int w = 0; w < words; ++w) {
                uint64_t a = neighbors(reach[0], w) & free[w];
                uint64_t b = neighbors(reach[1], w) & free[w];
                if (pref > 0) b &= ~a;
                if (pref < 0) a &= ~b;
                if (pref == 0) shared += weight(a & b);
                const uint64_t opened = a | b;
                any |= opened;
                free[w] &= ~opened;
                next[0][w] = a;
                next[1][w] = b;
                count[0] += weight(a);
                count[1] += weight(b);
                food[0] += weight(a & foodBits[w]);
                food[1] += weight(b & foodBits[w]);
            }
            if (!any) break;
            reach[0] = next[0];
            reach[1] = next[1];
        }
        std::array<float, 2> value{};
        for (int i = 0; i < 2; ++i) {
            const float area = count[i] - 0.5f * shared;
            const float need = std::min(27, units[i].length() + 5);
            const float shortage = std::max(0.0f, need - area);
            value[i] = 0.095f * area + 0.80f * food[i] - 0.46f * shortage;
        }
        return value;
    }

    bool externalBlock(int p, int time) const {
        return !land[p] || (owners[p] >= 0 && owners[p] != pair[0] &&
                           owners[p] != pair[1] && releases[p] > time);
    }

    Actions actions(int who, int time) const {
        Actions out;
        const Unit& u = units[who];
        const int h = u.head();
        for (int d = 0; d < 4; ++d) {
            if (d == ((u.dir + 2) & 3)) continue;
            const int p = h + delta[d];
            if (externalBlock(p, time)) continue;
            if (occupied[p] >= 0 && p != units[occupied[p]].tail()) continue;
            const bool grow = fodder[p] != 0;
            float order = (grow ? 3.9f : 0.0f) + 0.21f * degrees[p]
                          - 0.16f * std::min(int(nearestFood[p]), 15);
            if (occupied[p] == 1 - who) order -= 0.4f;
            int slot = out.size++;
            while (slot && out.moves[slot - 1].order < order) {
                out.moves[slot] = out.moves[slot - 1];
                --slot;
            }
            out.moves[slot] = Action{p, d, grow, order};
        }
        if (!out.size) {
            out.moves[out.size++] = Action{h + delta[u.dir], u.dir, false, 0.0f};
        }
        return out;
    }

    bool bodyCollision(int p, const Action actions[2]) const {
        const int who = occupied[p];
        return who >= 0 && (p != units[who].tail() || actions[who].grow);
    }

    void put(int p, int owner) {
        occupied[p] = owner;
        if (words) bodyBits[p >> 6] |= bit(p);
    }

    void clear(int p) {
        occupied[p] = -1;
        if (words) bodyBits[p >> 6] &= ~bit(p);
    }

    void eat(int p, bool restore) {
        fodder[p] = restore;
        if (words) foodBits[p >> 6] ^= bit(p);
    }

    void apply(const Action moves[2], Undo& prev) {
        for (int i = 0; i < 2; ++i) if (!moves[i].grow) {
            clear(units[i].tail());
            --units[i].end;
        }
        for (int i = 0; i < 2; ++i) {
            Unit& u = units[i];
            const Action& m = moves[i];
            prev.hp[i] = u.hp;
            prev.dir[i] = u.dir;
            u.dir = m.dir;
            u.body[--u.begin] = m.pos;
            put(m.pos, i);
            if (m.grow) eat(m.pos, false);
            u.hp = m.grow ? 100 : u.hp - 1;
        }
    }

    void undo(const Action moves[2], const Undo& prev) {
        for (int i = 0; i < 2; ++i) clear(units[i].head());
        for (int i = 0; i < 2; ++i) {
            Unit& u = units[i];
            ++u.begin;
            if (moves[i].grow) {
                eat(moves[i].pos, true);
            } else {
                ++u.end;
                put(u.tail(), i);
            }
            u.hp = prev.hp[i];
            u.dir = prev.dir[i];
        }
    }

    float evaluation(int time) const {
        const Unit& a = units[0];
        const Unit& b = units[1];
        const int ah = a.head(), bh = b.head(), lengthDiff = a.length() - b.length();
        const int dd = std::abs(ah / stride - bh / stride) + std::abs(ah % stride - bh % stride);
        float value = 6.25f * (a.length() - original[0]) - (duel ? 5.9f : 2.8f) * (b.length() - original[1]);
        value += 0.21f * (std::min(20, a.hp) - std::min(20, b.hp));
        value += 0.32f * (std::min(18, int(nearestFood[bh])) - std::min(18, int(nearestFood[ah])));
        if (lengthDiff < 0) value -= 0.66f * std::max(0, 7 - dd);
        if (lengthDiff > 0) value += (duel ? 0.60f : 0.22f) * std::max(0, 6 - dd);

        const Actions am = actions(0, time + 1), bm = actions(1, time + 1);
        int safe[2]{};
        for (int i = 0; i < am.size; ++i) {
            Action opts[2]{am.moves[i], bm.moves[0]};
            bool bad = externalBlock(opts[0].pos, time + 1) || bodyCollision(opts[0].pos, opts) ||
                       (a.hp <= 1 && !opts[0].grow);
            if (lengthDiff <= 0) for (int j = 0; j < bm.size; ++j) bad |= opts[0].pos == bm.moves[j].pos;
            safe[0] += !bad;
        }
        for (int j = 0; j < bm.size; ++j) {
            Action opts[2]{am.moves[0], bm.moves[j]};
            bool bad = externalBlock(opts[1].pos, time + 1) || bodyCollision(opts[1].pos, opts) ||
                       (b.hp <= 1 && !opts[1].grow);
            if (lengthDiff >= 0) for (int i = 0; i < am.size; ++i) bad |= am.moves[i].pos == opts[1].pos;
            safe[1] += !bad;
        }
        value += 1.13f * safe[0] - 0.86f * safe[1];
        if (!safe[0]) value -= 7.0f;
        if (!safe[1]) value += 5.4f;
        if (words) {
            const auto areas = territory();
            value += 1.36f * areas[0] - (duel ? 1.24f : 0.68f) * areas[1];
        }
        return value;
    }

    float pairValue(const Action& a, const Action& b, int time, int left, float lo, float hi) {
        const Action moves[2]{a, b};
        const int diff = units[0].length() - units[1].length();
        bool dead[2]{};
        for (int i = 0; i < 2; ++i) {
            const int p = moves[i].pos;
            dead[i] = externalBlock(p, time) || bodyCollision(p, moves) ||
                      (a.pos == b.pos && (i == 0 ? diff <= 0 : diff >= 0)) ||
                      (units[i].hp <= 1 && !moves[i].grow);
        }
        if (dead[0] && dead[1]) return duel ? -1.0f : -192.0f + 3.0f * time;
        if (dead[0]) return -220.0f + 3.0f * time;
        if (dead[1]) {
            return (duel ? 220.0f : 39.0f) - 2.0f * time + 2.0f * (units[0].length() - original[0]);
        }
        if (time == turns) {
            const int finalDiff = diff + int(a.grow) - int(b.grow);
            return finalDiff == 0 ? 0.0f : (finalDiff > 0 ? 120.0f : -120.0f);
        }
        Undo prev{};
        apply(moves, prev);
        const float v = left > 1 ? search(time + 1, left - 1, lo, hi) : evaluation(time);
        undo(moves, prev);
        return v;
    }

    float search(int time, int left, float lo, float hi) {
        if (((++nodes & 31) == 0 && Clock::now() >= until) || nodes >= 70000) {
            aborted = true;
            return 0.0f;
        }
        const Actions a = actions(0, time), b = actions(1, time);
        float best = -1000.0f;
        for (int i = 0; i < a.size; ++i) {
            float worst = 1000.0f;
            int first = 0;
            if (units[1].length() >= units[0].length()) {
                for (int j = 0; j < b.size; ++j) if (b.moves[j].pos == a.moves[i].pos) first = j;
            }
            for (int k = 0; k < b.size; ++k) {
                const int j = k == 0 ? first : (k <= first ? k - 1 : k);
                const float v = pairValue(a.moves[i], b.moves[j], time, left, lo, std::min(hi, worst));
                if (aborted) return 0.0f;
                worst = std::min(worst, v);
                if (worst <= lo) break;
            }
            best = std::max(best, worst);
            if (best >= hi) break;
            lo = std::max(lo, best);
        }
        return best;
    }

public:
    void start(const State& s, int foe, const uint8_t* g, const uint8_t* deg, const uint8_t* f,
               const uint16_t* near, const int8_t* own, const uint16_t* rel, int width,
               bool duelFight, Clock::time_point deadline) {
        land = g;
        degrees = deg;
        nearestFood = near;
        owners = own;
        releases = rel;
        stride = width;
        turns = s.limit - s.turn;
        const int cells = stride * stride;
        words = stride <= 33 ? (cells + 63) / 64 : 0;
        delta[0] = -stride;
        delta[1] = 1;
        delta[2] = stride;
        delta[3] = -1;
        pair[0] = s.me;
        pair[1] = foe;
        duel = duelFight;
        until = deadline;
        aborted = false;
        nodes = 0;
        std::fill_n(occupied, cells, -1);
        std::copy_n(f, cells, fodder);
        bodyBits.fill(0);
        groundBits.fill(0);
        foodBits.fill(0);
        if (words) for (int i = 0; i < cells; ++i) {
            const int w = i >> 6;
            if (!externalBlock(i, 3)) groundBits[w] |= bit(i);
            if (f[i]) foodBits[w] |= bit(i);
        }
        for (int i = 0; i < 2; ++i) {
            const auto& p = s.players[pair[i]];
            Unit& u = units[i];
            original[i] = p.length();
            u.begin = SearchDepth + 1;
            u.end = u.begin + p.length();
            u.hp = p.hp;
            u.dir = int(p.dir);
            for (int j = 0; j < p.length(); ++j) {
                const Pos at = p.body[j];
                const int a = (at.y + 1) * stride + at.x + 1;
                u.body[u.begin + j] = a;
                put(a, i);
            }
        }
    }

    bool runFocused(const Choice enemy[4], const bool active[4], float result[4], bool opening) {
        const Actions a = actions(0, 1), b = actions(1, 1);
        const int depthLimit = std::min(turns, opening ? 8 : (units[0].length() >= 16 ? 10 : 7));
        int order[3]{0, 1, 2}, threats[4]{};
        float prior[4]{};
        for (int i = 0; i < a.size; ++i) {
            const Action m = a.moves[i];
            prior[m.dir] = m.order * 0.42f;
            float sum = 0.0f, expected = 0.0f;
            for (int j = 0; j < b.size; ++j) {
                const float weight = 0.07f + enemy[b.moves[j].dir].weight;
                expected += weight * pairValue(m, b.moves[j], 1, 1, -1000.0f, 1000.0f);
                sum += weight;
                if (m.pos == b.moves[j].pos) threats[m.dir] = j;
            }
            prior[m.dir] += 0.31f * expected / sum;
            result[m.dir] = prior[m.dir];
        }
        bool completed = false;
        for (int depth = 2; depth <= depthLimit && Clock::now() < until; ++depth) {
            float values[4]{}, best = -1000.0f;
            int nextThreats[4]{};
            for (int i = 0; i < a.size && !aborted; ++i) {
                const Action act = a.moves[order[i]];
                if (!active[act.dir]) continue;
                float worst = 1000.0f;
                const float lo = depth >= 4 ? (best - prior[act.dir] - 14.0f) / 0.86f : -1000.0f;
                const int preferred = threats[act.dir];
                for (int k = 0; k < b.size && !aborted; ++k) {
                    const int j = k == 0 ? preferred : k <= preferred ? k - 1 : k;
                    const float v = pairValue(act, b.moves[j], 1, depth, lo, worst);
                    if (v < worst) {
                        worst = v;
                        nextThreats[act.dir] = j;
                    }
                    if (worst <= lo) break;
                }
                values[act.dir] = 0.86f * worst + prior[act.dir];
                best = std::max(best, 0.86f * worst + prior[act.dir]);
            }
            if (aborted) break;
            for (int i = 0; i < a.size; ++i) {
                const int d = a.moves[i].dir;
                result[d] = values[d];
                threats[d] = nextThreats[d];
            }
            std::sort(order, order + a.size, [&](int i, int j) {
                return result[a.moves[i].dir] > result[a.moves[j].dir];
            });
            completed = true;
        }
        if (completed) {
            float bestWorstCase = MinusInfinity;
            for (int i = 0; i < a.size; ++i) {
                const Action& act = a.moves[i];
                if (!active[act.dir]) continue;
                bestWorstCase = std::max(bestWorstCase, result[act.dir]);
            }
            if (bestWorstCase < -105.0f) {
                for (int i = 0; i < a.size; ++i) {
                    const Action act = a.moves[i];
                    if (!active[act.dir]) continue;
                    const float immediateMean = (prior[act.dir] - act.order * 0.42f) / 0.31f;
                    result[act.dir] = 0.57f * result[act.dir] + 0.43f * immediateMean;
                }
            }
        }

        return completed;
    }

    bool run(const Choice enemy[4], const bool active[4], float result[4], bool opening) {
        const Actions a = actions(0, 1), b = actions(1, 1);
        const int depthLimit = std::min(turns, opening ? 6 : 5);
        bool completed = false;
        for (int depth = 2; depth <= depthLimit && Clock::now() < until; ++depth) {
            float values[4]{};
            for (int i = 0; i < a.size && !aborted; ++i) {
                const Action& act = a.moves[i];
                if (!active[act.dir]) continue;
                float worst = 1000.0f, avg = 0.0f, sum = 0.0f;
                for (int j = 0; j < b.size && !aborted; ++j) {
                    const float v = pairValue(act, b.moves[j], 1, depth, -1000.0f, 1000.0f);
                    const float p = 0.10f + enemy[b.moves[j].dir].weight;
                    worst = std::min(worst, v);
                    avg += p * v;
                    sum += p;
                }
                values[act.dir] = 0.76f * worst + 0.24f * avg / std::max(0.01f, sum);
            }
            if (aborted) break;
            for (int d = 0; d < 4; ++d) result[d] = values[d];
            completed = true;
        }
        return completed;
    }
};


// Checks individual paths without putting an artificial cap on how many
// segments can move. Tail clocks advance only on non-growth steps.
class Escape {
    struct Space {
        int volume = 0, leaves = 0, release = Infinity, tailSlack = -Infinity, reach = 0;
    };

    struct Option {
        int pos = 0, dir = 0, grew = 0, hp = 0;
        float value = 0.0f;
        Space space;
    };

    const uint8_t* land = nullptr;
    const uint8_t* degree = nullptr;
    const uint16_t* releases = nullptr;
    const uint16_t* foodDistance = nullptr;
    const int8_t* owners = nullptr;
    int stride = 0, delta[4]{}, who = 0, length = 0, h = 0, direction = 0, health = 0;
    int passes = 0, visits = 0, deepest = 0, budget = 0, lookahead = 0, minimum = 0, remaining = 0;
    uint16_t own[MaxCells]{}, queue[130]{};
    uint8_t food[MaxCells]{}, depth[130]{}, growth[130]{};
    int stamp[MaxCells]{};
    Clock::time_point until;
    bool focused = false;

    bool enemyBody(int p, int t) const {
        return owners[p] >= 0 && owners[p] != who && releases[p] + (focused ? std::min(4, t / 5) : 0) > t;
    }

    bool legal(int p, int t, int grew, int hp) const {
        const bool eat = food[p] != 0;
        return land[p] && own[p] <= t - grew - eat && !enemyBody(p, t) && (hp > 1 || eat);
    }

    Space flood(int pos, int d, int t, int grew, int cap) {
        Space result;
        const int mark = ++visits, clock = t - grew;
        int end = 1;
        stamp[pos] = mark;
        queue[0] = pos;
        depth[0] = growth[0] = 0;
        for (int start = 0; start < end; ++start) {
            const int p = queue[start], travel = depth[start] + 1;
            const int extra = growth[start];
            result.reach = std::max(result.reach, travel - 1);
            int open = 0;
            for (int k = 0; k < 4; ++k) {
                if (start == 0 && k == ((d + 2) & 3)) continue;
                const int z = p + delta[k];
                if (!land[z] || stamp[z] == mark) continue;
                const int extraGrowth = extra + (food[z] != 0);
                const int rel = int(own[z]) - clock;
                if (rel > 1 || (rel == 1 && food[z])) {
                    result.release = std::min(result.release, rel);
                    const int slack = travel - extraGrowth - rel;
                    if (slack >= 0 && own[z] <= t + length)
                        result.tailSlack = std::max(slack, result.tailSlack);
                    continue;
                }
                if (enemyBody(z, t + 1)) {
                    result.release = std::min(result.release, int(releases[z]) - t);
                    continue;
                }
                ++open;
                if (end >= cap) {
                    result.volume = cap;
                    return result;
                }
                stamp[z] = mark;
                queue[end] = z;
                depth[end] = travel;
                growth[end] = extraGrowth;
                ++end;
            }
            if (!open) ++result.leaves;
        }
        result.volume = end;
        return result;
    }

    float shape(const Space& s, int len) const {
        const int target = std::min(113, std::max(26, len + 15));
        float v = (focused ? 0.087f : 0.065f) * std::min(target, s.volume) + (focused ? 0.063f : 0.046f) * s.reach;
        if (s.tailSlack >= 0) v += (focused ? 2.7f : 2.4f) + (focused ? 0.31f : 0.12f) * std::min(12, s.tailSlack);
        if (s.release > s.volume && s.volume <= len + 1) {
            v -= 8.0f + 0.22f * (len + 2 - s.volume);
        }
        return v;
    }

    bool search(const Option& here, int t, int trusted) {
        deepest = std::max(deepest, t);
        if (t >= lookahead) return true;
        if (++passes > budget || ((passes & 15) == 0 && Clock::now() >= until)) return false;
        const int len = length + here.grew;
        if (t >= minimum && here.hp >= 13 && (here.space.volume >= std::min(113, std::max(32, len + 23)) ||
            (here.space.tailSlack >= 3 && here.space.volume >= 10))) return true;
        if (here.space.volume + t <= deepest && here.space.volume <= len &&
            here.space.release > here.space.volume) return false;
        std::array<Option, 3> options;
        int count = 0;
        for (int nextDir = 0; nextDir < 4; ++nextDir) {
            if (nextDir == ((here.dir + 2) & 3)) continue;
            const int z = here.pos + delta[nextDir];
            if (!legal(z, t + 1, here.grew, here.hp)) continue;
            const bool eat = food[z] != 0;
            const int old = own[z];
            own[z] = t + 1 + length;
            food[z] = 0;
            const int g = here.grew + eat;
            const Space space = flood(z, nextDir, t + 1, g, std::min(113, std::max(32, len + 23)));
            const int hp = eat ? 100 : here.hp - 1;
            own[z] = old;
            food[z] = eat;
            float value = shape(space, len + eat) + 0.14f * degree[z];
            if (eat) value += here.hp < 25 ? 2.8f : 0.18f;
            if (here.hp <= 30) value -= 0.19f * std::min(18, int(foodDistance[z]));
            if (space.volume <= 1 && space.release > 1) value -= 14.0f;
            int slot = count++;
            while (slot && value > options[slot - 1].value) {
                options[slot] = options[slot - 1];
                --slot;
            }
            options[slot] = {z, nextDir, g, hp, value, space};
        }
        for (int i = 0; i < count; ++i) {
            const Option& child = options[i];
            if (i && (passes >= budget || (trusted >= 4 && child.space.volume < 3))) break;
            const int old = own[child.pos], item = food[child.pos];
            own[child.pos] = t + 1 + length;
            food[child.pos] = 0;
            const bool ok = search(child, t + 1, trusted + (i == 0));
            own[child.pos] = old;
            food[child.pos] = item;
            if (ok) return true;
        }
        return false;
    }

    float verify(const Plan& plan, int t, int tries) {
        int saved[MaxDepth + 1]{}, eaten[MaxDepth + 1]{};
        for (int i = 1; i <= t; ++i) {
            saved[i] = own[plan.path[i]];
            own[plan.path[i]] = i + length;
            eaten[i] = food[plan.path[i]];
            food[plan.path[i]] = 0;
        }
        const int p = plan.path[t];
        const int len = length + plan.grew;
        const Space space = flood(p, plan.dir, t, plan.grew, std::min(113, std::max(32, len + 23)));
        const Option opt{p, plan.dir, plan.grew, plan.hp, 0.0f, space};
        deepest = t;
        passes = 0;
        budget = tries;
        float score = shape(space, len);
        if (!search(opt, t, 0)) score -= 25.0f + 2.1f * (lookahead - deepest);
        for (int i = t; i >= 1; --i) {
            own[plan.path[i]] = saved[i];
            food[plan.path[i]] = eaten[i];
        }
        return score;
    }

public:
    void setup(int str, int actor, const Team& us, int turns, const uint8_t* g, const uint8_t* deg,
               const uint8_t* f, const uint16_t* nearest, const int8_t* o, const uint16_t* r,
               Clock::time_point deadline, bool focusedSafety = false) {
        focused = focusedSafety;
        land = g;
        degree = deg;
        releases = r;
        foodDistance = nearest;
        owners = o;
        stride = str;
        delta[0] = -stride;
        delta[1] = 1;
        delta[2] = stride;
        delta[3] = -1;
        who = actor;
        h = us.head;
        direction = us.dir;
        length = us.length;
        health = us.hp;
        remaining = turns;
        lookahead = std::min(remaining, 27 + std::min(21, length / 2));
        minimum = std::min(lookahead, focused ? 13 + std::min(8, length / 6) : 12);
        until = deadline;
        const int cells = stride * stride;
        std::copy_n(f, cells, food);
        for (int p = 0; p < cells; ++p) own[p] = owners[p] == who ? releases[p] : 0;
    }

    float rollout(int first, int attempt, const Target* goals, int goalCount,
                  const uint16_t distances[MaxTargets][MaxCells], const uint16_t rival[MaxCells],
                  int turns, float foodValue, uint32_t salt) {
        const int horizon = std::min(turns, 24 + std::min(length / 3, 13));
        const int cap = std::min(100, std::max(28, length + 15));
        uint16_t route[38]{}, saved[38]{};
        uint8_t eaten[38]{};
        int p = h, dir = direction, ate = 0, hp = health;
        int t = 0, squeeze = 0;
        bool stopped = false;
        float result = 0.0f, decay = 1.0f;
        Space final;
        uint32_t stream = salt + (attempt + 1) * 0x9e3779b9u;
        const auto noise = [&]() {
            stream ^= stream << 13;
            stream ^= stream >> 17;
            stream ^= stream << 5;
            return float(stream & 4095u) / 4095.0f;
        };
        const float roomScale = attempt % 4 == 0 ? 0.57f : attempt % 4 == 1 ? 0.83f :
                                attempt % 4 == 2 ? 0.40f : 0.60f;
        const float goalScale = attempt % 4 == 0 ? 1.8f : attempt % 4 == 1 ? 1.3f :
                                attempt % 4 == 2 ? 2.65f : 2.15f;
        for (t = 1; t <= horizon; ++t) {
            if ((t & 7) == 0 && Clock::now() >= until) { stopped = true; break; }
            Option best;
            best.value = MinusInfinity;
            for (int d = 0; d < 4; ++d) {
                if (d == ((dir + 2) & 3) || (t == 1 && d != first)) continue;
                const int z = p + delta[d];
                if (!legal(z, t, ate, hp)) continue;
                const int old = own[z];
                const int item = food[z];
                const bool grabs = item != 0;
                own[z] = t + length;
                food[z] = 0;
                const Space room = flood(z, d, t, ate + grabs, cap);
                float guide = 0.0f;
                for (int k = 0; k < goalCount; ++k) {
                    const int f = goals[k].pos, dist = distances[k][z];
                    if (!food[f] || dist >= 30 || dist > hp || dist + t > turns) continue;
                    float take = 6.2f / (2 + dist);
                    if (rival[f] + 1 < t + dist) take *= 0.78f;
                    guide = std::max(guide, take);
                }
                if (!ate && foodDistance[z] < Infinity && (guide < 0.20f || hp <= 42)) {
                    const float route = 6.8f / (2 + foodDistance[z]);
                    guide = std::max(guide, route) + (hp <= 42 ? 0.08f * (42 - hp) * route : 0.0f);
                }
                own[z] = old;
                food[z] = item;
                const float growBonus = grabs ? 4.9f + (hp < 27 ? 0.31f * (27 - hp) : 0.0f) : 0.0f;
                const float tight = room.volume <= length + ate + 1 && room.release > room.volume
                                    ? float(std::max(0, 21 - room.volume)) * 0.84f : 0.0f;
                const float jitter = attempt <= 3 ? 0.02f : 0.50f + 0.45f * (attempt % 5);
                float v = growBonus + roomScale * shape(room, length + ate + grabs) + goalScale * guide
                          - tight + 0.12f * degree[z] + noise() * jitter;
                if (rival[z] <= t && t <= 7 && degree[z] <= 2) v -= 0.60f;
                if (room.volume == 1 && room.release > 1 && t < turns) v -= 12.0f;
                if (v > best.value) best = {z, d, ate + grabs, grabs ? 100 : hp - 1, v, room};
            }
            if (best.value == MinusInfinity) {
                result -= 30.0f + 1.4f * (horizon - t);
                break;
            }
            const int z = best.pos;
            saved[t] = own[z];
            eaten[t] = food[z];
            route[t] = z;
            own[z] = t + length;
            food[z] = 0;
            if (best.grew > ate) {
                const float chance = rival[z] + 1 < t ? 0.61f : rival[z] <= t ? 0.81f : 1.0f;
                result += decay * (foodValue + 0.12f * std::max(0, 45 - hp)) * chance;
            }
            if (t < 12 && best.space.volume < std::min(24, length + ate) &&
                best.space.tailSlack < 3) ++squeeze;
            final = best.space;
            p = z;
            dir = best.dir;
            hp = best.hp;
            ate = best.grew;
            decay *= 0.91f;
        }
        const float quality = result + 0.32f * shape(final, length + ate) - 0.36f * squeeze
                             + 0.11f * std::max(0, hp - 65) - 0.33f * std::max(0, 25 - hp);
        while (--t >= 1) {
            own[route[t]] = saved[t];
            food[route[t]] = eaten[t];
        }
        return stopped ? MinusInfinity : quality;
    }

    float evaluate(const Plan& plan, int t, int tries) {
        if (t >= remaining) return 0.0f;
        return verify(plan, t, tries);
    }
};


class Player {
    int stride = 0, cells = 0, n = 0, me = 0, alive = 0, turn = 0, remaining = 0;
    int targetCount = 0, foodCount = 0, visitStamp = 0;
    int delta[4]{};
    Team teams[MaxTeams];
    Choice choices[MaxTeams][4];
    Forecast future[MaxTeams][12];
    int futureCount[MaxTeams]{};
    float growChance[MaxTeams]{};
    uint8_t ground[MaxCells]{}, degree[MaxCells]{}, food[MaxCells]{};
    int8_t owner[MaxCells]{}, targetIndex[MaxCells]{};
    uint16_t release[MaxCells]{}, coreDistance[MaxCells]{}, spurDepth[MaxCells]{};
    uint16_t eta[MaxTeams][MaxCells]{}, dist[MaxTargets][MaxCells]{}, nearest[MaxCells]{};
    uint16_t resources[MaxCells]{}, queue[MaxCells]{};
    int visited[MaxCells]{};
    unsigned int seen[MaxCells][4]{};
    unsigned int beamStamp = 0;
    int lastVisit[MaxCells]{};
    Target targets[MaxTargets]{};
    float discount[MaxDepth + 2]{};
    int rivalLead = 0;
    float bodyRisk[MaxCells][3]{};
    uint16_t rivalEta[MaxCells]{};
    Clock::time_point deadline;
    Combat combat;
    Escape escape;

    int index(Pos p) const { return (p.y + 1) * stride + p.x + 1; }

    // Peel dead-end trees so a food reward cannot disguise a one-way trap.
    void mapSpurs() {
        uint8_t coreDegree[MaxCells]{};
        std::copy_n(degree, cells, coreDegree);
        std::fill_n(coreDistance, cells, Infinity);
        std::fill_n(spurDepth, cells, 1);
        int end = 0;
        for (int p = 0; p < cells; ++p) if (ground[p] && coreDegree[p] < 2) queue[end++] = p;
        for (int start = 0; start < end; ++start) {
            const int p = queue[start];
            for (int d : delta) {
                const int z = p + d;
                if (!ground[z] || coreDegree[z] < 2) continue;
                spurDepth[z] = std::max(spurDepth[z], uint16_t(spurDepth[p] + 1));
                if (--coreDegree[z] == 1) queue[end++] = z;
            }
        }
        end = 0;
        for (int p = 0; p < cells; ++p) if (coreDegree[p] >= 2) {
            coreDistance[p] = 0;
            queue[end++] = p;
        }
        for (int start = 0; start < end; ++start) {
            const int p = queue[start];
            for (int d : delta) {
                const int z = p + d;
                if (!ground[z] || coreDistance[z] != Infinity) continue;
                coreDistance[z] = coreDistance[p] + 1;
                queue[end++] = z;
            }
        }
    }

    bool inSpur(int from, int to, int time) const {
        return coreDistance[to] > 0 && coreDistance[to] < Infinity &&
               coreDistance[to] > coreDistance[from] && remaining - time >= spurDepth[to];
    }


    void setup(const State& s) {
        if (stride != s.size + 2 || s.turn == 0) {
            stride = s.size + 2;
            cells = stride * stride;
            delta[0] = -stride;
            delta[1] = 1;
            delta[2] = stride;
            delta[3] = -1;
            std::fill_n(ground, cells, 0);
            std::fill_n(lastVisit, cells, -1000);
            for (int y = 0; y < s.size; ++y) {
                for (int x = 0; x < s.size; ++x) ground[index({x, y})] = s.is_land({x, y});
            }
            for (Pos p : s.walls) ground[index(p)] = 0;
            for (int p = stride + 1; p < cells - stride - 1; ++p) if (ground[p]) {
                degree[p] = 0;
                for (int d : delta) degree[p] += ground[p + d];
            }
            mapSpurs();
            discount[0] = 1.0f;
            for (int i = 1; i <= MaxDepth + 1; ++i) discount[i] = discount[i - 1] * 0.87f;
        }

        turn = s.turn;
        remaining = s.limit - turn;
        me = s.me;
        n = int(s.players.size());
        alive = 0;
        rivalLead = 0;
        foodCount = 0;
        targetCount = 0;
        std::fill_n(owner, cells, -1);
        std::fill_n(release, cells, 0);
        std::fill_n(food, cells, 0);
        std::fill_n(targetIndex, cells, -1);
        for (Pos p : s.food) {
            const int a = index(p);
            resources[foodCount++] = a;
            food[a] = 1;
        }
        for (Pos p : s.neutral) {
            const int a = index(p);
            resources[foodCount++] = a;
            food[a] = 2;
        }
        for (int i = 0; i < n; ++i) {
            Team& t = teams[i];
            t = Team{};
            const auto& p = s.players[i];
            if (!p.alive || p.body.empty()) continue;
            t.length = p.length();
            t.head = index(p.body.front());
            t.neck = p.length() >= 2 ? index(p.body[1]) : 0;
            t.tail = index(p.body.back());
            t.hp = p.hp;
            t.dir = int(p.dir);
            ++alive;
            for (int j = 0; j < t.length; ++j) {
                const int a = index(p.body[j]);
                owner[a] = i;
                release[a] = t.length - j;
            }
            if (i != me) rivalLead = std::max(rivalLead, t.length);
        }
        rivalLead -= teams[me].length;
        if (n == 2) {
            const float decay = teams[me].length <= 7 ? 0.80f : 0.87f;
            for (int i = 1; i <= MaxDepth + 1; ++i) discount[i] = discount[i - 1] * decay;
        }
        lastVisit[teams[me].head] = turn;
    }

    void foodDistances() {
        std::fill_n(nearest, cells, Infinity);
        for (int i = 0; i < foodCount; ++i) {
            const int a = resources[i];
            nearest[a] = 0;
            queue[i] = a;
        }
        int end = foodCount;
        for (int start = 0; start < end; ++start) {
            const int p = queue[start], at = nearest[p] + 1;
            for (int d : delta) {
                const int z = p + d;
                if (!ground[z] || nearest[z] != Infinity || release[z] > 3) continue;
                nearest[z] = at;
                queue[end++] = z;
            }
        }
    }

    bool freeFirst(int i, int d) const {
        const Team& t = teams[i];
        const int p = t.head + delta[d];
        return d != ((t.dir + 2) & 3) && ground[p] && release[p] <= 1;
    }

    float forecastWeight(int i, int p, int previous, int time) const {
        int exits = 0;
        for (int d : delta) {
            const int z = p + d;
            if (z != previous && ground[z] && release[z] <= time + 1) ++exits;
        }
        float w = 0.18f + 0.42f * exits + 2.9f / (1.0f + std::min(int(nearest[p]), 14));
        if (food[p]) w += teams[i].hp <= 18 ? 8.0f : 3.0f;
        if (exits == 0) w *= 0.12f;
        return w;
    }

    void forecast() {
        if (n == 2) for (int p = 0; p < cells; ++p) bodyRisk[p][1] = bodyRisk[p][2] = 0.0f;
        for (int i = 0; i < n; ++i) {
            growChance[i] = 0.0f;
            futureCount[i] = 0;
            for (int d = 0; d < 4; ++d) {
                Choice& c = choices[i][d];
                c = Choice{};
                if (!teams[i].length || d == ((teams[i].dir + 2) & 3)) continue;
                c.pos = teams[i].head + delta[d];
                c.grows = food[c.pos] != 0;
                c.possible = freeFirst(i, d);
                c.weight = c.possible ? forecastWeight(i, c.pos, teams[i].head, 1) : 0.015f;
                if (teams[i].hp == 1 && !c.grows) c.weight *= 0.05f;
            }
        }
        for (int i = 0; i < n; ++i) {
            float total = 0.0f;
            for (Choice& c : choices[i]) {
                if (c.possible) {
                    for (int j = 0; j < n; ++j) {
                        if (i == j || teams[j].length < teams[i].length) continue;
                        for (const Choice& o : choices[j]) if (o.possible && o.pos == c.pos) {
                            c.weight *= j == me ? 0.72f : 0.61f;
                        }
                    }
                }
                total += c.weight;
            }
            if (!total) continue;
            for (Choice& c : choices[i]) {
                c.weight /= total;
                if (c.grows) growChance[i] += c.weight;
                if (!c.possible || (teams[i].hp <= 1 && !c.grows)) continue;
                if (n == 2 && i != me) bodyRisk[c.pos][1] += c.weight;
                float weights[4]{};
                float sum = 0.0f;
                for (int d = 0; d < 4; ++d) {
                    const int z = c.pos + delta[d];
                    const int delay = owner[z] == i && c.grows;
                    if (z == teams[i].head || !ground[z] || release[z] + delay > 2) continue;
                    weights[d] = forecastWeight(i, z, c.pos, 2);
                    sum += weights[d];
                }
                if (sum <= 0.0f) continue;
                for (int d = 0; d < 4; ++d) if (weights[d] > 0.0f) {
                    const int z = c.pos + delta[d];
                    const float chance = c.weight * weights[d] / sum;
                    future[i][futureCount[i]++] = Forecast{z, teams[i].length + int(c.grows), chance};
                    if (n == 2 && i != me) bodyRisk[z][2] += chance;
                }
            }
        }
    }

    void arrival(int i) {
        auto* e = eta[i];
        std::fill_n(e, cells, Infinity);
        const int h = teams[i].head;
        e[h] = 0;
        queue[0] = h;
        int end = 1;
        const int cap = cells <= 1800 ? 55 : 47;
        for (int start = 0; start < end; ++start) {
            const int p = queue[start], t = e[p] + 1;
            if (t > cap) break;
            for (int d : delta) {
                const int z = p + d;
                if (!ground[z] || e[z] != Infinity || release[z] > t) continue;
                if (t == 1 && (z == teams[i].neck || z == h + delta[(teams[i].dir + 2) & 3])) continue;
                e[z] = t;
                queue[end++] = z;
            }
        }
    }

    int manhattan(int a, int b) const {
        return std::abs(a / stride - b / stride) + std::abs(a % stride - b % stride);
    }

    void prepareTargets() {
        for (int i = 0; i < n; ++i) if (teams[i].length) arrival(i);
        const Team& us = teams[me];
        const int maxTargets = cells <= 1400 ? MaxTargets : 10;
        for (int i = 0; i < foodCount; ++i) {
            const int a = resources[i];
            const int ours = eta[me][a] == Infinity ? manhattan(us.head, a) + 8 : eta[me][a];
            float p = float(ours);
            for (int j = 0; j < n; ++j) {
                if (j == me || !teams[j].length || eta[j][a] == Infinity) continue;
                const int adv = ours - int(eta[j][a]);
                if (adv >= 0) p += adv > 4 ? 0.70f : 0.25f * adv + 0.20f;
                if (adv == 0 && teams[j].length >= us.length) p += 0.85f;
            }
            p += 0.20f * (4 - degree[a]);
            if (targetCount == maxTargets && p >= targets[maxTargets - 1].priority) continue;
            int k = std::min(targetCount, maxTargets - 1);
            while (k && p < targets[k - 1].priority) {
                targets[k] = targets[k - 1];
                --k;
            }
            targets[k] = {a, p};
            targetCount = std::min(targetCount + 1, maxTargets);
        }
        for (int k = 0; k < targetCount; ++k) {
            const int a = targets[k].pos;
            targetIndex[a] = k;
            auto* dd = dist[k];
            std::fill_n(dd, cells, Infinity);
            dd[a] = 0;
            queue[0] = a;
            int end = 1;
            const int cap = cells <= 1400 ? 24 : 20;
            for (int start = 0; start < end; ++start) {
                const int p = queue[start], at = dd[p] + 1;
                if (at > cap) break;
                for (int d : delta) {
                    const int z = p + d;
                    if (!ground[z] || dd[z] != Infinity || release[z] > 3) continue;
                    dd[z] = at;
                    queue[end++] = z;
                }
            }
        }
    }

    float foodChance(int p, int time, int length) const {
        float chance = 1.0f;
        for (int j = 0; j < n; ++j) {
            if (j == me || !teams[j].length) continue;
            const int a = eta[j][p];
            if (a > time) continue;
            if (a == time) chance *= teams[j].length >= length ? 0.72f : 0.95f;
            else if (time - a <= 2) chance *= a <= 3 ? 0.72f : 0.89f;
            else chance *= a <= 3 ? 0.65f : 0.84f;
        }
        return chance;
    }

    float resourceValue(int p, int time, int length, int hp) const {
        if (!food[p]) return 0.0f;
        const float urgency = hp > 40 ? 0.0f : (40 - hp) * 0.20f;
        const float base = n == 2 && rivalLead <= -2 && length >= 11 ? 8.2f : n == 2 ? 12.7f : 9.0f;
        const float value = base + urgency + (rivalLead > 0 && remaining < 45 ? (n == 2 ? 2.1f : 1.7f) : 0.0f);
        const float chance = time == 1 ? 1.0f : foodChance(p, time, length);
        return discount[time - 1] * value * chance;
    }

    float immediate(int p) const {
        float lose = 0.0f, beat = 0.0f;
        bool contested = false;
        for (int i = 0; i < n; ++i) {
            if (i == me || !teams[i].length) continue;
            for (const Choice& c : choices[i]) if (c.possible && c.pos == p) {
                if (teams[i].length >= teams[me].length) {
                    contested = true;
                    lose += c.weight;
                } else {
                    beat += c.weight;
                }
            }
        }
        float value = (alive == 2 ? 8.5f : 3.0f) * std::min(1.0f, beat);
        if (inSpur(teams[me].head, p, 1)) value -= 74.0f;
        if (contested) value -= 40.0f + 135.0f * std::min(1.0f, lose);
        if (owner[p] >= 0 && owner[p] != me && growChance[owner[p]] > 0.015f)
            value -= 22.0f + 135.0f * growChance[owner[p]];
        return value;
    }

    float approaching(int p, int time, int length) const {
        const float shadow = n == 2 && time <= 4 ? (time == 2 ? 11.8f : 4.4f) *
            std::min(1.0f, (time >= 3 ? bodyRisk[p][2] : 0.0f) + (time <= 3 ? bodyRisk[p][1] : 0.0f)) : 0.0f;
        if (time == 2) {
            float risk = 0.0f;
            for (int j = 0; j < n; ++j) if (j != me) {
                for (int k = 0; k < futureCount[j]; ++k) {
                    const Forecast& f = future[j][k];
                    if (f.pos == p && f.length >= length) risk += f.chance;
                }
            }
            return 8.0f * std::min(risk, 1.0f) + shadow;
        }
        float risk = 0.0f;
        for (int j = 0; j < n; ++j) {
            if (j == me || !teams[j].length || teams[j].length + (time >= 4) < length) continue;
            const int adv = time - int(eta[j][p]);
            if (adv >= 0) risk = std::max(risk, adv == 0 ? 1.25f : adv <= 2 ? 0.72f : 0.24f);
        }
        return 0.36f * risk * discount[time - 2] + shadow;
    }

    float guide(const Plan& plan, int at, int depth) const {
        if (depth >= remaining) return 0.0f;
        float best = 0.0f, second = 0.0f;
        const int hp = plan.hp;
        const int length = teams[me].length + plan.grew;
        for (int k = 0; k < targetCount; ++k) {
            if (plan.eaten & (1u << k)) continue;
            const int p = targets[k].pos;
            int d = dist[k][at];
            if (d == Infinity) {
                if (eta[me][p] == Infinity && cells < 1500) continue;
                d = manhattan(at, p) + 7;
            }
            if (d <= 0 || d > remaining - depth || d > hp) continue;
            float v = 8.0f / (1.0f + 0.24f * d);
            if (hp <= 30) v *= 1.0f + 0.030f * (30 - hp);
            v *= foodChance(p, depth + d, length);
            if (v > best) {
                second = best;
                best = v;
            } else if (v > second) {
                second = v;
            }
        }
        return discount[depth] * (best + 0.24f * second);
    }

    bool available(const Plan& plan, int depth, int p, bool& grows) const {
        if (!ground[p]) return false;
        const int time = depth + 1;
        grows = food[p] != 0;
        const int k = targetIndex[p];
        if (grows && k >= 0 && (plan.eaten & (1u << k))) grows = false;
        const int len = teams[me].length + plan.grew;
        const int growDelay = plan.grew + grows;
        if (release[p]) {
            if (owner[p] == me) {
                if (release[p] + growDelay > time) return false;
            } else {
                const int delay = (time > 1 && growChance[owner[p]] > (n == 2 ? 0.36f : 0.66f)) +
                                  (n == 2 && time >= 5) + (n == 2 && time >= 8);
                if (release[p] + delay > time) return false;
            }
        }
        for (int k = depth; k >= std::max(1, time - len - int(grows) + 1); --k)
            if (plan.path[k] == p) return false;
        if (grows && targetIndex[p] < 0) {
            for (int k = 1; k < depth; ++k) if (plan.path[k] == p) grows = false;
        }
        return plan.hp > 1 || grows;
    }

    int area(const Plan& plan, int depth, int cap, bool dynamic) {
        const int stamp = ++visitStamp;
        const int first = plan.path[depth], len = teams[me].length + plan.grew;
        queue[0] = first;
        visited[first] = stamp;
        if (!dynamic) {
            for (int k = std::max(1, depth - len + 1); k < depth; ++k) visited[plan.path[k]] = stamp;
        }
        int end = 1;
        uint16_t distance[120]{};
        for (int start = 0; start < end; ++start) {
            const int p = queue[start], dt = distance[start] + 1;
            for (int d : delta) {
                const int z = p + d;
                if (!ground[z] || visited[z] == stamp) continue;
                const int t = depth + (dynamic ? dt : 1);
                if (release[z] && release[z] + (owner[z] == me ? plan.grew : 0) > t) continue;
                if (dynamic) {
                    bool blocked = false;
                    for (int k = std::max(1, depth + dt - len + 1); k <= depth; ++k) {
                        if (plan.path[k] == z) { blocked = true; break; }
                    }
                    if (blocked) continue;
                }
                if (end == cap) return cap;
                visited[z] = stamp;
                distance[end] = dt;
                queue[end++] = z;
            }
        }
        return end;
    }

    float safeTerritory(const Plan& plan, int depth, int cap) {
        const int mark = ++visitStamp, startPos = plan.path[depth];
        const int length = teams[me].length + plan.grew;
        queue[0] = startPos;
        visited[startPos] = mark;
        for (int i = std::max(1, depth - length + 1); i < depth; ++i) visited[plan.path[i]] = mark;
        uint16_t hops[92]{};
        int end = 1, localFood = 0, depthReached = 0;
        for (int k = 0; k < end; ++k) {
            const int p = queue[k];
            const int age = hops[k] + 1, t = depth + age;
            if (food[p] && p != startPos) ++localFood;
            depthReached = std::max(depthReached, age);
            for (int d = 0; d < 4; ++d) {
                if (k == 0 && d == ((plan.dir + 2) & 3)) continue;
                const int z = p + delta[d];
                if (!ground[z] || visited[z] == mark) continue;
                if (release[z] && release[z] + (owner[z] == me ? plan.grew : 0) > t) continue;
                bool threatened = false;
                for (int j = 0; j < n; ++j) if (j != me && teams[j].length) {
                    const int rival = eta[j][z];
                    const int leverage = teams[j].length >= length ? 0 : 1;
                    if (rival + leverage < t + int(alive == 2)) { threatened = true; break; }
                }
                if (threatened) continue;
                if (end >= cap) return 0.30f * cap + 0.39f * depthReached + 1.85f * localFood;
                visited[z] = mark;
                hops[end] = age;
                queue[end++] = z;
            }
        }
        const float shortage = float(cap - end) / cap;
        return 0.30f * end + 0.39f * depthReached + 1.85f * localFood - 11.0f * shortage * shortage;
    }


    float roomValue(const Plan& plan, int depth, int& stat) {
        const int len = teams[me].length + plan.grew;
        const int wanted = std::min(105, std::max(20, len + 12));
        stat = area(plan, depth, wanted, false);
        if (stat >= wanted) return 0.5f;
        const int moving = area(plan, depth, wanted, true);
        const float lack = 1.0f - float(moving) / wanted;
        const float hard = 1.0f - float(stat) / wanted;
        return 0.5f - 12.0f * lack * lack - 2.6f * hard * hard;
    }

    bool step(const Plan& source, int depth, int d, Plan& dest) const {
        const int p = source.path[depth] + delta[d];
        bool grows = false;
        if (!available(source, depth, p, grows)) return false;
        const int t = depth + 1;
        dest = source;
        dest.dir = d;
        dest.path[t] = p;
        if (grows) {
            dest.gain += resourceValue(p, t, teams[me].length + source.grew, source.hp);
            ++dest.grew;
            dest.hp = 100;
            if (targetIndex[p] >= 0) dest.eaten |= 1u << targetIndex[p];
        } else {
            --dest.hp;
        }
        if (t > 1) {
            dest.gain -= approaching(p, t, teams[me].length + source.grew);
            if (inSpur(source.path[depth], p, t)) dest.gain -= 34.0f * discount[t - 1];
        }
        int exits = 0;
        for (int k = 0; k < 4; ++k) {
            bool g;
            if (k != ((d + 2) & 3) && available(dest, t, p + delta[k], g)) ++exits;
        }
        const float mobility = 0.17f * exits + 0.035f * degree[p];
        const float familiarity = turn - lastVisit[p] < std::max(10, teams[me].length / 2) ? -0.14f : 0.0f;
        dest.value = dest.gain + guide(dest, p, t) + mobility + familiarity;
        if (!exits && t < remaining) dest.value -= 20.0f;
        return true;
    }

    // Roll out alternative food and space preferences on the roomier four-seat field.
    Dir chooseSampled(const State& s, const bool active[4], int fallback, Clock::time_point started) {
        for (int p = 0; p < cells; ++p) {
            rivalEta[p] = Infinity;
            for (int j = 0; j < n; ++j) if (j != me && teams[j].length)
                rivalEta[p] = std::min(rivalEta[p], eta[j][p]);
        }
        const Team& us = teams[me];
        const auto end = started + std::chrono::microseconds(s.turn == 0 ? 65000 : 6570);
        const auto rollEnd = started + std::chrono::microseconds(s.turn == 0 ? 35000 : 2850);
        escape.setup(stride, me, us, remaining, ground, degree, food, nearest, owner, release, rollEnd);
        float top[4] = {MinusInfinity, MinusInfinity, MinusInfinity, MinusInfinity};
        float next[4] = {MinusInfinity, MinusInfinity, MinusInfinity, MinusInfinity};
        const float reward = alive == 2 && rivalLead <= -4 && us.length >= 17 ? 7.5f :
                             alive >= 5 ? 12.2f : 11.5f;
        for (int trial = 0; trial < (s.turn == 0 ? 45 : 16); ++trial) {
            if (Clock::now() >= rollEnd) break;
            float q[4]{};
            for (int d = 0; d < 4; ++d) if (active[d]) {
                q[d] = escape.rollout(d, trial, targets, targetCount, dist, rivalEta, remaining,
                                      reward, uint32_t(us.head * 131 + turn * 17));
            }
            if (Clock::now() >= rollEnd) break;
            for (int d = 0; d < 4; ++d) if (active[d]) {
                if (q[d] > top[d]) { next[d] = top[d]; top[d] = q[d]; }
                else if (q[d] > next[d]) next[d] = q[d];
            }
        }
        const int threshold = alive == 2 ? 13 : 8;
        int foe = -1, distance = Infinity;
        for (int i = 0; i < n; ++i) if (i != me && teams[i].length) {
            const int d = manhattan(us.head, teams[i].head);
            if (d < distance || (d == distance && teams[i].length > teams[foe].length)) {
                foe = i;
                distance = d;
            }
        }
        float tactic[4]{};
        if (foe >= 0 && distance <= threshold && remaining > 1 && Clock::now() < end) {
            combat.start(s, foe, ground, degree, food, nearest, owner, release, stride, alive == 2, end);
            if (n == 2) combat.runFocused(choices[foe], active, tactic, s.turn == 0);
            else combat.run(choices[foe], active, tactic, s.turn == 0);
        }
        float best = MinusInfinity;
        for (int d = 0; d < 4; ++d) if (active[d]) {
            Plan initial, child;
            initial.path[0] = us.head;
            initial.hp = us.hp;
            initial.dir = us.dir;
            step(initial, 0, d, child);
            int room;
            const float shape = roomValue(child, 1, room);
            const float plan = next[d] > -1e5f ? 0.84f * top[d] + 0.16f * next[d] :
                               top[d] > -1e5f ? top[d] : child.value + shape;
            const float q = plan + child.value * 0.29f + 1.24f * shape + immediate(child.path[1]) +
                            (alive == 2 ? 1.27f : 0.94f) * tactic[d];
            if (q > best) { best = q; fallback = d; }
        }
        return Dir(fallback);
    }


    Dir lastTurn(const Team& us, int fallback) const {
        struct Terminal {
            const Player& bot;
            int positions[MaxTeams]{};
            bool grows[MaxTeams]{};
            float value = 0.0f, worst = 1.0f;

            explicit Terminal(const Player& p) : bot(p) {}

            void evaluate(float weight) {
                bool survives[MaxTeams]{};
                for (int i = 0; i < bot.n; ++i) {
                    const Team& t = bot.teams[i];
                    if (!t.length) continue;
                    const int z = positions[i];
                    if (!bot.ground[z]) continue;
                    if (bot.release[z] > 1 || (bot.release[z] == 1 && grows[bot.owner[z]])) continue;
                    bool collision = false;
                    for (int j = 0; j < bot.n; ++j) {
                        if (j != i && bot.teams[j].length >= t.length && positions[j] == z) {
                            collision = true;
                            break;
                        }
                    }
                    survives[i] = !collision && (t.hp > 1 || grows[i]);
                }
                float v = 0.0f;
                for (int i = 0; i < bot.n; ++i) if (i != bot.me) {
                    if (!bot.teams[i].length) {
                        v += 1.0f;
                    } else if (survives[bot.me] != survives[i]) {
                        v += survives[bot.me];
                    } else if (!survives[bot.me]) {
                        v += 0.5f;
                    } else {
                        const int us = bot.teams[bot.me].length + grows[bot.me];
                        const int them = bot.teams[i].length + grows[i];
                        v += us > them ? 1.0f : us == them ? 0.5f : 0.0f;
                    }
                }
                const float share = v / (bot.n - 1);
                value += weight * share;
                worst = std::min(worst, share);
            }

            void visit(int i, float weight) {
                if (i == bot.n) {
                    evaluate(weight);
                    return;
                }
                const Team& t = bot.teams[i];
                if (i == bot.me || !t.length) {
                    visit(i + 1, weight);
                    return;
                }
                for (int d = 0; d < 4; ++d) {
                    const Choice& c = bot.choices[i][d];
                    if (d == ((t.dir + 2) & 3) || c.weight <= 0.0f) continue;
                    positions[i] = c.pos;
                    grows[i] = c.grows;
                    visit(i + 1, weight * c.weight);
                }
            }
        };
        float best = MinusInfinity;
        for (int d = 0; d < 4; ++d) {
            if (d == ((us.dir + 2) & 3)) continue;
            Terminal sim(*this);
            sim.positions[me] = us.head + delta[d];
            sim.grows[me] = food[sim.positions[me]] != 0;
            sim.visit(0, 1.0f);
            const float score = sim.value + 0.14f * sim.worst + 0.002f * (d == us.dir);
            if (score > best) { best = score; fallback = d; }
        }
        return Dir(fallback);
    }


public:
    Dir choose(const State& s) {
        const auto started = Clock::now();
        const bool crowdedMatch = s.players.size() >= 8;
        const auto stop = started + std::chrono::microseconds(
            s.turn == 0 ? (crowdedMatch ? 38000 : 62000) : (crowdedMatch ? 5750 : 7200));
        deadline = started + std::chrono::microseconds(s.turn == 0 ? 15000 : 2500);
        setup(s);
        const Team& us = teams[me];
        int fallback = us.dir;
        if (!us.length || remaining <= 0) return Dir(fallback);
        bool active[4]{};
        int legal = 0;
        for (int d = 0; d < 4; ++d) if (freeFirst(me, d) && (us.hp > 1 || food[us.head + delta[d]])) {
            active[d] = true;
            ++legal;
            fallback = d;
        }
        if (legal == 1 && remaining != 1) return Dir(fallback);

        foodDistances();
        forecast();
        // With one move left, compare ranks for every joint order.
        if (remaining == 1) return lastTurn(us, fallback);
        if (!legal) {
            float best = MinusInfinity;
            for (int d = 0; d < 4; ++d) {
                if (!freeFirst(me, d)) continue;
                const int z = us.head + delta[d];
                float tie = 0.0f;
                for (int j = 0; j < n; ++j) if (j != me && teams[j].length <= us.length)
                    for (const Choice& c : choices[j]) if (c.possible && c.pos == z) tie += c.weight;
                if (tie > best) { best = tie; fallback = d; }
            }
            return Dir(fallback);
        }

        int foe = -1, distance = Infinity;
        for (int i = 0; i < n; ++i) if (i != me && teams[i].length) {
            const int d = manhattan(us.head, teams[i].head);
            if (d < distance || (d == distance && teams[i].length > teams[foe].length)) {
                foe = i;
                distance = d;
            }
        }

        prepareTargets();
        if (n == 4) return chooseSampled(s, active, fallback, started);
        const bool holdLead = n == 2 && rivalLead <= -2 && us.length >= 11;
        Plan initial;
        initial.path[0] = us.head;
        initial.hp = us.hp;
        initial.dir = us.dir;
        Lane lanes[3];
        int len = 0;
        for (int d = 0; d < 4; ++d) {
            if (!freeFirst(me, d) || (us.hp <= 1 && !food[us.head + delta[d]])) continue;
            Lane& lane = lanes[len++];
            lane.dir = d;
            lane.count = 1;
            lane.lastDepth = 1;
            step(initial, 0, d, lane.beam[0]);
            lane.first = lane.beam[0];
            lane.base = immediate(lane.beam[0].path[1]) + 0.035f * (d == us.dir);
            lane.base += (holdLead ? 1.2f : 0.8f) * roomValue(lane.beam[0], 1, lane.room);
            if (n == 2 && distance <= 19) {
                const int cap = std::min(31, std::max(13, us.length / 2 + 6));
                const float safety = 0.87f + (rivalLead >= 0 ? 0.43f : 0.0f);
                lane.base += safety * safeTerritory(lane.beam[0], 1, cap);
            }
            lane.best = lane.base + lane.beam[0].value;
        }

        int lastDepth = 1;
        std::array<Plan, 3 * Width> next;
        const int maxDepth = std::min(remaining, MaxDepth);
        int width = cells <= 1400 ? Width : Width - 5;
        for (int depth = 1; depth < maxDepth; ++depth) {
            if (Clock::now() >= deadline) break;
            bool any = false;
            for (int i = 0; i < len; ++i) {
                Lane& lane = lanes[i];
                int count = 0;
                for (int k = 0; k < lane.count; ++k) {
                    const Plan& parent = lane.beam[k];
                    for (int d = 0; d < 4; ++d) {
                        if (d == ((parent.dir + 2) & 3)) continue;
                        if (step(parent, depth, d, next[count])) ++count;
                    }
                }
                lane.count = 0;
                if (!count) continue;
                any = true;
                std::sort(next.begin(), next.begin() + count, [](const Plan& a, const Plan& b) {
                    return a.value > b.value;
                });
                beamStamp += 3;
                for (int k = 0; k < count && lane.count < width; ++k) {
                    unsigned int& mark = seen[next[k].path[depth + 1]][next[k].dir];
                    if (mark < beamStamp) mark = beamStamp;
                    if (mark >= beamStamp + 2) continue;
                    ++mark;
                    lane.beam[lane.count++] = next[k];
                }
                lane.lastDepth = depth + 1;
                lane.best = lane.base + lane.beam[0].value;
            }
            if (any) lastDepth = depth + 1;
            else break;
        }
        float tactic[4]{};
        if (foe >= 0 && distance <= (alive == 2 ? 12 : 8) && remaining > 1 && Clock::now() < stop) {
            const auto fightStop = stop - std::chrono::microseconds(crowdedMatch ? 0 : 1700);
            combat.start(s, foe, ground, degree, food, nearest, owner, release, stride, alive == 2, fightStop);
            if (n == 2) combat.runFocused(choices[foe], active, tactic, s.turn == 0);
            else combat.run(choices[foe], active, tactic, s.turn == 0);
        }
        if (!crowdedMatch) escape.setup(stride, me, us, remaining, ground, degree, food, nearest, owner, release, stop, n == 2);
        float best = MinusInfinity;
        for (int i = 0; i < len; ++i) {
            Lane& lane = lanes[i];
            float score = lane.best;
            if (lane.lastDepth < lastDepth) {
                score -= 16.0f + 4.0f * (lastDepth - lane.lastDepth);
            } else if (lastDepth < remaining && lane.count) {
                score = MinusInfinity;
                for (int k = 0; k < std::min(crowdedMatch ? 4 : 6, lane.count); ++k) {
                    int room;
                    const float shape = roomValue(lane.beam[k], lastDepth, room);
                    const float reserve = crowdedMatch ? 0.0f :
                        (Clock::now() < stop ? escape.evaluate(lane.beam[k], lastDepth, k == 0 ? 105 : 50) : -1.0f);
                    score = std::max(score, lane.base + lane.beam[k].value + (crowdedMatch ? 0.95f : 0.80f) * shape + (holdLead ? 1.04f : 0.75f) * reserve);
                }
            }
            if (!crowdedMatch && lastDepth < remaining && lane.room < us.length + 13 && Clock::now() < stop) {
                score += (holdLead ? 1.12f : 0.68f) * escape.evaluate(lane.first, 1, holdLead ? 145 : 110);
            }
            score += (crowdedMatch ? (alive == 2 ? 1.35f : 1.15f) : (holdLead ? 0.84f : 1.12f)) * tactic[lane.dir];
            if (score > best) { best = score; fallback = lane.dir; }
        }
        return Dir(fallback);
    }
};
} // namespace

snake::Dir decide(const snake::State& s) {
    static Player player;
    return player.choose(s);
}
