#!/usr/bin/env python3
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# data_files.py — 数据文件齐全性门禁：对照上游 Makefile.am 的安装清单核对一棵安装树
#
# ┌─ What : 读七个模块里每个 Makefile.am 的安装声明，换算成安装前缀下的路径，逐个核对文件在不在。
# │         上游的声明有三种写法：① automake 的 `xxxdir = $(kde_…)/…` 加 `xxx_DATA = 文件…`；
# │         ② `install-data-local:` 里一行一条的 `$(INSTALL_DATA) $(srcdir)/源 目标`（多是小图标、
# │         大图标的改名安装：mini-kcalc.xpm → icons/mini/kcalc.xpm）；③ for 循环——控制中心的
# │         信息页图标与 kasteroids 的精灵图这样装，按变量里的文件名逐个展开。文档与译文各有自己的
# │         门禁，这里不管；认不出的自定义命令原样列出来，得人工看
# │  Why  : CMake 是重写的安装规则，不照抄 automake。漏装数据文件不会有任何编译期或运行期报错——
# │         图标编辑器的工具栏按钮是一片黑（22 个工具栏图标没装）、kbiff 的信箱状态图、krn 与 ksirc
# │         的工具栏图标、各程序的小图标与大图标、kppp 各国的电话费率规则……2026-12 上机巡检各程序
# │         的启动画面时才发现，一共漏了四百来个文件。门禁把「上游声明要装的」与「实际装了的」
# │         对起来，以后再漏就过不了
# │  Who  : build.sh / dpkg-buildpackage 产出的暂存区；tests/gui/regression.py 的 t_data_files 与
# │         tests/gui/verify_installed.sh（对正式安装的 /usr/kde1 再核一遍）
# │  When : 改了任何 CMakeLists 的安装规则或纳入新的上游目录之后；回归电池与安装树终验各跑一次
# │  Where: tests/static/data_files.py；被核对的是安装树，不是源码树
# │  How  : 伪代码：对每个 Makefile.am → 合并续行、收出全部变量 →
# │          ① 每个 `名字_DATA` 配 `名字dir`：目录表达式换算成相对路径 → 文件逐个核对 →
# │          ② install-data-local：一条命令两个参数（源、目标）→ 目标换算成相对路径 → 核对 →
# │          ③ 两种 for 循环：按变量里的文件名逐个展开（一种去掉 mini-/large- 前缀）→ 核对 →
# │          其余认不出的记为「须人工看」→ 缺文件则列出并退出码 1
# 用法：data_files.py [安装前缀]      不给前缀时用 $K1T_PREFIX，再不然用 仓库根/staging/usr/kde1
import collections
import fnmatch
import os
import re
import sys


def find_repo():
    """仓库根：从本文件所在目录往上找，直到同时有 kdebase 与 kdelibs 的那一层"""
    d = os.path.dirname(os.path.abspath(__file__))
    while True:
        if os.path.isdir(os.path.join(d, 'kdebase')) and os.path.isdir(os.path.join(d, 'kdelibs')):
            return d
        parent = os.path.dirname(d)
        if parent == d:
            raise SystemExit('data_files.py：找不到仓库根目录（请设 K1_REPO）')
        d = parent


