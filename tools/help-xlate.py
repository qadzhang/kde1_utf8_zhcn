#!/usr/bin/env python3
# tools/help-xlate.py — 帮助正文的翻译流水线：清点英文帮助页 → 抽出可翻译单元 → 回填译文并校验 → 门禁核对
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : KDE 1 的帮助正文是静态 HTML（安装后在 share/doc/kde1/HTML/en/<程序>/…）。本工具围绕它做五件事：
# │          inventory  从各模块的 CMake 安装规则清点英文帮助页（仓库路径 → 安装后的相对路径）
# │          extract    把每页拆成「原文骨架 + 可翻译单元」，产出给译者（人或 AI 代理）的问题文件
# │          assemble   读入答文件，逐单元校验后回填，写出 zh_CN.UTF-8 版页面
# │          check      门禁：英文页都有中文页、骨架一致、每个单元的行内标签不增不减、没有成句未翻译的英文
# │          status     翻译进度
# │  Why  : 帮助浏览器按 KLocale::language() 找当前语言的目录（HTML/zh_CN.UTF-8/），找不到的页逐页退回
# │          default（指向 en）——中文帮助只要放进这个目录、随语言包交付即可。307 页、近九万个词只能由多个
# │          译者并行完成，而整页 HTML 交出去再收回来最容易出的事是标签被改、实体写坏、漏译。所以不让译者
# │          碰整页：只给按块切好的「单元」（一段文字连同其中的行内标签），收回来后由程序逐单元核对标签，
# │          再套回原页的骨架。骨架（块级标签、表格、属性）始终取自原页
# │  Who  : 译者只用 extract 的产物（问题文件）和答文件；维护者运行 assemble / check；
# │          tests/static/help_coverage.py 以 check --strict 作发版门禁
# │  When : 新增或改动英文帮助页之后重新 extract、翻译、assemble；每次发版前 check
# │  Where: 仓库 tools/；问题文件与答文件放在仓库之外的工作目录（缺省 ~/.cache/k1work/help/）；
# │          产物写进 kdebase/doc/zh_CN.UTF-8/（目录结构 = 安装树 HTML/zh_CN.UTF-8/ 之下的结构）
# │  How  : 单元的切法——把页面切成「标签 / 文字」两种片段顺序扫描，块级标签（P、H1、LI、TD、TR、HR……）
# │          之间连续的文字与行内标签（A、B、CODE、IMG……）是一个单元；TITLE 自成一个单元；PRE 到 </PRE>
# │          的内容并成一个单元、原样保留不送翻译；没有文字的片段（只有标签、空白、标点）留在骨架里。
# │          校验——译文里的行内标签必须与原文「同名同属性、数量相同」；不得引入块级标签；游离的尖括号、
# │          写坏的 & 实体不得比原文多；译文与原文只差空白、或没有汉字却连着出现英文虚词的，算疑似未翻译，
# │          除非登记在 tools/help-keep.txt（每行「原文<TAB># 理由」）。译文里出现术语变体（台湾习惯用语、
# │          旧译名，见 TERM_VARIANTS）的作为警告列出，check --strict 时不通过。整页不译的页面在豁免表里
# │          写成「PAGE <安装相对路径><TAB># 理由」，帮助浏览器会把它退回英文。
# │          资源路径——译文页里指向非 .html 文件（图片等）的相对路径改指英文目录下的同一文件
# │          （../../en/…，层级随页面深度而定），中文目录不重复存图；页间链接保持相对，落在中文目录内
#
# 用法：
#   python3 tools/help-xlate.py inventory [--tree <安装树前缀>]       清点英文帮助页；给了安装树则逐页对账
#   python3 tools/help-xlate.py extract [--work <目录>] [--page 路径…] 为英文页生成问题文件
#   python3 tools/help-xlate.py assemble [--work <目录>] [--page 路径…] [--dry-run] 读答文件，写出中文页并报告校验错误
#                                                                 （--dry-run 只校验不写，供译者自检）
#   python3 tools/help-xlate.py check [--work <目录>] [--strict]      门禁核对；--strict 时未豁免的疑似未翻译也算不通过
#   python3 tools/help-xlate.py status [--work <目录>]                各程序的翻译进度
#   问题文件：<工作目录>/q/<安装相对路径>.q.txt     答文件：<工作目录>/a/<安装相对路径>.a.txt
#   答文件格式：每个单元以「<<<单元号>>>」独占一行起头，其后到下一个标记（或文件末尾）的文字就是译文
import string
import unicodedata
import argparse
import glob
import os
import re
import sys
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..'))
MODULES = ('kdelibs', 'kdebase', 'kdegames', 'kdegraphics', 'kdeutils', 'kdenetwork', 'kdetoys')
ZH_TREE = os.path.join(REPO, 'kdebase', 'doc', 'zh_CN.UTF-8')
KEEP_FILE = os.path.join(HERE, 'help-keep.txt')
DEFAULT_WORK = os.path.expanduser('~/.cache/k1work/help')

