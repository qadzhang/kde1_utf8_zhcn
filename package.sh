#!/bin/sh
#
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
#   （本脚本由 GLM-5.3 创建；2026-11 增加按模块拆分的五个应用包、语言包拆分与 --stage-only）
#
# ┌─ What : 产出 KDE1 Revival 的 Debian 交付物——二进制包（kde1-core、五个可选应用包、
# │         各语言包 kde1-l10n-*、kde1 元包）与源码包（sdeb：.dsc/.orig/.debian），
# │         分目录存放于 dist/deb 与 dist/src（AGENTS.md §1 目标 5）
# │  Why  : 正式安装只经 deb 包（dpkg/apt），apt install 即装、lightdm 即现、
# │         apt remove 干净移除；core 与应用按模块拆分，元包承载会话集成。
# │         界面语言是独立、可选的资源：译文不随核心包走，每种语言一个语言包，
# │         装哪种由用户决定；装了之后在控制中心「区域设置」里选（或跟随登录语言）。
# │  Who  : 由维护者在仓库根目录执行（要求 7 模块已全部构建成功）
# │  When : 发布或每次需要交付包时；产物可重复生成
# │  Where: 仓库根目录；输入为各模块源码与构建系统，输出为 dist/ 下包文件
# │  How  : 见下方伪代码
#
# 伪代码：
#   1. 准备：确认 7 模块均已构建并安装进暂存区（存在 build/installed 标记）→ 否则提示先 ./build.sh；
#      工作树不得有未提交的改动（源码包取自 git HEAD，须与二进制包出自同一份源码）→ 否则提示先提交
#   2. 二进制内容树：
#        core 树 = tqt3+kdelibs+kdebase 以拷贝/DESTDIR 重新收编
#        五个应用树 = kdegames/kdegraphics/kdeutils/kdenetwork/kdetoys 以 DESTDIR 重新安装
#        语言树 = 从 core 树与五个应用树的 share/locale/kde1/ 下把每个语言目录拆出，
#                  同一语言的各编码目录（ja、ja_JP.UTF-8…）并成一个包；帮助目录
#                  share/doc/kde1/HTML/ 下的各语言子目录（zh_CN.UTF-8、de…）同样拆进语言包，
#                  英文（en，即 default）留在 core 与各应用包里
#   3. kde1-core：core 树（不含译文）+ 控制文件（Depends 声明运行库）→ dpkg-deb
#   4. 五个可选应用包：各自内容树 + Depends kde1-core → dpkg-deb
#   5. kde1-l10n-<语言>：每种语言一个包（Architecture: all，Depends kde1-core）→ dpkg-deb
#   6. kde1 元包：xsessions 会话入口 + /usr/bin/startkde-kde1 环境包装脚本；
#        Depends core，Recommends 五个应用包与简体中文语言包，Suggests 其余语言包
#   7. 源码包 sdeb：git archive 导出干净源码为 orig.tar.xz（剔除 debian/）；
#        debian.tar.xz 收编 debian/ 目录（control / changelog / copyright / rules / clean / source/，
#        同样取自 git HEAD——不含 dpkg-buildpackage 残留与 --stage-only 放进来的内容树）
#        ——成员路径以 debian/ 为根；.dsc 描述文件
#   8. 校验：dpkg-deb --info 各包；输出清单汇总
#      产物目录 dist/deb、dist/src 在出包前清空重建——里面只留本次的包（要留旧版本的包，请在重新打包前另存）
#   --stage-only：只组装各包的内容树并放进 debian/<包名>/（不生成控制文件与 deb），
#        供 dpkg-buildpackage（debian/rules）复用同一套组装逻辑，保证两条产出路径一致
set -e

ROOT="$PWD"
# ┌─ What : 包的版本（VERSION）与修订号（REL）取自 debian/changelog 的首条，本脚本不再各存一份
# │  Why  : 两条产出路径（直接运行本脚本、dpkg-buildpackage）必须给出同一个版本号；原来这里写死一份，
# │         与 changelog 各改各的，对不上时直接打包产出的是旧修订号的包
# │  Who  : 本脚本生成的全部控制文件（包文件名与各包之间的版本锁定）
# │  When : 脚本启动时；重新打包只改 debian/changelog
# │  Where: debian/changelog 首行，形如『kde1 (1.2.0~rc1-11) unstable; …』
# │  How  : 伪代码：取出括号里的完整版本 → 最后一个连字符之前是 VERSION（1.2.0~rc1）、之后是修订号（11）
# │          → 取不到（首行不是这个形状）即报错退出，不去猜
KDE1_VER="$(sed -n '1s/^kde1 (\([^)]*\)).*/\1/p' "$ROOT/debian/changelog")"
[ -n "$KDE1_VER" ] || { echo "错误：debian/changelog 首行取不到『kde1 (版本)』，无法确定包版本" >&2; exit 1; }
VERSION="${KDE1_VER%-*}"
REL="${KDE1_VER##*-}"
STAGING="$ROOT/staging"
DIST="$ROOT/dist"
OUTDEB="$DIST/deb"
OUTSRC="$DIST/src"
PKGTMP="$DIST/packagetmp"
STAGE_ONLY=0
[ "${1:-}" = "--stage-only" ] && STAGE_ONLY=1

