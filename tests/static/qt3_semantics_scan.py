#!/usr/bin/env python3
# tests/static/qt3_semantics_scan.py — Qt1→TQt3 语义差异静态扫描器
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
# Modifications written with GLM-5.4 (Z.ai)（2026-11-29：豁免按出现次数对账；--emit-known 对新发现只写 TODO）
#
# ┌─ What : 对全部 KDE1 源码（kdelibs/kdebase 及五个应用模块）做一遍「Qt1 写法在 TQt3 下
# │        变了语义」的模式扫描，输出 带文件:行号 的清单；未列入豁免表的发现 → 退出码 1。
# │ Why  : 底座迁移用编译期名字映射（Q→TQ）让 1999 年的代码「编得过」，但编得过≠语义对。
# │        已实证的四类缺陷（都是先在真机上炸了才回头找到的）：
# │          ① QFont::handle() 在 Xft 下恒为 0（kvt 字体设置全失效）；
# │          ② const QFont& 绑到按值返回的 QWidget::font()（kcminfo 段错误）；
# │          ③ 菜单缺省 id 从序号变成负数（kvt 选项菜单整体失灵，已由 tqt3 补丁 009 根治）；
# │          ④ const char* 指向临时 QString 的 data()（悬垂指针）。
# │        这些都能用确定的文本模式在源码里直接找出来——编译器（GCC 12）不报。
# │ Who  : 维护者发版前跑；新增/修改代码后跑。
# │ When : 任何时候（纯静态，不启动任何程序，不需要显示）。
# │ Where: 扫描 kde*/ 下的 *.cpp *.C *.c *.h *.H（跳过 build/ 等产物目录）。
# │ How  : 规则（每条一个稳定编号，豁免表按编号+文件+代码片段匹配，不按行号——
# │        行号会随编辑漂移，片段不会；同键登记几行只豁免几次出现）：
# │          R1 悬垂引用绑定：const <值类型> &x = <函数调用>();  （TQt3 里该类函数按值返回）
# │          R2 悬垂引用返回：返回类型是引用的函数里 return <按值调用>();
# │          R3 悬垂 C 串：const char *p = <调用>.data()/.ascii()/.utf8();
# │          R4 已不存在的信号/槽签名：TQt 常见成员名 + const char* 参数
# │             （TQt3 的 activated/setText/showTip/display 等已改收 int 或 const TQString&）
# │          R5 字体句柄：对 QFont 取 handle() 当核心 X 字体用
# │          R6 字节/码元混用：对 QString::data() 做指针加减后再用作下标
# │          R7 字符集分支：按 QFont::charSet() 分支（TQt3 只剩 Unicode 一个）
# │          R8 西文字族硬编码：QFont("helvetica"/"courier"/"times"…)
# │          R9 变参函数里直接传 TQString 对象：sprintf/debug/warning 的 %s 实参是不带
# │             .data()/.ascii() 的 TQString 变量（编译通过，运行期把对象指针当字符串读）
# │          R10 类名字符串未带 TQ 前缀：inherits/isA/queryList/child/className 判断里写
# │             "QLineEdit"、"QWidget" 等旧名——TQt3 的元对象类名全是 TQ 前缀，实测
# │             inherits("QLineEdit") 恒为 0，按类名找对象/判类型的代码静默失效（2026-11 一次
# │             清出 35 处：kfm 地址栏焦点判断、菜单栏浮动时的快捷键修复、ksirc 的 puke 远程
# │             控制插件全部类型分派等）
# │          R11 关窗当关描述符：QWidget 派生类的成员函数里裸写 close(fd)——解析到的是
# │             TQWidget::close(bool alsoDelete)，等于关掉窗口并删除自己，编译通过、运行即崩
# │             （2026-12 kedit 的载入函数就这么崩过）。类归属靠全仓 class 定义的继承关系判定，
# │             close(TRUE/FALSE/true/false) 是有意关窗，不报
# │          R12 把译文当 printf 格式串：tmp.sprintf(i18n(...), ...) 或 sprintf(buf, i18n(...), ...)。
# │             TQString::sprintf 把格式串按 Latin-1 逐字节升位，译文里的中文全是乱码（Qt1 的
# │             QString::sprintf 是按字节写的，底座换了语义就变了）；C 的 sprintf 则会被超长译文
# │             冲出定长缓冲（2026-12 ksame 的四处状态栏文字、kedit 的拼写检查进度）。一律改用
# │             kde_sprintf（port/q1compat.h 第 7 节）
# │        每条发现 = 规则|相对路径|代码片段。known_issues.txt 里登记过的（附理由）不告警——同一键
# │        登记几行就只豁免几次出现；理由仍是 TODO 占位的视同未豁免（见 load_known / classify）。
# └────────────────────────────────────────────────────────────────────────────
# 用法：qt3_semantics_scan.py [-q]      退出码：0=无新发现  1=有未豁免发现
import os, re, sys, argparse, collections

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
MODULES = ['kdelibs', 'kdebase', 'kdegames', 'kdegraphics', 'kdeutils', 'kdenetwork', 'kdetoys']
SKIP_DIRS = {'build', '.git', 'staging', 'tqt3', 'tqt3-build', 'automoc', '.deps', 'node_modules'}
EXTS = ('.cpp', '.C', '.c', '.h', '.H', '.cc')

