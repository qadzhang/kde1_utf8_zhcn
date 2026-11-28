#!/bin/bash
# tests/gui/kvt_asan.sh — 编一份带 AddressSanitizer 的 kvt，供终端模糊测试查内存错误（不碰构建树）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 按构建树里 kvt 目标自己的编译/链接参数，把 kvt 的源文件另行编译成带
# │        AddressSanitizer 的可执行文件，放进 $K1T_ROOT/asanprefix/bin/kvt；
# │        该前缀的 lib / tqt3 / share 指向被测安装树（K1T_PREFIX）。完成后打印用法。
# │ Why  : 屏幕缓冲（screen.c）的分配大小与搬动逻辑出错时，普通构建往往只是「偶尔花屏」，
# │        要靠运气才崩；消毒器构建会在越界读写、重叠拷贝发生的那一刻报出来并退出。
# │        不能直接给构建树加 -fsanitize=address：那会让整个 kdebase 全量重编。
# │ Who  : 维护者改过 kvt 的 screen.c / command.c 之后运行，随后跑 kvt_fuzz.py。
# │ When : 需要时；产物在 $K1T_ROOT 下，不进仓库、不进 deb 包。
# │ Where: 编译输出在 $K1T_ROOT/asan/；ASAN 报告写到 $K1T_ROOT/asan/Report.<pid>。
# │ How  : 伪代码：
# │          从 flags.make 取宏与头文件路径，从 link.txt 取链接库表
# │          逐个 .c 用 gcc、main.C 用 g++，加 -fsanitize=address -g -O1 编成目标文件
# │          用同一条库表链接成 kvt.asan
# │          bin/kvt 是一层包装：设 ASAN_OPTIONS（报告落文件、遇错即停）后 exec kvt.asan
# └────────────────────────────────────────────────────────────────────────────
# 用法：K1T_PREFIX=<仓库>/staging/usr/kde1 tests/gui/kvt_asan.sh
#       随后：K1T_PREFIX=$K1T_ROOT/asanprefix python3 tests/gui/kvt_fuzz.py
set -eu
ROOT=${K1T_ROOT:-/tmp/k1sim}
PREFIX=${K1T_PREFIX:-/usr/kde1}
REPO=$(cd "$(dirname "$0")/../.." && pwd)
B=$REPO/kdebase/build/kvt
SRC=$REPO/kdebase/kvt
[ -f "$B/CMakeFiles/kvt.dir/link.txt" ] || { echo "kvt_asan: 构建树里没有 kvt 目标（先跑一次 build.sh）: $B" >&2; exit 1; }
OUT=$ROOT/asan
P=$ROOT/asanprefix
rm -rf "$OUT" "$P"
mkdir -p "$OUT" "$P/bin"
FM=$B/CMakeFiles/kvt.dir/flags.make
DEF=$(grep '^C_DEFINES' "$FM" | sed 's/^C_DEFINES = //')
INC=$(grep '^C_INCLUDES' "$FM" | sed 's/^C_INCLUDES = //')
CXXINC=$(grep '^CXX_INCLUDES' "$FM" | sed 's/^CXX_INCLUDES = //')
LIBS=$(sed 's/.* -o kvt //' "$B/CMakeFiles/kvt.dir/link.txt")
ASAN="-fsanitize=address -fno-omit-frame-pointer -g -O1"
cd "$OUT"
for f in command screen utmp xsetup debug resources grkelot; do
  gcc -c $ASAN $DEF $INC -Wno-write-strings "$SRC/$f.c" -o "$f.o"
done
g++ -c $ASAN -include "$REPO/port/q1compat.h" -fpermissive -std=c++98 -Wno-write-strings $DEF $CXXINC "$SRC/main.C" -o main.C.o
g++ $ASAN command.o screen.o utmp.o xsetup.o debug.o resources.o main.C.o grkelot.o -o "$P/bin/kvt.asan" $LIBS
for d in lib tqt3 share; do ln -s "$PREFIX/$d" "$P/$d"; done
cat > "$P/bin/kvt" <<WRAP
#!/bin/sh
# 由 tests/gui/kvt_asan.sh 生成：带 AddressSanitizer 的 kvt 的包装（报告落文件、遇错即停）
export ASAN_OPTIONS=log_path=$OUT/Report:halt_on_error=1:detect_leaks=0
exec "$P/bin/kvt.asan" "\$@"
WRAP
chmod +x "$P/bin/kvt"
echo "kvt_asan: 已生成 $P/bin/kvt"
echo "  跑模糊：K1T_PREFIX=$P python3 $REPO/tests/gui/kvt_fuzz.py"
echo "  报告：  ls $OUT/Report.*   （没有文件 = 没有内存错误）"