# ── 1. 前置检查：7 模块构建标记
# What/Why：认 installed 而不是 built——build.sh 在 make 成功后就落 built、随后才 make install 到暂存区；
#        install 失败时 built 已存在，若只查它，下一次 ./package.sh 会拿上一次残留在暂存区的旧产物打包，
#        新编译的二进制不在包里。installed 只在 make install 成功后落盘，才代表暂存区与构建树一致。
for i in kdelibs kdebase kdegames kdegraphics kdeutils kdenetwork kdetoys; do
    if [ ! -f "$i/build/installed" ]; then
        echo "错误：模块 $i 尚未构建并安装到暂存区（缺 $i/build/installed），请先执行 ./build.sh" >&2
        exit 1
    fi
done

# ── 1b. 前置检查：工作树与 git HEAD 一致（What/Why）：源码包用 git archive 从 HEAD 导出，而二进制包
#        取自当前工作树的构建结果——两者必须对应同一份源码，否则「用户自己从源码包构建出的 deb」与
#        「apt 装的 deb」会悄悄分叉（实测：改动没提交就打包，源码包里还是修复前的源码，
#        从源码包构建当场编译失败）。How：已跟踪文件有任何未提交改动（未暂存或已暂存）即中止；
#        未跟踪文件（构建产物等）不管。--stage-only（dpkg-buildpackage 之下、目录里没有 .git）
#        不产源码包，不检查。
if [ "$STAGE_ONLY" = 0 ] && [ -d .git ]; then
    k1_dirty=$(git status --porcelain --untracked-files=no)
    if [ -n "$k1_dirty" ]; then
        echo "错误：源码包从 git HEAD 导出，而工作树里有未提交的改动，两者会分叉——请先提交再打包：" >&2
        printf '%s\n' "$k1_dirty" | head -20 >&2
        exit 1
    fi
fi

# ── 2. 组装内容树（增量 install，秒级完成）
# 包拆分（AGENTS.md §1 目标 5）：
#   kde1-core        —— tqt3 + kdelibs + kdebase（桌面必需，不含任何译文）
#   kde1-games / kde1-graphics / kde1-utils / kde1-network / kde1-toys —— 五个可选应用包
#   kde1-l10n-<语言> —— 各语言的译文（简体中文为 kde1-l10n-zh-cn），彼此独立、可单独装卸
#   kde1             —— 元包（会话集成；依赖 core，Recommends 五个应用包与简体中文语言包）
rm -rf "$PKGTMP"
mkdir -p "$PKGTMP/core" "$PKGTMP/games" "$PKGTMP/graphics" "$PKGTMP/utils" "$PKGTMP/network" "$PKGTMP/toys" \
         "$PKGTMP/l10n" "$OUTDEB" "$OUTSRC"
echo "=== 组装 core 树（tqt3 + kdelibs + kdebase）"
# tqt3：从 tqt3-build/ 手动拷贝产物（What/Why：不用 make install——TQt3 qmake 会把
# prefix 相对化进子 Makefile 与 INSTALL_ROOT 拼出坏路径；拷贝清单封闭可控）
mkdir -p "$PKGTMP/core/usr/kde1/tqt3/bin" "$PKGTMP/core/usr/kde1/tqt3/lib" \
         "$PKGTMP/core/usr/kde1/tqt3/include" "$PKGTMP/core/usr/kde1/tqt3/plugins" \
         "$PKGTMP/core/usr/kde1/tqt3/mkspecs"
cp tqt3-build/bin/tqmoc tqt3-build/bin/tqmake tqt3-build/bin/tqtfindtr tqt3-build/bin/tqtrename140 \
   "$PKGTMP/core/usr/kde1/tqt3/bin/" 2>/dev/null || true
find tqt3-build/include -maxdepth 1 -type l ! -xtype f -delete 2>/dev/null || true
# [KDE1 Revival 2026] 从 staging 取库而非 tqt3-build：build.sh 对 staging 副本做了
# qt_plgpath 焔入修正（改写为 /usr/kde1/tqt3/plugins），而 tqt3-build
# 目录下的库仍指向开发树（/root/仓库内 tqt3-build/plugins）——
# 误打包会让安装后的会话从开发树加载插件，与系统
# Trinity 目录叠加致输入法等插件重复注册（实测 TQt3
# 六条搜索路径均被扫描，日志刷“Feature xim already defined”）。
# 伪代码：
#   1. 暂存区里必须找得到 libtqt-mt 实体库（libtqt-mt.so.<x>.<y>.<z>）→ 找不到即中止
#      （What/Why：此前 cp 带 || true、后面只做"不含开发树路径"的负向校验，库文件缺失时
#        strings 失败被 2>/dev/null 吞掉、grep 不命中，照样打出不含 TQt3 的 kde1-core，
#        装上后整个桌面起不来；soname 不写死，按 glob 取实际文件名）
#   2. 拷贝 libtqt-mt.so* 与 *.prl，cp 失败即中止（不再吞错）
#   3. 对拷出的实体库做负向校验：不得含开发树插件路径
k1_tqtlib=""
for k1_f in "$STAGING/usr/kde1/tqt3/lib/"libtqt-mt.so.[0-9]*.[0-9]*.[0-9]*; do
    [ -f "$k1_f" ] || continue
    case "$k1_f" in *.bak) continue ;; esac
    k1_tqtlib="$k1_f"; break
