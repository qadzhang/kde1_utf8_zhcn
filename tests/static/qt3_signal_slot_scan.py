#!/usr/bin/env python3
# tests/static/qt3_signal_slot_scan.py — 信号/槽字符串连接的静态核对（仅读源码，不运行程序）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
# Modifications written with GLM-5.4 (Z.ai)（2026-11-29：#if 0 的 #else 分支按活代码处理；豁免键改为 文件|名字）
#
# ┌─ What : 收集全部 KDE1 源码里 connect(..., SIGNAL("x(...)"), ..., SLOT("y(...)")) 字符串中
# │        引用的信号/槽名，逐一核对「KDE1 各类或 TQt3 各类的 signals/slots 段里确有同名声明」；
# │        哪里都没声明的即列为发现。
# │ Why  : Qt1→TQt3 迁移里 SIGNAL/SLOT 是字符串，写错、或 TQt3 已改名/删除的信号槽在编译期
# │        完全无声，只在运行时报「No such signal/slot」「Incompatible sender/receiver」并让
# │        功能悄悄失效（本项目已实际踩到：textChanged(const char*)、activated(const char*)、
# │        display(const char*)、exit_loop() 槽、copyText() 等）。冒烟巡检只能覆盖随机点到的
# │        界面；本扫描对全部 connect 位点做系统核对，不依赖运行路径。
# │        局限（如实说明）：只核对「名字存在」，不核对「接收者类是否有该名字」与参数类型
# │        是否匹配——后者需要完整 C++ 类型推导，属 moc/TQt3 运行期才能判定的部分。
# │ Who  : tests/static；由维护者或 CI 手动/定时执行；发现项经人工判定后登记到 known_issues_signals.txt。
# │ When : 任何涉及信号槽的改动之后；发布打包之前。
# │ Where: 仓库根目录执行 `python3 tests/static/qt3_signal_slot_scan.py [--emit-known]`
# │        （--emit-known 按 known_issues_signals.txt 的行格式输出：已写明理由的原样保留，新发现写成 TODO）
# │ How  : 伪代码：
# │          1. 枚举 6 个 KDE1 模块的源文件（.cpp .C .h .H .c .cc）
# │          2. 每个文件：先去掉注释与字符串字面量、抹掉 #if 0 … #else/#elif/#endif 的死分支
# │             （只抹 #if 0 的那一支；#else/#elif 的另一支是活代码，#ifdef/#ifndef 两支都按活代码算）；
# │             其一是 SIGNAL(名字(…)) / SLOT(名字(…))
# │             的名字 → 用集；其二是扫「signals:/slots:/public slots: …」段，
# │             段内每个「返回类型 + 名字(」记为声明 → 声明集
# │          3. 对 TQt3 源码树做同样的第 2 步（TQt3 的 signals/slots 即其全部内建信号槽）
# │          4. 用集 −（KDE1 声明集 ∪ TQt3 声明集）= 发现集，按「引用所在文件|名字」逐处核对豁免表
# │             （登记 kdvi.cpp 的宏参数 s 不等于放过任何文件里叫 s 的信号）；减去已登记项后输出；
# │             仍有发现 → 退出码 1；豁免表里理由仍为 TODO 占位的条目视同未豁免
# │          名字归一：TQt3 把类名加了 TQ 前缀，而 KDE1 侧字符串里仍可能是旧名（QFoo）；
# │          参数里的类型不属于「名字」，比较前先截掉。
# └────────────────────────────────────────────────────────────────────────────
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MODULES = ['kdelibs', 'kdebase', 'kdegames', 'kdegraphics', 'kdeutils', 'kdenetwork', 'kdetoys']
SRC_EXT = ('.cpp', '.C', '.h', '.H', '.c', '.cc')
# TQt3 的类声明在其源码树的 src/ 下（include/ 只是一行转发头）；优先读打了补丁的构建树
TQT_SRC = os.path.join(ROOT, 'tqt3-build', 'src')
if not os.path.isdir(TQT_SRC):
    TQT_SRC = os.path.join(ROOT, 'tqt3', 'src')
KNOWN = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'known_issues_signals.txt')

# 源码里的写法是不带引号的 SIGNAL(clicked()) / SLOT(activated(int))——由宏自己字符串化。
# 参数部分允许一层嵌套括号（如 activated(const QString &)、dropAction(KDNDDropZone *)）
USE_RE = re.compile(r'\b(SIGNAL|SLOT)[ \t]*\([ \t]*([A-Za-z_]\w*)[ 	]*'
                    r'(?:\((?:[^()]|\([^()]*\))*\))?[ \t]*\)')