# 块级标签：它们之间夹的文字是一个单元。名单外的标签一律当块级处理（宁可多切，不可漏切）
BLOCK_TAGS = {
    'html', 'head', 'body', 'meta', 'link', 'base', 'title', 'isindex',
    'h1', 'h2', 'h3', 'h4', 'h5', 'h6', 'p', 'ul', 'ol', 'li', 'dl', 'dt', 'dd', 'menu', 'dir',
    'table', 'tr', 'td', 'th', 'caption', 'center', 'blockquote', 'pre', 'hr', 'br', 'div', 'address',
    'form', 'input', 'select', 'option', 'textarea', 'map', 'area', 'figure', 'eps', 'fig',
    'script', 'style', 'noscript', 'applet', 'param', 'frame', 'frameset', 'noframes', 'layer', 'multicol',
}
URL_ATTR_RE = re.compile(r'\b(src|href|background)\s*=\s*("[^"]*"|\'[^\']*\'|[^\s>]*)', re.I)
SCHEMES = ('http:', 'https:', 'ftp:', 'mailto:', 'file:', 'man:', 'info:', 'gopher:', 'telnet:', 'news:', 'javascript:')

TOKEN_RE = re.compile(r'<!--.*?-->|<!\[.*?\]>|<!DOCTYPE[^>]*>|<[^>]*>', re.S | re.I)
TAG_NAME_RE = re.compile(r'<\s*(/?)\s*([A-Za-z][A-Za-z0-9]*)')
ATTR_RE = re.compile(r'([^\s=/>]+)(?:\s*=\s*("[^"]*"|\'[^\']*\'|[^\s>]*))?', re.S)
TAG_OR_COMMENT_RE = re.compile(r'<!--.*?-->|</?[A-Za-z][^>]*>', re.S)
TAG_IN_TEXT_RE = re.compile(r'<!--.*?-->|</?\s*[A-Za-z][^>]*>', re.S)
CODE_LIKE_RE = re.compile(
    r'<\s*(code|kbd|tt|samp|var)\b[^>]*>.*?<\s*/\s*\1\s*>|<\s*(code|kbd|tt|samp|var)\b[^>]*/?>', re.S | re.I)
GOOD_ENTITY_RE = re.compile(r'&(#[0-9]+|#x[0-9a-fA-F]+|[A-Za-z][A-Za-z0-9]{1,31});')
STRAY_AMP_RE = re.compile(r'&(?![A-Za-z][A-Za-z0-9]{1,31};|#[0-9]+;|#x[0-9a-fA-F]+;)')
WORD_RE = re.compile(r"[A-Za-z][A-Za-z'\-]*")
# 英文虚词与界面常用词：译文里还连着出现这些词，说明整句没有翻译
STOPWORDS = ('the', 'and', 'of', 'to', 'a', 'an', 'is', 'are', 'you', 'your', 'with', 'for', 'in', 'on', 'this',
             'that', 'it', 'can', 'will', 'be', 'from', 'or', 'by', 'as', 'at', 'if', 'not', 'when', 'which',
             'click', 'window', 'file', 'dialog', 'button', 'select', 'press', 'menu')
CJK_RE = re.compile(r'[㐀-鿿豈-﫿]')
# 术语变体：译文中出现左边的写法就提示应改成右边的通行写法（台湾习惯用语、旧译名、同词异形）。
# 以当今 KDE 的 zh_CN 用语为准，与术语表 ~/.cache/k1work/help/GUIDE.md 同一口径
TERM_VARIANTS = {
    '窗口管理程序': '窗口管理器', '视窗': '窗口', '窗口管理器程序': '窗口管理器',
    '剪贴版': '剪贴板', '拖拽': '拖放', '拖曳': '拖放', '热键': '快捷键', '加速键': '快捷键',
    '菜单条': '菜单栏', '工具条': '工具栏', '状态条': '状态栏', '标题条': '标题栏', '选单': '菜单',
    '图示': '图标', '缺省': '默认', '预设': '默认', '登陆': '登录', '登出': '注销',
    '屏幕保护器': '屏幕保护程序', '屏保': '屏幕保护程序', '点按': '单击', '对话窗': '对话框',
    '英特网': '互联网', '因特网': '互联网', '字型': '字体', '象素': '像素', '伺服器': '服务器',
    '程式': '程序', '软体': '软件', '硬体': '硬件', '网路': '网络', '滑鼠': '鼠标', '列印': '打印',
    '使用者': '用户', '支援': '支持', '游标': '光标', '档案': '文件', '磁碟': '磁盘', '位址': '地址',
    '连线': '连接', '设定': '设置', '萤幕': '屏幕', '捷径': '快捷方式', '网址': 'URL',
}
TERM_RE = re.compile('|'.join(re.escape(k) for k in sorted(TERM_VARIANTS, key=len, reverse=True)))


# ────────────────────────── 清点 ──────────────────────────
def cmake_files():
    """各模块里的 CMakeLists.txt（不含构建树）"""
    for m in MODULES:
        base = os.path.join(REPO, m)
        if not os.path.isdir(base):
            continue
        for dp, dns, fns in os.walk(base):
            dns[:] = [d for d in dns if d not in ('build', '.git', 'automoc', '.deps')]
            if 'CMakeLists.txt' in fns:
                yield os.path.join(dp, 'CMakeLists.txt')


INSTALL_RE = re.compile(r'\bFILES\s+(.*?)\s+DESTINATION\s+\$\{KDE1_HTMLDIR\}/en/([^)\s]+)', re.S)


