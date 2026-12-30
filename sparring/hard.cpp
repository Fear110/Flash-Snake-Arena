#include "snake.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace {
using namespace snake;
using Clock = std::chrono::steady_clock;
constexpr int horizon = 24;
constexpr int width = 18;
constexpr int infinity = 30000;
constexpr float loss = -10000.0f;

struct Square {
    std::array<int, 4> next{};
    int home = 0;
    int alien = 0;
    int threat = 0;
    int tail = -1;
    int enemyDistance = infinity;
    std::array<int, 4> upperThreat{};
    std::array<unsigned char, 6> bodyPrediction{};
    std::array<unsigned short, 6> headPrediction{};
    bool food = false;
};

struct Path {
    std::array<int, horizon + 1> cells{};
    unsigned int meals = 0;
    unsigned char dir = 0, hunger = 0;
    float gain = 0, value = 0;
};

struct Search {
    const State& state;
    const Player& us;
    int stride, head;
    std::vector<Square> board;
    std::vector<int> foodDistance, queue, stamp, distance;
    std::array<float,4> opening{loss,loss,loss,loss};
    int version = 0, leader = 0;
    int depthLimit = horizon;
    Clock::time_point deadline;
    std::array<int, 4> offsets;

    explicit Search(const State& s)
        : state(s), us(s.players[s.me]), stride(s.size + 2), head(index(us.head())),
          board(stride * stride), foodDistance(board.size(), infinity), stamp(board.size()),
          distance(board.size()), offsets{-stride, 1, stride, -1} {
        queue.reserve(board.size());
        std::vector<unsigned char> land(board.size());
        for (int y = 0; y < s.size; ++y) for (int x = 0; x < s.size; ++x) {
            if (s.is_land({x,y})) land[index({x,y})]=1;
        }
        for (Pos p : s.walls) land[index(p)]=0;
        for (int a=stride+1; a<int(board.size())-stride; ++a) {
            if (!land[a]) continue;
            for (int d=0;d<4;++d) {
                const int b=a+offsets[d];
                if (land[b]) board[a].next[d]=b;
            }
        }
        for (Pos p : s.food) board[index(p)].food = true;
        for (Pos p : s.neutral) board[index(p)].food = true;
        for (const Player& p : s.players) if (p.alive) {
            if (p.id != s.me) leader = std::max(leader, p.length());
            for (int i = 0; i < p.length(); ++i) {
                Square& a = board[index(p.body[i])];
                if (p.id == s.me) a.home = p.length() - i;
                else a.alien = p.length() - i;
                if (i == p.length() - 1) a.tail = p.id;
            }
        }
    }

    int index(Pos p) const { return (p.y + 1) * stride + p.x + 1; }

    bool validOrder(const Player& p, int a) const {
        return a && (p.length() < 2 || a != index(p.body[1]));
    }

    bool movingBodyAllows(int a) const {
        return a && board[a].home <= 1 && board[a].alien <= 1;
    }

    void enemyFields() {
        for (const Player& p : state.players) if (p.alive && p.id != state.me) {
            int e = index(p.head());
            board[e].enemyDistance = 0;
            queue.push_back(e);
            for (int d = 0; d < 4; ++d) {
                const int a = board[e].next[d];
                if (!validOrder(p, a) || !movingBodyAllows(a)) continue;
                // Equal-length opponents can still force a tie when their own energy runs out.
                board[a].threat = std::max(board[a].threat, p.length());
            }
        }
        for (size_t i = 0; i < queue.size(); ++i) {
            const int a = queue[i], time = board[a].enemyDistance + 1;
            if (time > horizon + 5) continue;
            for (int b : board[a].next) if (b && board[b].enemyDistance > time &&
                    std::max(board[b].home, board[b].alien) <= time + 1) {
                board[b].enemyDistance = time;
                queue.push_back(b);
            }
        }
        queue.clear();
    }

    // Bound dangerous head contests by enumerating the next three steps.
    void hazardField() {
        for (const Player& p : state.players) if (p.alive && p.id != state.me) {
            const int start = index(p.head());
            for (int d = 0; d < 4; ++d) {
                const int first = board[start].next[d];
                if (!validOrder(p, first) || !movingBodyAllows(first)) continue;
                const int l = p.length() + board[first].food;
                for (int second : board[first].next) {
                    if (second == start || !second ||
                        board[second].alien > 2 - board[first].food || board[second].home > 2) continue;
                    board[second].upperThreat[2] = std::max(board[second].upperThreat[2], l);
                    for (int third : board[second].next) {
                        if (third == first || third == start || !third ||
                            board[third].alien > 3 - board[first].food - board[second].food ||
                            board[third].home > 3) continue;
                        board[third].upperThreat[3] = std::max(board[third].upperThreat[3], l + board[second].food);
                    }
                }
            }
        }
    }


