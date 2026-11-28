#!/bin/bash
# tests/gui/clients.sh — 列出 :95 上全部可见受管客户窗（带 WM_STATE 且已映射）及几何/装饰/桌面/粘滞/类名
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
