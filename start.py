"""闪擂 · 迷你军团｜离线入口"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import webbrowser

ROOT = Path(__file__).resolve().parent
ACTIONS = [
    ("replay", "看比赛回放"),
    ("score", "重算成绩榜"),
    ("check", "检查环境和题包"),
    ("challenge", "用自己的 C++ 程序挑战"),
    ("docs", "查阅文档"),
]
DOCS = [
    ("仓库指南", "README.md"), ("比赛条件", "CONDITIONS.md"),
    ("游戏规则", "workspace/RULES.md"), ("编程接口", "workspace/API.md"),
    ("正式任务", "workspace/PROMPT.md"), ("本地对战与重打", "engine/README.md"),
    ("评分方法", "tournament/README.md"), ("选手源码", "bots/README.md"),
    ("比赛回放", "replays/README.md"), ("复盘与统计", "analysis/README.md"),
    ("渲染器", "renderer/README.md"), ("立绘", "art/README.md"),
    ("体素角色", "characters/README.md"),
]


def run(script, *args):
    # Only invoke the fixed entry points packaged with the repository.
    return subprocess.run([sys.executable, "-B", "-X", "utf8", str(ROOT / script), *args],
                          cwd=ROOT, check=False).returncode


def environment():
    print(f"Python {sys.version.split()[0]}  ·  {sys.platform}")
    compiler = shutil.which(os.environ.get("CXX") or "g++")
    if os.name != "nt":
        print("原生对战需要 Windows x64。当前系统可看回放、查文档、重算榜单。")
    elif not compiler:
        print("找不到 g++。如需对战，请安装 MinGW-w64 并设置 PATH 或 CXX。")
    print("C++ 编译器路径", compiler or "未找到")
    required = ["replays/index.html", "tournament/score.py", "challenge.py",
                "workspace/submission/player.cpp", "engine/season.json", "build_engine.py"]
    for key in ("cn", "global"):
        required += [f"tournament/{key}/schedule.json", f"tournament/{key}/players.json",
                     f"results/{key}/verified.jsonl.gz"]
    missing = [file for file in required if not (ROOT / file).is_file()]
    if missing:
        print("缺少以下文件", *missing, sep="\n")
        return 1
    return run("build_engine.py", "--check")


def challenge():
    if os.name != "nt":
        print("本地对战使用 Windows x64 计时接口。详见 engine/README.md。")
        return 1
    roster = json.loads((ROOT / "tournament/global/players.json").read_text("utf-8-sig"))
    for key, name in roster.items():
        print(f"  {key:12}  {name}")
    rival = input("对手 ID [rookie]，输入 0 返回 > ").strip() or "rookie"
    if rival == "0":
        return 0
    if rival not in roster:
        print("未找到该对手，请按列表输入 ID。")
        return 1
    raw = input("输入或拖入 .cpp 文件，回车使用九行模板 > ").strip().strip("\"'")
    source = Path(raw).expanduser().resolve() if raw else ROOT / "workspace/submission/player.cpp"
    if not source.is_file() or source.suffix.lower() != ".cpp":
        print("找不到指定的 .cpp 文件。")
        return 1
    print("程序", source)
    print("对手", roster[rival])
    print("将调用编译器并运行以上程序，换座打两局。只运行你信任的源码。")
    if input("确认运行请输入 y，其他输入取消 > ").strip().lower() != "y":
        print("已取消。")
        return 0
    return run("challenge.py", str(source), "--opponent", rival)


def documents():
    pages = [(label, rel) for label, rel in DOCS if (ROOT / rel).is_file()]
    for i, (label, rel) in enumerate(pages, 1):
        print(f"  {i:2}  {label}  ·  {rel}")
    choice = input("文档编号，回车返回 > ").strip()
    if not choice:
        return 0
    if choice not in {str(i) for i in range(1, len(pages) + 1)}:
        print("请输入列表中的编号。")
        return 1
    print((ROOT / pages[int(choice) - 1][1]).read_text("utf-8-sig"))
    return 0


def execute(key, args):
    if key == "replay":
        page = ROOT / "replays/index.html"
        if not page.is_file():
            print("未找到 replays/index.html，请确认仓库已完整解压。")
            return 1
        print("本地回放页", page)
        if not args.no_open and not webbrowser.open(page.as_uri()):
            print("请在浏览器中手动打开上面的文件。")
        return 0
    if key == "score":
        return run("tournament/score.py", "--season", args.season)
    if key == "check":
        return environment()
    if key == "challenge":
        return challenge()
    return documents()


def main():
    parser = argparse.ArgumentParser(description=__doc__, epilog="例  python start.py score --season cn")
    aliases = {str(i): key for i, (key, _) in enumerate(ACTIONS, 1)}
    aliases.update({key: key for key, _ in ACTIONS})
    parser.add_argument("action", nargs="?", choices=aliases, help="不指定操作则进入交互菜单")
    parser.add_argument("--season", choices=["cn", "global", "all"], default="all", help="计分时选择赛季")
    parser.add_argument("--no-open", action="store_true", help="仅打印回放页路径")
    args = parser.parse_args()
    if sys.version_info < (3, 10):
        parser.error("请使用 Python 3.10 或更新版本。")
    if args.action:
        return execute(aliases[args.action], args)
    while True:
        print("\n闪擂 · 迷你军团\n")
        for i, (key, label) in enumerate(ACTIONS, 1):
            print(f"  {i}  {label}  ({key})")
        key = input("  0  退出\n\n选择 > ").strip().lower()
        if key in ("0", "q", "quit", "exit"):
            return 0
        if key in aliases:
            if execute(aliases[key], args):
                print("操作未完成，可选 3 检查环境。")
        else:
            print("请输入菜单编号或英文操作名。")


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (KeyboardInterrupt, EOFError):
        print("\n退出。")
        raise SystemExit(0)
    except (OSError, ValueError) as exc:
        raise SystemExit(str(exc))
