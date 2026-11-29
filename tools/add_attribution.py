#!/usr/bin/env python3
# tools/add_attribution.py — 给本次修改过的源文件补署名头（章程 §6.3 / §6.4 的落地工具）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 对给定的一批源文件，没有本项目署名头的按章程模板补上三行；已有旧型号署名、这次又改过的，
# │          在旧署名块后面再追加一个新型号的块（旧标注原样保留，不追溯改写）。
# │ Why  : AGENTS.md 要求对源码的实质性修改在文件头部原有声明之后追加标注，新增文件在文件头注明编写型号；
# │          一次改动几十个文件时手工加既费时又容易漏，位置也不统一。
# │ Who  : 在本仓库工作的代理与维护者；改完代码、提交之前运行。
# │ When : 任何一批源码修改之后；可重复运行（已有本型号署名的文件不会被重复追加）。
# │ Where: 只动命令行给出的文件。C/C++ 源文件的插入位置 = 文件里第一条预处理指令（#include/#if/#define……）
# │          之前，没有预处理指令的放在开头的说明注释块之后；统一用 // 风格（C99/GNU C 与 C++ 都接受）。
# │          CMake 文件（CMakeLists.txt / *.cmake）用 # 风格，插在文件第一行。
# │ How  : 伪代码——
# │          1. 文件里已有「Modifications written with <本型号>」→ 跳过
# │          2. 文件里有「Modifications written with <别的型号>」→ 在那一块（型号行 + 其后同前缀的说明行）
# │             之后插入本型号的块
# │          3. CMake 文件 → 插到文件最前面
# │          4. 其余：逐行找到第一条以 # 开头的预处理指令行（跳过位于 /* … */ 块注释内部的行），
# │             在它前面插入（与前一行之间留一个空行）；整份文件没有预处理指令 → 跳过开头的说明注释块后插入
# │          5. 按字节读写，不改变文件编码；只处理 .c/.cc/.cpp/.C/.h/.H 与 CMakeLists.txt/*.cmake，其它不碰
# 用法：git diff --name-only -- '*.cpp' '*.C' '*.c' '*.h' | python3 tools/add_attribution.py [--model GLM-5.4]
#       python3 tools/add_attribution.py [--model GLM-5.4] <文件>…
import os, re, sys

args = sys.argv[1:]
model = 'GLM-5.4'
files = []
while args:
    a = args.pop(0)
    if a == '--model':
        model = args.pop(0)
    else:
        files.append(a)
if not files and not sys.stdin.isatty():
    files = [l.strip() for l in sys.stdin if l.strip()]

MARK = re.compile(rb'Modifications written with (\S+) \(Z\.ai\)')
SRCS = ('.c', '.cc', '.cpp', '.C', '.h', '.H')
n_add = n_app = n_skip = 0
for p in files:
    is_cmake = os.path.basename(p) == 'CMakeLists.txt' or p.endswith('.cmake')
    if not (p.endswith(SRCS) or is_cmake) or not os.path.isfile(p):
        continue
    data = open(p, 'rb').read()
    marks = MARK.findall(data)
    if model.encode() in marks:
        n_skip += 1
        continue
    pre = b'#' if is_cmake else b'//'
    block = (pre + b'   Modified for the KDE1 Revival Project, 2026\n'
             + pre + b'   Maintainer: <\xe7\xbb\xb4\xe6\x8a\xa4\xe8\x80\x85\xe5\xa7\x93\xe5\x90\x8d> <\xe9\x82\xae\xe7\xae\xb1>\n'
             + pre + b'   Modifications written with ' + model.encode() + b' (Z.ai)\n')
    ins = block.rstrip(b'\n').split(b'\n')
    lines = data.split(b'\n')
    if marks:                                     # 已有别的型号的署名块：接在它那一块之后
        idx = max(i for i, l in enumerate(lines) if MARK.search(l))
        while idx + 1 < len(lines) and lines[idx + 1].startswith(pre + b'   '):
            idx += 1
        lines[idx + 1:idx + 1] = ins
        n_app += 1
    elif is_cmake:                                # CMake 文件：放最前面
        lines[0:0] = ins
        n_add += 1
    else:
        in_block = False
        at = None
        for i, l in enumerate(lines):
            s = l.strip()
            if in_block:
                if b'*/' in s:
                    in_block = False
                continue
            if s.startswith(b'/*') and b'*/' not in s:
                in_block = True
                continue
            if s.startswith(b'#'):
                at = i
                break
        if at is None:
            at = 0
            while at < len(lines) and (lines[at].strip() == b'' or lines[at].lstrip().startswith((b'/*', b'*', b'//'))):
                at += 1
        if at > 0 and lines[at - 1].strip() != b'':
            ins = [b''] + ins
        lines[at:at] = ins
        n_add += 1
    open(p, 'wb').write(b'\n'.join(lines))
    print(p)
print('新增署名头 %d 个，在旧署名后追加 %d 个，已有本型号署名跳过 %d 个（型号 %s）' % (n_add, n_app, n_skip, model))
