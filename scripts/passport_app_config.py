#!/usr/bin/env python3
"""AI 身份卡 App 编译期选装。

单一真相源是 firmware/passport_suite/main/apps.hpp 里的 ``enum class App``：
本脚本解析它得到每个 app 的位值，配置文件只写 ``枚举名=on|off``。核心页
(Home/Menu/Voice/Settings) 由固件的 coreApp() 恒定保留，无需配置。

用法:
  passport_app_config.py list
      列出所有可配置的 app（枚举名 + 中文名 + 位值）。
  passport_app_config.py template <file> [--preset full|empty]
      生成配置模板；full 全开、empty 全关。
  passport_app_config.py resolve <set> [file]
      供构建脚本调用，输出一行 5 个值:
        MASK LITE_FONT STUB_AUDIO NO_WALKIE SINGLE_PAGE
      <set> = full | all | custom
      custom 时读 file（默认 config/apps/custom.txt）；四个裁剪旋钮可由环境变量覆写。
"""
from __future__ import annotations

import argparse
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APPS_HPP = ROOT / "firmware/passport_suite/main/apps.hpp"

# 菜单顺序（kAllFunctions），仅用于 template 的输出顺序；mask 由枚举解析得到，
# 与此顺序无关。coreApp 的 Settings 也列在里面，但固件恒定保留。
MENU_ORDER = """Chat BlackDove Memo Dictation Translate Ledger Calc Todo Walkie
Codex Feishu Monitor Guard Slides PassLkr Status Focus Alarm
Calendar Countdown Stopwatch Forecast Typhoon Quake FlightRadar Train History
Rate Stock Macro News Hot Hacker Quiz Daily
Book Words Radio Podcast Noise Sound Sonar Score
Torch Alert Wheel Motion Wifi Qr Health Attractions Settings""".split()

LABELS = {
    "Home": "身份卡", "Chat": "小智语音", "Dictation": "语音输入", "Codex": "AI 控制器",
    "Focus": "番茄钟", "Monitor": "电脑状态", "Menu": "功能列表", "Radio": "收音机",
    "Settings": "系统设置", "Words": "背单词", "Slides": "PPT 翻页", "Alert": "警示灯",
    "Status": "状态牌", "Calendar": "万年历", "Countdown": "倒数日", "Torch": "手电筒",
    "Qr": "二维码", "News": "财经新闻", "Sonar": "蓝牙声呐", "Rate": "汇率",
    "Stopwatch": "秒表", "History": "历史今日", "Daily": "每日一句", "Quake": "地震速报",
    "Quiz": "知识问答", "Hacker": "HN 头条", "Wifi": "WiFi 探测", "Sound": "声音",
    "Motion": "移动监控", "Podcast": "播客", "Forecast": "天气预报", "Noise": "白噪音",
    "Alarm": "闹钟", "Stock": "自选股", "Typhoon": "台风路径", "Hot": "百度热榜",
    "Memo": "语音笔记", "Wheel": "随机转盘", "Translate": "中英翻译", "Guard": "离座锁屏",
    "Todo": "待办提醒", "Ledger": "语音记账", "Calc": "语音计算器", "Voice": "语音指令",
    "Walkie": "对讲机", "Macro": "宏观雷达", "Score": "记分牌", "Feishu": "飞书提醒",
    "Book": "电子书", "Health": "健康记录", "Train": "高铁查询", "BlackDove": "黑鸽语音",
    "FlightRadar": "飞行雷达", "Attractions": "景点", "PassLkr": "一键锁屏",
}

ALL_ON = 0xFFFFFFFFFFFFFFFF


def parse_enum() -> dict[str, int]:
    src = APPS_HPP.read_text(encoding="utf-8")
    match = re.search(r"enum class App\s*:\s*uint8_t\s*\{(.*?)\}", src, re.S)
    if not match:
        raise SystemExit("cannot parse App enum from apps.hpp")
    body = re.sub(r"//.*", "", match.group(1))
    values: dict[str, int] = {}
    current = 0
    for item in body.split(","):
        item = item.strip()
        if not item:
            continue
        if "=" in item:
            name, raw = item.split("=", 1)
            name, current = name.strip(), int(raw.strip(), 0)
        else:
            name = item
        values[name] = current
        current += 1
    return values