def cmake_statements(text, head):
    """取出每一个 head(…) 语句的括号内文本：按括号深度找配对的右括号，不跨语句
    ┌─ What : 在去掉注释的 CMake 文本里找所有 install( … )
    │  Why  : 用一个跨行的正则从 FILES 一路匹配到 DESTINATION，会从上一条装图标的 install(FILES …)
    │          一路吃到后面某条帮助页的 DESTINATION，把 .xpm、.kdelnk 都算成帮助页
    │  How  : 伪代码：每遇到 head( → 深度置 1 向后扫，( 加一、) 减一，归零时截出中间的文本"""
    for m in re.finditer(r'\b' + head + r'\s*\(', text):
        depth, i = 1, m.end()
        while i < len(text) and depth:
            depth += {'(': 1, ')': -1}.get(text[i], 0)
            i += 1
        yield text[m.end():i - 1]


def inventory():
    """英文帮助页清单 [(安装相对路径, 仓库路径)]，按安装相对路径排序。
    ┌─ What : 解析各模块 CMakeLists.txt 里的 install(FILES … DESTINATION ${KDE1_HTMLDIR}/en/…)
    │  Why  : 门禁要在没有构建树的仓库检出里也能知道「一共有哪些英文帮助页」；安装相对路径同时也是
    │          中文页在 kdebase/doc/zh_CN.UTF-8/ 下的路径
    │  When : 每个子命令开始时
    │  How  : 伪代码：去掉 # 注释 → 逐条匹配 install(FILES) → 文件名按空白切开（含 ${ 的变量跳过）→
    │          安装相对路径 = 目标目录 + 文件名。别的写法（变量、通配符）认不出来，由 inventory --tree
    │          与安装树逐页对账来发现"""
    pages = {}
    for cf in cmake_files():
        text = open(cf, encoding='utf-8', errors='replace').read()
        text = re.sub(r'#\[[^\]]*\]', '', text)
        text = re.sub(r'#[^\n]*', '', text)
        d = os.path.dirname(cf)
        # 同一文件里的简单变量 set(名字 值…)：个别模块（kpm、ksokoban）把帮助页清单先存进变量再装
        sets = {}
        for body in cmake_statements(text, 'set'):
            parts = body.split()
            if len(parts) >= 2 and re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', parts[0]):
                sets[parts[0]] = parts[1:]
        # file(GLOB 名字 通配符…)：ark 的帮助页清单是这么来的，按本目录展开
        for body in cmake_statements(text, 'file'):
            parts = body.split()
            if len(parts) >= 3 and parts[0].upper() == 'GLOB' and re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', parts[1]):
                hits = []
                for pat in parts[2:]:
                    hits += [os.path.relpath(x, d) for x in sorted(glob.glob(os.path.join(d, pat)))]
                sets[parts[1]] = hits
        for body in cmake_statements(text, 'install'):
            m = INSTALL_RE.search(body)
            if not m:
                continue
            names = []
            for fn in m.group(1).split():
                var = re.fullmatch(r'\$\{([A-Za-z_][A-Za-z0-9_]*)\}', fn)
                names += sets.get(var.group(1), []) if var else [fn]
            if not names:
                UNRESOLVED.append('%s：install(FILES) 里认不出的变量：%s' % (os.path.relpath(cf, REPO), m.group(1).strip()))
            for fn in names:
                if not fn.endswith('.html'):
                    continue
                rel = m.group(2).rstrip('/') + '/' + os.path.basename(fn)
                pages[rel] = os.path.normpath(os.path.join(d, fn))
    return sorted(pages.items())


UNRESOLVED = []


def read_en(path):
    return open(path, encoding='latin-1').read()


# ────────────────────────── 切页 ──────────────────────────
def norm_tag(tag):
    """标签 → (是否结束标签, 小写名, 排序后的 (属性名小写, 值) 元组)；不是标签返回 None。属性值去掉引号"""
    m = TAG_NAME_RE.match(tag)
    if not m:
        return None
    closing, name = m.group(1) == '/', m.group(2).lower()
    attrs = []
    for am in ATTR_RE.finditer(tag[m.end():tag.rfind('>')] if tag.endswith('>') else tag[m.end():]):
        attrs.append((am.group(1).lower(), (am.group(2) or '').strip('\'"')))
    return closing, name, tuple(sorted(attrs))


def tokens(html):
    """按顺序产出 ('tok', 标签或注释) 与 ('text', 文字)"""
    pos = 0
    for m in TOKEN_RE.finditer(html):
        if m.start() > pos:
            yield 'text', html[pos:m.start()]
        yield 'tok', m.group(0)
        pos = m.end()
    if pos < len(html):
        yield 'text', html[pos:]


def has_words(text):
    """去掉行内标签之后还有没有文字（字母、汉字、带字母的实体）；只有标点、数字、空白的不算"""
    plain = TAG_IN_TEXT_RE.sub('', text)
    return bool(re.search(r'[^\W\d_]|&#?[A-Za-z0-9]+;', plain, re.U)) and bool(
        re.search(r'[^\W\d_]', plain.replace('&lt;', '').replace('&gt;', '').replace('&amp;', ''), re.U))