    // Forecast bodies under several local preferences so a single guessed
    // opponent path cannot reserve an entire lane.
    void opponentPrediction() {
        for (const auto& p : state.players) if (p.alive && p.id != state.me) {
            for (int style = 0; style < 3; ++style) {
                std::vector<int> body;
                body.reserve(p.length() + 5);
                for (Pos pos : p.body) body.push_back(index(pos));
                std::array<int, 5> eaten{};
                for (int t = 1; t <= 5; ++t) {
                    const int a = body[0];
                    const int best = [&] {
                        float score = -1e9f;
                        int result = 0;
                        for (int b : board[a].next) {
                            if (!b || b == body[1]) continue;
                            const bool food = board[b].food &&
                                std::find(eaten.begin(), eaten.end(), b) == eaten.end();
                            const auto old = std::find(body.begin(), body.end(), b);
                            if (old != body.end() && (food || old != body.end() - 1)) continue;
                            if (board[b].home > t || (old == body.end() && board[b].alien > t)) continue;
                            int escape = 0, quality = 0;
                            for (int c : board[b].next) {
                                if (!c || c == a) continue;
                                if (c == body.back() && !food) { ++escape; continue; }
                                if (board[c].home > t + 1 || board[c].alien > t + 1) continue;
                                if (std::find(body.begin(), body.end(), c) != body.end()) continue;
                                ++escape;
                                for (int e : board[c].next) if (e && board[e].home <= t + 2 &&
                                                                     board[e].alien <= t + 2) ++quality;
                            }
                            float v = food * (8.0f + style * 3.0f) - foodDistance[b] * 0.65f +
                                escape * (style == 0 ? 1.4f : 0.6f) + quality * 0.13f -
                                (escape == 0 ? 24.0f : 0.0f);
                            int mh = std::abs(b / stride - head / stride) + std::abs(b % stride - head % stride);
                            if (style == 0) v += 0.18f * std::min(mh, 8);
                            if (style == 2) v -= 0.3f * std::min(mh, 8);
                            if (t == 1 && b - a == offsets[p.dir]) v += 0.05f;
                            v += 0.06f * ((unsigned(b * 743 + t * 453) % 11) - 5.0f);
                            if (v > score) { score = v; result = b; }
                        }
                        return result;
                    }();
                    if (!best) break;

                    const int len = int(body.size());
                    board[best].headPrediction[t] = std::max(int(board[best].headPrediction[t]), len);
                    const bool food = board[best].food &&
                        std::find(eaten.begin(), eaten.end(), best) == eaten.end();
                    if (!food) body.pop_back();
                    else eaten[t - 1] = best;
                    for (int b : body) ++board[b].bodyPrediction[t];
                    body.insert(body.begin(), best);
                }
            }
        }
    }

    void foodField() {
        for (int a = 1; a < int(board.size()); ++a) {
            if (board[a].food) {
                foodDistance[a] = 0;
                queue.push_back(a);
            }
        }
        for (size_t i = 0; i < queue.size(); ++i) {
            const int a = queue[i], time = foodDistance[a] + 1;
            for (int b : board[a].next) if (b && foodDistance[b] > time &&
                    std::max(board[b].home, board[b].alien) <= 5) {
                foodDistance[b] = time;
                queue.push_back(b);
            }
        }
        queue.clear();
    }

    int countMeals(unsigned int m) const {
        int c = 0;
        while (m) { m &= m - 1; ++c; }
        return c;
    }

    bool hasFood(const Path& p, int t, int a) const {
        if (!board[a].food) return false;
        for (int j = 1; j <= t; ++j) {
            if ((p.meals & (1u << j)) && p.cells[j] == a) return false;
        }
        return true;
    }

    bool freeAt(const Path& p, int n, int a, int growth) const {
        if (!a || board[a].home + growth > n || board[a].alien > n) return false;
        const int earliest = std::max(0, n - us.length() - growth + 1);
        for (int j = n - 1; j >= earliest; --j) if (p.cells[j] == a) return false;
        return true;
    }

