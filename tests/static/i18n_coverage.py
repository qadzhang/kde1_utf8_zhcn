#!/usr/bin/env python3
# tests/static/i18n_coverage.py — 界面翻译覆盖率门禁（仅读源码与译文，不运行程序）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
# Modifications written with GLM-5.4 (Z.ai)（2026-11-29：fuzzy 条目不再算作已翻译；
#     xgettext 的 --from-code 按文件真实编码选（原 latin1 是无效编码名，含非 ASCII 字节的 56 个源文件
#     被静默跳过）；废弃条目的 fuzzy 标记不再泄漏到下一条）
#
# ┌─ What : 用 GNU xgettext 从全部 KDE1 源码精确提取送交翻译的字符串（i18n()/translate()/
# │        I18N_NOOP 的实参），按运行时真实的查找链逐条核对 zh_CN 译文是否存在；
# │        任何一条查不到译文即判失败（退出码 1），并列出它属于哪个程序。
# │ Why  : 「界面全面中文化，覆盖率与英文对齐」是验收目标，但此前没有度量手段——
# │        2026-11 首次精确统计时查出 310 条界面串没有中文（整个屏幕保护程序族、ktalkd 的
# │        控制模块、显示设置的 Konsole 会话页等），都是用户先看见英文才发现的。有了这道
# │        门禁，新增或改动界面串而忘了补译文，发版前就会被拦下。
# │        必须用 xgettext 而不是正则：C 字符串会跨行拼接、中间夹注释、带 Latin-1 高位字节，
# │        正则提取的 msgid 与编译进程序的不一致（首版正则统计把 310 条算成了 494 条）。
# │ Who  : 维护者发版前跑；新增/修改任何界面字符串之后跑。
# │ When : 任何时候（纯静态）。
# │ Where: 仓库根目录执行 `python3 tests/static/i18n_coverage.py [-q] [--list-known]`
# │ How  : 伪代码：
# │          1. 对每个源文件单独跑 xgettext（--from-code 按文件真实编码给：能按 UTF-8 解码的用
# │             UTF-8，否则 ISO-8859-1——历史源文件是 Latin-1，高位字节按 Latin-1 解成码点再输出为
# │             UTF-8，与 KLocale::translate 查找前的转码规则一致；本项目新增的中文注释是 UTF-8），
# │             得到该文件的 msgid 集合
# │          2. 源文件 → 程序目录（域）：与各 .pot 的 msgid 集合求重合，取重合最多者；
# │             没有重合的文件、以及屏幕保护程序各模块，运行时直接回落到 kde 目录
# │          3. 已覆盖 = 该域的 zh_CN 译文里有这个 msgid（译文非空且不带 fuzzy——msgfmt 不编入
# │             fuzzy 条目，运行时仍是英文），或 kde 回退目录（kdelibs/po/zh_CN.UTF-8.po）里有——
# │             这正是 KLocale 的查找链：程序目录 → 去掉结尾 1 的原名 → kde
# │          4. 未覆盖 − 已甄别的豁免项（known_issues_i18n.txt，每项带理由；理由仍是 TODO 占位的
# │             视同未豁免，只是单独标为「待办」）= 失败清单
# └────────────────────────────────────────────────────────────────────────────
import glob
import os
import re
import subprocess
import sys
import collections

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MODULES = ['kdelibs', 'kdebase', 'kdegames', 'kdegraphics', 'kdeutils', 'kdenetwork', 'kdetoys']
SRC_EXT = ('.cpp', '.C', '.h', '.H', '.c', '.cc')
KNOWN = os.path.join(HERE, 'known_issues_i18n.txt')
XGETTEXT_ARGS = ['--keyword=i18n', '--keyword=translate', '--keyword=I18N_NOOP',
                 '--no-location', '--no-wrap']
ESC = {'n': '\n', 't': '\t', 'r': '\r', '"': '"', '\\': '\\', "'": "'", '0': '\0'}


def unesc(s):
    return re.sub(r'\\(.)', lambda m: ESC.get(m.group(1), m.group(1)), s)


