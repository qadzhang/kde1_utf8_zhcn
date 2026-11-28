#!/bin/bash
# tests/gui/verify_installed.sh — 安装树终验：被测对象换成系统里已安装的 /usr/kde1 与官方包装脚本
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 不设 K1T_PREFIX 起沙箱（沙箱因此用系统里已安装的 /usr/kde1 与 /usr/bin/startkde-kde1），
# │          依次跑回归电池、冒烟巡检、延迟门禁，然后关沙箱；各项输出落 $K1T_ROOT/installed_*.log。
# │ Why  : run.sh 之外的安装路径才是用户真正走的那条：apt 装进 /usr/kde1、经 lightdm 调官方包装脚本启动。
# │          对着仓库暂存区跑通不等于装进系统后没问题，所以打包安装之后必须对着安装树再验一遍。
# │ Who  : 维护者；dpkg/apt 安装新打的包之后。
# │ When : 每次安装或重装之后。要求当前用户没有别的 :95 沙箱在跑（本脚本会先停掉它）。
# │ Where: 在仓库任意位置执行；只读 /usr/kde1，不改系统里的任何东西。
# │ How  : 伪代码——
# │          1. 停掉现有沙箱 → 以缺省前缀重起（HOME 仍是副本、总线仍是私有的、显示仍是 :95）
# │          2. 逐项跑，每项上限 3000 秒，退出码记进汇总
# │          3. 关沙箱；有不通过的则退出码为 1
# └─────────────────────────────────────────────────────────────────
# 用法：tests/gui/verify_installed.sh
R=$(cd "$(dirname "$0")/../.." && pwd)
ROOT=${K1T_ROOT:-/tmp/k1sim}
cd "$R" || exit 1
mkdir -p "$ROOT"
unset K1T_PREFIX
fail=0
tests/gui/sim.sh stop > /dev/null 2>&1
K1T_STATS=4 tests/gui/sim.sh start 1920x992 xfce > "$ROOT/installed_sim.log" 2>&1; rc=$?
echo "sim(installed) start exit=$rc"; [ "$rc" = 0 ] || fail=1
run() { name=$1; shift; timeout 3000 "$@" > "$ROOT/installed_$name.log" 2>&1; rc=$?; echo "$name exit=$rc"; [ "$rc" = 0 ] || fail=1; }
run regression python3 -u tests/gui/regression.py
run smoke python3 -u tests/gui/smoke.py
run latency python3 -u tests/gui/latency.py
tests/gui/sim.sh stop > /dev/null 2>&1
[ "$fail" = 0 ] && echo "ALL PASS" || echo "SOME FAILED"
exit $fail