VALUE_TYPES = ('Font', 'FontMetrics', 'FontInfo', 'Size', 'Point', 'Rect', 'Color', 'Region', 'String',
               'Pixmap', 'Bitmap', 'Brush', 'Pen', 'WMatrix', 'Date', 'Time', 'DateTime', 'Variant',
               'KeySequence', 'Image', 'BoxLayoutItem' )
VT_RE = r'(?:T?Q(?:' + '|'.join(VALUE_TYPES) + r'))'

# 这些被调函数在 TQt3 里确实返回引用（不是悬垂），R1 对它们不告警
REF_CALLEES = {
    'text',            # TQListViewItem::text / TQListBoxItem::text / TQButton::text 等返回 const QString&
    'palette', 'paletteForegroundColor', 'listBox', 'sizeHint', 'minimumSizeHint',
    'operator[]', 'at', 'data', 'ascii', 'utf8', 'latin1', 'left', 'right', 'mid',
    'currentItem', 'firstChild', 'nextSibling', 'parent', 'child', 'c', 'name',
    'currentText', 'pixmap', 'iconSet', 'icon', 'font', 'fontMetrics',
}
# ……但其中这几个名字在 TQt3 里恰恰是按值返回的（最常见也最致命），单独点名
BYVALUE_CALLEES = {'font', 'fontMetrics', 'fontInfo', 'size', 'pos', 'rect', 'geometry', 'normalGeometry',
                   'frameGeometry', 'text', 'currentText', 'family', 'pointSize', 'boundingRect',
                   'center', 'topLeft', 'topRight', 'bottomLeft', 'bottomRight', 'sizeHint', 'pixmap',
                   'color', 'foreground', 'background', 'minimumSize', 'maximumSize', 'oldSize', 'oldPos',
                   'oldRect', 'globalPos', 'buttonText', 'itemRect', 'itemPos', 'visibleRect'}

R1 = re.compile(r'\bconst\s+' + VT_RE + r'\s*&\s*(\w+)\s*=\s*([^;]+);')
R1_CALL = re.compile(r'([A-Za-z_~][\w:~]*)\s*\(([^()]*(?:\([^()]*\)[^()]*)*)\)\s*(?:\.|->)?\s*$')
R3 = re.compile(r'\b(?:const\s+)?(?:unsigned\s+)?char\s*\*\s*(\w+)\s*=\s*([^;]*?\.(?:data|ascii|utf8|latin1)\(\))\s*;')
R3_CALL = re.compile(r'\w\s*\([^()]*\)\s*\.\s*(?:data|ascii|utf8|latin1)\(\)\s*$')   # 接收者是函数调用 → 临时
# TQt3 里已不再带 const char* 参数的常见信号/槽名（QComboBox::activated、QLabel::setText、
# QToolTipGroup::showTip、QLCDNumber::display、QLineEdit::textChanged 等）
QT_MEMBERS = r'(?:activated|highlighted|selected|textChanged|setText|showTip|display|currentChanged|clicked|pressed|released|returnPressed|returnedPressed|markedText|activatedId|urlSelected|aboutToShow|highlightedId)'
R4 = re.compile(r'\b(SIGNAL|SLOT)\s*\(\s*' + QT_MEMBERS + r'\s*\([^()]*const\s+char\s*\*[^()]*\)\s*\)')
R5 = re.compile(r'\.handle\(\)|->handle\(\)')
R6 = re.compile(r'\w+\.data\(\)\s*[+-]\s*\w+|\w+\s*=\s*\w+\.data\(\)\s*[+-]|\w+\s*-\s*\w+\.data\(\)')
R7 = re.compile(r'charSet\(\)\s*==|==\s*\w*::?[A-Z]\w*\s*::?\s*charSet|setCharSet\s*\(')
R8 = re.compile(r'QFont\s*\(\s*"\s*(helvetica|times|courier|charter|lucida|new century schoolbook|nil|utopia|symbol|fixed)"',
                re.IGNORECASE)
