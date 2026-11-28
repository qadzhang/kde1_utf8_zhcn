#!/usr/bin/env python3
# tests/gui/differential.py — 差分测试：同一组交互在「会话合成器开 / 关」两条渲染路径下结果必须一致
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 先后以 K1T_COMPOSITOR=1（kcompmgr 合成）与 0（X 服务器经典重绘）各启动一次沙箱会话，
# │        在两种模式下跑同一批不变量断言（残影=0、窗口可拖动开关、截图工具各模式可用），
# │        并把两种模式下 kspectacle 全屏截图的结果逐像素比较（屏蔽时钟区）。
# │ Why  : 合成器是绕开真机「桌面不刷新」的关键，但它必须对上层的程序透明——用户看不到
# │        区别，程序（截屏、录屏、自动化）取到的画面也不该有区别。两条路径各自「看着对」
# │        不等于「一样对」；用同一组断言与同一份画面互相印证，不依赖任何期望输出。
# │ Who  : 维护者改动合成器、TQt 补丁（004/006/007 均与重绘路径有关）或 kwm 之后运行。
# │ When : 发版前；会话仍在运行时不要跑（本脚本会重启沙箱会话）。
# │ Where: 虚拟屏 :95；由本脚本自行启停沙箱。
# │ How  : 伪代码：
# │          for 模式 in (合成器开, 合成器关)：
# │            以该模式重启沙箱 → 跑 regression.py 的 residue/kspectacle_cli 子集 → 记录结果
# │            kspectacle -b -n -f 截一张全屏 → 记录
# │          断言：两种模式断言全部通过；两张全屏图屏蔽时钟区后差异像素占比 < 1%
# └────────────────────────────────────────────────────────────────────────────
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import battery as B
from PIL import Image, ImageChops, ImageDraw

PREFIX = os.environ.get('K1T_PREFIX', '/usr/kde1')
SUBSET = os.environ.get('K1T_DIFF_SUBSET', 'residue,kspectacle_cli')


def session(compositor, action='start'):
    env = dict(os.environ, K1T_COMPOSITOR=str(compositor), K1T_PREFIX=PREFIX, K1T_STATS='4')
    subprocess.run([os.path.join(HERE, 'sim.sh'), 'stop'], env=env, capture_output=True)
    if action != 'start':
        return
    subprocess.run([os.path.join(HERE, 'sim.sh'), 'start', '1920x992', 'xfce'], env=env, check=True,
                   capture_output=True)
    time.sleep(7)


def run_subset(compositor):
    env = dict(os.environ, K1T_COMPOSITOR=str(compositor), K1T_PREFIX=PREFIX)
    r = subprocess.run([sys.executable, os.path.join(HERE, 'regression.py'), '--only', SUBSET],
                       env=env, capture_output=True, text=True, timeout=900)
    # 回归电池的汇总行是「== KDE1 回归电池: N/M 通过…」；解析不到按 0/0 计（下面会判失败）
    m = re.search(r'(\d+)/(\d+) 通过', r.stdout)
    fails = re.findall(r'^\s+FAIL\s+(.*)$', r.stdout, re.M)
    return (int(m.group(1)), int(m.group(2))) if m else (0, 0), fails


def full_shot(name):
    out = os.path.join(B.S, name + '.png')
    B.sync_screen()
    B.mv(B.W - 60, B.H // 2, 0.1)
    subprocess.run([os.path.join(HERE, 'run.sh'), os.path.join(PREFIX, 'bin', 'kspectacle'),
                    '-b', '-n', '-f', '-o', out],
                   env=dict(os.environ, K1T_PREFIX=PREFIX), capture_output=True, timeout=20)
    time.sleep(0.5)
    return out


def main():
    results = {}
    shots = {}
    ok_all = True
    for comp in (1, 0):
        print('== 会话合成器%s' % ('开' if comp else '关'), flush=True)
        session(comp)
        (p, t), fails = run_subset(comp)
        results[comp] = (p, t, fails)
        print('   不变量断言 %d/%d 通过%s' % (p, t, '' if p == t else '：' + '; '.join(fails)[:300]), flush=True)
        ok_all = ok_all and p == t and t > 0
        shots[comp] = full_shot('diff_comp%d' % comp)
    session(1)                       # 收尾：恢复为合成器开启的常规沙箱
    # 两种模式下的全屏画面：屏蔽时钟/托盘区后逐像素比较
    a = Image.open(shots[1]).convert('RGB')
    b = Image.open(shots[0]).convert('RGB')
    if a.size != b.size:
        print('   两张全屏图尺寸不同：%s vs %s' % (a.size, b.size))
        ok_all = False
        ratio = 1.0
    else:
        d = ImageChops.difference(a, b).convert('L').point(lambda v: 255 if v > 24 else 0)
        dr = ImageDraw.Draw(d)
        dr.rectangle((B.W - 140, B.H - 45, B.W - 1, B.H - 1), fill=0)     # 时钟
        dr.rectangle((B.W - 200, B.H - 45, B.W - 1, B.H - 1), fill=0)     # 托盘图标（可能闪烁）
        n = sum(1 for v in d.getdata() if v)
        ratio = 100.0 * n / (a.size[0] * a.size[1])
        print('   全屏画面差异像素占比 %.3f%%' % ratio)
        if n:
            d.save(os.path.join(B.S, 'diff_comp_diff.png'))
        ok_all = ok_all and ratio < 1.0
    print('\n== 差分结论：%s' % ('通过' if ok_all else '失败'))
    return 0 if ok_all else 1


if __name__ == '__main__':
    sys.exit(main())