done
if [ -z "$k1_tqtlib" ]; then
    echo "错误：暂存区没有 TQt3 实体库（$STAGING/usr/kde1/tqt3/lib/libtqt-mt.so.x.y.z），请先 ./build.sh" >&2
    exit 1
fi
cp -P "$STAGING/usr/kde1/tqt3/lib/libtqt-mt.so"* "$STAGING/usr/kde1/tqt3/lib/"*.prl "$PKGTMP/core/usr/kde1/tqt3/lib/" \
  || { echo "错误：拷贝 TQt3 运行库到打包树失败（源：$STAGING/usr/kde1/tqt3/lib/）" >&2; exit 1; }
# 负向校验：不得含开发树路径
if strings "$PKGTMP/core/usr/kde1/tqt3/lib/$(basename "$k1_tqtlib")" 2>/dev/null | grep -q "tqt3-build/plugins"; then
    echo "错误：打包后的 libtqt-mt 仍指向开发树插件路径" >&2
    exit 1
fi
cp -rL tqt3-build/include/* "$PKGTMP/core/usr/kde1/tqt3/include/"
cp -r tqt3-build/plugins/imageformats "$PKGTMP/core/usr/kde1/tqt3/plugins/" 2>/dev/null || true
# inputmethods 插件（libqxim.so）必装：XIM 输入法通道依赖（同 build.sh 注释）
cp -r tqt3-build/plugins/inputmethods "$PKGTMP/core/usr/kde1/tqt3/plugins/" 2>/dev/null || true
cp -r tqt3-build/mkspecs/* "$PKGTMP/core/usr/kde1/tqt3/mkspecs/" 2>/dev/null || true
# k1_install_tree 模块 目标树 [额外的 make 变量赋值…]：以 DESTDIR 把该模块 make install 进目标树
# What/Why：此前七处 install 的输出全部 > /dev/null 2>&1，make 失败时 set -e 直接退出而终端上
#        只有「=== 组装 … 树」一行，看不出失败位置与原因（章程 §5.1）。改为输出落到
#        $PKGTMP/install-<模块>.log，失败时报出模块名与日志路径再退出；成功时保持安静
# How ：( cd 模块/build && make install DESTDIR=目标 … ) 非零 → 报错 exit 1（日志目录在
#        --stage-only 的成功路径上才整树删除，失败时保留供排查）
k1_install_tree() {
    k1_mod="$1"; k1_tree="$2"; shift 2
    ( cd "$k1_mod/build" && make install DESTDIR="$k1_tree" "$@" > "$PKGTMP/install-$k1_mod.log" 2>&1 ) \
      || { echo "错误：模块 $k1_mod 的 make install 到 $k1_tree 失败，详见 $PKGTMP/install-$k1_mod.log" >&2; exit 1; }
}
for i in kdelibs kdebase; do
    k1_install_tree "$i" "$PKGTMP/core" LD_LIBRARY_PATH="$STAGING/usr/kde1/lib:$STAGING/usr/kde1/tqt3/lib"
done
echo "=== 组装五个可选应用包树（games/graphics/utils/network/toys 各归各包）"
k1_install_tree kdegames    "$PKGTMP/games"
k1_install_tree kdegraphics "$PKGTMP/graphics"
k1_install_tree kdeutils    "$PKGTMP/utils"
k1_install_tree kdenetwork  "$PKGTMP/network"
k1_install_tree kdetoys     "$PKGTMP/toys"

# ── 2b. 语言包：把译文（locale/kde1）与帮助语言子目录（doc/kde1/HTML）从六棵内容树拆进独立语言包
# What : ① 六棵内容树里的 share/locale/kde1/<语言>/ 合并进对应的 $PKGTMP/l10n/kde1-l10n-<语言>/；
#        ② 任一内容树里 share/doc/kde1/HTML/ 下的语言目录（en 与 default 除外）同样合并进对应语言包；
#        ③ *.pot 是源码期模板，不进任何二进制包
# Why  : 界面语言与帮助译文是可选资源——核心包与五个应用包都不应捆绑任何语言的 .mo 或非英文帮助；
#        同一语言在 core 与五个应用包里都有同名目录（如 br/、zh_CN.UTF-8/），若直接 mv 目录，第二个
#        模块搬入时会因目标非空目录已存在而失败，必须把目录内容合并过去再删源目录
# Who  : core / games / graphics / utils / network / toys 六棵内容树
# When : 六棵树组装完成之后、生成各包控制文件之前
# Where: package.sh（直接打包与 --stage-only 两条路径共用）
# How  : 伪代码：
#          l10n_pkg_name(目录名)：去字符集后缀 → 特例映射（zh_CN/zh_TW/en_UK/pt_BR/ja_JP）→ 其余小写
#          l10n_merge_dir(源目录, 目标父目录, 子目录名)：
#            mkdir -p 目标父目录/子目录名 → cp -a 源目录/. 目标父目录/子目录名/ → rm -rf 源目录
#          对六棵树逐一执行 l10n_absorb：
#            1. locale/kde1/*/ → l10n_merge_dir 到语言包树，登记包名；删 *.pot，尝试 rmdir 空目录（|| true）
#            2. doc/kde1/HTML/*/（跳过 en 与符号链接 default）→ l10n_merge_dir 到语言包树，登记包名
L10N_PKGS=""
l10n_pkg_name() {
    base="${1%%.*}"
    case "$base" in
        zh_CN) echo "kde1-l10n-zh-cn" ;;
        zh_TW) echo "kde1-l10n-zh-tw" ;;
        en_UK) echo "kde1-l10n-en-gb" ;;
        pt_BR) echo "kde1-l10n-pt-br" ;;
        ja_JP) echo "kde1-l10n-ja" ;;
        *)     echo "kde1-l10n-$(echo "$base" | tr 'A-Z' 'a-z')" ;;
    esac
}
l10n_add() {
    case " $L10N_PKGS " in *" $1 "*) ;; *) L10N_PKGS="$L10N_PKGS $1" ;; esac
}
l10n_merge_dir() {
    local src="${1%/}" dst="$2/$3"
    mkdir -p "$dst"
    cp -a "$src/." "$dst/"
    rm -rf "$src"
}
l10n_absorb() {
    local tree="$1" d dir pkg dest
    for d in "$tree"/usr/kde1/share/locale/kde1/*/; do
        [ -d "$d" ] || continue
        dir=$(basename "$d"); pkg=$(l10n_pkg_name "$dir")
        dest="$PKGTMP/l10n/$pkg/usr/kde1/share/locale/kde1"
        l10n_merge_dir "$d" "$dest" "$dir"
        l10n_add "$pkg"
    done
    rm -f "$tree"/usr/kde1/share/locale/kde1/*.pot
    rmdir "$tree/usr/kde1/share/locale/kde1" "$tree/usr/kde1/share/locale" 2>/dev/null || true
    for d in "$tree"/usr/kde1/share/doc/kde1/HTML/*/; do
        [ -d "$d" ] || continue
        dir=$(basename "$d")
        [ "$dir" = "en" ] && continue
        [ -L "${d%/}" ] && continue            # default → en
        pkg=$(l10n_pkg_name "$dir")
        dest="$PKGTMP/l10n/$pkg/usr/kde1/share/doc/kde1/HTML"
        l10n_merge_dir "$d" "$dest" "$dir"
        l10n_add "$pkg"
    done
}
for tree in core games graphics utils network toys; do
    l10n_absorb "$PKGTMP/$tree"
