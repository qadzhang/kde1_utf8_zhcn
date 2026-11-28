#!/usr/bin/env python3
# tools/fix_format_args.py — 按 GCC 的类型警告，给 printf 家族里当成字符串用的 TQString 实参补 .utf8().data()
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 读入 GCC 的 -Wformat 报告（「format ‘%s’ expects argument of type ‘char*’, but argument N has type
# │          ‘TQString’」），在报出的那个调用的第 N 个实参后面补上 `.utf8().data()`。
# │ Why  : Qt1 时代 text()/filePath()/currentKey() 这类接口返回 const char*，可以直接交给 %s；迁到 TQt3 之后
# │          它们返回 TQString 对象——对象经变参传给 %s，被当成字符串读的是对象指针：输出乱码，或者直接崩溃。
# │          编译能过（变参不做用户定义转换），只有 -Wformat 能查出来。
# │ Who  : 维护者；先把编译输出存成日志，再对本脚本运行。
# │ When : 编译器报出新的此类警告时；可重复运行（实参已带 .data() 的不会被重复包一层）。
# │ Where: 任意源码树；只动报告里列出的那一个实参。
# │ How  : 伪代码——
# │          1. 收集报告（文件、行、GCC 的实参序号 N）
# │          2. 在报告行里找 printf 家族的调用（调用可以跨行）：从左括号起做括号配平、跳过字符串与字符字面量，
# │             按最外层的逗号切出实参；一行里有多个调用时用 GCC 的列号定位到实参起点，仍定不了 → 报错停下，不猜
# │          3. 换算实参下标：fprintf 的格式串是第 2 个实参、sprintf 是第 3 个、成员函数 x.sprintf 的格式串
# │             是 GCC 眼里的第 2 个参数（第 1 个是 this）；报告的第 N 个参数 − 格式串的序号 = 变参序号
# │          4. 该实参若以 .data() 结尾 → 跳过；否则包成「实参.utf8().data()」
# │          5. 只处理类型写作 TQString / const TQString 的报告（char* 的其它形态、整数宽度不符不在此列）；
# │             按字节读写，不改变文件编码
# 用法：fix_format_args.py <GCC 日志文件>…
#       环境变量 SRC_FROM / SRC_TO：把报告里的路径前缀换成另一棵树
import os, re, sys

warn_re = re.compile(r'^(\S+):(\d+):\d+: warning: format .*%s.* expects argument of type .*char\*., but argument (\d+) has type .*TQString.*')
FROM = os.environ.get('SRC_FROM', '')
TO = os.environ.get('SRC_TO', '')
# 调用名 → 格式串在实参表里的下标；成员函数（x.sprintf）单列
PLAIN = {b'fprintf': 1, b'printf': 0, b'sprintf': 1, b'snprintf': 2, b'tqWarning': 0, b'tqDebug': 0, b'tqFatal': 0,
         b'qWarning': 0, b'qDebug': 0, b'syslog': 1}
call_re = re.compile(rb'(?<![A-Za-z0-9_])((?:[\w:\]>-]+(?:\.|->))?)(fprintf|printf|sprintf|snprintf|tqWarning|tqDebug|tqFatal|qWarning|qDebug|syslog)\s*\(')


def split_args(data, open_pos):
    """open_pos = 左括号的位置。返回 (各实参的 (起, 止) 字节区间, 右括号位置)；跨越多行；跳过字符串/字符字面量与嵌套括号"""
    i = open_pos + 1
    depth = 0
    args = []
    start = i
    while i < len(data):
        c = data[i]
        if c in (0x22, 0x27):                        # " 或 '
            q = c
            i += 1
            while i < len(data) and data[i] != q:
                i += 2 if data[i] == 0x5C else 1     # 反斜杠转义
            i += 1
            continue
        if c in (0x28, 0x5B, 0x7B):                  # ( [ {
            depth += 1
        elif c in (0x29, 0x5D, 0x7D):                # ) ] }
            if depth == 0:
                args.append((start, i))
                return args, i
            depth -= 1
        elif c == 0x2C and depth == 0:               # 最外层的逗号
            args.append((start, i))
            start = i + 1
        i += 1
    return None, None


