#!/usr/bin/env python3
# tests/static/i18n_coverage.py — 界面翻译覆盖率门禁（仅读源码与译文，不运行程序）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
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
# │          1. 对每个源文件单独跑 xgettext（--from-code=latin1：历史源文件是 Latin-1，
# │             高位字节按 Latin-1 解成码点再输出为 UTF-8——与 KLocale::translate 查找前的
# │             转码规则一致），得到该文件的 msgid 集合
# │          2. 源文件 → 程序目录（域）：与各 .pot 的 msgid 集合求重合，取重合最多者；
# │             没有重合的文件、以及屏幕保护程序各模块，运行时直接回落到 kde 目录
# │          3. 已覆盖 = 该域的 zh_CN 译文里有这个 msgid，或 kde 回退目录（kdelibs/po/
# │             zh_CN.UTF-8.po）里有——这正是 KLocale 的查找链：程序目录 → 去掉结尾 1 的
# │             原名 → kde
# │          4. 未覆盖 − 已甄别的豁免项（known_issues_i18n.txt，每项带理由）= 失败清单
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
                 '--no-location', '--from-code=latin1', '--no-wrap']
ESC = {'n': '\n', 't': '\t', 'r': '\r', '"': '"', '\\': '\\', "'": "'", '0': '\0'}


def unesc(s):
    return re.sub(r'\\(.)', lambda m: ESC.get(m.group(1), m.group(1)), s)


def po_msgids(text, need_translation):
    """po/pot 文本 → {msgid}；need_translation 为真时只取译文非空的条目"""
    res = set()
    cur = None
    tr = None
    mode = None
    for line in text.split('\n'):
        if line.startswith('#'):
            continue
        if line.startswith('msgid '):
            cur = line[7:-1]
            tr = ''
            mode = 0
        elif line.startswith('msgstr ') and cur is not None:
            tr = line[8:-1]
            mode = 1
        elif line.startswith('"') and cur is not None:
            if mode == 0:
                cur += line[1:-1]
            else:
                tr += line[1:-1]
        elif line.strip() == '' and cur is not None:
            if cur and (not need_translation or tr):
                res.add(unesc(cur))
            cur = None
    if cur and (not need_translation or tr):
        res.add(unesc(cur))
    return res


def read_text(path):
    return open(path, 'rb').read().decode('utf-8', 'surrogateescape')


def file_msgids(path):
    r = subprocess.run(['xgettext', '-o', '-'] + XGETTEXT_ARGS + [path], capture_output=True)
    if r.returncode not in (0, 1):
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
            known[unesc(key.strip())] = reason.strip()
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
    new = [x for x in missing if x[2].strip() not in known]
    total = sum(len(v) for v in file_ids.values())
    print('源码文件 %d 个，送交翻译的字符串 %d 条（含跨文件重复）；缺 zh_CN 译文 %d 条（已甄别豁免 %d，未豁免 %d）'
          % (len(file_ids), total, len(missing), len(missing) - len(new), len(new)))
    for m, d, s, where in new:
        print('  [%s/%s] %s' % (m, d, s.replace('\n', '\\n')[:140]))
        print('      来自 %s' % where)
    if '--list-known' in sys.argv:
        for x in missing:
            if x[2].strip() in known:
                print('  已豁免 [%s/%s] %s  —— %s' % (x[0], x[1], x[2].replace('\n', '\\n')[:90], known[x[2].strip()]))
    return 1 if new else 0


if __name__ == '__main__':
    sys.exit(main())