done
echo "=== 语言包（$(echo $L10N_PKGS | wc -w) 种）：$(echo $L10N_PKGS | tr '\n' ' ')"
# 1999 年个别脚本被 install 成 005（属主无读权，如 kfmsu2），统一修复属主读写位
chmod -R u+rwX "$PKGTMP/core" "$PKGTMP/games" "$PKGTMP/graphics" "$PKGTMP/utils" "$PKGTMP/network" "$PKGTMP/toys" "$PKGTMP/l10n"

# ── 控制文件公共生成函数：$1=内容树目录名 $2=包名 $3=依赖 $4=推荐（可空）$5=描述 $6=建议（可空）
# 推荐为空时不写 Recommends 行——空值的字段（「Recommends: 」）在 dpkg 语义上是缺软件包名，
# 与下方元包 Suggests 同一处理
mkctrl() {
    local d="$PKGTMP/$1/DEBIAN"
    mkdir -p "$d"
    cat > "$d/control" << EOF
Package: $2
Version: ${VERSION}-${REL}
Architecture: amd64
Maintainer: KDE1 Revival Project <maintainer@kde1-revival.local>
Section: x11
Priority: optional
Depends: $3
EOF
    [ -n "$4" ] && echo "Recommends: $4" >> "$d/control"
    [ -n "$6" ] && echo "Suggests: $6" >> "$d/control"
    cat >> "$d/control" << EOF
Description: $5
 The classic KDE 1.1.2 desktop (1999), restored to run natively on
 Debian 12 with full multibyte (UTF-8) support: fontconfig/Xft
 rendering, fcitx5/fcitx input via XIM, UTF-8 clipboard interop, and a
 WebKit2GTK dual-engine kfm browser. Interface translations are shipped
 separately as kde1-l10n-<lang> packages and can be selected in the
 KDE Control Center.
EOF
}