    bool extend(const Path& prev, int t, int d, Path& out) const {
        const int a = board[prev.cells[t - 1]].next[d];
        if (!a || a == prev.cells[std::max(0, t - 2)]) return false;
        const bool meal = hasFood(prev, t - 1, a);
        const int total = countMeals(prev.meals) + meal;
        if ((!meal && prev.hunger <= 1) || !freeAt(prev, t, a, total)) return false;
        out = prev;
        out.cells[t] = a;
        out.dir = d;
        out.hunger = meal ? 100 : prev.hunger - 1;
        if (meal) {
            out.meals |= 1u << t;
            const bool chase = board[a].enemyDistance + 1 < t && leader >= us.length() + total;
            const float reward = (state.players.size() <= 4 ? 11.2f : 12.6f) + 0.08f * std::max(0, 55 - int(prev.hunger));
            out.gain += (chase ? 0.75f : 1.0f) * reward / (1.0f + 0.13f * (t - 1));
        }
        if (t > 1 && t <= 5) {
            const Square& cell = board[a];
            out.gain -= (7.5f - 0.7f * t) * cell.bodyPrediction[t];
            const int length = us.length() + total - meal;
            if (cell.headPrediction[t] >= length) out.gain -= (t == 2 ? 15.0f : 9.0f - t);
            if (t <= 3 && cell.upperThreat[t] >= length) out.gain -= (t == 2 ? 6.5f : 3.0f);
        }
        const int enemy = board[a].enemyDistance;
        if (enemy <= t + 1 && t <= 6) {
            const float rivalry = us.length() + total > leader ? 0.27f : 1.0f;
            out.gain -= rivalry * (t <= 2 ? 0.72f : 0.28f) *
                (enemy + 1 < t ? 1.2f : 1.0f);
        }

        int escape = 0;
        for (int b : board[a].next) {
            if (b != prev.cells[t - 1] && freeAt(out, t + 1, b, total + hasFood(out, t, b))) {
                ++escape;
            }
        }
        out.gain -= escape == 1 ? 0.26f : 0.0f;
        const int foodDist = std::min(22, foodDistance[a] + (board[a].food ? 4 : 0));
        const float hunger = std::max(0, 45 - int(out.hunger)) * 0.018f;
        out.value = out.gain + escape * 0.58f
                    - ((state.players.size() <= 4 ? 0.18f : 0.33f) + hunger) * foodDist - (escape == 0 ? 16.0f : 0.0f);
        return true;
    }

    struct Area {
        int normal = 0, safe = 0;
        float gains = 0;
        int nearest = 30, farthest = 0;
    };

    Area evaluateRegion(const Path& p, int t, int limit, bool strict) {
        const int start = p.cells[t], total = countMeals(p.meals);
        Area area;
        const int mark = ++version;
        queue.clear();
        queue.push_back(start);
        stamp[start] = mark;
        distance[start] = 0;
        for (size_t j = 0; j < queue.size() && int(queue.size()) < limit; ++j) {
            const int a = queue[j], next = distance[a] + 1;
            for (int b : board[a].next) {
                if (!b || stamp[b] == mark || (a == start && b == p.cells[t - 1])) continue;
                const int nt = next + t;
                const bool food = hasFood(p, t, b);
                const int growth = total + food;
                const auto& x = board[b];
                if (x.home && x.home + growth > (strict ? t + 1 : nt)) continue;
                if (x.alien > (strict ? t + 1 : nt)) continue;
                bool busy = false;
                for (int k = t - 1; k >= std::max(0, (strict ? t+1 : nt) - us.length() - growth + 1); --k) {
                    if (p.cells[k] == b) { busy = true; break; }
                }
                if (busy) continue;
                if (nt <= 5 && x.bodyPrediction[nt] >= 2) continue;
                if (nt <= 3 && strict && x.upperThreat[nt] >= us.length() + total) continue;
                if (nt <= 5 && x.headPrediction[nt] >= us.length() + total) continue;

                stamp[b] = mark;
                distance[b] = next;
                queue.push_back(b);
                const int rival = x.enemyDistance;
                if (rival > next + 1 || rival == infinity) ++area.safe;
                if (food) {
                    const float proximity = nt <= 5 && rival < nt ? 0.42f : 1.0f;
                    area.gains += proximity / (1.3f + next);
                    area.nearest = std::min(area.nearest, next);
                }
                area.farthest = std::max(area.farthest, next);
            }
        }
        area.normal = int(queue.size()) - 1;
        return area;
    }

    float rootPenalty(const Path& p) {
        const int target = std::min(100, 36 + us.length() / 3);
        const auto fast = evaluateRegion(p, 1, target, true);
        if (fast.normal >= target) return 0;
        const auto relaxed = evaluateRegion(p, 1, target, false);
        const float cramped = (target - fast.normal) / float(target);
        const float closed = (target - relaxed.normal) / float(target);
        return 13.0f*cramped*cramped + 38.0f*closed*closed;
    }

    struct Lane {
        int filled = 0;
        int shortest = 25;
        float foodScore = 0.0f;
        int harm = 0;
    };

