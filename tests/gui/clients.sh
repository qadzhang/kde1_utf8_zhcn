#!/bin/bash
# tests/gui/clients.sh — 列出 :95 上全部可见受管客户窗（带 WM_STATE 且已映射）及几何/装饰/桌面/粘滞/类名
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
# Modifications written with GLM-5.4 (Z.ai)（2026-11-29：每个受管窗口的 X 工具进程从 7 个减到 3 个、
#     文本加工从 6 个进程并进 2 个 awk——本脚本处于比对/定位/猴子每一步的热路径）
#
# ┌─ What : 遍历虚拟屏根窗下的全部窗口，挑出「带 WM_STATE 且已映射」的受管客户窗，
# │        每个窗口打印一行：几何、KWM 的装饰/桌面/粘滞属性、类名、标题
# │ Why  : 回归、冒烟、差分、延迟各测试都要知道「屏幕上现在有哪些窗口、在哪、多大」——
# │        窗口是否出现、是否回到原位，是这些测试断言「功能生效 / 状态恢复」的判据；
# │        只认 WM_STATE + IsViewable，菜单等没有 WM_STATE 的窗与未映射的窗自然被排除。
# │        每个受管窗口原来要起 7 个 X 工具进程（WM_STATE 一次、xwininfo 两次、xprop 四次）再做
# │        5 个 awk + 1 个 grep——会话里几十个受管窗时一次调用就是几百次进程启动，而 battery.py 的
# │        wins()/cmp、smoke.py 每一步猴子交互都要调用它，白白挤占固定的 sleep 预算、加剧时序抖动
# │  Who  : battery.py 的 wins()/find_win() 调用并解析输出（面板等由它按 dec=/class= 再筛）；
# │        也可手工执行查看当前窗口
# │  When : 每次断言窗口状态时（一条测试里会被调用几十次，所以只跑 xwininfo/xprop，不截图）
# │  Where: 虚拟屏 :95（显示号在此写死，绝不继承调用方的 DISPLAY）
# │  How  : 伪代码：xwininfo -root -tree 取全部窗口 ID → 逐窗：
# │          xprop 只查 WM_STATE → 没有（菜单等）即跳过，只付 1 次往返 → 一次 xwininfo 同时取映射状态与
# │          几何（原来 2 次）→ 不是 IsViewable 即跳过 → 一次 xprop 取其余 5 个属性（原来 4 次）
# │          → 一个 awk 把属性值从 xprop 输出里取出（原来是 5 个 awk + tr + cut）→ 输出一行。
# │          筛选步不把 6 个属性并成一次 xprop 调用：xprop 对每个属性名各发一次请求，并进去会让
# │          占绝大多数的非受管窗也付 6 次往返（实测比原版还慢）。
# │          输出格式与原来逐字节相同（battery.py / smoke.py 按它解析）：
# │          「0xID x+y WxH dec=0x.. desk=.. sticky=.. class=.. name="..."」（标题含引号，与原来一致）
# └────────────────────────────────────────────────────────────────────────────
export DISPLAY=:95
for w in $(xwininfo -root -tree 2>/dev/null | awk '/^ +0x[0-9a-f]+ /{print $1}'); do
  # 先只查 WM_STATE：没有它的窗（菜单、工具提示、面板内部窗……占根窗下窗口的绝大多数）到此为止
  st=$(xprop -id "$w" WM_STATE 2>/dev/null)
  case "$st" in
    *"WM_STATE(WM_STATE)"*) ;;
    *) continue ;;
  esac
  xi=$(xwininfo -id "$w" 2>/dev/null) || continue
  case "$xi" in
    *"Map State: IsViewable"*) ;;
    *) continue ;;
  esac
  # 受管且可见的窗才付其余属性的往返：一次 xprop 调用全取（原来是 4 次）
  props=$(xprop -id "$w" KWM_WIN_DECORATION KWM_WIN_DESKTOP KWM_WIN_STICKY WM_CLASS WM_NAME 2>/dev/null)
  # 属性值：xprop 对每个存在的属性打一行「NAME(NAME) = 值」，不存在的打「NAME:  no such property …」
  # （不含「= 」，$2 为空，与原来单独查询时的结果一致）。WM_NAME 的类型可能是 STRING/COMPOUND_TEXT/
  # UTF8_STRING，所以按「WM_NAME(」前缀匹配而不写死类型；值仍取第一个「= 」之后到下一个「= 」之前。
  # 字段分隔符用 0x1F 而不是制表符：read 的 IFS 里制表符属空白类，连续两个会被并成一个分隔符，
  # 空值（不存在的属性）就被吃掉、后面整体错位（kpanel 的窗没有 KWM_WIN_DESKTOP，实测踩到）
  IFS=$'\x1f' read -r dec dk stk cls name < <(printf '%s\n' "$props" | awk -F'= ' '
    /^KWM_WIN_DECORATION\(/ { dec = $2 }
    /^KWM_WIN_DESKTOP\(/    { dk  = $2 }
    /^KWM_WIN_STICKY\(/     { stk = $2 }
    /^WM_CLASS\(/           { cls = $2 }
    /^WM_NAME\(/            { name = $2 }
    END {
      gsub(/"/, "", cls); sub(/,.*/, "", cls)       # "kvt", "Kvt" → kvt
      printf "%s\037%s\037%s\037%s\037%s\n", dec, dk, stk, cls, name
    }')
  geo=$(printf '%s\n' "$xi" | awk '/Absolute upper-left X/{x=$NF} /Absolute upper-left Y/{y=$NF} /Width/{w=$NF} /Height/{h=$NF} END{print x"+"y" "w"x"h}')
  echo "$w $geo dec=$dec desk=$dk sticky=$stk class=$cls name=$name"
done
