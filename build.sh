#!/bin/sh
#
#  Modified for the KDE1 Revival Project, 2026
#  Maintainer: <维护者姓名> <邮箱>
#  Modifications written with GLM-5.3 (Z.ai)
#  Modifications written with GLM-5.4 (Z.ai)
#  （本脚本继承自上游 NishiOwO/kde1；2026-08 起改为「构建 + DESTDIR 暂存」模式，
#    取消 sudo 直接安装——正式安装一律通过 deb 包，见 AGENTS.md §1 目标 5；
#    2026-08 底座由 Qt 1.45 更换为 TQt3 r14.1.6，构建段见下方 tqt3 部分；
#    2026-11 编译标志统一采用 dpkg-buildflags 并按标志变化自动重配）
#
# ┌─ What : 一键按序构建 TQt3 底座与 6 个 KDE1 模块，安装结果统一装入 ./staging 暂存区
# │  Why  : KDE 1 各模块有严格的构建顺序依赖（各模块要用 tqt3 的头文件/库/moc，
# │         kdelibs 之后才是应用），须按序构建；同时本项目规定正式安装只经 deb 包、
# │         构建脚本不得 sudo 写入系统目录，故统一重定向到仓库内暂存区，
# │         开发期直接从暂存区运行验证——零提权、零系统侵入
# │  Who  : 由维护者在仓库根目录执行；与 clean.sh 逆向配合（清理 tqt3-build/、
# │         各模块 build/ 与 staging/）
# │  When : 源码就位后执行；任一步失败可重复执行——TQt3 段凭标记文件断点续跑，
# │         KDE 模块段每次都跑 make（按时间戳增量）与 make install（只拷变化文件）
# │  Where: 仓库根目录；TQt3 构建于 tqt3-build/（tqt3/ 快照保持 pristine 永不落笔），
# │         KDE 模块编译产物在各模块 build/ 子目录，安装暂存于 ./staging/<prefix>
# │  How  : 见下方伪代码
#
# 伪代码：
#   1. 平台探测：若是 NetBSD，导出 X11R7/pkg 的头文件与库搜索路径（其他平台跳过）
#   2. 解析 --prefix=（默认 /usr/kde1）：
#        a. prefix 是 deb 安装后的最终系统路径；KDE 模块的 CMake 安装映射到
#           ./staging<prefix>；TQt3 安装到 ./staging<prefix>/tqt3（独立子树，
#           卸载干净、TQTDIR 明确）
#        b. 把 staging<prefix>/bin 与 staging<prefix>/tqt3/bin 加入 PATH ——
#           后续模块的 CMake 经 PATH 找到刚安装的 tqmoc
#        c. 把两个 lib 目录加入 LD_LIBRARY_PATH —— 后续模块链接时能找到 libtqt-mt
#        d. 给 cmake 追加 CMAKE_PREFIX_PATH=staging<prefix> —— 供 find_package/
#           find_path 命中暂存区里先前模块的安装
#   3. 并发度：取 /proc/cpuinfo 中 processor 行数；取不到（容器等）回退 4
#   4. TQt3 构建（tqt3/ 快照零修改，章程红线）：
#        a. 若 tqt3-build/ 不存在：拷贝 tqt3/ → tqt3-build/，按文件名序打入
#           tqt3-patches/*.patch（数量与清单见 tqt3-patches/README.md）；
#           若已存在但补丁集指纹变了（补丁有增删改）：把被补丁触及的文件从
#           快照拷回、重新打入全部补丁、删 built/installed 标记强制增量重编重装
#        b. 无 configured 标记则 configure（thread/xft/xrender/system 三方库/
#           xrandr；configure 完成后把 dpkg-buildflags 里的加固选项追加进 .qmake.cache——
#           TQt3 的 qmake 不读环境里的 CFLAGS/CXXFLAGS，见下方「TQt3 底座的加固标志」）
#           -L 多架构库路径；prefix 用最终真实路径使插件路径烧入正确值）
#        c. 无 built 标记则 make -jN
#        d. 无 installed 标记则手动拷贝产物到暂存区（bin/lib/include/plugins/
#           mkspecs；include 用 cp -rL 解符号链接——不用 make install，
#           因 TQt3 的 qmake 会把 prefix 相对化、与 INSTALL_ROOT 拼接出坏路径）
#           → 头文件内容戳（k1_stamp_headers：按 sha256 对账，变化的 touch 到现在，下游必然重编）
#   5. 对 6 个 KDE 模块依序（模块清单与 clean.sh 必须保持同步，见 AGENTS.md §6 第 7 条）：
#        mkdir build/ → 无 configured 标记则 cmake 配置并落标记 →
#        每次 make -jN（增量）→ 每次 make install DESTDIR=<仓库>/staging
#        → kdelibs 之后做头文件内容戳（下游 5 个模块据此决定是否重编）；
#        任一步失败：向 stderr 输出含位置与原因的中文错误并立即退出非零
#      （configured 标记缓存昂贵的 cmake 配置；make/install 天然增量无需标记——
#        历史上 built/installed 标记曾把首次构建后的源码修改全部无声跳过，已废弃）
#   6. 全部完成后输出从暂存区运行桌面的环境变量提示（含 TQTDIR 与
#      QT_PLUGIN_PATH——后者保证开发期从暂存区加载图片格式插件）

