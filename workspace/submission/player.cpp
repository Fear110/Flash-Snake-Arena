#include "snake.hpp"
using namespace snake;
// Only this file is submitted. Replace this minimal example with your strategy.
Dir decide(const State& s) {
    for (Dir d : {UP, RIGHT, DOWN, LEFT}) {
        if (s.can_move(d) && s.occupant(move(s.players[s.me].head(), d)) < 0) return d;
    }
    return s.players[s.me].dir;
}