REPO = os.environ.get('K1_REPO') or find_repo()
MODULES = ('kdebase', 'kdelibs', 'kdeutils', 'kdegames', 'kdegraphics', 'kdenetwork', 'kdetoys')
# automake 的 kde 目录变量 → 安装前缀下的相对路径
KDE_DIRS = {
    'kde_datadir': 'share/apps', 'kde_icondir': 'share/icons', 'kde_minidir': 'share/icons/mini',
    'kde_sounddir': 'share/sounds', 'kde_toolbardir': 'share/toolbar', 'kde_applkdir': 'share/applnk',
    'kde_appsdir': 'share/applnk', 'kde_mimedir': 'share/mimelnk', 'kde_wallpaperdir': 'share/wallpapers',
    'kde_confdir': 'share/config', 'kde_bindir': 'bin', 'kde_libdir': 'lib', 'kde_partdir': 'parts',
    'kde_includedir': 'include', 'kde_htmldir': 'share/doc/kde1/HTML', 'kde_locale': 'share/locale',
    'kde_cgidir': 'cgi-bin', 'kde_toolboxdir': 'share/toolbox', 'kde_l18ndir': 'share/l18n',
}
# 不必核对的：文档与译文各有自己的门禁
SKIP_PREFIX = ('share/doc', 'share/locale')
SKIP_VARS = {'EXTRA_DIST', 'DISTCLEANFILES', 'CLEANFILES', 'MAINTAINERCLEANFILES', 'SUBDIRS', 'INCLUDES',
             'METASOURCES', 'noinst_DATA'}
LOOP_STRIP = re.compile(
    r"@list='\$\((\w+)\)';\s*for p in \$\$list;\s*do\s*file2=`echo \$\$p \| sed -e \"s#([\w-]+)##\"`;\s*"
    r"echo \"[^\"]*\";\s*\$\(INSTALL_DATA\) \$\(srcdir\)/\$\$p (.+?)/\$\$file2")
LOOP_PLAIN = re.compile(
    r"@for file in \$\((\w+)\);\s*do\s*echo [^;]*;\s*\$\(INSTALL_DATA\) \$\(srcdir\)/\$\$file (\S+)/\$\$file")
# 上游声明要装、本项目有意不装的：（源码目录, 安装前缀下的相对目录) → 理由
EXEMPT = {
    # 菜单编辑器的图标调色板列出的是 icons/mini 目录本身；这一目录里的 mini-xxx.xpm 是 kdebase/pics 同一批
    # 图标的副本，已按去前缀的名字装在那里（ball.xpm……）。带点的 mini.xxx.xpm 是 KDE 1.0 时代的旧文件名，
    # 源码里没有任何地方引用
    ('kdebase/kmenuedit/icons', 'share/icons/mini'): '与 kdebase/pics 的图标重复（去前缀的名字已装）或无人引用的旧文件名',
    # 上游的安装目录少了个 s（apps/Graphic），程序读的是 apps/Graphics；CMake 装在程序读的那一边
    ('kdebase/kappfinder/apps/Graphics', 'share/apps/kappfinder/apps/Graphic'): '上游路径是笔误，已装在 apps/Graphics',
    # 控制中心模块的样板（kcontrol/sample）没有纳入构建，它的图标不装
    ('kdebase/kcontrol/sample', 'share/icons/mini'): 'kcontrol/sample 是没有纳入构建的样板模块',
    # kppplogview（拨号日志查看器）没有纳入构建，它的菜单项不装
    ('kdenetwork/kppp/logview', 'share/applnk/Internet'): 'kppplogview 没有纳入构建，菜单项指过去的程序不存在',
}
# 上游 install-data-local 里认不出、本项目有意不照办的命令：(源码目录, 命令里的一段) → 理由
CUSTOM_EXEMPT = [
    # 装机时按机器上有没有 /cdrom、/mnt/cdrom 之类的目录决定装不装「光盘」的磁盘导航示例链接；
    # 现代系统的挂载点不在这些地方，这条规则装不出有意义的东西
    ('kdebase/kpanel/sample_kdelnk_files', 'CD-ROM.kdelnk', '按光盘挂载目录是否存在决定装不装示例链接，现代系统不适用'),
]
# 单个文件的豁免：(源码目录, 安装前缀下的相对目录, 文件名) → 理由
EXEMPT_FILE = {
    # 精灵图目录里一个名为 .pbm 的历史遗留文件（上游的 find 也会把它装进去）；不是任何精灵
    ('kdegames/kasteroids/sprites', 'share/apps/kasteroids/sprites', '.pbm'): '源码树里的历史遗留空文件',
}
INSTALL_LINE = re.compile(r'\$\(INSTALL_(?:DATA|SCRIPT)\)\s+(?:\$\(srcdir\)/)?(\S+)\s+(.+)$')