def split_page(html):
    """把一页拆成骨架与单元。
    返回 (items, units)：items 是 [('raw', 文本) | ('unit', 单元号)]，units 是 [{'src': 文本, 'kind': 类型}]，
    类型取 'text'（普通单元）、'title'（TITLE 的内容）、'pre'（PRE 的内容，原样保留）、'raw'（没有可翻译文字，
    整段留在骨架里）。
    ┌─ What : 按标签 / 文字片段顺序扫描，收集可翻译单元
    │  Why  : 译者只该拿到「一段话」，整页的块结构（表格、列表、属性）不交到他们手上
    │  When : extract、assemble 对英文页做；check 对英文页与中文页各做一次
    │  Where: 本文件；调用方只认返回的骨架与单元
    │  How  : 伪代码：新开单元 = 在骨架末尾放一个占位、在单元表末尾加一项
    │          扫描片段——
    │            在 PRE 里：片段追加进当前单元；遇到 </PRE> → 收尾，</PRE> 原样进骨架
    │            在 TITLE 里：同理，遇到 </TITLE> 收尾
    │            注释 / DOCTYPE / 认不出名字的写法 → 收尾当前单元，原样进骨架
    │            <PRE>、<TITLE> 的开始标签 → 收尾当前单元，标签原样进骨架，新开对应类型的单元
    │            块级标签 → 收尾当前单元，标签原样进骨架
    │            行内标签或文字 → 没有打开的单元就新开 text 单元，片段追加进去
    │          收尾（text 单元）——两端的纯空白退回骨架；去掉行内标签后没有文字的，整段退回骨架并标 raw"""
    items, units = [], []
    state = {'open': None, 'mode': None}

    def open_new(kind):
        units.append({'src': '', 'kind': kind})
        state['open'] = len(units) - 1
        state['mode'] = kind
        items.append(('unit', state['open']))

    def finish():
        idx, mode = state['open'], state['mode']
        if idx is None:
            return
        src = units[idx]['src']
        if mode == 'pre':                      # 没等到 </PRE> 就到了页尾：内容原样保留
            items[items.index(('unit', idx))] = ('raw', src)
            units[idx]['kind'] = 'raw'
        elif mode == 'title':
            units[idx]['src'] = src.strip()
        else:
            lead = src[:len(src) - len(src.lstrip())]
            trail = src[len(src.rstrip()):]
            core = src.strip()
            pos = items.index(('unit', idx))
            if core and has_words(core):
                units[idx]['src'] = core
                repl = ([('raw', lead)] if lead else []) + [('unit', idx)] + ([('raw', trail)] if trail else [])
                items[pos:pos + 1] = repl
            else:
                items[pos:pos + 1] = [('raw', src)]
                units[idx]['kind'] = 'raw'
        state['open'], state['mode'] = None, None

    for kind, frag in tokens(html):
        mode = state['mode']
        if mode in ('pre', 'title'):
            if kind == 'tok':
                info = norm_tag(frag)
                if info and info[0] and info[1] == mode and not (mode == 'title' and TAG_NAME_RE.match(frag) is None):
                    end = frag
                    finish()
                    items.append(('raw', end))
                    continue
            units[state['open']]['src'] += frag
            continue
        if kind == 'tok':
            info = norm_tag(frag)
            if info is None or not frag.startswith(('<!', '<?')):
                pass
            if info is None:
                finish()
                items.append(('raw', frag))
                continue
            closing, name, _attrs = info
            if name in ('pre', 'title'):
                finish()
                items.append(('raw', frag))
                if not closing:
                    open_new(name)
            elif name in BLOCK_TAGS:
                finish()
                items.append(('raw', frag))
            else:
                if state['open'] is None:
                    open_new('text')
                units[state['open']]['src'] += frag
        else:
            if state['open'] is None:
                open_new('text')
            units[state['open']]['src'] += frag
    finish()
    return items, units


def live_units(units):
    """送翻译的单元：[(单元号, 原文, 类型)]，raw 与 pre 不在其中"""
    return [(i, u['src'], u['kind']) for i, u in enumerate(units) if u['kind'] in ('text', 'title')]


# ────────────────────────── 问题文件 / 答文件 ──────────────────────────
def write_question(path, rel, live):
    """问题文件：页标记 + 每个可翻译单元的「单元号一行 + 原文 + 空行」"""
    lines = ['<<<PAGE %s>>>' % rel]
    for no, src, _kind in live:
        lines.append('<<<UNIT %d>>>' % no)
        lines.append(src)
        lines.append('')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'w', encoding='utf-8').write('\n'.join(lines))


MARK_UNIT_RE = re.compile(r'^<<<UNIT (\d+)>>>\s*$')


def read_answer(path):
    """答文件 → {单元号: 译文}：单元号标记之后到下一个标记（或文件末尾）的文字，去掉首尾空白"""
    if not os.path.exists(path):
        return {}
    ans, cur = {}, None
    for line in open(path, encoding='utf-8', errors='replace').read().split('\n'):
        m = MARK_UNIT_RE.match(line)
        if m:
            cur = int(m.group(1))
            ans[cur] = []
        elif line.startswith('<<<'):
            cur = None
        elif cur is not None:
            ans[cur].append(line)
    return {k: '\n'.join(v).strip() for k, v in ans.items()}


