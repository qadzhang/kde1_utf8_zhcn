#!/usr/bin/env python3
# tests/static/i18n_coverage.py — 界面翻译覆盖率门禁（仅读源码与译文，不运行程序）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
# Modifications written with GLM-5.4 (Z.ai)（2026-11-29：fuzzy 条目不再算作已翻译；
#     xgettext 的 --from-code 按文件真实编码选（原 latin1 是无效编码名，含非 ASCII 字节的 56 个源文件
#     被静默跳过）；废弃条目的 fuzzy 标记不再泄漏到下一条；2026-11-30：属于可执行目标的源文件改按程序
#     运行时真实加载的目录判定覆盖（原按 .pot 交集归类，kpmdocked 被 Exit/Error/Options 这类通用词带进
#     ark 域，7 条英文界面串被算成已翻译；同类假通过共 139 条）；kpm 的 TRANS 宏纳入提取关键字）
#
# ┌─ What : 用 GNU xgettext 从全部 KDE1 源码精确提取送交翻译的字符串（i18n()/translate()/
# │        I18N_NOOP()/TRANS 的实参），按运行时真实的查找链逐条核对 zh_CN 译文是否存在；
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
# │          2a. 只被可执行目标编译的源文件：从 CMake 取它的可执行目标，目标名 / KApplication 的
# │             第三个参数 / insertCatalogue 给出运行时查找的目录（以 1 结尾的改名目录按 KLocale 的
# │             规则回落到原名），已覆盖 = 这些目录的 zh_CN 译文或 kde 回退目录里有这个 msgid——
# │             程序查得到才算数，不看别的域里有没有碰巧相同的词
# │          2b. 其余源文件（库、插件、不属于任何目标的）→ 程序目录（域）：与各 .pot 的 msgid 集合
# │             求重合，取重合最多者；没有重合的文件、以及屏幕保护程序各模块，运行时直接回落到 kde 目录
# │          3. 已覆盖 = 该域的 zh_CN 译文里有这个 msgid（译文非空且不带 fuzzy——msgfmt 不编入
# │             fuzzy 条目，运行时仍是英文），或 kde 回退目录（kdelibs/po/zh_CN.UTF-8.po）里有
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
IDENTICAL_OK = set()			# 豁免表里登记过的「中英同形」条目（main 读入）
IDENTICAL = set()			# 本次扫描见到的、译文照抄英文且未登记的条目
BAD_FFFD = set()				# msgid / msgstr 里带替换符 U+FFFD 的条目
XGETTEXT_ARGS = ['--keyword=i18n', '--keyword=translate', '--keyword=I18N_NOOP', '--keyword=TRANS',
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
        if cur and need_translation:
            # [KDE1 Revival 2026-12] 译文与英文原文一字不差的条目：中英同形的（URL、KB、PID、程序名）是
            # 正常译文，但「照抄英文充数」也长这样——kpm 的关于框、klock 的 16 个屏幕保护程序名都这样
            # 混在「已翻译」里。同形条目必须在 known_issues_i18n.txt 里登记过才算已翻译；记下来供报告标注。
            # msgid / msgstr 里出现替换符 U+FFFD 的一律判损坏（历史转码事故的残留，如 kdvi 的一条斯洛伐克语译文）
            for raw in (cur, tr):
                if '\ufffd' in unesc(raw):
                    BAD_FFFD.add(unesc(raw))
            # 首尾空白不参与比较：豁免表的键就是去首尾空白后的源串
            if tr and unesc(tr).strip() == unesc(cur).strip() and unesc(cur).strip() not in IDENTICAL_OK:
                IDENTICAL.add(unesc(cur).strip())
                state['cur'] = state['tr'] = state['mode'] = None
                state['fz'] = False
                return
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


CMAKE_SRC_RE = re.compile(r'\.(cpp|C|c|cc)$')


def cmake_text(path):
    """CMakeLists 文本 → 去掉 # 注释、拼接续行之后的纯命令文本。"""
    text = read_text(path)
    return re.sub(r'\\\n', ' ', re.sub(r'(?m)#[^\n]*', '', text))


def reached_cmake_lists(module):
    """→ 模块里从根 CMakeLists 沿 add_subdirectory 可达的全部 CMakeLists 路径。
    ┌─ What : 从 <模块>/CMakeLists.txt 出发递归收集 add_subdirectory 指到的子目录的 CMakeLists
    │ Why  : [KDE1 Revival 2026-11-30] 树里留着不被构建的目录（kcontrol/sample 是控制中心模块的示例
    │        模板，上层以 #add_subdirectory(sample) 注释掉），它自己也声明了 kcmbell 目标；不过滤就会把
    │        示例的源文件算进真 kcmbell 的名下，凭空报出「KDE Control Application Sample 缺译」
    │ When : cmake_targets 每次解析前；How  : 伪代码：
    │          待访问 = [模块根 CMakeLists]；结果 = []
    │          取出一个，没读过 → 记入结果，读它的命令文本，add_subdirectory(x) 的 x
    │            （相对当前 CMakeLists 所在目录）加入待访问
    │          注释掉的 add_subdirectory 已被 cmake_text 删掉，自然不可达；
    │          if/else 两个分支里的 add_subdirectory 都算可达（宁可多查一个条件构建的目录）
    └────────────────────────────────────────────────────────────────────────"""
    seen, todo = [], [os.path.join(REPO, module, 'CMakeLists.txt')]
    while todo:
        cl = todo.pop()
        if os.path.isdir(cl):                    # add_subdirectory 给的是目录名：目录下没有 CMakeLists 的（如
            cl = os.path.join(cl, 'CMakeLists.txt')   # kdelibs/po）构建时会被忽略，这里同样跳过
        if cl in seen or not os.path.isfile(cl):
            continue
        seen.append(cl)
        for sub in re.findall(r'(?m)^\s*add_subdirectory\s*\(\s*"?([\w.\-/]+)"?', cmake_text(cl)):
            todo.append(os.path.normpath(os.path.join(os.path.dirname(cl), sub)))
    return seen


def cmake_targets(module):
    """一个模块的 CMakeLists → [(目标名, [源文件绝对路径], 是否可执行)]。
    ┌─ What : 解析模块内全部 CMakeLists.txt 的 set / add_executable / add_library 命令，展开源文件列表变量
    │ Why  : [KDE1 Revival 2026-11-30] 程序运行时查哪个翻译目录取决于它是哪个可执行目标（目录名 =
    │        KApplication 构造函数的第三个参数，没给则取可执行文件名），这个事实只有 CMake 知道。
    │        原实现一律按「与哪个 .pot 的 msgid 重合最多」给源文件归类，会被通用词带偏：kpmdocked
    │        （docked.C）的字符串不在任何 .pot 里，仅凭 Exit/Error/Options 这些词与 ark.pot 重合 7 条
    │        而被归入 ark 域，ark 的译文恰好都有这几个词，于是它 9 条界面串里的 7 条被算成已翻译——
    │        运行时查的却是 kpmdocked 目录（根本不存在），一直是英文。同一类假通过共 139 条
    │        （kcmikbd 102、kcmkonsole 22、kfmexec 4、kpmdocked 7，另有 4 条损坏/缺失的 msgid）。
    │ When : 每次运行时每个模块各解析一遍；How  : 伪代码：
    │          读 CMakeLists → 去掉 # 注释、拼接续行 → 按括号配对切出一条条命令：
    │            set(VAR a b …)              → 记下变量内容（源文件列表变量都在本文件定义，按文件各自为政）
    │            add_executable / add_library → 第一个实参是目标名，其余实参里的源文件名（展开 ${VAR}、
    │                                            按 CMakeLists 所在目录补全路径）就是它的源文件
    │          只看从模块根 CMakeLists 沿 add_subdirectory 可达的那些 CMakeLists（见 reached_cmake_lists）
    └────────────────────────────────────────────────────────────────────────"""
    targets, lists = [], {}
    for cl in reached_cmake_lists(module):
        text = cmake_text(cl)
        base = os.path.dirname(cl)
        lists.clear()

        def expand(tokens):
            out = []
            for t in tokens:
                names = re.findall(r'\$\{(\w+)\}', t)
                if names and re.fullmatch(r'\$\{\w+\}', t):
                    out.extend(expand(lists.get(names[0], [])))
                elif names:
                    out.append(re.sub(r'\$\{(\w+)\}', lambda mm: ' '.join(lists.get(mm.group(1), [])), t))
                else:
                    out.append(t.strip().strip('"'))
            return out

        depth, start = 0, -1
        for i, ch in enumerate(text):
            if ch == '(':
                if depth == 0:
                    start = i
                depth += 1
            elif ch == ')' and depth:
                depth -= 1
                if depth:
                    continue
                args = expand(text[start + 1:i].split())
                line = text[max(0, start - 60):start]
                kw = line[line.rfind('\n') + 1:].split()
                kw = kw[0] if kw else ''
                if kw == 'set' and args:
                    lists[args[0]] = args[1:]
                elif kw in ('add_executable', 'add_library') and args:
                    srcs = [os.path.normpath(os.path.join(base, a)) for a in args[1:] if CMAKE_SRC_RE.search(a)]
                    targets.append((args[0], srcs, kw == 'add_executable'))
    return targets


def executable_catalogs(zh):
    """→ ({源文件相对路径: [(目标名, 该程序查得到的 zh_CN msgid 集合), …]}, {库/插件的源文件相对路径})。
    ┌─ What : 按 KLocale 的查找链算出每个可执行目标运行时能查到的全部 zh_CN 译文
    │ Why  : 见 cmake_targets（可执行目标的源文件不能再按 .pot 交集归类判定覆盖）
    │ When : main() 开头一次；How  : 伪代码：
    │          对每个可执行目标：
    │            目录名 = 主源文件里 KApplication(…, "名字") / KControlApplication(…, "名字") /
    │              new KLocale("名字") 给的名字，没给则取目标名
    │            再加上源文件里 insertCatalogue("名字") 显式追加的目录
    │            每个目录名按 KLocale 的改名回退解析：本语言有 <名>.po → 用它；没有、且以 1 结尾、
    │              去掉 1 有 → 用去掉 1 的；都没有 → 该目录在 zh_CN 下不存在（译文集合为空）
    │            可查到的译文 = 这些目录的译文 ∪ kde 回退目录（kdelibs 的全部 zh_CN 译文）
    │          同时记下 add_library 目标的源文件（它们被宿主程序加载，宿主的目录这里算不出来，仍按域归类判）
    └────────────────────────────────────────────────────────────────────────"""
    exe_of, lib_files = collections.defaultdict(list), set()
    for m in MODULES:
        for name, srcs, is_exe in cmake_targets(m):
            rels = [os.path.relpath(s, REPO) for s in srcs]
            if not is_exe:
                lib_files.update(rels)
                continue
            main_cat, extra, texts = None, [], []
            for s in srcs:
                if not os.path.exists(s):
                    continue
                texts.append(read_text(s))
            for txt in texts:
                # 基类构造的第三个参数就是应用名：KApplication，或控制中心模块的基类 KControlApplication
                mm = re.search(r'(?:K(?:Control)?Application\s*\(\s*\w+\s*,\s*\w+\s*,|new\s+KLocale\s*\()\s*"([^"]+)"', txt)
                if main_cat is None and mm:
                    main_cat = mm.group(1)
                extra += re.findall(r'insertCatalogue\s*\(\s*"([^"]+)"', txt)
            have = set(zh['kdelibs'])
            for cat in [main_cat or name] + extra:
                for cand in (cat, cat[:-1] if cat.endswith('1') else None):
                    if cand is not None and zh.get((m, cand)):
                        have |= zh[(m, cand)]
                        break
            for rel in rels:
                exe_of[rel].append((name, have))
    return exe_of, lib_files


def load_known():
    known = {}
    if os.path.exists(KNOWN):
        for line in open(KNOWN, encoding='utf-8'):
            line = line.rstrip('\n')
            # 注释行 = 文件头的说明（# 后面是空、空格或框线字符）。键本身以 # 开头的条目写成「#<TAB>理由」，
            # 不是注释——否则「#」这种源串永远登记不进来（knu 的一条译文就卡在这里）
            if not line or (line.startswith('#') and (len(line) == 1 or line[1] in ' \u2500\u2502\u250c\u2514')):
                continue
            key, _, reason = line.partition('\t')
            # 理由形如「# <文字>」：去掉前导的 # 再比较，TODO 占位判定（main）只看文字本身
            known[unesc(key.strip()).strip()] = reason.strip().lstrip('#').strip()	# 去转义后再剥一次首尾空白
    return known


def main():
    quiet = '-q' in sys.argv
    # 豁免表要先于译文解析读入：登记过的中英同形条目才算已翻译（见 po_msgids）
    known = load_known()
    todo = {k: v for k, v in known.items() if not v or v.startswith('TODO')}
    IDENTICAL_OK.clear()
    IDENTICAL_OK.update(k for k, v in known.items() if k not in todo)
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

    exe_of, lib_files = executable_catalogs(zh)
    missing, n_exact = [], 0
    for (m, d), files in sorted(dom_files.items()):
        have = (zh.get((m, d), set()) if d != 'kde' else set()) | kde
        for rel in files:
            exes = exe_of.get(rel, [])
            # 只被可执行目标编译的源文件：按程序真实加载的目录判（见 cmake_targets）。
            # 同时被库目标编译的、或不属于任何可执行目标的（库、插件）：宿主的目录算不出来，仍按域归类判，
            # 且若它也在某个可执行目标里，该目标查不到译文同样算缺
            exact = bool(exes) and rel not in lib_files
            n_exact += exact
            for s in sorted(file_ids[rel]):
                if exact:
                    ok = all(s in x[1] for x in exes)
                else:
                    ok = s in have and all(s in x[1] for x in exes)
                if ok:
                    continue
                if exes:
                    names = '+'.join(sorted(x[0] for x in exes))
                    missing.append((m, names if exact else d, s, rel))
                else:
                    missing.append((m, d, s, files[0] if len(files) == 1 else '%d 个文件' % len(files)))

    # [KDE1 Revival 2026-11] 豁免表里理由以 TODO 开头（或为空）的条目视同未豁免（与另两道静态门禁同一规矩）：
    # 登记它只是为了把「已知、已指派但尚未补译」与「新发现」分开列，退出码照样是 1，直到补上译文或改成具体理由
    todo = {k: v for k, v in known.items() if not v or v.startswith('TODO')}
    exempt = {k: v for k, v in known.items() if k not in todo}
    new = [x for x in missing if x[2].strip() not in exempt]
    n_todo = sum(1 for x in new if x[2].strip() in todo)
    total = sum(len(v) for v in file_ids.values())
    for t in sorted(BAD_FFFD):
        print('  【译文损坏】msgid / msgstr 里有替换符 U+FFFD：%s' % t.replace('\n', '\\n')[:120])
    bad_fffd = bool(BAD_FFFD)
    print('源码文件 %d 个，送交翻译的字符串 %d 条（含跨文件重复；其中 %d 个源文件按可执行目标的真实目录核对）；'
          '缺 zh_CN 译文 %d 条（已甄别豁免 %d，未豁免 %d：其中登记待办 %d，新发现 %d）'
          % (len(file_ids), total, n_exact, len(missing), len(missing) - len(new), len(new), n_todo, len(new) - n_todo))
    full = '--full' in sys.argv            # --full：缺译条目完整输出不截断（补译时照抄 msgid 用）
    for m, d, s, where in new:
        k = s.strip()
        tag = ('  【待办】' + todo[k]) if k in todo else ''
        if k in IDENTICAL:
            tag += '  【译文照抄英文：要么补译，要么在 known_issues_i18n.txt 登记为中英同形并写明理由】'
        shown = s.replace('\n', '\\n')
        print('  [%s/%s] %s%s' % (m, d, shown if full else shown[:140], tag))
        print('      来自 %s' % where)
    if '--list-known' in sys.argv:
        for x in missing:
            if x[2].strip() in known:
                print('  已豁免 [%s/%s] %s  —— %s' % (x[0], x[1], x[2].replace('\n', '\\n')[:90], known[x[2].strip()]))
    return 1 if (new or bad_fffd) else 0


if __name__ == '__main__':
    sys.exit(main())