def read_makefile(path):
    text = open(path, encoding='latin-1').read()
    text = re.sub(r'\\\n\s*', ' ', text)          # 合并续行
    variables = collections.OrderedDict()
    for m in re.finditer(r'^\s*([A-Za-z0-9_]+)\s*=\s*(.*)$', text, re.M):
        variables.setdefault(m.group(1), []).append(re.sub(r'\s+#.*$', '', m.group(2)).strip())
    return text, variables


def expand(value, variables, depth=0):
    """展开本文件里定义的变量；$(kde_…) 与别处定义的原样保留"""
    if depth > 8:
        return value

    def rep(m):
        name = m.group(1)
        if name in variables and not name.startswith('kde_') and not name.endswith('_DATA'):
            return expand(variables[name][0], variables, depth + 1)
        return m.group(0)
    return re.sub(r'\$\((\w+)\)', rep, value)


def kde_target(value, variables):
    """把安装目录表达式换算成安装前缀下的相对路径；认不出来返回 None"""
    value = expand(value, variables).strip()
    value = re.sub(r'^\$\(DESTDIR\)', '', value)
    m = re.match(r'^\$\(prefix\)/(.*)$', value)
    if m:
        rel = m.group(1)
    else:
        rel = None
        for var, path in KDE_DIRS.items():
            token = '$(' + var + ')'
            if value.startswith(token):
                rel = path + value[len(token):]
                break
        if rel is None:
            return None
    rel = re.sub(r'/+', '/', rel).strip('/')
    # $(kde_minidir)/../large/x → share/icons/large/x
    parts = []
    for part in rel.split('/'):
        if part == '..' and parts:
            parts.pop()
        elif part != '.':
            parts.append(part)
    return '/'.join(parts)