# ────────────────────────── 校验 ──────────────────────────
def tags_of(text):
    return [norm_tag(t) for t in TAG_OR_COMMENT_RE.findall(text) if not t.startswith('<!--')]


def text_only(html):
    """去掉标签，并剔除 code / kbd / tt / samp / var 里的内容（命令、按键名、文件名不参与「是否翻译」的判断）"""
    return TAG_IN_TEXT_RE.sub(' ', CODE_LIKE_RE.sub(' ', html))


def collapse(s):
    return ' '.join(s.split())


def stray(text):
    """(游离的尖括号数, 写坏的 & 数)：去掉合法的标签、注释、实体之后剩下的"""
    no_tags = TAG_OR_COMMENT_RE.sub(' ', text)
    no_ent = GOOD_ENTITY_RE.sub(' ', no_tags)
    return no_ent.count('<') + no_ent.count('>'), len(STRAY_AMP_RE.findall(no_ent))


def check_unit(src, dst, allow_same=True):
    """译文相对原文的结构校验：返回 (错误列表, 疑似未翻译列表)"""
    errors = []
    stags, dtags = Counter(tags_of(src)), Counter(tags_of(dst))
    if stags != dtags:
        def fmt(counter):
            names = []
            for c, n, attrs in list(counter.elements())[:4]:
                names.append(('/' if c else '') + n + ('' if c or not attrs else ' (' + ' '.join(a for a, _v in attrs) + ')'))
            return ', '.join(names) or '无'
        errors.append('行内标签不一致（原文多出：%s；译文多出：%s）' % (fmt(stags - dtags), fmt(dtags - stags)))
    for c, n, _a in dtags:
        if n in BLOCK_TAGS:
            errors.append('译文里出现了块级标签 <%s%s>' % ('/' if c else '', n))
    s_stray, d_stray = stray(src), stray(dst)
    if d_stray[0] > s_stray[0]:
        errors.append('译文里有游离的尖括号（应写成 &lt; / &gt;）')
    if d_stray[1] > s_stray[1]:
        errors.append('译文里有写坏的 & 实体（字面的 & 应写成 &amp;）')
    if not dst.strip():
        errors.append('没有译文')
    warns = untranslated(src, dst, allow_same)
    for m in TERM_RE.finditer(text_only(dst)):
        warns.append('术语「%s」应作「%s」' % (m.group(0), TERM_VARIANTS[m.group(0)]))
    return errors, warns


KEY_NAME_RE = re.compile(r'(CTRL|ALT|SHIFT|ESC|ENTER|TAB|SPACE|BACKSPACE|INSERT|DELETE|HOME|END|PAGE\s*UP|PAGE\s*DOWN'
                         r'|UP|DOWN|LEFT|RIGHT|[A-Z]|F\d{1,2})$', re.I)
ENTITY_RE = re.compile(r'&(?:#[0-9]+|#x[0-9a-f]+|[a-z][a-z0-9]*);', re.I)


def plain_tokens(text):
    """去掉实体、还原重音字母之后按空白切出来的词（首尾的标点不算）"""
    t = unicodedata.normalize('NFKD', ENTITY_RE.sub(' ', text))
    t = ''.join(ch for ch in t if not unicodedata.combining(ch))
    return [w.strip(string.punctuation) for w in t.split() if w.strip(string.punctuation)]


def untranslatable(text):
    """与原文相同的单元里，本来就不该翻译的几类：信箱、网址与绝对路径；按键名；人名与产品名。
    ┌─ What : 认出三类不必翻译的文本并返回类别，认不出返回空串
    │  Why  : 「与原文相同」要逐条人工登记豁免的话，一张作者名单就是几十行；而这几类有清楚的形态：
    │          带信箱或网址、整行是按键名、每个词都是首字母大写的人名/产品名（或含数字的代号）。
    │          页面标题（TITLE 单元）不在此列——标题留成英文就是漏译
    │  When : untranslated() 判定「与原文相同」时
    │  How  : 伪代码：
    │            没有拉丁字母 → 「没有拉丁字母」
    │            含 @、带协议头的路径（file:/ man: ftp:// …）、以 / 或 ~/ 开头 → 「信箱、网址或绝对路径」
    │            每个词都是按键名（Ctrl、Alt、F1、单个字母……）且写了加号或修饰键 → 「按键名」
    │            「程序名 版本号」「数字 = 数字 bps」这两种定式 → 原样保留
    │            不超过 8 个词、每个词首字母大写或含数字、不含英文虚词 → 「人名或产品名」"""
    t = unicodedata.normalize('NFKD', ENTITY_RE.sub(' ', text)).strip()
    if not re.search(r'[A-Za-z]', t):
        return '没有拉丁字母'
    if '@' in t or re.search(r'\b[a-z][a-z0-9+.\-]*:/', t) or t.startswith('/') or t.startswith('~/'):
        return '信箱、网址或绝对路径'
    toks = plain_tokens(t)
    if toks and all(KEY_NAME_RE.match(w) for w in toks) and re.search(r'\+|CTRL|ALT|SHIFT|ESC', t, re.I):
        return '按键名'
    if re.fullmatch(r'[a-z0-9][\w.\-+]* \d+(\.\d+)*[a-z]?', t):
        return '程序名与版本号'
    if re.fullmatch(r'\d+ = \d+ bps', t):
        return '调制解调器的波特率代码'
    if 2 <= len(toks) <= 8 and not any(w.lower() in STOPWORDS for w in toks) \
            and all(w[0].isupper() or any(ch.isdigit() for ch in w) for w in toks):
        return '人名或产品名'
    return ''


