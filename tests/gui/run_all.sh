#!/bin/bash
# tests/gui/run_all.sh — 一条命令跑完全部 GUI 测试（沙箱独占，虚拟屏 :95）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 在 :95 沙箱里依次跑回归电池、冒烟巡检、延迟门禁、终端模糊、合成器差分、带 AddressSanitizer
# │          的终端模糊；各项输出落 $K1T_ROOT/final_*.log，末尾打印各项退出码；任一项失败则本脚本退出码为 1。
# │ Why  : 发版前的全量验证项多，手工逐条跑既费时又容易漏；一条命令跑完并给出汇总。
# │ Who  : 维护者；改动 kdelibs/kdeui、kwm、合成器、kvt 或 TQt 补丁之后。
# │ When : 需要全量验证时。要求 7 个模块已构建（先 ./build.sh）。
# │ Where: 在仓库任意位置执行；被测安装树由 K1T_PREFIX 指定，缺省 /usr/kde1。
# │ How  : 伪代码——
# │          1. 起沙箱（K1T_STATS=4：回归电池里的合成器统计要用）
# │          2. 逐项跑，每项上限 3000 秒，退出码记进汇总；有不通过的记下
# │          3. 另编一份带 AddressSanitizer 的 kvt，把 K1T_PREFIX 换成 $K1T_ROOT/asanprefix 再压 200 份语料
# │          （只清 $K1T_ROOT/asan/ 下的旧报告；该目录里没有 Report.* 文件 = 没有内存错误）
# │          4. 不关沙箱——差分测试会自行重启沙箱，收尾请显式执行 tests/gui/sim.sh stop
# └─────────────────────────────────────────────────────────────────
# 用法：K1T_PREFIX=<仓库>/staging/usr/kde1 tests/gui/run_all.sh
#       之后：tests/gui/sim.sh stop
R=$(cd "$(dirname "$0")/../.." && pwd)
ROOT=${K1T_ROOT:-/tmp/k1sim}
cd "$R" || exit 1
mkdir -p "$ROOT"
fail=0
K1T_STATS=4 tests/gui/sim.sh start 1920x992 xfce > "$ROOT/final_sim.log" 2>&1; rc=$?
echo "sim start exit=$rc"; [ "$rc" = 0 ] || fail=1
run() { name=$1; shift; timeout 3000 "$@" > "$ROOT/final_$name.log" 2>&1; rc=$?; echo "$name exit=$rc"; [ "$rc" = 0 ] || fail=1; }
run regression python3 -u tests/gui/regression.py
run smoke python3 -u tests/gui/smoke.py
run latency python3 -u tests/gui/latency.py
run fuzz env K1T_FUZZ_N=24 python3 tests/gui/kvt_fuzz.py
run differential python3 -u tests/gui/differential.py
tests/gui/kvt_asan.sh > "$ROOT/final_asan_build.log" 2>&1; rc=$?
echo "asan_build exit=$rc"; [ "$rc" = 0 ] || fail=1
rm -f "$ROOT"/asan/Report.*
K1T_PREFIX="$ROOT/asanprefix" K1T_FUZZ_N=200 K1T_FUZZ_SEED=${K1T_FUZZ_SEED:-20261129} \
  timeout 3000 python3 tests/gui/kvt_fuzz.py > "$ROOT/final_fuzz_asan.log" 2>&1; rc=$?
echo "fuzz_asan exit=$rc"; [ "$rc" = 0 ] || fail=1
[ "$fail" = 0 ] && echo "ALL PASS" || echo "SOME FAILED"
exit $fail