    Lane localLane(const Path& p, int turn, int cap, const std::array<int,4>& offsets) {
        const int start=p.cells[turn];
        const int growth=countMeals(p.meals);
        Lane lane;
        const int mark=++version;
        queue.clear();
        queue.push_back(start);
        stamp[start]=mark;
        distance[start]=0;
        for (size_t i=0;i<queue.size() && int(queue.size())<cap;++i) {
            const int a=queue[i], step=distance[a]+1;
            for (int d : offsets) {
                const int b=board[a].next[d];
                if (!b || stamp[b]==mark) continue;
                const auto& x=board[b];
                const int t=turn+step;
                const bool meal=hasFood(p,turn,b);
                const int total=growth+meal;
                if (x.home && x.home+total>t) continue;
                if (x.alien>t) continue;
                bool occupied = false;
                for (int j=turn-1;j>=std::max(0,t-us.length()-total+1);--j) {
                    if (p.cells[j]==b) {occupied=true;break;}
                }
                if (occupied) continue;
                if (t<=3 && x.upperThreat[t]>=us.length()+growth) ++lane.harm;
                stamp[b]=mark;
                queue.push_back(b);
                distance[b]=step;
                if (meal) {
                    lane.foodScore += 2.6f/(step+0.8f);
                    lane.shortest=std::min(lane.shortest,step);
                }
            }
        }
        lane.filled=int(queue.size());
        return lane;
    }

    float sideExit(const Path& p, int turn, int radius) {
        static constexpr std::array<int,4> clockwise{0,1,2,3};
        const auto lane=localLane(p,turn,radius,clockwise);
        const int need=std::max(14,std::min(35,13+us.length()/4));
        const int miss=std::max(0,need-lane.filled);
        const float empty=miss*miss*(0.045f+0.0008f*us.length());
        const float hunger=std::max(0,35-int(p.hunger))*0.018f;
        return 0.12f*lane.filled - empty + 2.3f*lane.foodScore -
            (0.19f+hunger)*lane.shortest - 0.8f*lane.harm;
    }


    float finalValue(const Path& p, int depth) {
        const int need = std::min(100, std::max(32, us.length() / 2 + 16));
        const auto area = evaluateRegion(p, depth, need, false);
        const float cramped = std::max(0, need - area.normal) / float(need);
        float score = p.value - 28.0f * cramped * cramped;
        score += area.gains * 3.8f;
        score -= (p.hunger < 45 ? 0.29f : 0.11f) * std::min(20, area.nearest);
        return score;
    }


    // Give immediate collision risks priority over any longer route.
    void prepare() {
        enemyFields();
        foodField();
        opponentPrediction();
        hazardField();
        for (int d = 0; d < 4; ++d) {
            const int a = board[head].next[d];
            if (!validOrder(us, a) || !movingBodyAllows(a) ||
                (us.hp <= 1 && !board[a].food)) continue;
            float penalty = 0;
            if (board[a].threat >= us.length()) {
                penalty += board[a].threat == us.length() ? 85.0f : 120.0f;
            }
            const int id = board[a].tail;
            if (id >= 0 && id != state.me) {
                const auto& p = state.players[id];
                const int from = index(p.head());
                for (int e = 0; e < 4; ++e) {
                    const int b = board[from].next[e];
                    if (validOrder(p, b) && board[b].food) { penalty += 67.0f; break; }
                }
            }
            opening[d] = -penalty;
        }
    }

    static uint64_t signature(const Path& p, int depth) {
        uint64_t key = p.meals;
        for (int i = std::max(1, depth - 6); i <= depth; ++i) {
            key = (key ^ uint32_t(p.cells[i])) * 1099511628211ull;
        }
        return key;
    }