# ── 平台适配：NetBSD 的 X11 与第三方包装在 /usr/X11R7 与 /usr/pkg 下，
#    默认搜索路径不含它们，导出后供下方 cmake 调用的编译器拾取；其他平台此段为空操作
args="-DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++  -DCMAKE_POLICY_VERSION_MINIMUM=3.5"
if [ "`uname -s`" = "NetBSD" ]; then
	CPPFLAGS="-I/usr/X11R7/include -I/usr/pkg/include"
	LDFLAGS="-L/usr/X11R7/lib -L/usr/pkg/lib"
	CXXFLAGS="$CPPFLAGS"
	CFLAGS="$CPPFLAGS"
	export CXXFLAGS CFLAGS LDFLAGS
fi

# ── 参数解析：目前仅识别 --prefix=（默认 /usr/kde1）；随后组装暂存区路径与
#    PATH/LD_LIBRARY_PATH/CMAKE_PREFIX_PATH 三个查找链（见文件头伪代码第 2 步）
prefix="/usr/kde1"
for i in $@; do
	case "$i" in
		--prefix=*)
			prefix=`echo $i | sed "s/--prefix=//g"`
			;;
	esac
done
staging="$PWD/staging"
args="$args -DCMAKE_INSTALL_PREFIX=$prefix -DCMAKE_PREFIX_PATH=$staging$prefix"
# KDE1_REPO_ROOT：FindTQt3.cmake 定位 port/ 脚手架的仓库根（安装版探测文件
# 自身路径推不出仓库根，必须显式传入）
args="$args -DKDE1_REPO_ROOT=$PWD"
# ── KDE 模块找包辅助（What/Why）：kdelibs 把 FindKDE1.cmake 装到 <CMAKE_ROOT>/Modules、
#    且 KDE1InstallDirs.cmake 硬编码 /usr/kde1 真实路径——DESTDIR 暂存模式下二者均不可达，
#    故显式传入模块搜索路径与全部 find 结果的 cache 值（find_path/find_library 见 cache
#    已定义即跳过），使 kdelibs 之后的 5 个模块在零系统安装下互相找到暂存区里的产物
args="$args -DCMAKE_MODULE_PATH=$staging/usr/share/cmake-3.25/Modules"
args="$args -DKDE1_INCLUDE_DIR=$staging$prefix/include/kde1"
for lib in kdecore kdeui kfile kfm kimgio khtmlw jscript mediatool kspell; do
	args="$args -DKDE1_`echo $lib | tr a-z A-Z`=$staging$prefix/lib/lib$lib.so"
done
PATH="$staging$prefix/bin:$staging$prefix/tqt3/bin:$PATH"
LD_LIBRARY_PATH="$staging$prefix/lib:$staging$prefix/tqt3/lib:$LD_LIBRARY_PATH"
export PATH LD_LIBRARY_PATH

# ── 并发度：/proc/cpuinfo 的 processor 行数即逻辑核数；取不到时回退 4
count=`grep processor /proc/cpuinfo | wc -l | sed "s/ //g"`
if [ "$count" = "0" ]; then
	count=4
fi

# ── 编译标志（What/Why/Who/When/Where/How）──────────────────────────────────────
#   What : 全部构建（TQt3 底座 + KDE1 六模块）统一用 Debian 的构建标志 dpkg-buildflags：
#          -O2 -g、栈保护、_FORTIFY_SOURCE、-Wformat -Werror=format-security、relro 链接。
#   Why  : 两条产出路径必须同一套标志。此前开发期构建不带任何标志（cmake 空配置 = -O0、无加固），
#          而 dpkg-buildpackage 之下 debhelper 会导出 dpkg-buildflags——结果源码包按 Debian 标准
#          流程构建时在 kdebase 就因 31 处「译文当格式串」触发 -Werror=format-security 编译失败，
#          开发期构建却毫无察觉；装出来的 deb 与用户自己从源码包构建的 deb 也是两种二进制。
#   Who  : TQt3 的 configure/make 与各模块的 cmake；非 Debian 环境（没有 dpkg-buildflags）不设任何标志。
#          注意：cmake 直接读环境里的 CFLAGS/CXXFLAGS/LDFLAGS；TQt3 的 qmake 不读——它只认 mkspec 与
#          .qmake.cache 里的 QMAKE_* 变量，加固选项由下方「TQt3 底座的加固标志」一段另行传入
#   When : 构建开始前一次。环境里已有 CFLAGS/CXXFLAGS（dpkg-buildpackage 之下）时原样沿用。
#   How  : 伪代码——
#          1. 环境里没有 CFLAGS/CXXFLAGS 且有 dpkg-buildflags → 导出它的 CPPFLAGS/CFLAGS/CXXFLAGS/LDFLAGS
#          2. CPPFLAGS 并进 CFLAGS/CXXFLAGS 后清空：cmake 只认 CFLAGS/CXXFLAGS/LDFLAGS 三个环境变量，
#             单独的 CPPFLAGS（-D_FORTIFY_SOURCE=2）会被丢掉
#          3. 把标志签名叫 k1_flags；各构建树把它记在 .flags-applied，签名一变就重新配置
#             （TQt3 整树重建、模块删 configured 标记），不让新旧两种标志编出的对象文件混在一起；
#             TQt3 的加固选项与 configure 选项也计入签名
if [ -z "${CFLAGS:-}${CXXFLAGS:-}" ] && command -v dpkg-buildflags >/dev/null 2>&1; then
	eval "$(dpkg-buildflags --export=sh)"