def po_msgids(text, need_translation):
    """po/pot 文本 → {msgid}；need_translation 为真时只取「译文非空且不带 fuzzy 标记」的条目。
    ┌─ What : 逐行状态机解析 po；条目的注释行（# 开头）里出现「#, fuzzy」即给本条打上 fuzzy 标记
    │  Why  : [KDE1 Revival 2026-11] msgfmt 缺省不把 fuzzy 条目编进 .mo（KDE1Macros.cmake 的 msgfmt
    │         参数没有 --use-fuzzy），运行时这些界面串是英文。原实现跳过全部 # 行、只看 msgstr 非空，
    │         把 fuzzy 条目算成已翻译——kfax 的「打开传真」、kpaint 的两个色深项此前就这样以英文上屏而
    │         门禁仍报 100%。
    │  When : 读每个 .pot / zh_CN .po 时；How  : 伪代码：遇到注释行 → 若已在本条目内（上一条没有空行
    │         分隔）先结算上一条；「#,」行含 fuzzy 则置标记；「#~」行是废弃条目（obsolete，msgfmt 不编译）
    │         → 清掉标记：它前面的「#, fuzzy」属于这条废弃条目，不是下一条活条目的（kfm.po 里
    │         「#, fuzzy / #~ msgid "Browse" … / #: kfmgui.cpp / msgid "Browse with &WebKit Engine"」
    │         曾让一条 msgfmt 正常编译的译文被当成 fuzzy）；msgid/msgstr/续行照旧累加；空行或文件尾
    │         结算：msgid 非空且（不要求译文 或（译文非空 且 非 fuzzy））才计入集合；结算后清标记
    └────────────────────────────────────────────────────────────────────────"""
    res = set()
    state = {'cur': None, 'tr': None, 'mode': None, 'fz': False}

    def flush():
        cur, tr, fz = state['cur'], state['tr'], state['fz']
        if cur and (not need_translation or (tr and not fz)):
            res.add(unesc(cur))
        state['cur'] = state['tr'] = state['mode'] = None
        state['fz'] = False

    for line in text.split('\n'):
        if line.startswith('#'):
            if state['cur'] is not None:
                flush()                     # 注释行只会出现在条目之前：说明上一条没有空行分隔就结束了
            if line.startswith('#,') and 'fuzzy' in line:
                state['fz'] = True
            elif line.startswith('#~'):
                state['fz'] = False          # 废弃条目的标记不往下一条泄漏
            continue
        if line.startswith('msgid '):
            if state['cur'] is not None:
                flush()
            state['cur'] = line[7:-1]
            state['tr'] = ''
            state['mode'] = 0
        elif line.startswith('msgstr ') and state['cur'] is not None:
            state['tr'] = line[8:-1]
            state['mode'] = 1
        elif line.startswith('"') and state['cur'] is not None:
            if state['mode'] == 0:
                state['cur'] += line[1:-1]
            else:
                state['tr'] += line[1:-1]
        elif line.strip() == '' and state['cur'] is not None:
            flush()
    flush()
    return res


def read_text(path):
    return open(path, 'rb').read().decode('utf-8', 'surrogateescape')


def file_msgids(path):
    """一个源文件 → msgid 集合（xgettext 提取）。
    ┌─ What : 按文件的真实编码给 xgettext 的 --from-code：整份文件能按 UTF-8 解码 → UTF-8，否则 ISO-8859-1
    │  Why  : [KDE1 Revival 2026-11] 原来写死 --from-code=latin1——这不是合法编码名，xgettext 退回 ASCII，
    │         随即对「含非 ASCII 字节的文件」只打一句警告（返回码 1）且不输出任何 msgid；而本项目的源文件
    │         大量带 UTF-8 中文注释（5W1H），这类文件里的界面串从此在门禁眼里不存在：实测 56 个文件、
    │         1735 条送交翻译的字符串从未被核对过（kfm/kedit/kmail/kiconedit 等整个程序），门禁却报 100%。
    │         历史文件是 Latin-1（高位字节在作者名字里），新增注释是 UTF-8，所以按文件探测而不是写死一种
    │  When : 对每个源文件各一次；How  : 伪代码：读文件字节 → 试 UTF-8 解码 → 成功 from-code=UTF-8，
    │         失败 ISO-8859-1 → xgettext → 返回码不是 0/1（真错误）→ 空集；返回码 1 只是有警告（如未闭合
    │         的字符串），照常解析输出
    └────────────────────────────────────────────────────────────────────────"""
    with open(path, 'rb') as f:
        data = f.read()
    try:
        data.decode('utf-8')
        enc = 'UTF-8'
    except UnicodeDecodeError:
        enc = 'ISO-8859-1'
    r = subprocess.run(['xgettext', '-o', '-', '--from-code=' + enc] + XGETTEXT_ARGS + [path],
                       capture_output=True)
    if r.returncode not in (0, 1):
        sys.stderr.write('警告：xgettext 处理 %s 失败（返回码 %d）：%s\n'
                         % (os.path.relpath(path, REPO), r.returncode, r.stderr.decode('utf-8', 'replace').strip()))
        return set()
    return po_msgids(r.stdout.decode('utf-8', 'surrogateescape'), False)