def col_offset(line, col):
    """GCC 报的列号 → 行内字节偏移。GCC 的列按制表符展开计数（跳到下一个 8 的倍数再 +1）；只在纯 ASCII 行上可靠"""
    off, c = 0, 1
    while off < len(line) and c < col:
        if line[off] == 0x09:
            c = (c // 8 + 1) * 8 + 1
        else:
            c += 1
        off += 1
    return off


sites = {}
COLS = {}          # 文件 → 行 → GCC 参数序号 → 列号（一行里有多个调用时用来定位）
for log in sys.argv[1:]:
    for l in open(log, encoding='utf-8', errors='replace'):
        m = warn_re.match(l)
        if m:
            p = m.group(1)
            if FROM and p.startswith(FROM):
                p = TO + p[len(FROM):]
            sites.setdefault(p, {}).setdefault(int(m.group(2)), set()).add(int(m.group(3)))
            COLS.setdefault(p, {}).setdefault(int(m.group(2)), {})[int(m.group(3))] = int(l.split(':', 3)[2])

n = 0
for p, byline in sorted(sites.items()):
    data = open(p, 'rb').read()
    # 行号 → 字节偏移
    offs = [0] + [m.end() for m in re.finditer(rb'\n', data)]
    for ln, gnums in sorted(byline.items(), reverse=True):       # 同一文件里从后往前改，偏移不乱
        seg_start = offs[ln - 1]
        seg_end = offs[ln] if ln < len(offs) else len(data)
        line = data[seg_start:seg_end]
        calls = []
        for cm in call_re.finditer(data, seg_start, seg_end):
            args, close = split_args(data, cm.end() - 1)
            if args:
                calls.append((cm, args, close))
        if not calls:
            sys.exit('第 %s:%d 行没找到调用：%r' % (p, ln, line[:120]))
        edits = []
        for gnum in sorted(gnums, reverse=True):
            # 一个调用里该改哪个实参：GCC 的第 N 个参数 − 格式串的序号 = 变参序号
            def pick(cm, args):
                obj, fn = cm.group(1), cm.group(2)
                member = obj.endswith((b'.', b'->'))            # x.sprintf(… / p->sprintf(…
                if member and fn != b'sprintf':
                    sys.exit('第 %s:%d 行是不认识的成员调用 %s%s(：%r' % (p, ln, obj.decode(), fn.decode(), line[:120]))
                fmt_idx = 0 if member else PLAIN[fn]
                gcc_fmt_arg = 2 if member else fmt_idx + 1
                k = fmt_idx + (gnum - gcc_fmt_arg)
                return k if 0 <= k < len(args) else None
            cands = [(cm, args, pick(cm, args)) for cm, args, close in calls]
            cands = [c for c in cands if c[2] is not None]
            if len(cands) > 1:
                # 一行里有多个调用：用 GCC 的列号定位到实参的起始位置（只在纯 ASCII 行上可靠）
                want = seg_start + col_offset(line, COLS[p][ln][gnum])
                cands = [c for c in cands if c[1][c[2]][0] + (c[1][c[2]][1] - c[1][c[2]][0] - len(data[c[1][c[2]][0]:c[1][c[2]][1]].rstrip())) == want]
            if len(cands) != 1:
                sys.exit('第 %s:%d 行无法确定是哪个调用的第 %d 个参数（候选 %d 个）：%r' % (p, ln, gnum, len(cands), line[:120]))
            cm, args, k = cands[0]
            a, b = args[k]
            expr = data[a:b]
            if expr.rstrip().endswith(b'.data()'):
                continue
            # 实参两端的空白留在原地，只包住表达式本身
            lead = len(expr) - len(expr.lstrip())
            trail = len(expr) - len(expr.rstrip())
            edits.append((a + lead, b - trail))
        for a, b in edits:
            data = data[:a] + b'(' + data[a:b] + b').utf8().data()' + data[b:]
            n += 1
    open(p, 'wb').write(data)
    print('%-56s %d 行' % (p, len(byline)))
print('共修改 %d 处，%d 个文件' % (n, len(sites)))
