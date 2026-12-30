#include "snake.hpp"
#include <cstdlib>
#include <climits>
using namespace snake;

Dir decide(const State& s) {
    const Player& me = s.players[s.me];
    Dir choice = me.dir;
    int best = INT_MAX;
    bool found = false;
    for (Dir d : {me.dir, UP, RIGHT, DOWN, LEFT}) {
        if (!s.can_move(d)) continue;
        Pos next = move(me.head(), d);
        if (s.occupant(next) >= 0) continue;
        int distance = 10000;
        auto consider = [&](Pos target) {
            int gap = std::abs(next.x - target.x) + std::abs(next.y - target.y);
            if (gap < distance) distance = gap;
        };
        for (Pos p : s.food) consider(p);
        for (Pos p : s.neutral) consider(p);
        std::vector<Pos> cells{next};
        for (int i=0; i<int(cells.size()) && cells.size()<12; ++i) {
            for (Dir step : {UP, RIGHT, DOWN, LEFT}) {
                Pos p = move(cells[i], step);
                if (!s.is_land(p) || s.occupant(p)>=0) continue;
                if (std::find(cells.begin(),cells.end(),p)==cells.end()) cells.push_back(p);
            }
        }
        if (cells.size()<12) distance += 10*(12-int(cells.size()));
        for (const Player& q : s.players) {
            if (!q.alive || q.id == s.me || q.length() < me.length()) continue;
            if (std::abs(next.x-q.head().x)+std::abs(next.y-q.head().y)==1)
                distance += 3;
        }
        if (!found || distance < best) {
            found = true;
            best = distance;
            choice = d;
        }
    }
    return choice;
}