def source_files():
    for m in MODULES:
        base = os.path.join(REPO, m)
        for dp, dn, fn in os.walk(base):
            dn[:] = [d for d in dn if d not in ('build', '.git', 'doc', 'po')]
            for f in fn:
                if f.endswith(SRC_EXT):
                    yield m, os.path.join(dp, f)


def load_known():
    known = {}
    if os.path.exists(KNOWN):
        for line in open(KNOWN, encoding='utf-8'):
            line = line.rstrip('\n')
            if not line or line.startswith('#'):
                continue
            key, _, reason = line.partition('\t')
            # 理由形如「# <文字>」：去掉前导的 # 再比较，TODO 占位判定（main）只看文字本身
            known[unesc(key.strip())] = reason.strip().lstrip('#').strip()
    return known


def main():
    quiet = '-q' in sys.argv
    pots = {}
    zh = collections.defaultdict(set)
    for m in MODULES:
        for pot in glob.glob(os.path.join(REPO, m, 'po', '*.pot')):
            dom = os.path.splitext(os.path.basename(pot))[0]
            pots[(m, dom)] = po_msgids(read_text(pot), False)
        for po in glob.glob(os.path.join(REPO, m, 'po', 'zh_CN.UTF-8', '*.po')) + \
                [os.path.join(REPO, m, 'po', 'zh_CN.UTF-8.po')]:
            if os.path.exists(po):
                ids = po_msgids(read_text(po), True)
                zh[m] |= ids
                zh[(m, os.path.splitext(os.path.basename(po))[0])] = ids
    kde = zh['kdelibs']

    dom_files = collections.defaultdict(list)
    file_ids = {}
    for m, path in source_files():
        ids = file_msgids(path)
        if not ids:
            continue
        rel = os.path.relpath(path, REPO)
        file_ids[rel] = ids
        best, best_n = None, 0
        for (mm, d), ps in pots.items():
            if mm != m:
                continue
            n = len(ids & ps)
            if n > best_n:
                best_n, best = n, d
        if '/kscreensaver/' in rel:
            best = None                      # 屏幕保护程序没有自己的译文目录，回落到 kde
        dom_files[(m, best or 'kde')].append(rel)

    missing = []
    for (m, d), files in sorted(dom_files.items()):
        have = (zh.get((m, d), set()) if d != 'kde' else set()) | kde
        ids = set()
        for rel in files:
            ids |= file_ids[rel]
        for s in sorted(ids):
            if s not in have:
                missing.append((m, d, s, files[0] if len(files) == 1 else '%d 个文件' % len(files)))

    known = load_known()
    # [KDE1 Revival 2026-11] 豁免表里理由以 TODO 开头（或为空）的条目视同未豁免（与另两道静态门禁同一规矩）：
    # 登记它只是为了把「已知、已指派但尚未补译」与「新发现」分开列，退出码照样是 1，直到补上译文或改成具体理由
    todo = {k: v for k, v in known.items() if not v or v.startswith('TODO')}
    exempt = {k: v for k, v in known.items() if k not in todo}
    new = [x for x in missing if x[2].strip() not in exempt]
    n_todo = sum(1 for x in new if x[2].strip() in todo)
    total = sum(len(v) for v in file_ids.values())
    print('源码文件 %d 个，送交翻译的字符串 %d 条（含跨文件重复）；缺 zh_CN 译文 %d 条（已甄别豁免 %d，未豁免 %d：其中登记待办 %d，新发现 %d）'
          % (len(file_ids), total, len(missing), len(missing) - len(new), len(new), n_todo, len(new) - n_todo))
    for m, d, s, where in new:
        k = s.strip()
        tag = ('  【待办】' + todo[k]) if k in todo else ''
        print('  [%s/%s] %s%s' % (m, d, s.replace('\n', '\\n')[:140], tag))
        print('      来自 %s' % where)
    if '--list-known' in sys.argv:
        for x in missing:
            if x[2].strip() in known:
                print('  已豁免 [%s/%s] %s  —— %s' % (x[0], x[1], x[2].replace('\n', '\\n')[:90], known[x[2].strip()]))
    return 1 if new else 0


if __name__ == '__main__':
    sys.exit(main())