fi
if [ -n "${CPPFLAGS:-}" ]; then
	CFLAGS="${CFLAGS:-}${CFLAGS:+ }$CPPFLAGS"
	CXXFLAGS="${CXXFLAGS:-}${CXXFLAGS:+ }$CPPFLAGS"
	CPPFLAGS=""
fi
export CFLAGS CXXFLAGS CPPFLAGS
export LDFLAGS="${LDFLAGS:-}"
k1_flags="C=[$CFLAGS] X=[$CXXFLAGS] L=[${LDFLAGS:-}]"

# ┌─ TQt3 底座的加固标志（What/Why/Who/When/Where/How）
#   What : 从 dpkg-buildflags 给出的编译/链接标志里挑出加固选项，configure 之后写进 tqt3-build/.qmake.cache：
#          QMAKE_CFLAGS / QMAKE_CXXFLAGS 追加栈保护、_FORTIFY_SOURCE 等；QMAKE_LFLAGS 追加 relro。
#          不带过来的：-g / -O2（mkspec 自己给：QMAKE_CFLAGS 有 -g，发行版带 -O2）、
#          -ffile-prefix-map（调试路径映射，与加固无关）、-Wformat -Werror=format-security
#          （对上游快照代码一票否决——一处不过整树编不出来，而 TQt3 不经手用户输入的格式串）、-Wdate-time
#   Why  : TQt3 的 qmake 不读环境里的 CFLAGS/CXXFLAGS：mkspec 把 QMAKE_CFLAGS 写死成
#          "-pipe -g …"，生成的 Makefile 里只有它自己的标志。实测底座库 libtqt-mt 一个 __stack_chk_fail、
#          一个 __*_chk 符号都没有——与各模块的标志不是一套，README 里「同一套标志」的说法对底座不成立。
#          .qmake.cache 是 configure 自己存放附加标志的地方（-I/-L 就以 "QMAKE_CXXFLAGS+= …" 的形式写在那里）；
#          生成的各个 Makefile 都依赖它，追加之后下一趟 make 会重新生成 Makefile 再编译
#   Who  : build.sh 的 TQt3 构建段；被测对象 tqt3-build/ 里的 libtqt-mt 与插件
#   When : 环境标志定下来之后算一次；configure 成功之后写入
#   Where: tqt3-build/.qmake.cache（构建树内的文件，pristine 快照 tqt3/ 不动）
#   How  : 伪代码——逐个令牌看 CXXFLAGS：以 -fstack-protector 开头、-D_FORTIFY_SOURCE=、-fstack-clash-protection、
#          -fcf-protection、-D_GLIBCXX_ASSERTIONS → 收进加固集合；逐个令牌看 LDFLAGS：-Wl,-z,relro /
#          -Wl,-z,now / 二者合一 → 收进链接加固集合。环境里没有标志（非 Debian）→ 两个集合为空，什么都不写
k1_tqt_hard=""
for k1_f in $CXXFLAGS; do
	case "$k1_f" in
	-fstack-protector*|-D_FORTIFY_SOURCE=*|-fstack-clash-protection|-fcf-protection*|-D_GLIBCXX_ASSERTIONS)
		k1_tqt_hard="$k1_tqt_hard${k1_tqt_hard:+ }$k1_f" ;;
	esac
done
k1_tqt_hard_l=""
for k1_f in ${LDFLAGS:-}; do
	case "$k1_f" in
	-Wl,-z,relro|-Wl,-z,now|-Wl,-z,relro,-z,now)
		case " $k1_tqt_hard_l " in *" $k1_f "*) ;; *) k1_tqt_hard_l="$k1_tqt_hard_l${k1_tqt_hard_l:+ }$k1_f" ;; esac ;;
	esac
done
# configure 选项写在一个变量里：指纹把它与加固选项一并记下，改了任何一项都会从 pristine 快照重建构建树
# （configure 只在没有 configured 标记时跑一次；对象文件不随命令行标志变化而重编，只能整树重来）。
# -xrandr：屏幕分辨率变了（虚拟机窗口拉伸、显示器切换、笔记本合盖接坞）TQt3 收到 XRandR 事件后更新
# Xlib 的屏幕尺寸与 QApplication::desktop() 的几何——原来写 -no-xrandr，这两个缓存自登录起永不过期，
# 之后弹出的菜单按旧屏幕尺寸裁边、桌面图标按旧尺寸排布。libxrandr 是 kcompmgr 的既有依赖，不新增包。
# 不带 -Werror=format-security 的理由见上。其余选项的说明见下方 configure 处的注释。
k1_tqt_cfg="-fast -xft -xrender -qt-gif -no-xcursor -xrandr -no-nis -no-imgfmt-mng -system-zlib -system-libpng -system-libjpeg -L/usr/lib/x86_64-linux-gnu -I/usr/include"
k1_flags="$k1_flags T=[$k1_tqt_hard|$k1_tqt_hard_l|$k1_tqt_cfg]"

