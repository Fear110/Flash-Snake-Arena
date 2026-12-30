# SDK 速查

只依赖 `#include "snake.hpp"` 及 C++17 标准库。入口是全局 `snake::Dir decide(const snake::State& s)`。每回合调用一次，不能读写标准输入输出，stderr 被丢弃。SDK 入口负责协议与计时。

- `using namespace snake;` 后直接使用 `UP, RIGHT, DOWN, LEFT`（0 到 3）。`Pos{x,y}` 可比较相等。`move(pos,d)`、`opposite(d)` 只做坐标变换，不验证安全。
- `s.me` 是我方整数下标，不是对象。`const Player& me=s.players[s.me];`。`s.players` 含出局者，按编号排列。字段 `id,alive,dir,hp,kills,death,reason,body`；`death` 生存时为 -1，`body` 从队长到尾部，出局为空；`head()` 出局返回 {-1,-1}，`length()` 包含队长。
- `s.turn` 已完成步数，开局为 0；`s.limit, s.done, s.size`。`s.land[y][x]` 字符 '1' 陆地、'0' 海；`s.walls, s.food, s.neutral` 是坐标数组，`s.events` 是上一回合事件文本。`s.is_land(pos)` 越界返回 false，`s.is_wall(pos)` 仅判断实体障碍，`s.occupant(pos)` 当前身体所属编号或 -1。
- `s.can_move(d)` 只检查方向、逆行及静态地形，**不检查身体、对手意图和体力**。`budget_left()` 为估计剩余 CPU 毫秒，可能为负，建议留余量。
- `State future=simulate(s,orders);`，其中 `std::vector<Dir> orders` 按全体编号排列，缺失的尾部编号按原方向，勿把默认填充的 UP 当作缺省。返回新状态，不改原局面。无随机源版本精确执行确定性碰撞、招募和体力，不生成随机掉落和补给；`std::mt19937 rng(123); auto alt=simulate(s,orders,rng);` 连同随机事件一起推演，消耗你自己的随机源。无法获得裁判未来随机状态。