# 按类名查找/判断的调用上下文 + 不带 TQ 前缀的 Qt 类名字面量（"QUIT" 之类不在此列：它不在这些调用的参数位上）
R10_CTX = re.compile(r'\binherits\s*\(|\bisA\s*\(|\bqueryList\s*\(|\bclassName\s*\(\s*\)|\bqt_cast\s*\(|->\s*child\s*\(|\.child\s*\(|::child\s*\(')
R10 = re.compile(r'"Q[A-Z][A-Za-z0-9]+"')
# R11：成员函数头（返回类型可含 ::、指针、引用；函数体在下一行的列 0 花括号里）与裸 close(标识符)
MEMBER_SIG = re.compile(r'\b(\w+)\s*::\s*~?\w+\s*\([^;{}]*\)\s*(?:const\s*)?(?:throw\s*\([^)]*\))?\s*$')
R11 = re.compile(r'(?<![:.\w>])close\s*\(\s*([A-Za-z_]\w*)\s*\)')
R11_BOOL = {'TRUE', 'FALSE', 'true', 'false'}

# R12：把译文当 printf 格式串。① TQString 的 sprintf 接译文（tmp.sprintf(i18n(...), ...)）；
# ② C 的 sprintf 把译文格式化进字符缓冲（sprintf(buf, i18n(...), ...)）。kde_sprintf 不在其中（前面没有点、
# 前面是下划线）；snprintf 有长度上限，不报
R12 = re.compile(r'\.\s*sprintf\s*\(\s*(?:i18n|klocale->translate|tr)\s*\('
                 r'|(?<![A-Za-z_])sprintf\s*\(\s*[A-Za-z_]\w*(?:\[[^\]]*\])?\s*,\s*(?:i18n|klocale->translate)\s*\(')
_WIDGET_CLASSES = None

def iter_tqt_headers():
    """tqt3 快照里的类定义头文件：公共头（include/ntq*.h）与实现头（src/**\/*.h）"""
    import glob
    seen = set()
    for pat in ('tqt3/include/ntq*.h', 'tqt3/src/**/*.h'):
        for path in glob.glob(os.path.join(REPO, pat), recursive=True):
            if path not in seen:
                seen.add(path); yield path

def widget_classes():
    """QWidget 的全部后代类名（含带 TQ 前缀与不带前缀两种写法），首次调用时从全仓的 class 定义算出来并缓存。
    ┌─ What : 收集所有「class X : public A, public B」的继承边，从 QWidget 出发求可达类
    │  Why  : R11 要判断「这个成员函数属于谁」——是不是窗口部件，只有看继承链才知道
    │  When : 扫描开始后第一次用到时
    │  How  : 伪代码：遍历各模块的源文件与头文件，加上 tqt3/include 与 tqt3/src 下的头文件（项目里的类多半
    │          直接继承 TQt 自己的部件，不连上它们继承链就断在半路）→ 记继承边 → 自 QWidget 做宽度优先
    │          → 类名去掉 TQ 前缀再并进集合
    └────────────────────────────────────────────────────────────────"""
    global _WIDGET_CLASSES
    if _WIDGET_CLASSES is not None: return _WIDGET_CLASSES
    parents = {}
    cls = re.compile(r'\b(?:class|struct)\s+(?:T?Q_EXPORT\s+)?(\w+)\s*:\s*([^{;]+)')
    base = re.compile(r'(?:public|protected|private|virtual)\s+(\w+)')
    for path in list(iter_files()) + list(iter_tqt_headers()):
        for m in cls.finditer(strip_comments(read(path))):
            parents.setdefault(m.group(1), set()).update(base.findall(m.group(2)))
    kids = {}
    for c, bs in parents.items():
        for b in bs: kids.setdefault(b, set()).add(c)
    # 同一个类在仓库里写 QFoo（经 port/ 映射到 TQFoo）、在 tqt3 头文件里写 TQFoo：两种写法当成同一个节点
    def aliases(name):
        if name[:1] == 'Q' and len(name) > 1: return {name, 'TQ' + name[1:]}
        if name.startswith('TQ') and len(name) > 2: return {name, name[1:]}
        return {name}
    names = set(); stack = ['QWidget', 'TQWidget']
    while stack:
        for k in sum((list(kids.get(a, ())) for a in aliases(stack.pop())), []):
            if k not in names:
                names.add(k); stack.append(k)
    names = set(sum((list(aliases(n)) for n in names), []))
    _WIDGET_CLASSES = names
    return names