# ┌─ TQt3 底座构建段（取代原 qt1 段） ─────────────────────────────────────────
# │ What : 在 tqt3-build/ 中构建 TQt3 r14.1.6 并把产物拷入暂存区 <prefix>/tqt3
# │ Why  : tqt3/ 是上游 pristine 快照（零修改红线）；一切必要修改以
# │        tqt3-patches/*.patch 形式存在、构建时打入 tqt3-build/——快照与补丁
# │        分离，tqt3 升级时重拉新快照即可（git 地址与版本记录于 README.md）
# │ When : 首次构建；以及 tqt3-patches/ 变化后（自动同步进构建树并增量重编，见下方
# │        「补丁集指纹」；删 tqt3-build/ 则整体重来）
# └─ 三级标记 configured/built/installed 与 KDE 模块一致，断点续跑
tqt3dir="$staging$prefix/tqt3"
# ┌─ 补丁集指纹（What/Why）：tqt3-build/ 一旦建立便长期存在，而 tqt3-patches/ 会随
# │  开发增删改。此前"改了补丁却没删 tqt3-build/"时，改动静默进不了库——实测
# │  踩坑：新增菜单序号补丁后 libtqt 没重编，验证时误以为补丁无效。故把已打入
# │  补丁集的指纹与触及文件清单记在构建树里，每次构建先比对，不一致即自动同步。
# │  How  : 指纹 = 全部补丁内容的 sha256；触及文件 = 各补丁 `+++ b/<路径>` 头去重。
# │        补丁头部的 '#' 说明行不影响 patch 识别（patch 自动跳到首个 diff 头）。
k1_patch_sum=`cat tqt3-patches/*.patch 2>/dev/null | sha256sum | cut -d' ' -f1`
k1_patch_files=`grep -h '^+++ ' tqt3-patches/*.patch 2>/dev/null | sed 's#^+++ b/##; s/[[:space:]].*//' | sort -u`