def configurable(values: dict[str, int]) -> list[str]:
    """菜单里可开关的 app（排除 coreApp 的 Home/Menu/Voice/Settings 与占位项）。"""
    skip = {"Home", "Menu", "Voice", "Settings", "RetiredOtp", "Count"}
    return [name for name in MENU_ORDER if name in values and name not in skip]


def parse_config(path: Path, values: dict[str, int]) -> set[str]:
    enabled: set[str] = set()
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        name, eq, state = line.partition("=")
        name, state = name.strip(), state.strip().lower()
        if not eq or name not in values or state not in ("on", "off"):
            raise SystemExit(f"{path}:{number}: expected '<App>=on|off' with a valid App name, got {raw!r}")
        if state == "on":
            enabled.add(name)
    return enabled


def mask_of(names: set[str], values: dict[str, int]) -> int:
    mask = 0
    for name in names:
        mask |= 1 << values[name]
    return mask


def template(path: Path, preset: str, values: dict[str, int]) -> None:
    if preset == "full":
        on = set(configurable(values))
    else:
        on = set()
    header = [
        "# AI 身份卡 App 编译期清单  ——  每行 <枚举名>=on|off，改完重新打包即可生效。",
        "# 身份卡主页 / 菜单 / 语音指令 / 系统设置是运行时核心页，恒定保留，不在下表。",
        "# 用 'python3 scripts/passport_app_config.py list' 查看全部枚举名与中文名。",
        "",
    ]
    rows = []
    for name in configurable(values):
        rows.append(f"{name}={'on' if name in on else 'off':<3}  # {LABELS.get(name, name)}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(header + rows) + "\n", encoding="utf-8")
    print(f"WROTE {path} presets={preset}")


def env_flag(name: str, default: int) -> int:
    raw = os.environ.get(name)
    if raw is None:
        return default
    if raw not in ("0", "1"):
        raise SystemExit(f"{name} must be 0 or 1, got {raw!r}")
    return int(raw)


def resolve(app_set: str, apps_file: str | None, values: dict[str, int]) -> str:
    # 两个档位：full 全开；custom 读清单。四个裁剪旋钮默认全关（不裁源码），
    # custom 档可用环境变量按需开启（PASSPORT_LITE_FONT/STUB_AUDIO/NO_WALKIE/SINGLE_PAGE）。
    if app_set in ("full", "all"):
        mask = ALL_ON
        font, audio, walkie, single = 0, 0, 0, 0
    elif app_set == "custom":
        path = Path(apps_file) if apps_file else ROOT / "config/apps/custom.txt"
        if not path.is_absolute():
            path = ROOT / path
        if not path.exists():
            raise SystemExit(f"custom app set needs a config file: {path} "
                             "(copy config/apps/custom.txt and edit it)")
        enabled = parse_config(path, values)
        mask = mask_of(enabled, values)
        font = env_flag("PASSPORT_LITE_FONT", 0)
        audio = env_flag("PASSPORT_STUB_AUDIO", 0)
        walkie = env_flag("PASSPORT_NO_WALKIE", 0)
        single = env_flag("PASSPORT_SINGLE_PAGE", 0)
    else:
        raise SystemExit(f"unknown app set: {app_set} (use full|custom)")
    return f"0x{mask:016X} {font} {audio} {walkie} {single}"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("list")

    p_tpl = sub.add_parser("template")
    p_tpl.add_argument("file")
    p_tpl.add_argument("--preset", choices=("full", "empty"), default="full")

    p_res = sub.add_parser("resolve")
    p_res.add_argument("set", metavar="set")
    p_res.add_argument("file", nargs="?")

    args = parser.parse_args()
    values = parse_enum()
    if args.cmd == "list":
        for name in configurable(values):
            print(f"{name:<16} bit={values[name]:<3} {LABELS.get(name, name)}")
    elif args.cmd == "template":
        template(Path(args.file), args.preset, values)
    else:
        print(resolve(args.set, args.file, values))


if __name__ == "__main__":
    main()