KNOWN_HEAD = '''# tests/static/known_issues.txt — Qt1→TQt3 语义扫描的豁免表
#
# ┌─ What : qt3_semantics_scan.py 的已甄别发现清单。扫描器每条发现 = 规则|文件|代码片段，
# │        登记在此的不再告警；未登记的发现使扫描器以退出码 1 失败（发版门禁）。
# │ Why  : 扫描规则是文本模式，必然包含「形似而实非」的写法；把它们连同甄别理由固定
# │        下来，后来者不必重复甄别，新代码引入同类写法时又能被立刻拦住。
# │ How  : 每行「规则|相对路径|代码片段<TAB># 理由」。按片段而非行号匹配（行号会漂移）。
# │        由 `qt3_semantics_scan.py --emit-known` 生成：表中已写明理由的条目原样保留理由，
# │        本次新出现的发现写成「TODO 待甄别」占位——扫描器把 TODO 理由视同未豁免（退出码 1）。
# │        甄别方法：是真缺陷就修掉源码（不要登记）；确认是误报，就把那一行的 TODO 换成具体理由。
# │        同一条目在同文件里出现 N 次，表中就要有 N 行（每行只豁免一次出现）——复制已豁免的写法
# │        到同文件另一处，不会自动豁免。
# └────────────────────────────────────────────────────────────────────────────
'''

def load_known():
    """读豁免表 → (Counter{（规则, 文件, 片段）: 登记次数}, {同键: 理由})。
    ┌─ What : 每一数据行算一次登记；同一键出现 N 行 = 允许它在同文件里出现 N 次
    │  Why  : [KDE1 Revival 2026-11] 以前把表读成集合、按「规则|文件|片段」匹配——开发者把一行已豁免的写法
    │         复制到同文件另一处（例如 R5 的 handle() 取字体句柄），同样匹配既有豁免、不告警。
    │         登记次数与出现序号对账后，多出来的出现就是未豁免发现
    │  When : 每次扫描；How  : 伪代码：逐行 → 跳过注释/空行 → 按 | 切三段，第三段去掉「<TAB># 理由」
    │         → Counter[键] += 1、理由存进字典（最后一次出现的为准）
    └────────────────────────────────────────────────────────────────────────"""
    path = os.path.join(HERE, 'known_issues.txt')
    known = collections.Counter()
    reasons = {}
    if os.path.exists(path):
        for l in open(path, encoding='utf-8'):
            l = l.rstrip('\n')
            if not l.strip() or l.lstrip().startswith('#'): continue
            # 行格式：规则|文件|代码片段<TAB># 豁免理由（片段之后的制表符+# 起为理由，不参与匹配）
            parts = l.split('|', 2)
            if len(parts) == 3:
                snip, _, reason = parts[2].partition('\t#')
                key = (parts[0].strip(), parts[1].strip(), snip.strip())
                known[key] += 1
                reasons[key] = reason.strip()
    return known, reasons


def is_todo(reason):
    """豁免理由是否仍是占位（TODO 开头或为空）：占位条目视同未豁免"""
    return (not reason) or reason.startswith('TODO')