# 把当前 tqt3-patches/ 下的全部补丁按文件名序打入 tqt3-build/（目录为空则跳过）
k1_apply_patches() {
	for p in tqt3-patches/*.patch; do
		[ -e "$p" ] || continue
		echo "=== TQt3：打入补丁 $p"
		( cd tqt3-build && patch -p1 --forward < "../$p" ) || { echo "错误：补丁 $p 打入失败，已中止" >&2; exit 1; }
	done
}

# ┌─ 头文件内容戳（What/Why/Who/When/Where/How）────────────────────────────────
#   What : 安装树里的头文件按「内容」而不是「时间戳」决定下游要不要重编：每次把头文件装进暂存区之后
#          对安装树做一份 sha256 清单，与上一轮比较——新增或内容变化的头文件 touch 到现在（mtime 比任何
#          已有目标文件都新，依赖它的下游目标必然重编）；内容没变的头文件把 mtime 恢复成上一轮记下的
#          「戳时间」（不是放着不管，原因见 Why 第 2 条）。
#   Why  : 1. cmake install 总是重新拷贝文件并保留源文件的 mtime（实测 cmake 3.25：内容相同也拷、目标
#             mtime 回到源文件 mtime；TQt3 段的 cp 不带 -p 则一律变成现在）。当头文件的源 mtime 比下游模块里
#             「在旧头安装之前编出的目标文件」旧时——典型：别的代理改了 kdelibs 头文件后直接 cmake --build
#             下游模块，之后 build.sh 才把新头装进暂存区——make 判定目标比头新、无需重编，产出与头文件
#             ABI 不一致的二进制（实测 kpanel 启动即段错误：kconfigbase.h 的 writeEntry 返回类型变了）。
#          2. 既然 cmake install 每次都把 mtime 拨回源文件的时间，上一轮 touch 过的头文件到下一轮又变旧——
#             若上一轮 touch 之后下游还没来得及编（构建被打断），这一轮头文件又比目标旧，仍会漏编。
#             所以内容没变的头文件要恢复成上一轮记下的戳时间：下游已编过的，目标比它新、不重编（常规
#             增量构建不受影响）；下游还没编的，目标比它旧、这一轮补编。
#   Who  : build.sh 的 TQt3 段（$tqt3dir/include，下游是全部 6 个 KDE 模块）与主循环的 kdelibs 段
#          （$staging$prefix/include，下游是其后的 5 个模块）。
#   When : 每次把头文件安装进暂存区之后——TQt3 段只在 installed 标记缺失（真的重新拷了）时；
#          kdelibs 段每次 build.sh（make install 每次都跑）。
#   Where: 清单记在各构建树自己的目录里（tqt3-build/.header-stamp、kdelibs/build/.header-stamp，均被
#          git 忽略），每行「sha256 戳时间(纳秒) 相对路径」；首轮没有清单时视为全部变化（下游全量重编一次，
#          顺带修复此前可能已经错配的目标文件）。
#   How  : 伪代码（python3 实现：避开 sh 对路径/时间戳的引号与纳秒精度问题，与下方 qt_plgpath 修正同一写法）：
#            1. 遍历安装树全部普通文件 → 相对路径 → sha256
#            2. 读上一轮清单 {相对路径: (sha256, 戳时间 ns)}；读不到 → 空表（首轮，全部按变化处理）
#            3. 对每个文件：清单里没有 或 sha256 不同 → 变化：mtime 设为现在，戳时间 = 现在
#                          否则 → 没变：当前 mtime ≠ 记录的戳时间（被 cmake install 拨回去了）→ 恢复为戳时间
#            4. 原子写入本轮清单；打印 新增/变化/恢复 的文件数，变化的列出文件名（最多 10 个）
#            5. python 异常退出 → 调用方把安装树全部文件 touch 到现在（宁可多重编，不可漏编）并继续
#   用法：k1_stamp_headers <安装树头文件目录> <记清单的构建目录> <标签>
k1_stamp_headers() {
	if ! python3 - "$1" "$2" "$3" <<'K1STAMP'
import sys, os, hashlib, time
def stamp(hdr, bdir, label):
    if not os.path.isdir(hdr):
        raise RuntimeError('头文件安装目录不存在：%s' % hdr)
    man = os.path.join(bdir, '.header-stamp')
    now = time.time_ns()
    cur = {}
    for dp, dn, fn in os.walk(hdr):
        for f in fn:
            p = os.path.join(dp, f)
            if not os.path.isfile(p):          # 悬空符号链接等
                continue
            with open(p, 'rb') as fh:
                cur[os.path.relpath(p, hdr)] = hashlib.sha256(fh.read()).hexdigest()
    prev = {}
    if os.path.exists(man):
        for line in open(man, encoding='utf-8', errors='surrogateescape'):
            parts = line.rstrip('\n').split(' ', 2)
            if len(parts) == 3:
                prev[parts[2]] = (parts[0], int(parts[1]))
    changed, restored, kept = [], 0, 0
    out = []
    for rel, h in sorted(cur.items()):
        p = os.path.join(hdr, rel)
        st = os.stat(p)
        if rel not in prev or prev[rel][0] != h:
            os.utime(p, ns=(st.st_atime_ns, now))     # 内容新增/变化：戳到现在
            out.append((h, now, rel)); changed.append(rel)
        else:
            stamp = prev[rel][1]
            if st.st_mtime_ns != stamp:
                os.utime(p, ns=(st.st_atime_ns, stamp))   # 内容没变：恢复上一轮的戳时间
                restored += 1
            else:
                kept += 1
            out.append((h, stamp, rel))
    tmp = man + '.tmp'
    with open(tmp, 'w', encoding='utf-8', errors='surrogateescape') as fh:
        for h, t, rel in out:
            fh.write('%s %d %s\n' % (h, t, rel))
    os.replace(tmp, man)
    print('=== 头文件内容戳[%s]：%d 个文件，新增/变化 %d（已 touch 到现在），内容没变 %d（其中恢复戳时间 %d）'
          % (label, len(cur), len(changed), restored + kept, restored))
    for rel in changed[:10]:
        print('    变化：%s' % rel)
    if len(changed) > 10:
        print('    ……另有 %d 个' % (len(changed) - 10))
try:
    stamp(sys.argv[1], sys.argv[2], sys.argv[3])
except Exception as e:        # 任何异常都只报一行原因、退非零，由调用方兜底（见下方警告）
    print('错误：头文件内容戳失败：%s' % e, file=sys.stderr)
    sys.exit(1)
K1STAMP
	then
		echo "警告：头文件内容戳（$3）失败，改为把 $1 下全部文件 touch 到现在——下游会全量重编（宁可多重编，不可漏编）" >&2
		find "$1" -type f -exec touch {} + \
		  || { echo "错误：$1 下文件 touch 失败（权限？），下游可能漏编，已中止" >&2; exit 1; }
	fi
}

# 标志指纹（What/Why）：configure/make 只在建立构建树时读一次环境里的编译标志；标志一变（首次启用
# dpkg-buildflags、换机器、换发行版）就得整树重来，否则新旧两种标志编出的对象文件会混进同一个库
if [ -d tqt3-build ] && [ "`cat tqt3-build/.flags-applied 2>/dev/null`" != "$k1_flags" ]; then
	echo "=== TQt3：编译标志有变化，从 pristine 快照重建构建树 tqt3-build/"
	rm -rf tqt3-build
fi
if [ ! -d tqt3-build ]; then
	echo "=== TQt3：从 pristine 快照建立构建树 tqt3-build/"
	cp -a tqt3 tqt3-build || { echo "错误：拷贝 tqt3/ → tqt3-build/ 失败（磁盘空间？）" >&2; exit 1; }
	k1_apply_patches
	echo "$k1_flags" > tqt3-build/.flags-applied
elif [ "`cat tqt3-build/.patches-applied 2>/dev/null`" != "$k1_patch_sum" ]; then
	# 伪代码：被（现行的或上次记录的）补丁触及的文件先从 pristine 快照拷回 →
	#        重新打入全部补丁 → 删 built/installed 标记，让下面的 make/拷贝增量重做
	echo "=== TQt3：补丁集有变化，同步到构建树 tqt3-build/"
	# What：把被（现行或上次记录的）补丁触及的文件恢复到 pristine 状态，让全部补丁能重新干净打入
	# Why ：此前这个循环接在管道后面、跑在子壳里——cp 失败（磁盘满/权限）无人知晓、exit 也退不出脚本，
	#       该文件仍带旧补丁，随后 patch --forward 判定"已应用"跳过 → 被撤销补丁的旧代码留在库里
	# How ：伪代码：清单（现行触及文件 ∪ 上次记录）经 here-doc 喂给 while（主壳执行，exit 生效）→
	#         逐行：空行跳过；在 pristine 里存在 → cp -a 拷回，失败即报错中止；
	#               不在 pristine 里 → 必是某补丁新增的文件（--- /dev/null），从构建树删除让 patch 重新创建
	while read -r f; do
		[ -n "$f" ] || continue
		if [ -e "tqt3/$f" ]; then
			cp -a "tqt3/$f" "tqt3-build/$f" \
			  || { echo "错误：从 pristine 快照拷回 tqt3/$f 失败（磁盘空间/权限？），补丁集同步中止" >&2; exit 1; }
		else
			rm -f "tqt3-build/$f"
		fi
	done <<K1EOF
$( { echo "$k1_patch_files"; cat tqt3-build/.patches-files 2>/dev/null; } | sort -u )
K1EOF
	k1_apply_patches
	rm -f tqt3-build/built tqt3-build/installed
fi
echo "$k1_patch_sum" > tqt3-build/.patches-applied
echo "$k1_patch_files" > tqt3-build/.patches-files
cd tqt3-build || { echo "错误：进入 tqt3-build/ 失败" >&2; exit 1; }
export TQTDIR="$PWD"
if [ ! -e configured ]; then
	# 配置要点：-thread 必需（TQt3 多线程版库）；-xft/-xrender 是现代字体渲染通道；
	# -qt-gif 必需——TQt3 默认关闭 GIF 解码（历史专利遗留），而 KDE1 大量素材是
	# GIF（ksame 石子图/kworldwatch 世界地图/kodo 指南图等），不解码则这些应用
	# 拿到空 pixmap（ksame 牌面全灰、kworldwatch 直接 abort）；GIF 专利早已过期；
	# -system-* 用 Debian 系统库；-L 补多架构库路径（configure 只认传统路径）；
	# -no-nis 规避 SunRPC 头缺失（现代 glibc 已移除）；prefix 用最终真实路径
	# 使 TQT_INSTALL_PLUGINS 等烧入值与 deb 安装后一致
	# 选项清单在上方 k1_tqt_cfg（与构建标志指纹记在一起）
	( echo yes; sleep 2; echo yes ) | ./configure -thread -prefix "$prefix/tqt3" $k1_tqt_cfg \
		> "$PWD/configure.log" 2>&1 \
	  || { echo "错误：TQt3 configure 失败，详见 tqt3-build/configure.log" >&2; exit 1; }
	# 加固标志（What/Why/How 见上方「TQt3 底座的加固标志」）：追加进 configure 刚写好的 .qmake.cache。
	# 只追加、不改写——configure 写进去的 .qmake.cache 路径、库目录等条目原样保留
	if [ -n "$k1_tqt_hard$k1_tqt_hard_l" ]; then
		{
			echo "# [KDE1 Revival 2026-12] 加固标志：build.sh 追加，来源 dpkg-buildflags（改标志请改 build.sh，不要手改）"
			if [ -n "$k1_tqt_hard" ]; then
				echo "QMAKE_CFLAGS+= $k1_tqt_hard"
				echo "QMAKE_CXXFLAGS+= $k1_tqt_hard"
			fi
			if [ -n "$k1_tqt_hard_l" ]; then
				echo "QMAKE_LFLAGS+= $k1_tqt_hard_l"
			fi
			:
		} >> .qmake.cache || { echo "错误：向 tqt3-build/.qmake.cache 追加加固标志失败（磁盘空间/权限？）" >&2; exit 1; }
	fi
	# XRandr 真的编进去了才算配置成功：configure 的探测结果写在 .qmake.cache 里（链上 libXrandr）；
	# 探测失败时它会静默退回「不支持」，这里拦下来，不让一个悄悄关掉 XRandr 的底座混出去
	grep -q '^QMAKE_LIBS_X11 = -lXrandr ' .qmake.cache 	  || { echo "错误：TQt3 configure 没有启用 XRandr（需要 libxrandr-dev），详见 tqt3-build/configure.log" >&2; exit 1; }
	touch configured
fi
if [ ! -e built ]; then
	# What/Why：designer/uic 等构建期工具链接主库 libtqt-mt（tquic 处理 .ui 时
	# 动态加载），必须把构建树 lib/ 放进运行期查找路径，否则 tquic 报
	# "cannot open shared object file"（KDE1 虽不用 designer，但顶层 make 会遍历）
	LD_LIBRARY_PATH="$TQTDIR/lib:$LD_LIBRARY_PATH"
	export LD_LIBRARY_PATH
	make -j$count > "$PWD/make.log" 2>&1 \
	  || { echo "错误：TQt3 编译失败，详见 tqt3-build/make.log（并发度 $count）" >&2; exit 1; }
	touch built
fi
if [ ! -e installed ]; then
	# 手动拷贝产物（What/Why）：不用 make install——TQt3 的 qmake 会把 prefix
	# 相对化进子 Makefile，与 INSTALL_ROOT 拼出坏路径；产物清单封闭可控：
	# bin（tqmoc/tqmake 及脚本工具）、lib（主库+prl）、include（cp -rL 解符号
	# 链接成实体，q*.h 与 ntq*.h 双套全备）、plugins（图片格式等运行时插件）、
	# mkspecs（tqmake 运行所需）
	# What/Why：先清空目标再拷（幂等重装）——Qt3 configure 生成的 ntqconfig.h
	# 是只读文件，重复安装时 cp 会拒绝覆盖；顺带保证旧版本残留不累积
	rm -rf "$tqt3dir/bin" "$tqt3dir/lib" "$tqt3dir/include" "$tqt3dir/plugins" "$tqt3dir/mkspecs"
	mkdir -p "$tqt3dir/bin" "$tqt3dir/lib" "$tqt3dir/include" "$tqt3dir/plugins" "$tqt3dir/mkspecs"
	# [KDE1 Revival 2026-12] tqlrelease：kdelibs 用它把 TQt 自带文字的译文编成 qt.qm（见 KDE1Macros.cmake 的 install_tqt_qm）
	cp bin/tqmoc bin/tqmake bin/tqtfindtr bin/tqtrename140 bin/tqlrelease "$tqt3dir/bin/" 2>/dev/null \
	  || { echo "错误：拷贝 TQt3 bin/ 工具失败（tqmoc/tqmake 应已编译）" >&2; exit 1; }
	cp -P lib/libtqt-mt.so* lib/*.prl "$tqt3dir/lib/" 2>/dev/null
	# [KDE1 Revival 2026] 运行期插件路径烧入修正：Qt3 的 configure 以
	# $TQTDIR（=构建树）生成 qt_plgpath，运行期库会去构建树加载插件，
	# 与系统 TDE 的插件目录叠加致图像/输入法解码器重复注册损坏
	# （真机钉钉 logo.ico 内嵌 PNG 解码失败实锤）。改写为正式安装路径。
	# 伪代码：
	#   1. 待改写的坏路径 = 「qt_plgpath=」+ 构建树实际路径 + /plugins（由 $TQTDIR 传入——仓库搬过家，
	#      写死某个绝对路径的版本在新位置永远匹配不上，修正会静默落空）
	#   2. 目标路径 = 「qt_plgpath=」+ --prefix + /tqt3/plugins（由 $prefix 传入：$tqt3dir 就是
	#      <staging><prefix>/tqt3，去掉 staging 根即得；此前写死 /usr/kde1，--prefix 另有所指时
	#      其余 qt_*path 跟着变、唯独插件路径烧成 /usr/kde1/tqt3/plugins，装到别处就找不到图片/输入法插件）
	#   3. 坏路径比目标路径短 → 无法原位改写，报错中止（改写只在同长度以内用 NUL 填充）
	#   4. 逐个 libtqt-mt：已是目标路径 → 跳过；含坏路径 → 原位改写；两者都不是 → 计数为 0，报错中止
	python3 - "$tqt3dir/lib" "$TQTDIR" "$prefix" <<'K1PATCH' \
	  || { echo "错误：TQt3 运行期插件路径（qt_plgpath）烧入修正失败，已中止" >&2; exit 1; }
import sys, glob, os
BAD = b"qt_plgpath=" + os.path.realpath(sys.argv[2]).rstrip("/").encode("utf-8") + b"/plugins"
# 目标路径以 staging 根换算：$tqt3dir = <staging><prefix>/tqt3 → <prefix>/tqt3/plugins
target = b"qt_plgpath=" + sys.argv[3].rstrip("/").encode("utf-8") + b"/tqt3/plugins"
if len(BAD) < len(target):
    sys.exit("错误：构建树路径过短（%s），烧入的插件路径原位改写后放不下目标路径；请把仓库放在更长的路径下再构建" % sys.argv[2])
done = 0
for lib in glob.glob(sys.argv[1] + "/libtqt-mt.so.*.*.*"):
    if lib.endswith(".bak"): continue
    data = open(lib, "rb").read()
    if target in data:
        done += 1
        continue
    if BAD in data:
        open(lib, "wb").write(data.replace(BAD, target + b"\x00" * (len(BAD) - len(target))))
        print("已改写 qt_plgpath:", lib)
        done += 1
if not done:
    sys.exit("错误：libtqt-mt 里既没有目标插件路径，也没有构建树路径（%s）" % BAD.decode("utf-8"))
K1PATCH
	# What/Why：上游 r14.1.6 删除了 src/attic/ 但 include/ 残留两个悬垂符号链接
	#（qttableview.h/qtmultilineedit.h，上游遗留 bug），cp -rL 解引用时会报错——
	# 拷贝前删除悬垂链接（其目标 attic 已由 port/src 脚手架另行提供）
	find include -maxdepth 1 -type l ! -xtype f -delete 2>/dev/null || true
	cp -rL include/* "$tqt3dir/include/" \
	  || { echo "错误：拷贝 TQt3 include/ 失败" >&2; exit 1; }
	cp -r plugins/imageformats "$tqt3dir/plugins/" 2>/dev/null || true
	# inputmethods 插件（libqxim.so）必装：TQt3 的 XIM 输入法以插件形式
	# 提供，缺失则全部 KDE1 程序无 XIM 通道——fcitx5/fcitx 经 XIM 接入
	# 完全失效（kedit 按键直落、无候选窗；实测 2026-09-19 沙箱复现）
	cp -r plugins/inputmethods "$tqt3dir/plugins/" 2>/dev/null || true
	cp -r mkspecs/* "$tqt3dir/mkspecs/" 2>/dev/null || true
	# 头文件内容戳（见 k1_stamp_headers 的 What/Why）：cp 不带 -p 把全部头文件都变成「现在」，
	# 这里按内容对账——内容没变的恢复上一轮的戳时间（下游不必全量重编），新增/变化的才保持现在
	k1_stamp_headers "$tqt3dir/include" "$PWD" tqt3
	touch installed
fi
cd ..

# ── 主构建循环：6 个模块严格按依赖顺序；configured/built/installed 三个标记文件
#    实现断点续跑（已成功的步骤直接跳过）；install 经 DESTDIR 重定向到暂存区，全程无提权；
#    模块清单与 clean.sh 保持同步
for i in kdelibs kdebase kdegames kdegraphics kdeutils kdenetwork kdetoys; do
	echo "=== 开始处理模块：$i"
	mkdir -p $i/build
	cd $i/build
	# 标志指纹变了 → 删 configured 强制重新配置：cmake 只在配置时把命令行上的标志写进各目标的
	# flags.make，而每个目标文件都依赖自己的 flags.make——flags.make 一变即全部重编，不会新旧混编
	if [ -e configured ] && [ "`cat .flags-applied 2>/dev/null`" != "$k1_flags" ]; then
		echo "=== $i：编译标志有变化，重新配置"
		rm -f configured
	fi
	if [ ! -e "configured" ]; then
		# 标志必须显式写在命令行上（What/Why）：cmake 只在首次配置时读环境里的 CFLAGS/CXXFLAGS，
		# 之后一直用缓存值——不显式传入的话，已有构建目录永远吃不到新标志。
		# -fno-strict-aliasing（What/Why）：1999 年的源码写于编译器实际执行严格别名规则之前，
		# -O2 下按该规则优化可能悄悄改变行为；没有逐处审计过，故对 KDE1 模块关掉这一项优化
		#（代价可忽略；TQt3 是上游自行维护的代码，按上游 configure 的结果构建，不在此列）
		cmake .. $args \
			-DCMAKE_C_FLAGS="$CFLAGS -fno-strict-aliasing" \
			-DCMAKE_CXX_FLAGS="$CXXFLAGS -fno-strict-aliasing" \
			-DCMAKE_EXE_LINKER_FLAGS="${LDFLAGS:-}" \
			-DCMAKE_SHARED_LINKER_FLAGS="${LDFLAGS:-}" \
			-DCMAKE_MODULE_LINKER_FLAGS="${LDFLAGS:-}" \
		  || { echo "错误：模块 $i 的 cmake 配置失败，已中止（目录：仓库根/$i/build）" >&2; exit 1; }
		echo "$k1_flags" > .flags-applied
		touch configured
	fi
	# [KDE1 Revival 2026] built/installed 不再作跳过门：make 自身按时间戳
	# 增量编译、make install 只拷变化文件——曾经的"标记存在即跳过"让首次
	# 构建之后的任何源码修改都被无声忽略（实测 2026-09-19：改 55 个源文件
	# 后重跑 build.sh，staging 产物纹丝不动）。configured 仍缓存（cmake
	# 配置昂贵且少变）。
	rm -f built installed
	make -j$count || { echo "错误：模块 $i 的编译失败，已中止（目录：仓库根/$i/build，并发度 $count）" >&2; exit 1; }
	touch built
	make install DESTDIR="$staging" || { echo "错误：模块 $i 安装到暂存区失败，已中止（DESTDIR：$staging）" >&2; exit 1; }
	touch installed
	# 头文件内容戳（见 k1_stamp_headers 的 What/Why）：只有 kdelibs 装的头文件被下游模块编译时包含，
	# 所以只在 kdelibs 之后做；make install 每次都跑，这里也每次对账（开销 = 几百个文件的 sha256）
	if [ "$i" = kdelibs ]; then
		k1_stamp_headers "$staging$prefix/include" "$PWD" kdelibs
	fi
	cd ../..
done

# ── 收尾提示：开发期从暂存区运行的方法；正式安装只走 deb 包
#    QT_PLUGIN_PATH：开发期把图片格式插件指向暂存区（安装到系统后无需设置，
#    插件路径已烧入最终真实前缀）
echo "TQt3 与全部 6 个模块构建并暂存完成（未写入任何系统目录）。开发期运行："
echo "  export TQTDIR=$staging$prefix/tqt3"
echo "  export QT_PLUGIN_PATH=$staging$prefix/tqt3/plugins"
echo "  export PATH=$staging$prefix/bin:\$PATH"
echo "  export LD_LIBRARY_PATH=$staging$prefix/lib:$staging$prefix/tqt3/lib"
echo "  export KDEDIR=$staging$prefix"
echo "正式安装请使用 dist/deb/ 下的 deb 包（dpkg -i / apt install），不要直接使用暂存区部署。"
