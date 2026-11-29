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
#   1. 准备：确认 7 模块均构建过（存在 build 标记）→ 否则提示先 ./build.sh；
#      工作树不得有未提交的改动（源码包取自 git HEAD，须与二进制包出自同一份源码）→ 否则提示先提交
#   2. 二进制内容树：
#        core 树 = tqt3+kdelibs+kdebase 以拷贝/DESTDIR 重新收编
#        五个应用树 = kdegames/kdegraphics/kdeutils/kdenetwork/kdetoys 以 DESTDIR 重新安装
#        语言树 = 从 core 树的 share/locale/kde1/ 下把每个语言目录拆出，
#                  同一语言的各编码目录（ja、ja_JP.UTF-8…）并成一个包
#   3. kde1-core：core 树（不含译文）+ 控制文件（Depends 声明运行库）→ dpkg-deb
#   4. 五个可选应用包：各自内容树 + Depends kde1-core → dpkg-deb
#   5. kde1-l10n-<语言>：每种语言一个包（Architecture: all，Depends kde1-core）→ dpkg-deb
#   6. kde1 元包：xsessions 会话入口 + /usr/bin/startkde-kde1 环境包装脚本；
#        Depends core，Recommends 五个应用包与简体中文语言包，Suggests 其余语言包
#   7. 源码包 sdeb：git archive 导出干净源码为 orig.tar.xz（剔除 debian/）；
#        debian.tar.xz 收编 debian/ 目录（control / changelog / copyright / rules / clean / source/）
#        ——成员路径以 debian/ 为根；.dsc 描述文件
#   8. 校验：dpkg-deb --info 各包；输出清单汇总
#   --stage-only：只组装各包的内容树并放进 debian/<包名>/（不生成控制文件与 deb），
#        供 dpkg-buildpackage（debian/rules）复用同一套组装逻辑，保证两条产出路径一致
set -e

ROOT="$PWD"
VERSION="1.2.0~rc1"
REL="9"
STAGING="$ROOT/staging"
DIST="$ROOT/dist"
OUTDEB="$DIST/deb"
OUTSRC="$DIST/src"
PKGTMP="$DIST/packagetmp"
STAGE_ONLY=0
[ "${1:-}" = "--stage-only" ] && STAGE_ONLY=1

# ── 1. 前置检查：7 模块构建标记
for i in kdelibs kdebase kdegames kdegraphics kdeutils kdenetwork kdetoys; do
    if [ ! -f "$i/build/built" ]; then
        echo "错误：模块 $i 尚未构建，请先执行 ./build.sh" >&2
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
cp -P "$STAGING/usr/kde1/tqt3/lib/libtqt-mt.so"* "$STAGING/usr/kde1/tqt3/lib/"*.prl "$PKGTMP/core/usr/kde1/tqt3/lib/" 2>/dev/null || true
# 同步打包后校验：不得含开发树路径
if strings "$PKGTMP/core/usr/kde1/tqt3/lib/libtqt-mt.so.3.5.0" 2>/dev/null | grep -q "tqt3-build/plugins"; then
    echo "错误：打包后的 libtqt-mt 仍指向开发树插件路径" >&2
    exit 1
fi
cp -rL tqt3-build/include/* "$PKGTMP/core/usr/kde1/tqt3/include/"
cp -r tqt3-build/plugins/imageformats "$PKGTMP/core/usr/kde1/tqt3/plugins/" 2>/dev/null || true
# inputmethods 插件（libqxim.so）必装：XIM 输入法通道依赖（同 build.sh 注释）
cp -r tqt3-build/plugins/inputmethods "$PKGTMP/core/usr/kde1/tqt3/plugins/" 2>/dev/null || true
cp -r tqt3-build/mkspecs/* "$PKGTMP/core/usr/kde1/tqt3/mkspecs/" 2>/dev/null || true
for i in kdelibs kdebase; do
    ( cd "$i/build" && LD_LIBRARY_PATH="$STAGING/usr/kde1/lib:$STAGING/usr/kde1/tqt3/lib" make install DESTDIR="$PKGTMP/core" > /dev/null 2>&1 )
done
echo "=== 组装五个可选应用包树（games/graphics/utils/network/toys 各归各包）"
( cd kdegames/build  && make install DESTDIR="$PKGTMP/games"   > /dev/null 2>&1 )
( cd kdegraphics/build && make install DESTDIR="$PKGTMP/graphics" > /dev/null 2>&1 )
( cd kdeutils/build  && make install DESTDIR="$PKGTMP/utils"   > /dev/null 2>&1 )
( cd kdenetwork/build && make install DESTDIR="$PKGTMP/network" > /dev/null 2>&1 )
( cd kdetoys/build   && make install DESTDIR="$PKGTMP/toys"    > /dev/null 2>&1 )

# ── 2b. 语言包：把译文从 core 树里拆出来，每种语言一个独立包
# What : share/locale/kde1/<语言目录>/ 整体搬到 $PKGTMP/l10n/kde1-l10n-<语言>/ 下
# Why  : 界面语言是可选资源——核心包不该绑定某一种语言；用户装哪种译文、事后在
#        控制中心「区域设置」里选哪种语言，都与核心包无关
# How  : 伪代码：
#          *.pot 是源码期的翻译模板，不是运行时数据 → 不进任何二进制包
#          对每个语言目录：目录名 → 包名（去字符集后缀；zh_CN→zh-cn、en_UK→en-gb、
#            pt_BR→pt-br；ja 与 ja_JP.* 并为 ja；其余小写）→ 记入语言包清单（去重、保序）
LOCALE="$PKGTMP/core/usr/kde1/share/locale/kde1"
rm -f "$LOCALE"/*.pot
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
if [ -d "$LOCALE" ]; then
    for d in "$LOCALE"/*/; do
        [ -d "$d" ] || continue
        dir=$(basename "$d")
        pkg=$(l10n_pkg_name "$dir")
        dest="$PKGTMP/l10n/$pkg/usr/kde1/share/locale/kde1"
        mkdir -p "$dest"
        mv "$d" "$dest/"
        case " $L10N_PKGS " in *" $pkg "*) ;; *) L10N_PKGS="$L10N_PKGS $pkg" ;; esac
    done