def classify(findings, known, reasons):
    """把发现分成 (已豁免, 未豁免)。同一（规则, 文件, 片段）按出现顺序编号，第 k 次出现只有 k ≤ 登记次数
    且理由不是 TODO 占位时才算豁免"""
    seen = collections.Counter()
    exempt, new = [], []
    for f in findings:
        key = (f[0], f[1].rsplit(':', 1)[0], f[2])
        seen[key] += 1
        if seen[key] <= known.get(key, 0) and not is_todo(reasons.get(key, '')):
            exempt.append(f)
        else:
            new.append(f)
    return exempt, new

def iter_files():
    for m in MODULES:
        base = os.path.join(REPO, m)
        if not os.path.isdir(base): continue
        for dp, dns, fns in os.walk(base):
            dns[:] = [d for d in dns if d not in SKIP_DIRS]
            for fn in fns:
                if fn.endswith(EXTS):
                    yield os.path.join(dp, fn)

def strip_comments(text):
    """去掉 // 与 /* */ 注释，但保持行号不变（注释内容替换为空格）——
    被注释掉的旧代码不该参与扫描"""
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    text = re.sub(r'//[^\n]*', '', text)
    return text

def top_level_blocks(lines):
    """按「列 0 的 { … }」切出各函数/顶层块：返回 [(起始行号, 结束行号)]（0 基、含两端）"""
    blocks, start = [], None
    for i, l in enumerate(lines):
        if l.startswith('{') and start is None:
            start = i
        elif l.startswith('}') and start is not None:
            blocks.append((start, i)); start = None
    return blocks

def read(path):
    try:
        return open(path, 'rb').read().decode('utf-8', errors='replace')
    except Exception:
        return ''

# 局部变量声明：QString name; / QString name = ...; / const QString name(...); （允许初始化式）
QSTRING_LOCAL = re.compile(r'^\s*(?:const\s+)?(?:QString|TQString|QCString|TQCString|QFont|QFontInfo|QColor|QRect|QSize|QPoint|QPixmap)\s*&?\s*(\w+)\s*(?:\[[^\]]*\])?\s*(?:=[^;]*)?[;,]\s*(?://.*)?$')
# 变参调用：printf 族可带一个前导实参（缓冲区/流）；裸的 debug/warning/fatal 必须格式串打头
# （KDE1 代码里有同名的消息框函数 warning(父窗, 标题, 文本)，不是变参函数）
FMT = r'"((?:[^"\\]|\\.)*)"'
VARARG_CALL = re.compile(
    r'\b(?:(?:sprintf|vsprintf|printf|fprintf|kdebug|qDebug|tqDebug|qWarning|tqWarning)\s*\(\s*(?:[\w>.()\[\]-]*\s*,\s*)?'
    + FMT + r'((?:,[^;\n]*)?)\)\s*;'
    r'|(?:debug|warning|fatal)\s*\(\s*' + FMT + r'((?:,[^;\n]*)?)\)\s*;)', re.S)
SPEC = re.compile(r'%(?!%|n)[.*0-9\-+#hlLz]*([a-zA-Z])')

def split_args(argstr):
    """按顶层逗号切分实参（忽略括号/引号内的逗号）"""
    args, depth, cur, q = [], 0, '', None
    for ch in argstr:
        if q:
            cur += ch
            if ch == q: q = None
            continue
        if ch in '"\'': q = ch
        elif ch in '([{': depth += 1
        elif ch in ')]}': depth -= 1
        if ch == ',' and depth == 0:
            args.append(cur.strip()); cur = ''
        else:
            cur += ch
    if cur.strip(): args.append(cur.strip())
    return args

