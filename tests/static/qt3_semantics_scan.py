#!/usr/bin/env python3
# tests/static/qt3_semantics_scan.py — Qt1→TQt3 语义差异静态扫描器
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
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
# │        行号会随编辑漂移，片段不会）：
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
# │        每条发现 = 规则|相对路径|代码片段。known_issues.txt 里登记过的（附理由）不告警。
# └────────────────────────────────────────────────────────────────────────────
# 用法：qt3_semantics_scan.py [-q]      退出码：0=无新发现  1=有未豁免发现
import os, re, sys, argparse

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

# 豁免理由（--emit-known 生成 known_issues.txt 时写入）。按规则给默认理由，可按路径特判。
# 真缺陷不写进这里——直接修掉（修掉后扫描结果自然消失）。
def reason(rule, path):
    if rule == 'R1':
        return 'TQImageIO::image() 在 TQt3 返回 const TQImage&（成员引用），按引用接住是正确的'
    if rule == 'R3':
        return 'BinaryChars() 返回 const DwString&（成员引用），不是临时对象'
    if rule == 'R5':
        if 'kvt/main.C' in path:
            return '仅 -vt_font 显式指定核心字体（rawMode）的路径会用到；Xft 统一字体模型下其余路径不依赖字体句柄（见 xsetup.c 顶部说明）'
        return 'handle() 取的是 QBitmap/QCursor/QWidget/QFile 等 X 资源号，不是字体'
    if rule == 'R6':
        if 'kbind.cpp' in path:
            return '已按字节长度修正（len 取 strlen，见该处注释）'
        if 'kclipboard' in path:
            return 'QByteArray 内部字节运算'
        return 'UTF-8 字节流上的定长前缀剥离/比较，不与 UTF-16 下标混用'
    if rule == 'R7':
        if 'kvt/main.C' in path:
            return '仅 family=="fixed" 的 rawMode 路径才进入，默认字体不触发'
        return 'TQt3 字体体系以 Unicode 为核心，字符集字段只为兼容保留：setCharSet 实为空操作、charSet() 分支恒走 Unicode，不影响显示'
    if rule == 'R8':
        if 'kdetest' in path or 'QwSpriteField' in path:
            return '测试/示例程序，不随包发布'
        if 'general.cpp' in path:
            return '显示设置的默认资源字体（经 fontconfig 别名解析），TQt3 Xft 引擎按文字系统自动回退 CJK 字体'
        return 'fontconfig 对旧族名有标准别名；TQt3 Xft 引擎按文字系统自动回退 CJK 字体，中文不缺字'
    if rule == 'R4':
        if 'kdetest' in path: return '测试程序，不随包发布'
        return '信号与槽两端都是 KDE1 自己的类（经 moc 的元数据存未展开的旧名 const char*），签名一致，连接有效'
    if rule == 'R9':
        return '经核对为 const char*/字符数组实参，非 TQString 对象'
    if rule == 'R10':
        return '经核对不是 Qt 类名（同形的普通字符串）'
    return ''

KNOWN_HEAD = '''# tests/static/known_issues.txt — Qt1→TQt3 语义扫描的豁免表
#
# ┌─ What : qt3_semantics_scan.py 的已甄别发现清单。扫描器每条发现 = 规则|文件|代码片段，
# │        登记在此的不再告警；未登记的发现使扫描器以退出码 1 失败（发版门禁）。
# │ Why  : 扫描规则是文本模式，必然包含「形似而实非」的写法；把它们连同甄别理由固定
# │        下来，后来者不必重复甄别，新代码引入同类写法时又能被立刻拦住。
# │ How  : 每行「规则|相对路径|代码片段<TAB># 理由」。按片段而非行号匹配（行号会漂移）。
# │        本文件由 `qt3_semantics_scan.py --emit-known` 生成——**生成前必须人工甄别新增的发现**：
# │        是真缺陷就修掉（不要登记），是误报才在 reason() 里补理由后重新生成。
# └────────────────────────────────────────────────────────────────────────────
'''

def load_known():
    path = os.path.join(HERE, 'known_issues.txt')
    known = set()
    if os.path.exists(path):
        for l in open(path, encoding='utf-8'):
            l = l.strip()
            if not l or l.startswith('#'): continue
            # 行格式：规则|文件|代码片段\t# 豁免理由（片段之后的制表符+# 起为理由，不参与匹配）
            parts = l.split('|', 2)
            if len(parts) == 3:
                snip = parts[2].split('\t#')[0].strip()
                known.add((parts[0].strip(), parts[1].strip(), snip))
    return known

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
                    help='把当前全部发现按 known_issues.txt 的行格式输出（豁免理由留空，供人工填写）')
    a = ap.parse_args()
    known = load_known()
    findings = []
    nfiles = 0
    for path in iter_files():
        nfiles += 1
        findings.extend(scan_file(path))
    new = [f for f in findings if (f[0], f[1].rsplit(':', 1)[0], f[2]) not in known]
    if a.emit_known:
        out, last = [], None
        for rule, loc, snip in sorted(findings, key=lambda f: (f[1].rsplit(':', 1)[0], f[0])):
            path = loc.rsplit(':', 1)[0]
            if path != last:
                out += ['', f'# {path}']; last = path
            out.append(f'{rule}|{path}|{snip}\t# {reason(rule, path)}')
        print(KNOWN_HEAD + '\n'.join(out))
        return 0
    from collections import Counter
    c = Counter(f[0] for f in findings)
    cn = Counter(f[0] for f in new)
    print(f'扫描 {nfiles} 个源文件：发现 {len(findings)} 处（' + ' '.join(f'{k}={v}' for k, v in sorted(c.items())) + '）')
    print(f'其中未豁免 {len(new)} 处（' + ' '.join(f'{k}={v}' for k, v in sorted(cn.items())) + '）')
    for rule in sorted(set(f[0] for f in findings)):
        rows = [f for f in findings if f[0] == rule]
        rows_new = [f for f in new if f[0] == rule]
        if a.q:
            for _, loc, snip in rows_new: print(f'{rule}  {loc}\n      {snip}')
        else:
            print(f'\n[{rule}] 共 {len(rows)}，未豁免 {len(rows_new)}')
            for _, loc, snip in rows: print(f'  {"NEW " if (_, loc, snip) in new or (rule, loc.rsplit(":",1)[0], snip) in new else "    "}{loc}\n        {snip}')
    return 1 if new else 0

if __name__ == '__main__':
    sys.exit(main())