def untranslated(src, dst, allow_same=True):
    """疑似未翻译的理由列表：与原文相同；没有汉字且含英文虚词（命令、按键、文件名不计）。
    allow_same 为 false 时（页面标题），与原文相同一律报出来；否则先看它是不是本来就不该翻译的那几类"""
    s, d = collapse(text_only(src)), collapse(text_only(dst))
    if not d:
        return []
    if len(plain_tokens(d)) >= 2 and d == s:
        return ['与原文相同'] if not (allow_same and untranslatable(s)) else []
    if CJK_RE.search(d):
        return []
    words = WORD_RE.findall(d)
    stops = sum(1 for w in words if w.lower() in STOPWORDS)
    if stops >= 2 and sum(len(w) for w in words) >= 12:
        return ['没有汉字且含英文虚词']
    return []


def load_keep():
    """豁免表 tools/help-keep.txt → (单元级 {归一化原文: 理由}, 整页级 {安装相对路径: 理由})。
    每行「条目<TAB># 理由」：条目以 PAGE 开头的是整页豁免（这一页不要求有中文页，帮助浏览器退回英文），
    其余是单元原文（去标签、去首尾空白、连续空白并成一个之后比对）"""
    keep, pages = {}, {}
    if os.path.exists(KEEP_FILE):
        for l in open(KEEP_FILE, encoding='utf-8'):
            l = l.rstrip('\n')
            if not l.strip() or l.lstrip().startswith('#'):
                continue
            item, _, reason = l.partition('\t#')
            item = item.strip()
            if item.startswith('PAGE '):
                pages[item[5:].strip()] = reason.strip()
            else:
                keep[collapse(text_only(item))] = reason.strip()
    return keep, pages


def kept(src, keep):
    return collapse(text_only(src)) in keep


# ────────────────────────── 写页 ──────────────────────────
CHARSET_RE = re.compile(r'charset\s*=\s*[\w\-]+', re.I)


def fix_charset(html):
    """字符集声明改成 utf-8；页面没有声明的，在 </TITLE> 之后补一条；连 <TITLE> 都没有的残缺页（如 kview.html）补在最前面"""
    if CHARSET_RE.search(html):
        return CHARSET_RE.sub('charset=utf-8', html)
    out = re.sub(r'(</TITLE\s*>)', r'\g<1>\n<META HTTP-EQUIV="content-type" CONTENT="text/html; charset=utf-8">',
                 html, count=1, flags=re.I)
    if not CHARSET_RE.search(out):
        out = '<META HTTP-EQUIV="content-type" CONTENT="text/html; charset=utf-8">\n' + out
    return out


def unrewrite_urls(html, rel):
    """核对用：把译文页里改指英文目录的相对路径还原成原文里的写法，好与原文逐项比较。
    rewrite_urls 把「图片名」改写成「(../)×(页面深度+1) en/ 页面所在目录/图片名」，这里按同一规则去掉前缀"""
    prefix = '../' * (len(os.path.dirname(rel).split('/')) + 1 if os.path.dirname(rel) else 1) + 'en/'
    if os.path.dirname(rel):
        prefix += os.path.dirname(rel).replace(os.sep, '/') + '/'
    return re.sub(r'((?:src|href|background)\s*=\s*)(["\']?)' + re.escape(prefix),
                  lambda m: m.group(1) + m.group(2), html, flags=re.I)


def rewrite_urls(html, rel):
    """译文页里指向非 .html 文件的相对路径，改指英文目录下的同一文件。
    ┌─ What : 改写 src / href / background 属性里「相对路径 + 扩展名不是 .html/.htm」的值
    │  Why  : 中文目录只放译文页，不重复存图片；图片、下载文件都在英文目录里
    │  When : assemble 写出每一页时
    │  How  : 伪代码：页面在语言目录下第 depth 层 → 上跳 depth+1 级到 HTML/，再进 en/ 与页面同层的文件；
    │          锚点（#…）、以 / 开头、带协议（http: mailto: …）的不动；.html 的页间链接不动
    │          （落在中文目录里，缺页由帮助浏览器退回英文）"""
    page_dir = os.path.dirname(rel)
    up = '../' * (len(page_dir.split('/')) + 1) if page_dir else '../'

    def fix_tag(m):
        def fix_attr(am):
            val = am.group(2) or ''
            q = val[:1] if val[:1] in '"\'' else ''
            v = val[1:-1] if q else val
            if not v or v[0] in '#/' or any(v.lower().startswith(s) for s in SCHEMES):
                return am.group(0)
            path, _sep, frag = v.partition('#')
            if not path or re.search(r'\.html?$', path, re.I):
                return am.group(0)
            target = os.path.normpath(os.path.join(page_dir, path)).replace(os.sep, '/')
            return '%s=%s%s%s%s' % (am.group(1), q, up + 'en/' + target, ('#' + frag) if frag else '', q)
        return URL_ATTR_RE.sub(fix_attr, m.group(0))
    return re.sub(r'<[A-Za-z][^>]*>', fix_tag, html)