# 语言包控制文件：$1=包名 $2=语言英文名
# What : 生成 kde1-l10n-<语言> 的 control；除对 kde1-core 的严格版本依赖外，还声明 Breaks / Replaces
#        核心包与五个应用包 1.2.0~rc1-13 之前的版本
# Why  : 1.2.0~rc1-13 之前五个应用包各自捆绑全部语言的 .mo、核心包与部分应用包含非英文帮助；译文迁入
#        语言包后，按 Debian Policy §7.6.1 必须同时声明 Breaks + Replaces，否则从 rc1-12 升级会在
#        解包阶段报「正试图覆盖 xxx.mo，它同时被包含于软件包 kde1-games」而中断，留下半升级状态
# Who  : 与 debian/control 里 35 个语言包段保持一致（dpkg-buildpackage 走 debian/control）
# How  : 伪代码：写 control 头与 Depends → 写 Breaks、Replaces（版本上限固定为迁出首个版本）→ 写描述
l10n_lang_name() {
    case "$1" in
        kde1-l10n-zh-cn) echo "Simplified Chinese" ;;
        kde1-l10n-zh-tw) echo "Traditional Chinese" ;;
        kde1-l10n-en-gb) echo "English (United Kingdom)" ;;
        kde1-l10n-pt-br) echo "Portuguese (Brazil)" ;;
        kde1-l10n-br) echo "Breton" ;;        kde1-l10n-ca) echo "Catalan" ;;
        kde1-l10n-cs) echo "Czech" ;;         kde1-l10n-da) echo "Danish" ;;
        kde1-l10n-de) echo "German" ;;        kde1-l10n-el) echo "Greek" ;;
        kde1-l10n-eo) echo "Esperanto" ;;     kde1-l10n-es) echo "Spanish" ;;
        kde1-l10n-et) echo "Estonian" ;;      kde1-l10n-fi) echo "Finnish" ;;
        kde1-l10n-fr) echo "French" ;;        kde1-l10n-he) echo "Hebrew" ;;
        kde1-l10n-hr) echo "Croatian" ;;      kde1-l10n-hs) echo "Serbo-Croatian" ;;
        kde1-l10n-hu) echo "Hungarian" ;;     kde1-l10n-is) echo "Icelandic" ;;
        kde1-l10n-it) echo "Italian" ;;       kde1-l10n-ja) echo "Japanese" ;;
        kde1-l10n-ko) echo "Korean" ;;        kde1-l10n-mk) echo "Macedonian" ;;
        kde1-l10n-nl) echo "Dutch" ;;         kde1-l10n-no) echo "Norwegian" ;;
        kde1-l10n-pl) echo "Polish" ;;        kde1-l10n-pt) echo "Portuguese" ;;
        kde1-l10n-ro) echo "Romanian" ;;      kde1-l10n-ru) echo "Russian" ;;
        kde1-l10n-sk) echo "Slovak" ;;        kde1-l10n-sl) echo "Slovenian" ;;
        kde1-l10n-sv) echo "Swedish" ;;       kde1-l10n-th) echo "Thai" ;;
        kde1-l10n-tr) echo "Turkish" ;;
        *) echo "$1" ;;
    esac
}
K1_L10N_MOVES="kde1-core (<< 1.2.0~rc1-13), kde1-games (<< 1.2.0~rc1-13), kde1-graphics (<< 1.2.0~rc1-13), kde1-utils (<< 1.2.0~rc1-13), kde1-network (<< 1.2.0~rc1-13), kde1-toys (<< 1.2.0~rc1-13)"
mkctrl_l10n() {
    local d="$PKGTMP/l10n/$1/DEBIAN"
    mkdir -p "$d"
    cat > "$d/control" << EOF
Package: $1
Version: ${VERSION}-${REL}
Architecture: all
Maintainer: KDE1 Revival Project <maintainer@kde1-revival.local>
Section: localization
Priority: optional
Depends: kde1-core (= ${VERSION}-${REL})
Breaks: ${K1_L10N_MOVES}
Replaces: ${K1_L10N_MOVES}
Description: KDE 1.2.0 RC1 $2 translations
 $2 interface translations (menus, dialogs, messages) for the KDE 1
 desktop. Once installed, the language can be chosen in the KDE Control
 Center ("Locale settings"), or is used automatically when it is the
 language selected at login.
EOF
}

# ── 2c. kde1 元包内容树（会话入口 + startkde 包装）：两条产出路径（直接出 deb / 经 dpkg-buildpackage）共用
META="$PKGTMP/meta"
mkdir -p "$META/usr/share/xsessions" "$META/usr/bin" "$META/DEBIAN"
sed "s|@KDE1_PREFIX@|/usr/kde1|g" "$DIST/staging-integration/startkde-kde1.in" \
    > "$META/usr/bin/startkde-kde1"