    int choose() {
        const int maxWidth = width;

        int bestDir = us.dir;
        int roots = 0;
        std::array<std::array<Path, width>, 4> beam{};
        std::array<int, 4> counts{};
        std::array<float, 4> scores{};
        Path origin;
        origin.cells[0] = head;
        origin.dir = us.dir;
        origin.hunger = us.hp;
        float bestScore = loss * 2;
        for (int d = 0; d < 4; ++d) {
            scores[d] = loss * 2;
            if (opening[d] == loss || !extend(origin, 1, d, beam[d][0])) continue;
            opening[d] -= rootPenalty(beam[d][0]);
            ++roots;
            counts[d] = 1;
            scores[d] = finalValue(beam[d][0], 1) + opening[d];
            if (scores[d] > bestScore) { bestDir = d; bestScore = scores[d]; }
        }
        if (roots <= 1) return bestDir;

        std::array<Path, 3 * width> children{};
        std::array<uint64_t, width> seen{};
        for (int t = 2; t <= depthLimit; ++t) {
            if (Clock::now() >= deadline) break;
            bool any = false;
            for (int d = 0; d < 4; ++d) {
                if (!counts[d]) continue;
                int k = 0;
                for (int i = 0; i < counts[d]; ++i) {
                    const Path& p = beam[d][i];
                    for (int j : {0, 1, 3}) {
                        if (extend(p, t, (p.dir + j) & 3, children[k])) {
                            if (state.players.size() >= 7 && (t <= 3 || (t <= 12 && (t % 3 == 0 || children[k].hunger == 100)))) {
                                children[k].value += sideExit(children[k], t, 28);
                            }
                            ++k;
                        }
                    }
                }
                std::sort(children.begin(), children.begin() + k,
                          [](const Path& a, const Path& b) { return a.value > b.value; });
                counts[d] = 0;
                for (int i = 0; i < k && counts[d] < maxWidth; ++i) {
                    const uint64_t key = signature(children[i], t);
                    if (std::find(seen.begin(), seen.begin() + counts[d], key) != seen.begin() + counts[d]) continue;
                    seen[counts[d]] = key;
                    beam[d][counts[d]++] = children[i];
                }
                if (counts[d]) {
                    any = true;
                    float local = loss;
                    for (int i = 0; i < std::min(state.players.size() <= 4 ? 6 : 8, counts[d]); ++i) {
                        local = std::max(local, finalValue(beam[d][i], t));
                    }
                    scores[d] = local + opening[d] + 3.8f * t;
                }
            }
            if (!any) break;
            bestDir = int(std::max_element(scores.begin(), scores.end()) - scores.begin());
        }
        return bestDir;
    }
};
} // namespace

namespace {
struct Duel {
    struct Cell {
        std::array<int, 4> next{};
        unsigned char degree = 0;
    };
    struct Team {
        std::vector<int> ring;
        int front = 0, len = 0, hp = 0, dir = 0;
        int last(int i) const {return i < int(ring.size()) ? i : i-int(ring.size());}
        int head() const { return ring[front]; }
        int neck() const { return ring[last(front+1)]; }
        int tail() const { return ring[last(front+len-1)]; }
    };
    struct Move {
        int dir = 0, target = 0;
        bool eat = false;
        float quality = 0;
    };
    struct Undo {
        std::array<int, 2> previousTail{}, overwritten{}, hp{}, dir{};
    };
    const snake::State& state;
    int n, stride;
    std::vector<Cell> cells;
    std::vector<unsigned char> occupied, food;
    std::vector<int> distToFood, queue, items, xx, yy;
    std::array<Team, 2> teams;
    int depthLimit = 7;

    int nodes = 0;
    bool aborted = false;
    Clock::time_point deadline;

    explicit Duel(const snake::State& s, Clock::time_point end)
        : state(s), n(s.size), stride(n+2), cells(stride*stride),
          occupied(cells.size()), food(cells.size()), distToFood(cells.size(), 32), xx(cells.size()), yy(cells.size()), deadline(end) {
        std::vector<unsigned char> land(cells.size());
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            if (s.is_land({x,y})) land[index({x,y})] = 1;
        }
        for (auto a : s.walls) land[index(a)] = 0;
        for (int a = stride + 1; a < int(cells.size()) - stride; ++a) {
            if (!land[a]) continue;
            xx[a]=a%stride;
            yy[a]=a/stride;
            int adj[] = {a-stride, a+1, a+stride, a-1};
            for (int d = 0; d < 4; ++d) if (land[adj[d]]) {
                cells[a].next[d] = adj[d];
                ++cells[a].degree;
            }
        }
        for (auto p : s.food) food[index(p)] = 1;
        for (auto p : s.neutral) food[index(p)] = 1;
        for (int a = 1; a < int(food.size()); ++a) if (food[a]) items.push_back(a);
        for (int i = 0; i < 2; ++i) {
            const auto& p = s.players[i == 0 ? s.me : 1 - s.me];
            auto& q = teams[i];
            q.hp = p.hp;
            q.dir = p.dir;
            q.len = p.length();
            q.ring.resize(q.len + 10);
            for (int k = 0; k < q.len; ++k) {
                const int a = index(p.body[k]);
                q.ring[k] = a;
                occupied[a] = i + 1;
            }
        }
        queue.reserve(cells.size());
        for (int a : items) {
            distToFood[a] = 0;
            queue.push_back(a);
        }
        for (size_t i = 0; i < queue.size(); ++i) {
            const int a = queue[i], time = distToFood[a] + 1;
            if (time > 9) continue;
            for (int b : cells[a].next) if (b && distToFood[b] > time) {
                distToFood[b] = time;
                queue.push_back(b);
            }
        }
    }

    int index(Pos p) const { return (p.y+1)*stride+p.x+1; }

    int manhattan(int a, int b) const {
        return std::abs(xx[a] - xx[b]) + std::abs(yy[a] - yy[b]);
    }

    bool likelyOpen(int i, int a) const {
        return a && (!occupied[a] || teams[i].tail() == a || teams[1-i].tail() == a);
    }

