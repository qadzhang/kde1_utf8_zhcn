#!/bin/bash
# tests/gui/run.sh — 在沙箱会话环境里执行一条命令（仅 :95）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 给「单独启动某个 KDE1 程序做复现/调试」准备与沙箱会话相同的环境
# │ Why  : 必须与沙箱会话同环境：同一 HOME 副本、同一私有 dbus、显示强制 :95；
# │        绝不继承调用方（真机会话）的 DISPLAY/DBUS
# │ Who  : 维护者与代理在开发 shell 里手工执行；被启动的程序继承本脚本导出的整套环境
# │ When : 沙箱会话已启动（sim.sh start 之后）时；此时没有沙箱会话则拿不到私有总线地址
# │        （DBUS 变量被清除），语言退回 K1T_LANG / zh_CN.UTF-8
# │ Where: 仓库 tests/gui/；工作目录切到沙箱 HOME 副本（$K1T_ROOT/home），
# │        程序落在里面的文件不碰真机目录
# │ How  : 私有总线地址取 sim.sh 记在 $K1T_ROOT/bus_addr 的值（旧会话退而从 :95 的 kpanel environ 捞），
# │        取不到即拒绝运行——地址留空会让 libdbus 回落到真机总线；其余变量在此重设。
# │        与 sim.sh 同样的两道对外隔离：打印走沙箱打印桩（$ROOT/bin 排在 PATH 最前）、
# │        音频流进沙箱的空输出设备（PULSE_SINK 取 sim.sh 记下的设备名）
# └──────────────────────────────────────────────────────────────────────────
# 用法：run.sh <命令> [参数...]        K1T_PREFIX=<前缀> 时改用该安装树
set -u
ROOT=${K1T_ROOT:-/tmp/k1sim}
H=$ROOT/home
PREFIX=${K1T_PREFIX:-/usr/kde1}
export HOME=$H
export DISPLAY=:95
# 与沙箱会话同一语言（sim.sh 把它记在 kpanel 进程环境里；取不到时用 K1T_LANG 或简体中文）
_kp=""; for _p in $(pgrep -u "$(id -un)" -x kpanel); do
  if tr '\0' '\n' < /proc/$_p/environ 2>/dev/null | grep -q '^DISPLAY=:95$'; then _kp=$_p; break; fi; done
if [ -n "$_kp" ]; then export LANG="$(tr '\0' '\n' < /proc/$_kp/environ | grep '^LANG=' | cut -d= -f2-)"; fi
export LANG="${K1T_LANG:-${LANG:-zh_CN.UTF-8}}"
# [KDE1 Revival 2026-12] 原写法 tr '_' ':' 把 zh_CN 变成了 zh:CN。LANGUAGE 是冒号分隔的语言列表：
# 先写完整的 zh_CN，再写只带语言的 zh（现代 gettext 工具用它做回退；KDE1 自己读的是 LANG / KDE_LANG）
_k1l="${LANG%%.*}"; export LANGUAGE="${_k1l}:${_k1l%%_*}"; unset _k1l
export KDEDIR="$PREFIX" TQTDIR="$PREFIX/tqt3"
export PATH="$PREFIX/bin:/usr/local/bin:/usr/bin:/bin"
[ -z "${K1T_REAL_PRINT:-}" ] && [ -d "$ROOT/bin" ] && export PATH="$ROOT/bin:$PATH"
[ -f "$ROOT/pulse_sink" ] && export PULSE_SINK="$(cat "$ROOT/pulse_sink")"
export LD_LIBRARY_PATH="$PREFIX/lib:$PREFIX/tqt3/lib"
export XMODIFIERS=@im=fcitx QT_IM_MODULE=fcitx GTK_IM_MODULE=fcitx
export XDG_RUNTIME_DIR=/run/user/$(id -u)
unset DBUS_SESSION_BUS_ADDRESS DBUS_SESSION_BUS_PID
# 私有总线地址：优先取 sim.sh 记下的 $ROOT/bus_addr；旧会话没有这个文件时再从 :95 的 kpanel environ 里捞。
# 绝不允许留空运行：地址为空时 libdbus 会回落到 ~/.dbus/session-bus-address 指向的真机会话总线，
# 被测程序就会注册到用户真正在用的桌面上去（曾因此在真机总线上抢走过 watcher 名）
b=""
[ -s "$ROOT/bus_addr" ] && b=$(head -n 1 "$ROOT/bus_addr")
if [ -z "$b" ]; then
  for pid in $(pgrep -u "$(id -un)" -x kpanel); do
    if tr '\0' '\n' < /proc/$pid/environ 2>/dev/null | grep -q '^DISPLAY=:95$'; then
      b=$(tr '\0' '\n' < /proc/$pid/environ | grep '^DBUS_SESSION_BUS_ADDRESS=' | cut -d= -f2-)
      [ -n "$b" ] && break
    fi
  done
fi
if [ -z "$b" ]; then
  echo "run.sh: 取不到沙箱私有总线地址（沙箱没起来？先 sim.sh start）——为避免误连真机总线，拒绝运行" >&2
  exit 1
fi
export DBUS_SESSION_BUS_ADDRESS="$b"
cd "$H"
exec "$@"