chmod 755 "$META/usr/bin/startkde-kde1"
cp "$DIST/staging-integration/kde1.desktop" "$META/usr/share/xsessions/"
# （TQt3 工具已随 tqt3 子树入包，无需额外软链；元包不放任何文件——
#   曾在这里建过一个空的 /usr/kde1/bin，dpkg 卸不干净空目录之外的痕迹，故不建）
if [ "$STAGE_ONLY" = 1 ]; then
    # 只组装内容树：放进 debian/<包名>/，控制文件由 dpkg-buildpackage 取自 debian/control
    for pair in core:kde1-core games:kde1-games graphics:kde1-graphics utils:kde1-utils \
                network:kde1-network toys:kde1-toys meta:kde1; do   # meta 树已在上面组装好
        tree="${pair%%:*}"; pkg="${pair#*:}"
        rm -rf "$ROOT/debian/$pkg"; mkdir -p "$ROOT/debian/$pkg"
        cp -a "$PKGTMP/$tree/." "$ROOT/debian/$pkg/"
    done
    for pkg in $L10N_PKGS; do
        rm -rf "$ROOT/debian/$pkg"; mkdir -p "$ROOT/debian/$pkg"
        cp -a "$PKGTMP/l10n/$pkg/." "$ROOT/debian/$pkg/"
    done
    rm -rf "$PKGTMP"
    echo "=== 已把各包内容树放进 debian/<包名>/（供 dpkg-buildpackage 使用）"
    exit 0
fi

# ┌─ What : 产物目录只留本次的包
# │  Why  : dist/deb 与 dist/src 整个是生成物（不在版本管理里）；原来只往里放、不清旧的，重新打包后
# │         两个修订号的包并排躺着，安装时容易装到旧的，「分目录存放」也就名存实亡
# │  Who  : 直接运行本脚本出包时（--stage-only 不产出包，不碰这两个目录）
# │  When : 出包之前
# │  How  : 伪代码：删掉两个产物目录再重建——要留旧版本的包，请在重新打包之前另存 */
rm -rf "$OUTDEB" "$OUTSRC"
mkdir -p "$OUTDEB" "$OUTSRC"

# ── 3. kde1-core
echo "=== 打包 kde1-core"
# Depends 与 debian/control 的 kde1-core 同一份（按包内全部 ELF 的 NEEDED 汇总逐库声明，
# readelf -d + dpkg -S 核实包名）——此前这里缺 libopengl0（kpipes/kspace/kmorph3d 三个屏保
# 启动即缺库）、libpulse0（maudio）、libpam0g（kdm/kcheckpass/屏保）、libuuid1（libtqt-mt/tqmake）、
# libsystemd0/libxss1（kde1-screenlockinvoker），且与 control 已分叉（control 有 libxss1 这里没有）
mkctrl core kde1-core \
    "libx11-6, libxext6, libxss1, libxmu6, libxpm4, libsm6, libice6, libxrender1, libxinerama1, libxcursor1, libxi6, libxau6, libxdmcp6, libxft2, libfontconfig1, libfreetype6, libxcomposite1, libxdamage1, libxfixes3, libxrandr2, libgl1, libglx0, libopengl0, libglu1-mesa, libjpeg62-turbo, libpng16-16, libgif7, libwebp7, libtiff6, zlib1g, libssl3, libdbus-1-3, libcrypt1, libtinfo6, libgdbm6, libkpathsea6, libpam0g, libsystemd0, libuuid1, libpulse0, libglib2.0-0, libgtk-3-0, libwebkit2gtk-4.1-0, libstdc++6, libgcc-s1" \
    "fonts-noto-cjk" \
    "KDE 1.2.0 RC1 core desktop (TQt3, kdelibs, kdebase) - restored"
# kcheckpass1 的 PAM 服务配置是系统范围的配置文件：登记为 conffile，升级时 dpkg 保留管理员的修改
if [ -f "$PKGTMP/core/etc/pam.d/kde1" ]; then
    printf '/etc/pam.d/kde1\n' > "$PKGTMP/core/DEBIAN/conffiles"
else
    echo "错误：core 树里没有 etc/pam.d/kde1（kcheckpass1 的 PAM 服务配置），锁屏后无法核对口令" >&2; exit 1
fi
dpkg-deb --root-owner-group -b "$PKGTMP/core" "$OUTDEB/kde1-core_${VERSION}-${REL}_amd64.deb"

# ── 4. 五个可选应用包（按模块各归各包；依赖 core，版本锁定保证同批二进制）
echo "=== 打包 kde1-games / kde1-graphics / kde1-utils / kde1-network / kde1-toys"
mkctrl games kde1-games \
    "kde1-core (= ${VERSION}-${REL})" \
    "" \
    "KDE 1.2.0 RC1 games (kdegames) - restored"
dpkg-deb --root-owner-group -b "$PKGTMP/games" "$OUTDEB/kde1-games_${VERSION}-${REL}_amd64.deb"