# 段首标签：signals: / slots: / public slots: / Q_SIGNALS: 等（Qt1、Qt3、Trinity 三代写法）
SEC_RE = re.compile(r'^[ \t]*(?:(?:public|protected|private)[ \t]+)?'
                    r'(?:signals|slots|Q_SIGNALS|Q_SLOTS|TQ_SIGNALS|TQ_SLOTS)[ \t]*(?::|\b)', re.M)
# 段结束：下一个访问修饰标签（带或不带 slots/signals），或类体结束
END_RE = re.compile(r'^[ \t]*(?:(?:public|protected|private)[ \t]*'
                    r'(?::|slots\b|Q_SLOTS\b|TQ_SLOTS\b|signals\b|Q_SIGNALS\b|TQ_SIGNALS\b)|\};)', re.M)
# 语句（已按 ; 切开并压缩空白）里的函数声明：一个或多个「类型记号」+ 名字 + 左括号。
# 类型记号 = 标识符/带作用域的标识符/带模板参数的标识符，后面可跟指针、引用记号
DECL_RE = re.compile(r'^(?:virtual[ \t]+|inline[ \t]+|static[ \t]+)*'
                     r'(?:[A-Za-z_]\w*(?:::\w+)?(?:<[^(){};=]*>)?[\s\*&]+)+'
                     r'([A-Za-z_]\w*)[ \t]*\(')
# 语句块内可能粘在声明前面的访问/信号槽标签（普通访问标签或 signals:/slots: 标签）
LABEL_RE = re.compile(r'(?:(?:public|protected|private)[ \t]+)?'
                      r'(?:signals|slots|Q_SIGNALS|Q_SLOTS|TQ_SIGNALS|TQ_SLOTS)[ \t]*:'
                      r'|(?:public|protected|private)[ \t]*:')
# 去注释/字符串用的整体正则（一次扫描，比逐字符循环快两个数量级）
STRIP_RE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)


def blank_out(text):
    """把一段文本换成等长空白（保留换行，行号不变）"""
    return ''.join('\n' if ch == '\n' else ' ' for ch in text)


def strip_code(text):
    """去掉注释与字符串/字符字面量，并抹掉 #if 0 的死分支（均换成等长空白，行号不变）。
    ┌─ What : 用一个栈跟踪嵌套的条件编译：每层记「当前这一支是不是 #if 0 的死支」
    │  Why  : [KDE1 Revival 2026-11] 原实现进入 #if 0 后一路抹到配对的 #endif——把 #else 分支也抹了，
    │         而 #else 分支恰恰是活代码：里面声明的槽被抹掉后，引用它的 connect 被报成「未声明」（误报），
    │         引用它的 SIGNAL/SLOT 也被漏查。#ifdef/#ifndef 的两支静态判不出死活，都按活代码处理
    │  When : 每个源文件解析前；How  : 伪代码：遇 #if 0 → 压栈 True；遇其它 #if/#ifdef/#ifndef → 压栈 False；
    │         遇 #else/#elif → 栈顶改 False（#if 0 的另一支是活的）；遇 #endif → 弹栈；
    │         栈里有任何 True 的行 → 抹掉；#if 0 行自身也抹掉
    └────────────────────────────────────────────────────────────────────────"""
    code = STRIP_RE.sub(lambda m: blank_out(m.group(0)), text)
    out = []
    stack = []                     # 每层一个布尔：True = 这一层的当前分支是 #if 0 的死支
    for line in code.split('\n'):
        st = line.lstrip()
        if re.match(r'#\s*if\s+0\b', st):
            stack.append(True)
            out.append(blank_out(line))
            continue
        if re.match(r'#\s*if(def|ndef)?\b', st):
            stack.append(False)
        elif re.match(r'#\s*(else|elif)\b', st):
            if stack:
                stack[-1] = False
        elif re.match(r'#\s*endif\b', st):
            if stack:
                stack.pop()
        out.append(blank_out(line) if any(stack) else line)
    return '\n'.join(out)


def iter_files(base, exts):
    for dp, dn, fn in os.walk(base):
        dn[:] = [d for d in dn if d not in ('build', '.git', 'staging', 'doc', 'po')]
        for f in fn:
            if f.endswith(exts):
                yield os.path.join(dp, f)


def name_of(sig):
    """'clicked(int)' / 'textChanged (const QString &)' → 'clicked' / 'textChanged'"""
    return sig.split('(')[0].strip()