def render(items, units, answers):
    """骨架 + 译文 → 整页：raw 原样；pre 原样；其余取译文"""
    out = []
    for kind, val in items:
        if kind == 'raw':
            out.append(val)
        elif units[val]['kind'] == 'pre':
            out.append(units[val]['src'])
        else:
            out.append(answers.get(val, ''))
    return ''.join(out)


def verify_pair(src_html, dst_html, keep, rel=''):
    """独立核对一对页面（不依赖答文件）：返回 (错误列表, 未豁免的疑似未翻译列表)。
    ┌─ What : 英文页与中文页各自切页，比骨架、比单元、逐单元比行内标签
    │  Why  : assemble 只保证「写出时」没问题；之后手工改过的中文页、英文页改动后没重译的，都靠这里把关
    │  How  : 伪代码：中文页须声明 charset=utf-8 → 两页的块级标签序列（只比标签名，META 除外——
    │          英文页没写字符集声明时 fix_charset 会在中文页里补一条）须相同 →
    │          单元数与类型序列须相同 → 每对单元跑 check_unit（pre 不比；译文里改指英文目录的图片路径先还原）
    │          → 疑似未翻译且不在豁免表的记下"""
    errors, warns = [], []
    if not re.search(r'charset\s*=\s*utf-8', dst_html, re.I):
        errors.append('中文页没有声明 charset=utf-8')
    s_items, s_units = split_page(src_html)
    d_items, d_units = split_page(dst_html)
    # META 不计入骨架：英文页没有字符集声明时 fix_charset 会在中文页里补一条
    def block_tags(items):
        return [norm_tag(v)[1] for k, v in items
                if k == 'raw' and norm_tag(v) and norm_tag(v)[1].lower() != 'meta']
    s_block = block_tags(s_items)
    d_block = block_tags(d_items)
    if s_block != d_block:
        errors.append('骨架不同：英文 %d 个块级标签，中文 %d 个' % (len(s_block), len(d_block)))
        return errors, warns
    s_live = [(i, u) for i, u in enumerate(s_units) if u['kind'] in ('text', 'title', 'pre')]
    d_live = [(i, u) for i, u in enumerate(d_units) if u['kind'] in ('text', 'title', 'pre')]
    if len(s_live) != len(d_live) or [u['kind'] for _i, u in s_live] != [u['kind'] for _i, u in d_live]:
        errors.append('单元对不上：英文 %d 个，中文 %d 个' % (len(s_live), len(d_live)))
        return errors, warns
    for (sn, su), (_dn, du) in zip(s_live, d_live):
        if su['kind'] == 'pre':
            continue
        errs, warns_u = check_unit(su['src'], unrewrite_urls(du['src'], rel), su['kind'] != 'title')
        errors += ['单元 %d：%s' % (sn, e) for e in errs]
        exempt = kept(su['src'], keep)
        warns += ['单元 %d（%s）：%s' % (sn, collapse(text_only(su['src']))[:60], w)
                  for w in warns_u if not (exempt and not w.startswith('术语'))]
    if s_live and not CJK_RE.search(text_only(dst_html)):
        errors.append('整页没有汉字')
    return errors, warns


# ────────────────────────── 子命令 ──────────────────────────
def selected(args):
    pages = [p for p in inventory() if p[0] not in load_keep()[1]]
    if getattr(args, 'page', None):
        want = set(args.page)
        pages = [p for p in pages if p[0] in want]
    return pages


def cmd_inventory(args):
    """清点；给了安装树就把清单与安装树 HTML/en/ 下的页面逐页对账"""
    pages = inventory()
    bad = [rel for rel, page in pages if not os.path.exists(page)]
    print('CMake 清点出 %d 个英文帮助页，分属 %d 个顶层目录' % (len(pages), len({r.split('/')[0] for r, _p in pages})))
    for rel in bad:
        print('   仓库里不存在：', rel)
    for u in UNRESOLVED:
        print('   ', u)
    bad += UNRESOLVED
    if args.tree:
        en = os.path.join(args.tree.rstrip('/'), 'share', 'doc', 'kde1', 'HTML', 'en')
        in_tree = set()
        for dp, _dns, fns in os.walk(en):
            for fn in fns:
                if fn.endswith('.html'):
                    in_tree.add(os.path.relpath(os.path.join(dp, fn), en).replace(os.sep, '/'))
        listed = {rel for rel, _p in pages}
        for rel in sorted(in_tree - listed):
            print('   安装树里有、清单漏了：', rel)
        for rel in sorted(listed - in_tree):
            print('   清单里有、安装树没有：', rel)
        print('与安装树对账：安装树 %d 页，漏 %d，多 %d' % (len(in_tree), len(in_tree - listed), len(listed - in_tree)))
        bad += [rel for rel in sorted(in_tree - listed)] + [rel for rel in sorted(listed - in_tree)]
    return 1 if bad else 0


def cmd_extract(args):
    """为英文页生成问题文件"""
    n_pages = n_units = words = 0
    for rel, page in selected(args):
        live = live_units(split_page(read_en(page))[1])
        write_question(os.path.join(args.work, 'q', rel + '.q.txt'), rel, live)
        n_pages += 1
        n_units += len(live)
        words += len(WORD_RE.findall(text_only(' '.join(s for _n, s, _k in live))))
    print('已为 %d 个英文帮助页生成问题文件：%d 个单元、约 %d 个词 → %s' % (n_pages, n_units, words, os.path.join(args.work, 'q')))
    return 0


