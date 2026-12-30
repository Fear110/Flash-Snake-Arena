[中文](README.md)

# Flash Snake Arena

Each contestant had up to an hour to implement one C++17 bot for two-, four- and eight-player matches. Teams collect apples and recruit survivors on six islands. A match ends after 400 turns or when at most one team remains. Fourteen domestic submissions played 17,100 games. Seven international entries and two alternate harness attempts brought the global field to 23 submissions and 18,900 games. Both seasons include five sparring programs excluded from official places.

![The contestants](characters/preview.jpg)

## Verify the leaderboards

From the extracted repository root, use Python 3.10 or newer. The standings check needs only the standard library. No model access, network or C++ compiler is required.

```sh
python tournament/score.py
python analysis/costs.py
python appendix/deepseek/score.py
```

The first command recomputes both seasons from archived match outcomes, including penalties. Each format uses a separate Bradley–Terry fit with the simple sparring bot as the zero point. The three format scores are averaged. The second command verifies the API estimates and Pareto frontiers. The last one checks four same-task attempts from a separate experiment. The domestic champion was Kimi (Kimi Code), the global champion was GPT-6.3 Astra Max (Codex).

## Explore

- Open [replays/index.html](replays/index.html) locally in a recent browser. Try domestic games 481 and 482 with the seats swapped. Load any of the [97 recordings](replays/index.csv) from the file selector.
- [Conditions](CONDITIONS_en.md) · [original prompts](prompts/README.md) · [rules](workspace/RULES.md) · [API](workspace/API.md) · [submitted bots](bots/README.md) · [sparring bots](sparring/README.md).
- [Domestic results](results/cn/standings.csv) · [Global results](results/global/standings.csv) · [source analysis](analysis/programs/README.md) · [interviews](interviews/README.md).
- [Blender renderer](renderer/README.md) · [voxel models](characters/README.md) · [art](art/README.md) · [sound credits](audio/README.md).

For a local challenge use Windows x64 and MinGW-w64 g++. Only compile trusted code in an isolated environment. Run `python build_engine.py`, then `python challenge.py --opponent DS-CC`. To submit a local competitor copy [the template](workspace/submission/player.cpp) to player.cpp in the root and run `python challenge.py player.cpp --opponent DS-CC`. Run `python engine/verify_replays.py` after building to replay all archived actions. A fresh match may differ because some contestants stop searching based on the clock.

The project includes original source and data instead of prebuilt binaries. The hosted competition and timing infrastructure are not needed. See [MIT](LICENSE), [upstream MIT notice](LICENSE.meow-ai-arena), [third-party notices](THIRD_PARTY_NOTICES.md) and [art credits and restrictions](characters/CREDITS.md). The root license does not grant trademark rights or replace upstream terms.