def collect(base, exts, used, declared, use_sites, record_uses):
    for path in iter_files(base, exts):
        try:
            text = open(path, encoding='utf-8', errors='surrogateescape').read()
        except OSError:
            continue
        code = strip_code(text)
        if record_uses:
            for m in USE_RE.finditer(code):
                used.add(m.group(2))
                use_sites.setdefault(m.group(2), []).append(
                    (os.path.relpath(path, ROOT), code.count('\n', 0, m.start()) + 1))
        pos = 0
        while True:
            s = SEC_RE.search(code, pos)
            if not s:
                break
            e = END_RE.search(code, s.end())
            body = code[s.end():e.start() if e else len(code)]
            pos = e.start() if e else len(code)
            for stmt in body.split(';'):
                # 内联写法的槽（void foo() { … }）会在下一条声明前留下一个闭花括号，先剥掉
                stmt = stmt.strip(' \t\n}').lstrip('}')
                # 同一段里可以再出现标签（1999 年的写法常见「public slots: … signals: …」连排，
                # 也常见段中间插回 public:），标签会粘在后一条声明所在的语句块开头：
                # 取最后一个标签 → 其后的文本才是这条声明；最后一个是普通访问标签则不属于本段
                last = None
                for lab in LABEL_RE.finditer(stmt):
                    last = lab
                if last:
                    if not re.search(r'signals|slots', last.group(0)):
                        continue
                    stmt = stmt[last.end():]
                d = DECL_RE.match(' '.join(stmt.split()))
                if d:
                    declared.add(d.group(1))


def load_known():
    """读豁免表 → {「相对路径|名字」: 理由}。
    ┌─ What : 每行「相对路径|名字<TAB># 理由」；理由为空或以 TODO 开头的条目视同未登记
    │  Why  : [KDE1 Revival 2026-11] 原表只按名字登记、全局生效——登记了宏参数名 slot，任何文件里叫 slot
    │         的真信号从此免检。豁免必须绑定到引用所在的具体文件
    │  When : 每次扫描；How  : 伪代码：逐行 → 跳过注释/空行 → 按 <TAB> 切出键与理由 → 键必须含「|」
    │         （不带文件的名字级豁免不再接受，直接报错让人改成 文件|名字）→ 理由是 TODO/空 → 不计入
    └────────────────────────────────────────────────────────────────────────"""
    known = {}
    if not os.path.exists(KNOWN):
        return known
    for line in open(KNOWN, encoding='utf-8'):
        line = line.rstrip('\n')
        if not line.strip() or line.startswith('#'):
            continue
        key, _, reason = line.partition('\t')
        key = key.strip()
        if '|' not in key:
            sys.exit('known_issues_signals.txt 的豁免必须写成「相对路径|名字」：%r 不带文件，请补上文件' % key)
        reason = reason.lstrip('#').strip()
        if not reason or reason.startswith('TODO'):
            continue
        known[key] = reason
    return known


def main():
    emit = '--emit-known' in sys.argv
    used, declared_kde, declared_tqt = set(), set(), set()
    sites = {}
    for m in MODULES:
        base = os.path.join(ROOT, m)
        if os.path.isdir(base):
            collect(base, SRC_EXT, used, declared_kde, sites, True)
    if os.path.isdir(TQT_SRC):
        collect(TQT_SRC, ('.h', '.cpp'), used, declared_tqt, sites, False)
    all_decl = declared_kde | declared_tqt
    findings = sorted(n for n in used if n not in all_decl)
    known = load_known()
    # 发现粒度 = 引用所在文件|名字（见 load_known 的 Why）：同一个名字在别的文件里出现仍要报
    pairs = sorted(set((rel, n) for n in findings for (rel, _) in sites.get(n, [])))
    new = [pr for pr in pairs if ('%s|%s' % pr) not in known]
    print('信号/槽字符串引用 %d 个不同名字；KDE1 声明 %d 个，TQt3 声明 %d 个；未声明 %d 个（%d 处引用；已登记 %d 处，新发现 %d 处）'
          % (len(used), len(declared_kde), len(declared_tqt), len(findings), len(pairs),
             len(pairs) - len(new), len(new)))
    if emit:
        # 已写明理由的条目原样保留；新出现的写成 TODO 占位（扫描器视同未登记）——重生成豁免表不能
        # 一次性把新发现合法化，真缺陷要改源码而不是登记
        for rel, n in pairs:
            r = known.get('%s|%s' % (rel, n))
            if r is None:
                r = 'TODO 待甄别：真缺陷就修掉源码（不要登记），确认是误报再把本行理由写明'
            print('%s|%s\t# %s' % (rel, n, r))
        return 0
    for rel, n in pairs:
        r = known.get('%s|%s' % (rel, n))
        ss = [ln for (f, ln) in sites.get(n, []) if f == rel]
        print('  %-32s %s:%s%s' % (n, rel, ','.join(str(x) for x in ss[:4]) + (' …' if len(ss) > 4 else ''),
                                   ('  【已知】' + r) if r else '  【新发现】'))
    return 1 if new else 0


if __name__ == '__main__':
    sys.exit(main())