def audit(prefix):
    """返回 (核对了多少个文件, {源码目录: {安装前缀下的相对目录: [缺的文件名]}}, [(源码目录, 认不出的命令)])"""
    total = 0
    missing = collections.OrderedDict()
    manual = []
    for mod in MODULES:
        for root, dirs, files in os.walk(os.path.join(REPO, mod)):
            dirs[:] = [d for d in dirs if d not in ('build', 'po', 'doc', 'kdetest')]
            if 'Makefile.am' not in files:
                continue
            text, variables = read_makefile(os.path.join(root, 'Makefile.am'))
            here = os.path.relpath(root, REPO)

            def check(rel, name):
                """核对 前缀/rel/name；rel 是文件路径时 name 传空串。登记过豁免的（源码目录, 相对目录）不报"""
                if (here, rel if name else os.path.dirname(rel)) in EXEMPT:
                    return
                if (here, rel, name) in EXEMPT_FILE:
                    return
                path = os.path.join(prefix, rel, name) if name else os.path.join(prefix, rel)
                if not os.path.exists(path):
                    missing.setdefault(here, collections.OrderedDict()) \
                        .setdefault(rel if name else os.path.dirname(rel), []) \
                        .append(name if name else os.path.basename(rel))

            def members(var):
                """变量 var 里的文件名（展开本文件里引用到的别的变量）。
                值是反引号里的 find 命令时（kasteroids 的精灵图）按它的 -name 模式在源码目录里递归收，
                返回相对于源码目录的路径；别的 shell 语法认不出，返回 None"""
                out = []
                for value in variables.get(var, []):
                    m_find = re.search(r'`\s*cd\s+\$\(srcdir\)\s*&&\s*find\s+\.(.*?)`', value)
                    if m_find:
                        pats = re.findall(r'-name\s+\"([^\"]+)\"', m_find.group(1))
                        for root2, dirs2, files2 in os.walk(root):
                            dirs2[:] = [x for x in dirs2 if x not in ('build', 'doc')]
                            for f2 in files2:
                                if any(fnmatch.fnmatch(f2, pat) for pat in pats):
                                    out.append(os.path.relpath(os.path.join(root2, f2), root).replace(os.sep, '/'))
                        continue
                    if '`' in value or '$$' in value:
                        return None
                    out += [t for t in expand(value, variables).split() if t and '$' not in t]
                return out

            # ① xxxdir + xxx_DATA
            for name, values in variables.items():
                if not name.endswith('_DATA') or name in SKIP_VARS:
                    continue
                dirvar = name[:-5] + 'dir'
                if dirvar not in variables:
                    continue
                rel = kde_target(variables[dirvar][0], variables)
                if rel is None or rel.startswith(SKIP_PREFIX):
                    continue
                names = []
                for value in values:
                    names += [t for t in expand(value, variables).split() if t and '$' not in t]
                for f in names:
                    total += 1
                    check(rel, os.path.basename(f))

            # ②③ install-data-local
            for m in re.finditer(r'^install-data-local[^:]*:\s*\n((?:[ \t]+[^\n]*\n?)+)', text, re.M):
                for raw in m.group(1).splitlines():
                    line = raw.strip().rstrip(';').strip()
                    if not line or line.startswith(('#', 'fi', 'done', 'else', 'then', '-')):
                        continue
                    # ③ 两种 for 循环：按变量里的文件名逐个展开
                    m_strip = LOOP_STRIP.search(line)
                    m_plain = LOOP_PLAIN.search(line)
                    if m_strip or m_plain:
                        if m_strip:
                            var, strip, dest = m_strip.group(1), m_strip.group(2), m_strip.group(3)
                        else:
                            var, strip, dest = m_plain.group(1), '', m_plain.group(2)
                        rel = kde_target(dest, variables)
                        names = members(var)
                        if rel is None or not names:
                            manual.append((here, line))
                            continue
                        if rel.startswith(SKIP_PREFIX):
                            continue
                        for f in names:
                            total += 1
                            shown = f[len(strip):] if strip and f.startswith(strip) else f
                            # 成员带子目录的（find . 的输出）按目录逐层核对
                            check(rel + '/' + os.path.dirname(shown) if os.path.dirname(shown) else rel,
                                  os.path.basename(shown))
                        continue
                    if '$$' in line or ' for ' in line or line.endswith('\\'):
                        if not line.startswith('@echo') and '$(kde_htmldir)' not in line:
                            manual.append((here, line))
                        continue
                    # ② 一条命令两个参数（源、目标）
                    m2 = INSTALL_LINE.match(line)
                    if not m2:
                        if line.startswith(('$(mkinstalldirs)', '@', '$(LN_S)')) or not line.startswith('$'):
                            continue
                        manual.append((here, line))
                        continue
                    rel = kde_target(m2.group(2), variables)
                    if rel is None:
                        manual.append((here, line))
                        continue
                    if rel.startswith(SKIP_PREFIX):     # 文档、译文各有自己的门禁
                        continue
                    total += 1
                    check(rel, '')
    return total, missing, manual


def main():
    prefix = (sys.argv[1] if len(sys.argv) > 1 else os.environ.get('K1T_PREFIX')
              or os.path.join(REPO, 'staging/usr/kde1'))
    total, missing, manual = audit(prefix)
    manual = [(here, line) for here, line in manual
              if not any(here == h and key in line for h, key, _why in CUSTOM_EXEMPT)]
    n = sum(len(v) for d in missing.values() for v in d.values())
    print('对照上游 Makefile.am 的安装清单核对 %s：%d 个数据文件，缺 %d 个（%d 个目录）；另有 %d 条自定义安装命令须人工看'
          % (prefix, total, n, len(missing), len(manual)))
    for here, rels in missing.items():
        for rel, names in rels.items():
            print('  %s → %s（%d 个）：%s' % (here, rel, len(names), ' '.join(names)))
    for here, line in manual:
        print('  [须人工看] %s: %s' % (here, line[:160]))
    return 1 if n else 0


if __name__ == '__main__':
    sys.exit(main())
