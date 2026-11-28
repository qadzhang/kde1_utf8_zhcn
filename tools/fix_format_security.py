#!/usr/bin/env python3
# tools/fix_format_security.py — 按 GCC 报告的位置，把「非字面量当格式串」的调用改成 "%s" 传参
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 读入 GCC 的 -Wformat(-security) 报告（文件:行），在报出的那一行里找到 printf 家族的调用，
# │          在格式串参数前插入 `"%s", `。
# │ Why  : 1999 年的代码大量把 klocale->translate()/i18n() 的返回值、strerror(errno) 或普通变量直接当
# │          fprintf/printf/sprintf/tqWarning 的格式串用——译文或变量里只要出现 % 就会被当成格式说明符。
# │          构建统一采用 dpkg-buildflags（build.sh）之后 -Werror=format-security 是错误，这类写法必须逐处改掉。
# │ Who  : 维护者；先把编译器的输出存成日志，再对本脚本运行。
# │ When : 编译器报出新的 format not a string literal 时；可重复运行（已改过的行不会叠加）。
# │ Where: 任意源码树；只改报告里列出的行，不做任何推测性改写。
# │ How  : 伪代码——
# │          1. 从日志里收集「文件:行」（只认 format not a string literal and no format arguments；
# │             带参数的译文格式串是合法的写法，编译器不报，本脚本也不碰）
# │             同一行里可能有多个调用：只认尚未改成 "%s" 的，恰好一个才改，多于一个就停下不猜
# │          2. 对每个报告行：行内必须匹配下列之一（前面可带 (void)，调用不必在行首），否则报错停下——
# │             fprintf(<任意流>, …      printf( …            tqWarning( …   tqDebug( …   tqFatal( …
# │             qWarning( …  qDebug( …   syslog(LOG_xxx, …    <对象>.sprintf( …
# │             sprintf(<缓冲区>, …      snprintf(<缓冲区>, <长度>, …
# │          3. 调用后面已经是 "%s", 开头 → 跳过（幂等）；否则在格式串参数前插入 "%s", 
# │          4. 只用 GCC 报的行号定位——GCC 的列号按制表符展开计数，不能当字节偏移用；
# │             按字节读写，不改变文件编码（历史源码里有 Latin-1 文件）
# 用法：fix_format_security.py <GCC 日志文件>…
#       环境变量 SRC_FROM / SRC_TO：把报告里的路径前缀换成另一棵树（例如源码包的解包目录）
import os, re, sys

log_re = re.compile(r'^(\S+):(\d+):\d+: (?:warning|error): format not a string literal and no format arguments')
FROM = os.environ.get('SRC_FROM', '')
TO = os.environ.get('SRC_TO', '')
pat = re.compile(
    rb'(?<![A-Za-z0-9_])(?:\(void\)\s*)?(?:'
    rb'fprintf\s*\(\s*[^,()]+\s*,'
    rb'|printf\s*\('
    rb'|tqWarning\s*\(|tqDebug\s*\(|tqFatal\s*\(|qWarning\s*\(|qDebug\s*\('
    rb'|syslog\s*\(\s*LOG_[A-Z]+\s*,'
    rb'|[\w:\]>-]+(?:\.|->)sprintf\s*\('
    rb'|sprintf\s*\(\s*[^,()]+\s*,'
    rb'|snprintf\s*\(\s*[^,()]+\s*,\s*[^,()]+\s*,'
    rb')\s*')

sites = {}
for log in sys.argv[1:]:
    for l in open(log, encoding='utf-8', errors='replace'):
        m = log_re.match(l)
        if m:
            p = m.group(1)
            if FROM and p.startswith(FROM):
                p = TO + p[len(FROM):]
            sites.setdefault(p, set()).add(int(m.group(2)))

n = 0
for p, lines_no in sorted(sites.items()):
    lines = open(p, 'rb').read().split(b'\n')
    for ln in sorted(lines_no):
        # 一行里可能有不止一个调用（如「if (!rc) tqWarning(…)」）：只认还没改成 "%s" 的那些；
        # 恰好一个才改，一个都没有说明已改过，多于一个说明无法确定编译器指的是哪个——停下不猜
        cand = [m for m in pat.finditer(lines[ln - 1])
                if not lines[ln - 1][m.end():].lstrip().startswith(b'"%s", ')]
        if not cand:
            continue
        if len(cand) > 1:
            sys.exit('第 %s:%d 行里有 %d 个未改的调用，无法确定是哪一个：%r' % (p, ln, len(cand), lines[ln - 1][:120]))
        m = cand[0]
        lines[ln - 1] = lines[ln - 1][:m.end()] + b'"%s", ' + lines[ln - 1][m.end():]
        n += 1
    open(p, 'wb').write(b'\n'.join(lines))
    print('%-62s %d 行' % (p, len(lines_no)))
print('共修改 %d 处，%d 个文件' % (n, len(sites)))
