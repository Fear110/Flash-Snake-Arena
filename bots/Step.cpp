#include "snake.hpp"
using namespace snake;

int nearest_dist(const State& s, Pos from) {
    int best = INT_MAX;
    for (Pos f : s.food)
        best = std::min(best, abs(f.x - from.x) + abs(f.y - from.y));
    for (Pos n : s.neutral)
        best = std::min(best, abs(n.x - from.x) + abs(n.y - from.y));
    return best == INT_MAX ? -1 : best;
}

Dir decide(const State& s) {
    const Player& me = s.players[s.me];
    if (!me.alive || me.body.empty()) return me.dir;

    std::vector<std::vector<char>> occ(s.size, std::vector<char>(s.size, 0));
    std::vector<Pos> exp_heads;
    std::vector<int> lens;
    for (const auto& p : s.players) {
        if (!p.alive) continue;
        for (Pos b : p.body) {
            if (b.x >= 0 && b.x < s.size && b.y >= 0 && b.y < s.size) {
                occ[b.y][b.x] = 1;
            }
        }
        if (p.id != s.me && !p.body.empty()) {
            exp_heads.push_back(move(p.head(), p.dir));
            lens.push_back(p.length());
        }
    }

    int old_dist = nearest_dist(s, me.head());

    std::vector<Dir> dirs = {UP, RIGHT, DOWN, LEFT};
    Dir best = me.dir;
    int best_score = -1000000;

    for (Dir d : dirs) {
        if (!s.can_move(d)) continue;
        Pos nh = move(me.head(), d);
        if (occ[nh.y][nh.x]) continue;

        int score = 0;

        bool has_food = std::find(s.food.begin(), s.food.end(), nh) != s.food.end();
        bool has_neutral = std::find(s.neutral.begin(), s.neutral.end(), nh) != s.neutral.end();
        if (has_food) score += 300;
        else if (has_neutral) score += 260;

        if (old_dist >= 0) {
            int new_dist = nearest_dist(s, nh);
            if (new_dist >= 0 && new_dist < old_dist) score += 60;
        }

        for (size_t i = 0; i < exp_heads.size(); ++i) {
            if (exp_heads[i].x < 0) continue;
            int dist = abs(exp_heads[i].x - nh.x) + abs(exp_heads[i].y - nh.y);
            if (lens[i] >= me.length() && dist <= 1) {
                score -= 150;
            }
        }

        int free = 0;
        for (Dir nd : {UP, RIGHT, DOWN, LEFT}) {
            Pos nb = move(nh, nd);
            if (nb.x < 0 || nb.x >= s.size || nb.y < 0 || nb.y >= s.size) continue;
            if (!s.is_land(nb) || s.is_wall(nb)) continue;
            if (occ[nb.y][nb.x]) continue;
            ++free;
        }
        score += free * 18;
        if (free <= 1) score -= 500;

        if (nh.x <= 2 || nh.x >= s.size - 3 || nh.y <= 2 || nh.y >= s.size - 3) {
            score -= 100;
        }

        if (me.hp <= 20) {
            if (has_food) score += 500;
            else if (has_neutral) score += 400;
            else score -= 300;
        } else if (me.hp <= 40) {
            if (has_food) score += 200;
            else if (has_neutral) score += 150;
        }

        if (d == me.dir) score += 10;

        if (score > best_score) {
            best_score = score;
            best = d;
        }
    }

    return best;
}