def cmd_assemble(args):
    """读答文件、逐单元校验、写出中文页。有任何错误的页不写出（免得坏页进安装树）"""
    keep = load_keep()
    written = error_pages = warn_count = 0
    for rel, page in selected(args):
        apath = os.path.join(args.work, 'a', rel + '.a.txt')
        if not os.path.exists(apath):
            continue
        items, units = split_page(read_en(page))
        answers = read_answer(apath)
        problems, warns = [], []
        for no, src, kind in live_units(units):
            errs, ws = check_unit(src, answers.get(no, ''))
            problems += ['单元 %d：%s' % (no, e) for e in errs]
            ws = [w for w in ws if not (kept(src, keep) and not w.startswith('术语'))]
            warn_count += len(ws)
            if ws and not errs:
                warns.append('单元 %d（%s）：%s' % (no, collapse(text_only(src))[:60], '；'.join(ws)))
        if problems:
            error_pages += 1
            print('✗ %s' % rel)
            for p in problems[:8]:
                print('     ', p)
            continue
        if not args.dry_run:
            out = os.path.join(ZH_TREE, rel)
            os.makedirs(os.path.dirname(out), exist_ok=True)
            open(out, 'w', encoding='utf-8').write(rewrite_urls(fix_charset(render(items, units, answers)), rel))
        written += 1
        for w in warns:
            print('? %s %s' % (rel, w))
    print('%s %d 个中文帮助页%s；有校验错误、未写出的 %d 页；警告（疑似未翻译 / 术语变体）%d 处'
          % ('试运行通过' if args.dry_run else '已写出', written, '' if args.dry_run else ' → ' + ZH_TREE, error_pages, warn_count))
    return 1 if error_pages else 0


def cmd_check(args):
    """门禁核对：对每一对页面跑 verify_pair"""
    keep, pages_keep = load_keep()
    pages, errors, warns, n = 0, [], 0, 0
    keep, pages_keep = load_keep()
    for rel, page in inventory():
        if rel in pages_keep:
            continue
        pages += 1
        zh = os.path.join(ZH_TREE, rel)
        if not os.path.exists(zh):
            errors.append('%s：没有中文页' % rel)
            continue
        n += 1
        errs, ws = verify_pair(read_en(page), open(zh, encoding='utf-8').read(), keep, rel)
        errors += ['%s：%s' % (rel, e) for e in errs]
        shown = 0
        for w in ws:
            shown += 1
            if shown <= 40:
                print('?', rel, w[:200])
        warns += len(ws)
    print('英文帮助页 %d 个（另有整页豁免 %d 个），有中文页的 %d 个；结构错误 %d 处；警告（疑似未翻译 / 术语变体）%d 处'
          % (pages, len(pages_keep), n, len(errors), warns))
    for e in errors[:60]:
        print('   ', e[:300])
    return 1 if errors or (args.strict and warns) else 0


def cmd_status(args):
    """各顶层目录（程序）的翻译进度"""
    done, need = Counter(), Counter()
    for rel, page in selected(args):
        app = rel.split('/')[0]
        live = live_units(split_page(read_en(page))[1])
        ans = read_answer(os.path.join(args.work, 'a', rel + '.a.txt'))
        need[app] += len(live)
        done[app] += sum(1 for no, _s, _k in live if ans.get(no, '').strip())
    print('%-20s %8s %8s %6s' % ('目录', '已译单元', '应译单元', '进度'))
    for app in sorted(need, key=lambda a: -need[a]):
        print('%-20s %8d %8d %5.0f%%' % (app, done[app], need[app], 100.0 * done[app] / need[app]))
    td, tn = sum(done.values()), sum(need.values())
    print('%-20s %8d %8d %5.0f%%' % ('合计', td, tn, 100.0 * td / tn if tn else 100.0))
    return 0


def main():
    ap = argparse.ArgumentParser(description='帮助正文的翻译流水线（清点 / 抽单元 / 回填 / 核对 / 进度）')
    sub = ap.add_subparsers(dest='cmd', required=True)
    for name, help_ in (('inventory', '清点英文帮助页'), ('extract', '生成问题文件'), ('assemble', '回填译文'),
                        ('check', '门禁核对'), ('status', '翻译进度')):
        p = sub.add_parser(name, help=help_, description=help_)
        p.add_argument('--work', default=DEFAULT_WORK, help='问题文件与答文件所在目录（缺省 %(default)s）')
        if name == 'inventory':
            p.add_argument('--tree', default='', help='安装树前缀（如 staging/usr/kde1），给了就逐页对账')
        if name in ('extract', 'assemble'):
            p.add_argument('--page', action='append', default=[], help='只处理这个安装相对路径（可重复）')
        if name == 'assemble':
            p.add_argument('--dry-run', action='store_true', help='只校验答文件，不写页面')
        if name == 'check':
            p.add_argument('--strict', action='store_true', help='未豁免的疑似未翻译也算不通过')
    args = ap.parse_args()
    return globals()['cmd_' + args.cmd](args)


if __name__ == '__main__':
    sys.exit(main())