# 应用包调用的外部工具与 debian/control 同一份声明（改一处必须同步另一处）：
#   graphics：kghostview 经 execvp 调 gs        → Recommends ghostscript
#   utils   ：klpq 用 cups-bsd 的 lpq/lprm/lpc  → Recommends cups-bsd；
#             ark 的 zip 压缩文件靠 zip / unzip（常见格式）→ Recommends；
#             ar 格式靠 binutils 的 ar、lzh 靠 lhasa（提供 lha）、.tar.lzo 靠 lzop、
#             .tar.Z 的压紧靠 ncompress 的 compress（解开用 gzip）→ Suggests
#   network ：ksirc 的引擎 dsirc 是 perl 脚本    → Depends perl-base；
#             kppp → pppd、kmail → 本机 MTA、knu → ping/traceroute/host/finger → Suggests
mkctrl graphics kde1-graphics \
    "kde1-core (= ${VERSION}-${REL})" \
    "ghostscript" \
    "KDE 1.2.0 RC1 graphics applications (kdegraphics) - restored"
dpkg-deb --root-owner-group -b "$PKGTMP/graphics" "$OUTDEB/kde1-graphics_${VERSION}-${REL}_amd64.deb"

mkctrl utils kde1-utils \
    "kde1-core (= ${VERSION}-${REL})" \
    "cups-bsd, zip, unzip" \
    "KDE 1.2.0 RC1 utilities (kdeutils) - restored" \
    "binutils, lhasa, lzop, ncompress"
dpkg-deb --root-owner-group -b "$PKGTMP/utils" "$OUTDEB/kde1-utils_${VERSION}-${REL}_amd64.deb"

mkctrl network kde1-network \
    "kde1-core (= ${VERSION}-${REL}), perl-base" \
    "" \
    "KDE 1.2.0 RC1 network applications (kdenetwork) - restored" \
    "ppp, mail-transport-agent, iputils-ping, traceroute, bind9-dnsutils, finger"
dpkg-deb --root-owner-group -b "$PKGTMP/network" "$OUTDEB/kde1-network_${VERSION}-${REL}_amd64.deb"

mkctrl toys kde1-toys \
    "kde1-core (= ${VERSION}-${REL})" \
    "" \
    "KDE 1.2.0 RC1 toys (kdetoys) - restored"
dpkg-deb --root-owner-group -b "$PKGTMP/toys" "$OUTDEB/kde1-toys_${VERSION}-${REL}_amd64.deb"

# ── 5. 语言包：每种语言一个，Architecture: all，与核心包同版本
echo "=== 打包语言包"
L10N_OTHER=""
for pkg in $L10N_PKGS; do
    mkctrl_l10n "$pkg" "$(l10n_lang_name "$pkg")"
    dpkg-deb --root-owner-group -b "$PKGTMP/l10n/$pkg" "$OUTDEB/${pkg}_${VERSION}-${REL}_all.deb"
    [ "$pkg" = "kde1-l10n-zh-cn" ] || L10N_OTHER="$L10N_OTHER $pkg"
done
[ -n "$L10N_PKGS" ] || { echo "错误：core 树里没有任何语言目录，至少应有 zh_CN.UTF-8" >&2; exit 1; }

# ── 6. kde1 元包：会话集成（零手工配置，见 AGENTS.md §1 目标 5/6）
echo "=== 打包 kde1 元包（会话集成）"
# What/Why：Suggests = 其余语言包（逗号分隔）+ 几个可选工具。语言包清单可能为空（例如只带简体中文），
#           列表为空时不能留下「Suggests:, 」这样的空项——dpkg-deb 会以「字段中缺少软件包名」拒收整个元包。
# How  ：先把清单拼成「a, b, c」，非空时再补尾逗号；为空则整个前缀为空串
L10N_SUGGEST=$(echo $L10N_OTHER | sed 's/ /, /g')
L10N_SUGGEST=${L10N_SUGGEST:+$L10N_SUGGEST, }
cat > "$META/DEBIAN/control" << EOF
Package: kde1
Version: ${VERSION}-${REL}
Architecture: amd64
Maintainer: KDE1 Revival Project <maintainer@kde1-revival.local>
Section: x11
Priority: optional
Depends: kde1-core (= ${VERSION}-${REL})
Recommends: kde1-games (= ${VERSION}-${REL}), kde1-graphics (= ${VERSION}-${REL}), kde1-utils (= ${VERSION}-${REL}), kde1-network (= ${VERSION}-${REL}), kde1-toys (= ${VERSION}-${REL}), kde1-l10n-zh-cn (= ${VERSION}-${REL}), cups-bsd, cups
Suggests:${L10N_SUGGEST}fcitx5 | fcitx, pulseaudio-utils | osspd, xterm
Description: KDE 1.2.0 RC1 Revival - session integration metapackage
 Installs the lightdm session entry (KDE 1.2.0 RC1 Revival) and the
 startkde-kde1 wrapper which sets KDEDIR/PATH/LD_LIBRARY_PATH,
 conditionally starts fcitx5/fcitx (XIM input, if installed) and
 preloads libpulsedsp so 1999-era OSS sounds route to
 PipeWire/PulseAudio (if pulseaudio-utils installed). Zero manual
 configuration. Interface languages are separate packages: the
 Simplified Chinese one (kde1-l10n-zh-cn) is recommended, every other
 kde1-l10n-* package is optional and can be added at any time.