    int directions(int i, std::array<Move, 3>& moves) const {
        const auto& p = teams[i];
        int count = 0;
        for (int shift : {0, 1, 3}) {
            const int d = (p.dir + shift) & 3;
            const int a = cells[p.head()].next[d];
            if (!likelyOpen(i, a) || a == p.neck()) continue;
            Move m;
            m.dir = d;
            m.target = a;
            m.eat = food[a] != 0;
            m.quality = m.eat ? 6.0f : -0.28f * std::min(13, distToFood[a]);
            for (int b : cells[a].next) {
                if (likelyOpen(i, b) && b != p.head()) m.quality += 0.95f + 0.12f * cells[b].degree;
            }
            moves[count++] = m;
        }
        for (int j = 1; j < count; ++j) {
            for (int k = j; k > 0 && moves[k].quality > moves[k-1].quality; --k) {
                std::swap(moves[k], moves[k-1]);
            }
        }
        if (!count) {
            const int a = cells[p.head()].next[p.dir];
            moves[0] = {p.dir, a, a && food[a], -20.0f};
        }
        return std::max(count, 1);
    }

    // Apply matching simultaneous orders with the public collision rules.
    // Terminal pairs restore the released tails before returning.
    int execute(const Move& a, const Move& b, Undo& undo) {
        const Move moves[] = {a,b};
        for (int i = 0; i < 2; ++i) {
            Team& q = teams[i];
            undo.hp[i] = q.hp;
            undo.dir[i] = q.dir;
            if (!moves[i].eat) {
                undo.previousTail[i] = q.tail();
                occupied[q.tail()] = 0;
            }
        }
        int dead = 0;
        for (int i = 0; i < 2; ++i) {
            const auto& m = moves[i];
            const auto& other = moves[1 - i];
            const auto& q = teams[i];
            if (!m.target || occupied[m.target] ||
                (m.target == other.target && q.len <= teams[1-i].len) ||
                (q.hp <= 1 && !m.eat)) dead |= 1 << i;
        }
        if (dead) {
            for (int i = 0; i < 2; ++i) if (undo.previousTail[i]) occupied[undo.previousTail[i]] = i + 1;
            return dead;
        }
        for (int i = 0; i < 2; ++i) {
            Team& q = teams[i];
            const auto& m = moves[i];
            q.front = q.front ? q.front - 1 : int(q.ring.size()) - 1;
            undo.overwritten[i] = q.ring[q.front];
            q.ring[q.front] = m.target;
            occupied[m.target] = i + 1;
            q.dir = m.dir;
            if (m.eat) {
                ++q.len;
                food[m.target] = 0;
                q.hp = 100;
            } else {
                --q.hp;
            }
        }
        return 0;
    }

    void revert(const Move& a, const Move& b, const Undo& undo) {
        const Move moves[] = {a,b};
        occupied[a.target] = 0;
        occupied[b.target] = 0;
        for (int i = 0; i < 2; ++i) {
            Team& q = teams[i];
            const auto& m = moves[i];
            if (m.eat) {
                --q.len;
                food[m.target] = 1;
            } else {
                occupied[undo.previousTail[i]] = i + 1;
            }
            q.ring[q.front] = undo.overwritten[i];
            q.front = q.last(q.front+1);
            q.hp = undo.hp[i];
            q.dir = undo.dir[i];
        }
    }

    int countOpen(int start, int a, int exclude, const Team& p, const Team& q) const {
        int score = 0;
        for (int b : cells[a].next) if (b && b != start && b != exclude) {
            if (!occupied[b] || b == p.tail() || b == q.tail()) {
                if (p.len <= q.len && manhattan(b, q.head()) == 1 && b != q.neck()) score += 1;
                else score += 3;
            }
        }
        return score;
    }