fi
echo "=== 语言包（$(echo $L10N_PKGS | wc -w) 种）：$(echo $L10N_PKGS | tr '\n' ' ')"
# 1999 年个别脚本被 install 成 005（属主无读权，如 kfmsu2），统一修复属主读写位
chmod -R u+rwX "$PKGTMP/core" "$PKGTMP/games" "$PKGTMP/graphics" "$PKGTMP/utils" "$PKGTMP/network" "$PKGTMP/toys" "$PKGTMP/l10n"

# ── 控制文件公共生成函数：$1=内容树目录名 $2=包名 $3=依赖 $4=推荐 $5=描述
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
Recommends: $4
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

# ── 3. kde1-core
echo "=== 打包 kde1-core"
mkctrl core kde1-core \
    "libx11-6, libxext6, libxmu6, libxpm4, libsm6, libice6, libxrender1, libxinerama1, libxcursor1, libxi6, libxft2, libfontconfig1, libfreetype6, libxcomposite1, libxdamage1, libxfixes3, libxrandr2, libgl1, libglu1-mesa, libjpeg62-turbo, libpng16-16, libgif7, libwebp7, libtiff6, zlib1g, libssl3, libdbus-1-3, libcrypt1, libtinfo6, libgdbm6, libkpathsea6, libstdc++6, libgcc-s1, libwebkit2gtk-4.1-0" \
    "fonts-noto-cjk" \
    "KDE 1.2.0 RC1 core desktop (TQt3, kdelibs, kdebase) - restored"
dpkg-deb --root-owner-group -b "$PKGTMP/core" "$OUTDEB/kde1-core_${VERSION}-${REL}_amd64.deb"

# ── 4. 五个可选应用包（按模块各归各包；依赖 core，版本锁定保证同批二进制）
echo "=== 打包 kde1-games / kde1-graphics / kde1-utils / kde1-network / kde1-toys"
mkctrl games kde1-games \
    "kde1-core (= ${VERSION}-${REL})" \
    "" \
    "KDE 1.2.0 RC1 games (kdegames) - restored"
dpkg-deb --root-owner-group -b "$PKGTMP/games" "$OUTDEB/kde1-games_${VERSION}-${REL}_amd64.deb"

mkctrl graphics kde1-graphics \
    "kde1-core (= ${VERSION}-${REL})" \
    "" \
    "KDE 1.2.0 RC1 graphics applications (kdegraphics) - restored"
dpkg-deb --root-owner-group -b "$PKGTMP/graphics" "$OUTDEB/kde1-graphics_${VERSION}-${REL}_amd64.deb"

mkctrl utils kde1-utils \
    "kde1-core (= ${VERSION}-${REL})" \
    "" \
    "KDE 1.2.0 RC1 utilities (kdeutils) - restored"
dpkg-deb --root-owner-group -b "$PKGTMP/utils" "$OUTDEB/kde1-utils_${VERSION}-${REL}_amd64.deb"

mkctrl network kde1-network \
    "kde1-core (= ${VERSION}-${REL})" \
    "" \
    "KDE 1.2.0 RC1 network applications (kdenetwork) - restored"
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
mkdir -p "$DEBSRC/kde1_${VERSION}-${REL}/debian"
cp -r "$ROOT/debian/." "$DEBSRC/kde1_${VERSION}-${REL}/debian/"
# 源码包里只收控制/规则文件：--stage-only 放进来的各包内容树不属于源码包
rm -rf "$DEBSRC/kde1_${VERSION}-${REL}/debian/"kde1*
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