def scan_file(path):
    """返回 [(rule, snippet, lineno)]"""
    out = []
    text = strip_comments(read(path))
    if not text.strip(): return out
    rel = os.path.relpath(path, REPO)
    lines = text.split('\n')
    # 函数返回类型为引用的行号集合（供 R2 用）
    ref_ret_lines = set()
    for i, l in enumerate(lines):
        s = l.strip()
        if s.startswith('//') or s.startswith('*') or s.startswith('/*'): continue
        code = s.split('//')[0]
        # R1
        for m in R1.finditer(code):
            rhs = m.group(2).strip()
            if rhs.startswith('static_cast') or rhs.startswith('dynamic_cast') or rhs.startswith('*'):
                continue
            cm = R1_CALL.search(rhs)
            if not cm: continue
            callee = cm.group(1).split('::')[-1].split('->')[-1]
            if callee in BYVALUE_CALLEES or (callee not in REF_CALLEES and '(' in rhs):
                out.append(('R1', code.strip()[:160], i + 1))
        # R3
        for m in R3.finditer(code):
            rhs = m.group(2)
            if R3_CALL.search(rhs) and 'static' not in rhs and 'const static' not in rhs:
                out.append(('R3', code.strip()[:160], i + 1))
        # R4
        for m in R4.finditer(code):
            out.append(('R4', code.strip()[:160], i + 1))
        # R5
        if 'QFont' in text or 'font' in code.lower():
            for m in R5.finditer(code):
                if 'QFont' in text:
                    out.append(('R5', code.strip()[:160], i + 1))
        # R6
        for m in R6.finditer(code):
            out.append(('R6', code.strip()[:160], i + 1))
        # R7
        for m in R7.finditer(code):
            out.append(('R7', code.strip()[:160], i + 1))
        # R8
        for m in R8.finditer(code):
            out.append(('R8', code.strip()[:160], i + 1))
        # R10：按类名查找/判断的调用里出现了不带 TQ 前缀的 Qt 类名字面量
        if R10_CTX.search(code):
            for m in R10.finditer(code):
                out.append(('R10', code.strip()[:160], i + 1))
        # R2 的前提：这一行若是「返回引用的函数头」，记下来
        if re.search(r'&\s*[A-Za-z_]\w*\s*\(', s) and not s.startswith('return') and ';' not in s:
            ref_ret_lines.add(i)
        if re.search(r'&\s*[A-Za-z_]\w*::[~A-Za-z_]\w*\s*\(', s):
            ref_ret_lines.add(i)
    # R9：按函数（列 0 花括号的顶层块）收集 TQString 类局部变量名，只在该块内查变参实参——
    # 变量名按文件全局收集会被同名异型（char str[]/const char* s/time_t result）淹没
    for (b0, b1) in top_level_blocks(lines):
        blk_lines = lines[b0:b1 + 1]
        vnames = set()
        for l in blk_lines:
            m = QSTRING_LOCAL.match(l)
            if m: vnames.add(m.group(1))
        if not vnames: continue
        btext = '\n'.join(blk_lines)
        for m in VARARG_CALL.finditer(btext):
            fmt, argstr = (m.group(1), m.group(2)) if m.group(1) is not None else (m.group(3), m.group(4))
            lineno = b0 + btext.count('\n', 0, m.start()) + 1
            specs = [t for t in SPEC.findall(fmt) if t in 'diouxXeEfgGcsp']
            args = split_args(argstr.lstrip(','))
            for i, a in enumerate(args):
                if a in vnames and (i < len(specs) or not specs):
                    out.append(('R9', btext[m.start():m.end()].split('\n')[0].strip()[:160], lineno))
    # R11：QWidget 派生类的成员函数体内裸调 close(标识符)。函数头独占一行、函数体在列 0 的花括号里
    wc = widget_classes()
    cur = None
    for i, l in enumerate(lines):
        s = l.strip()
        if cur is not None:
            for m in R11.finditer(s):
                if m.group(1) not in R11_BOOL and cur in wc:
                    out.append(('R11', s[:160], i + 1))
        if l.startswith('}'):
            cur = None
        elif cur is None and '(' in s and ';' not in s and '"' not in s and not s.startswith(('return', 'if', 'while', 'else')):
            m = MEMBER_SIG.search(s)
            if m: cur = m.group(1)
    # R12：把译文当 printf 格式串（见 R12 定义处的说明）。调用可能跨行——`s.sprintf(` 与 `i18n(` 各在一行时
    # 逐行查不到（kshisen 的状态栏因此整行方框，界面上机巡检才发现）；把本行与后面两行拼起来查，
    # 命中落在首行范围内的才报，同一处调用只报一次
    for i, l in enumerate(lines):
        s = l.strip()
        if s.startswith('//'): continue
        joined = ' '.join([s] + [x.strip() for x in lines[i + 1:i + 3]])
        m = R12.search(joined)
        if m and m.start() < len(s):
            out.append(('R12', joined[:160], i + 1))
    # R2a：单行写法  const T &f(...) const { return x->byValue(); }
    for i, l in enumerate(lines):
        code = l.strip()
        if code.startswith('//'): continue
        m = re.search(r'&\s*\w+\s*\([^;]*\)\s*(?:const\s*)?\{\s*return\s+([^;]+);', code)
        if m:
            rhs = m.group(1).strip()
            if re.search(r'(->|\.)\s*(%s)\s*\(' % '|'.join(BYVALUE_CALLEES), rhs) and not rhs.startswith('*'):
                out.append(('R2', code[:160], i + 1))
    # R2：函数头返回引用 → 其后 40 行内的 return <按值调用>();
    for i in sorted(ref_ret_lines):
        depth_ok = False
        for j in range(i, min(len(lines), i + 40)):
            s = lines[j].strip()
            if s.startswith('//'): continue
            if '{' in s: depth_ok = True
            if not depth_ok: continue
            m = re.match(r'return\s+([A-Za-z_(][^;]*?)\s*;', s)
            if m:
                rhs = m.group(1)
                cm = re.search(r'([A-Za-z_]\w*)\s*\([^()]*\)\s*(?:\.\s*\w+\s*\([^()]*\)\s*)?$', rhs)
                if cm and not rhs.startswith('*') and not rhs.startswith('static_cast') and 'new ' not in rhs:
                    callee = cm.group(1)
                    if callee in BYVALUE_CALLEES or re.search(r'(->|\.)\s*(%s)\s*\(' % '|'.join(BYVALUE_CALLEES), rhs):
                        out.append(('R2', s[:160], j + 1))
                break   # 只看函数里第一个 return
            if s == '}' : break
    return [(r, rel + ':' + str(ln), snip) for (r, snip, ln) in out]

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('-q', action='store_true', help='只列未豁免的发现')
    ap.add_argument('--emit-known', action='store_true',
                    help='把当前全部发现按 known_issues.txt 的行格式输出（表里已有理由的原样保留，新发现写成 TODO 占位，供人工甄别）')
    a = ap.parse_args()
    known, reasons = load_known()
    findings = []
    nfiles = 0
    for path in iter_files():
        nfiles += 1
        findings.extend(scan_file(path))
    exempt, new = classify(findings, known, reasons)
    if a.emit_known:
        # [KDE1 Revival 2026-11] 表里已有具体理由的条目原样保留；本次新出现的写成 TODO 占位——
        # 扫描器把 TODO 视同未豁免（见 is_todo），所以重生成豁免表不能一次性把新发现合法化。
        # 原先按规则给「听起来合理的默认理由」，真缺陷会被整表登记成误报
        out, last = [], None
        for rule, loc, snip in sorted(findings, key=lambda f: (f[1].rsplit(':', 1)[0], f[0])):
            path = loc.rsplit(':', 1)[0]
            if path != last:
                out += ['', f'# {path}']; last = path
            r = reasons.get((rule, path, snip), '')
            if is_todo(r):
                r = 'TODO 待甄别：真缺陷就修掉源码（不要登记），确认是误报再把本行理由写明'
            out.append(f'{rule}|{path}|{snip}\t# {r}')
        print(KNOWN_HEAD + '\n'.join(out))
        return 0
    from collections import Counter
    c = Counter(f[0] for f in findings)
    cn = Counter(f[0] for f in new)
    print(f'扫描 {nfiles} 个源文件：发现 {len(findings)} 处（' + ' '.join(f'{k}={v}' for k, v in sorted(c.items())) + '）')
    print(f'其中未豁免 {len(new)} 处（' + ' '.join(f'{k}={v}' for k, v in sorted(cn.items())) + '）')
    newset = set(new)
    for rule in sorted(set(f[0] for f in findings)):
        rows = [f for f in findings if f[0] == rule]
        rows_new = [f for f in new if f[0] == rule]
        if a.q:
            for _, loc, snip in rows_new: print(f'{rule}  {loc}\n      {snip}')
        else:
            print(f'\n[{rule}] 共 {len(rows)}，未豁免 {len(rows_new)}')
            for f in rows: print(f'  {"NEW " if f in newset else "    "}{f[1]}\n        {f[2]}')
    return 1 if new else 0

if __name__ == '__main__':
    sys.exit(main())
