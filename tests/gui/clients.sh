#!/bin/bash
# tests/gui/clients.sh — 列出 :95 上全部可见受管客户窗（带 WM_STATE 且已映射）及几何/装饰/桌面/粘滞/类名
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 遍历虚拟屏根窗下的全部窗口，挑出「带 WM_STATE 且已映射」的受管客户窗，
# │        每个窗口打印一行：几何、KWM 的装饰/桌面/粘滞属性、类名、标题
# │ Why  : 回归、冒烟、差分、延迟各测试都要知道「屏幕上现在有哪些窗口、在哪、多大」——
# │        窗口是否出现、是否回到原位，是这些测试断言「功能生效 / 状态恢复」的判据；
# │        只认 WM_STATE + IsViewable，菜单等没有 WM_STATE 的窗与未映射的窗自然被排除
# │  Who  : battery.py 的 wins()/find_win() 调用并解析输出（面板等由它按 dec=/class= 再筛）；
# │        也可手工执行查看当前窗口
# │  When : 每次断言窗口状态时（一条测试里会被调用几十次，所以只跑 xwininfo/xprop，不截图）
# │  Where: 虚拟屏 :95（显示号在此写死，绝不继承调用方的 DISPLAY）
# │  How  : 伪代码：xwininfo -root -tree 取全部窗口 ID → 逐窗 xprop 查 WM_STATE（没有即跳过）
# │        → Map State 不是 IsViewable 即跳过 → xwininfo 取绝对坐标与宽高 → xprop 取
# │        KWM_WIN_DECORATION / KWM_WIN_DESKTOP / KWM_WIN_STICKY → WM_CLASS 取类名（逗号前一段）、
# │        WM_NAME 取标题 → 按固定格式输出一行
# 输出每行：0xID x+y WxH dec=0x.. desk=.. sticky=.. class=.. name="..."
export DISPLAY=:95
for w in $(xwininfo -root -tree 2>/dev/null | awk '/^ +0x[0-9a-f]+ /{print $1}'); do
  xprop -id $w WM_STATE 2>/dev/null | grep -q "WM_STATE(WM_STATE)" || continue
  st=$(xwininfo -id $w 2>/dev/null | awk '/Map State/{print $3}')
  [ "$st" = "IsViewable" ] || continue
  geo=$(xwininfo -id $w | awk '/Absolute upper-left X/{x=$NF} /Absolute upper-left Y/{y=$NF} /Width/{w=$NF} /Height/{h=$NF} END{print x"+"y" "w"x"h}')
  dec=$(xprop -id $w KWM_WIN_DECORATION 2>/dev/null | awk -F'= ' '{print $2}')
  dk=$(xprop -id $w KWM_WIN_DESKTOP 2>/dev/null | awk -F'= ' '{print $2}')
  stk=$(xprop -id $w KWM_WIN_STICKY 2>/dev/null | awk -F'= ' '{print $2}')
  cls=$(xprop -id $w WM_CLASS 2>/dev/null | awk -F'= ' '{print $2}' | tr -d '"' | cut -d, -f1)
  name=$(xprop -id $w WM_NAME 2>/dev/null | awk -F'= ' '{print $2}')
  echo "$w $geo dec=$dec desk=$dk sticky=$stk class=$cls name=$name"
done