    float features(int i) const {
        const Team& p = teams[i];
        const Team& q = teams[1 - i];
        const bool late = state.turn >= state.limit - 70;
        int open = 0;
        int largest = 0;
        int a = p.head();
        int reach = 0;
        int choose = 0;
        const int diff = p.len - q.len;
        for (int b : cells[a].next) {
            if (!likelyOpen(i, b) || b == p.neck()) continue;
            if (diff <= 0 && manhattan(b, q.head()) == 1 && b != q.neck()) continue;
            if (b == q.tail()) ++open;
            else open += 3;
            const int openness = countOpen(a, b, p.neck(), p, q);
            choose += openness;
            largest = std::max(largest, openness);
            for (int c : cells[b].next) {
                if (!c || c == a || !likelyOpen(i, c)) continue;
                reach += countOpen(b, c, a, p, q);
            }
        }
        int nearestThreat = std::max(0, 7 - manhattan(a,q.head()));
        float score = 1.24f * open + 0.60f * largest + 0.16f * choose + 0.055f * reach;
        if ((late && diff > 0) || (diff > 4 && p.len >= 18)) {
            score += 0.22f * reach;
        }
        if (nearestThreat && diff < 0) score -= (0.9f + (q.len>=p.len+3 ? 0.32f : 0.0f)) * nearestThreat;
        if (nearestThreat && diff > 0) score += 0.47f * nearestThreat;
        if (open == 0) score -= 48.0f;
        else if (largest == 0) score -= 23.0f;
        else if (largest <= 3) score -= 3.5f;
        if (p.hp < 40) score -= 0.22f * (40 - p.hp);
        float foodAccess = 0.0f;
        float closest = 100;
        for (int b : items) if (food[b]) {
            const int d = manhattan(a, b);
            const int enemy = manhattan(q.head(), b);
            const float cost = d + (enemy < d || (enemy == d && diff <= 0) ? 2.6f : 0.0f);
            if (cost < closest) closest = cost;
            foodAccess += 5.2f / (2.0f + cost);
        }
        if (closest < 100) score += foodAccess - std::min(20.0f, closest) * (p.hp < 35 ? 0.94f : 0.64f);
        return score;
    }

    float evaluate() {

        const int gap = teams[0].len - teams[1].len;
        const int proximity = manhattan(teams[0].head(), teams[1].head());
        const float advantage = gap == 0 ? 0.0f : (gap > 0 ? 1.0f : -1.0f);
        return (state.turn >= state.limit - 30 ? 15.0f : 9.2f) * gap + advantage * std::max(0, 5 - proximity) * 1.6f +
               0.011f * (teams[0].hp - teams[1].hp) + features(0) - features(1);
    }

    float leaf(int depth) {
        const auto& a = teams[0];
        const auto& b = teams[1];
        if (state.turn + depth >= state.limit) {
            if (a.len > b.len) return 3000.0f;
            if (b.len > a.len) return -3000.0f;
            return 0;
        }
        return evaluate();
    }

    float terminal(int dead, int depth) const {
        if (dead == 1) return -3000.0f + depth * 10;
        if (dead == 2) return 3000.0f - depth * 10;
        if (teams[0].len >= teams[1].len) return -100.0f;
        return 95.0f;
    }

    float search(int depth, int remaining, float alpha, float beta, int* chosen) {
        if ((++nodes & 31) == 0 && Clock::now() >= deadline) aborted = true;
        if (aborted || remaining == 0 || state.turn + depth >= state.limit) return leaf(depth);
        std::array<Move, 3> us, them;
        const int nUs = directions(0, us), nThem = directions(1, them);
        float result = -100000.0f;
        for (int i = 0; i < nUs; ++i) {
            float worst = 100000.0f;
            float bound = depth ? alpha : alpha - escapeValues[us[i].dir];
            for (int j = 0; j < nThem; ++j) {
                Undo undo;
                const int dead = execute(us[i], them[j], undo);
                float v;
                if (dead) {
                    v = terminal(dead, depth+1);
                } else {
                    v = search(depth+1, remaining-1, bound, std::min(worst,beta), nullptr);
                    revert(us[i], them[j], undo);
                }
                worst = std::min(worst, v);
                if ((worst <= bound && depth > 0) || aborted) break;
            }
            if (depth == 0 && std::abs(worst) < 1000.0f) worst += escapeValues[us[i].dir];
            if (worst > result) {
                result = worst;
                if (chosen) *chosen = us[i].dir;
            }
            alpha = std::max(alpha,worst);
            if (alpha >= beta || aborted) break;
        }
        return result;
    }

    // This longer search ignores future opponent moves. Its role is to
    // detect routes that close behind the head even with no new opposition.
    struct Escape {
        std::array<int, 23> trail{};
        int dir = 0;
        int grown = 0;
        uint32_t foodMask = 0;
        float value = 0;
    };
    std::array<float,4> escapeValues;