EOF
dpkg-deb --root-owner-group -b "$META" "$OUTDEB/kde1_${VERSION}-${REL}_amd64.deb"

# ── 7. 源码包 sdeb（.orig 不含 debian/；debian.tar.xz 为打包规则）
echo "=== 组装源码包"
# 源码取自 git HEAD（保证干净）：工作区有未提交改动时，源码包会落后于上面刚打出的二进制包
if [ -n "$(git status --porcelain 2>/dev/null | grep -v '^??' | head -1)" ]; then
    echo "警告：工作区有未提交的改动，源码包取自 HEAD，可能与同批二进制包不一致（请先提交再打包）" >&2
fi
git archive --format=tar --prefix="kde1_${VERSION}/" HEAD > "$OUTSRC/kde1_${VERSION}.orig.tar"
# 从 orig 中剔除 debian/（标准布局：debian 部分单独成档）
tar -f "$OUTSRC/kde1_${VERSION}.orig.tar" --delete "kde1_${VERSION}/debian" 2>/dev/null || true
xz -f "$OUTSRC/kde1_${VERSION}.orig.tar"

DEBSRC="$PKGTMP/debian-src"
mkdir -p "$DEBSRC/kde1_${VERSION}-${REL}"
# What/Why：debian/ 与 orig 同源——从 git HEAD 导出，而不是 cp 工作树（上面第 1b 步已保证
#        已跟踪文件与 HEAD 一致）。直接拷会把本目录里跑过 dpkg-buildpackage 的残留
#        （.debhelper/、files、*.substvars、debhelper-build-stamp）以及 --stage-only 放进来的
#        各包内容树一并打进 debian.tar.xz；git archive 只取受控文件，天然不含这些。
# How ：先导出成 tar 文件再解包——直接接管道时 sh 取的是 tar 的退出码，git 失败会被吞掉
git archive --format=tar HEAD debian/ > "$PKGTMP/debian.tar" \
  || { echo "错误：从 git HEAD 导出 debian/ 失败，源码包无从生成" >&2; exit 1; }
tar -xf "$PKGTMP/debian.tar" -C "$DEBSRC/kde1_${VERSION}-${REL}/"
# 源码包 3.0 (quilt) 要求 debian.tar.xz 的成员路径以 debian/ 为根（不是 <源码包>-<版本>/debian/）
tar -cJf "$OUTSRC/kde1_${VERSION}-${REL}.debian.tar.xz" -C "$DEBSRC/kde1_${VERSION}-${REL}" debian

# What/Why：.dsc 的 Binary / Standards-Version / Build-Depends 一律取自 debian/control（单一事实来源）——
#           早先在这里手抄一份，debian/control 后来补了 debhelper-compat 等，抄本不会跟着变，
#           按 .dsc 装 build-dep 再构建就会缺包。Architecture 按 Debian 规范写 any（二进制包与体系结构相关；
#           .dsc 的该字段只允许 all / any，写具体体系结构名不是合法取值）。
# How  ：awk 折行展开 Build-Depends（续行以空格开头，原样拼接即得「, 」分隔），Package 名拼成逗号清单
SRC_BUILDDEP=$(awk '/^Build-Depends:/{f=1; sub(/^Build-Depends: */, ""); printf "%s", $0; next} f && /^ /{printf "%s", $0; next} f{exit}' debian/control)
SRC_BINARIES=$(awk '/^Package: /{printf "%s%s", sep, $2; sep=", "}' debian/control)
SRC_STANDARDS=$(sed -n 's/^Standards-Version: *//p' debian/control)
[ -n "$SRC_BUILDDEP" ] && [ -n "$SRC_BINARIES" ] && [ -n "$SRC_STANDARDS" ] \
  || { echo "错误：从 debian/control 读不出 Build-Depends / Package / Standards-Version，.dsc 无从生成" >&2; exit 1; }
cat > "$OUTSRC/kde1_${VERSION}-${REL}.dsc" << EOF
Format: 3.0 (quilt)
Source: kde1
Binary: ${SRC_BINARIES}
Version: ${VERSION}-${REL}
Maintainer: KDE1 Revival Project <maintainer@kde1-revival.local>
Architecture: any
Standards-Version: ${SRC_STANDARDS}
Build-Depends: ${SRC_BUILDDEP}
Files:
EOF
for f in "$OUTSRC/kde1_${VERSION}.orig.tar.xz" "$OUTSRC/kde1_${VERSION}-${REL}.debian.tar.xz"; do
    size=$(stat -c%s "$f")
    md5=$(md5sum "$f" | cut -d' ' -f1)
    echo " $(echo $md5) $(printf %8d $size) $(basename $f)" >> "$OUTSRC/kde1_${VERSION}-${REL}.dsc"
done

rm -rf "$PKGTMP"
echo "=== 完成，产物清单："
ls -la "$OUTDEB" "$OUTSRC"