    void rootEscape() {
        constexpr int beamWidth = 14;
        escapeValues.fill(0);
        const auto& us = teams[0];
        const auto& them = teams[1];
        const int len = us.len, head = us.head();
        const int ahead = us.len - them.len;
        std::vector<int> own(cells.size()), enemy(cells.size()), meal(cells.size());
        for (int i=0; i<us.len; ++i) own[us.ring[(us.front+i)%us.ring.size()]]=us.len-i;
        for (int i=0; i<them.len; ++i) enemy[them.ring[(them.front+i)%them.ring.size()]]=them.len-i;
        for (int i=0; i<int(items.size()) && i<31; ++i) meal[items[i]]=1u<<i;
        std::array<Move,3> moves;
        int count=directions(0,moves);
        std::array<std::array<Escape,beamWidth>,3> beam{};
        std::array<int,3> sizes{};
        int start[3] = {};
        int life[3] = {};
        float root[3] = {};
        for (int j=0;j<count;++j) {
            const auto m=moves[j];
            if (!m.target || (us.hp<=1 && !m.eat)) continue;
            auto& p=beam[j][0];
            p.dir=m.dir;
            p.trail[0]=head;
            p.trail[1]=m.target;
            p.grown=m.eat;
            p.foodMask=meal[m.target];
            start[j]=m.target;
            sizes[j]=1;
            life[j]=1;
        }
        std::array<Escape,beamWidth*3> children{};
        for (int t=2; t<=22 && state.turn+t<=state.limit; ++t) {
            if (Clock::now() >= deadline) break;
            for (int j=0;j<count;++j) {
                if (!sizes[j]) continue;
                int added=0;
                for (int k=0;k<sizes[j];++k) {
                    const Escape& p=beam[j][k];
                    for (int shift : {0,1,3}) {
                        int dir=(p.dir+shift)&3;
                        int a=cells[p.trail[t-1]].next[dir];
                        if (!a || enemy[a] > t) continue;
                        const bool eat=food[a] && !(p.foodMask&meal[a]);
                        const int growth=p.grown+eat, gap=ahead+growth;
                        if ((own[a] && own[a]+growth>t) || (us.hp<=t && growth==0)) continue;
                        bool clash=false;
                        for (int f=std::max(0,t-len-growth+1); f<t; ++f) if (p.trail[f]==a) {clash=true;break;}
                        if (clash) continue;
                        Escape &c=children[added++];
                        c=p;
                        c.dir=dir;
                        c.trail[t]=a;
                        c.grown=growth;
                        if (eat) c.foodMask|=meal[a];
                        c.value += eat ? (ahead<0 ? 2.9f : 1.8f) : 0.0f;
                        const int near=manhattan(a,them.head());
                        if (t<=5 && near<=t+1 && gap <= 0) c.value -= 1.7f;
                        float openness=0;
                        for (int b:cells[a].next) {
                            if (!b || b==p.trail[t-1] || (own[b] && own[b]+growth>t+1) || enemy[b]>t+1) continue;
                            bool blocked = false;
                            for (int f=std::max(0,t+1-len-growth+1); f<t; ++f) if (p.trail[f]==b) {blocked=true;break;}
                            if (!blocked) openness+=0.7f;
                        }
                        c.value += openness*0.055f - (openness==0.0f ? 6.0f : 0.0f);
                    }
                }
                if (!added) {sizes[j]=0;continue;}
                std::sort(children.begin(), children.begin()+added, [](const Escape& a,const Escape& b){return a.value>b.value;});
                sizes[j]=0;
                std::array<uint64_t,beamWidth> keys{};
                for (int k=0;k<added && sizes[j]<beamWidth;++k) {
                    uint64_t key=children[k].foodMask;
                    for (int r=std::max(0,t-6);r<=t;++r) key=(key^children[k].trail[r])*1099511628211ull;
                    if (std::find(keys.begin(),keys.begin()+sizes[j],key)!=keys.begin()+sizes[j]) continue;
                    keys[sizes[j]]=key;
                    beam[j][sizes[j]++]=children[k];
                }
                life[j]=t;
                root[j]=children[0].value;
            }
        }
        const int bestLife=*std::max_element(life,life+count);
        for (int j=0;j<count;++j) if (start[j]) {
            escapeValues[moves[j].dir] = -4.8f * (bestLife-life[j]) + 0.40f*root[j];
        }
    }


    int choose() {
        int best = teams[0].dir;
        const auto hardDeadline=deadline;
        deadline=std::min(deadline, Clock::now()+std::chrono::microseconds(1050));
        rootEscape();
        deadline=hardDeadline;
        for (int d = 1; d <= depthLimit && Clock::now() < deadline; ++d) {
            int option = best;
            float value = search(0, d, -100000.0f, 100000.0f, &option);
            if (aborted) break;
            best = option;
            if (std::abs(value) > 2000.0f) break;
        }
        return best;
    }
};
} // namespace


snake::Dir decide(const snake::State& s) {
    const auto begin = Clock::now();
    if (s.done || s.players[s.me].body.empty()) return s.players[s.me].dir;
    if (s.players.size() == 2 && s.players[1-s.me].alive) {
        Duel duel(s, begin + std::chrono::microseconds(4350));
        return snake::Dir(duel.choose());
    }
    Search search(s);
    search.deadline = begin + std::chrono::microseconds(4500);
    search.depthLimit = std::min(s.players.size() <= 4 ? horizon : 21, std::max(1, s.limit - s.turn));
    search.prepare();
    return snake::Dir(search.choose());
}












