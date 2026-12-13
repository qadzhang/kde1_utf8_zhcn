#!/usr/bin/env python3
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# tour.py — 界面巡检：逐个启动程序、截下它的窗口、拼成缩略图总览
#
# ┌─ What : 对命令行列出的每个程序：拷一份沙箱 HOME 当它私有的 HOME → 经 run.sh 启动 → 等几秒 → 把它名下
# │          每个不小于 60×60 的可见窗口截成图 → 收掉；最后拼成每张 8 格的总览图，stderr 另存日志。
# │          程序名后面可以带启动参数（`kwrite1|/路径/文件.txt`）
# │  Why  : 「不崩、能打开文件」的用例抓不到画面上的毛病——视图没显示、工具栏是一片黑块、标题被压住、
# │          状态栏整行方框。2026-12 就是这样逐个截图才查出画图程序没有画布、三百多个图标没装、
# │          四川省斗的状态栏是乱码……每一处都是看了才知道。巡检靠人看图，总览图一张放八个程序，
# │          四五十个程序翻六七张图就看完了
# │  Who  : 维护者与代理；只读被测安装树，不碰用户的 HOME（每个程序各用一份沙箱 HOME 的副本）
# │  When : 新纳入一批程序、动了字体与布局底座（TQt 补丁、kdelibs 的窗口部件）之后；需要沙箱会话已启动
# │  Where: tests/gui/tour.py；截图、总览与日志写到 $K1T_ROOT/tour/
# │  How  : 伪代码：对每个程序——拷 HOME 副本 → run.sh env HOME=副本 程序 [参数]（stderr 进日志）→ 等 →
# │          xdotool 按窗口类名列出可见窗口、量掉太小的（图标窗、提示）→ import 逐个截 → 结束进程组 →
# │          程序已自己退出的记下退出码 → 全部跑完后拼总览（每格 470×400，等比缩小，至多放大两倍）
# 用法：K1T_PREFIX=<安装前缀> python3 tests/gui/tour.py kcalc1 kedit "kwrite1|/tmp/示例.txt" …
#       只要按已有的截图重新拼总览（不重新启动程序）：K1_TOUR_COMPOSE=1 python3 tests/gui/tour.py <程序名…>
import os
import re
import shutil
import signal
import subprocess
import sys
import time

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
PREFIX = os.environ.get('K1T_PREFIX', '/usr/kde1')
ROOT = os.environ.get('K1T_ROOT', '/tmp/k1sim')          # 沙箱根（HOME 副本在里面）
OUT = os.path.join(ROOT, 'tour')
SHOTS = os.path.join(OUT, 'shots')
ENV = dict(os.environ, DISPLAY=':95', K1T_PREFIX=PREFIX)
PER_SHEET, COLS, CELL_W, CELL_H = 8, 4, 470, 400


def sh(*args, timeout=20):
    return subprocess.run(args, capture_output=True, text=True, env=ENV, timeout=timeout).stdout


def windows(app):
    """程序名下不小于 60×60 的可见窗口：[(窗口号, 宽, 高)]"""
    out = []
    for v in sh('xdotool', 'search', '--onlyvisible', '--classname', app).split():
        m = re.search(r'Width:\s+(\d+).*?Height:\s+(\d+)', sh('xwininfo', '-id', v), re.S)
        if m and int(m.group(1)) >= 60 and int(m.group(2)) >= 60:
            out.append((v, int(m.group(1)), int(m.group(2))))
    return out


def tour(app, args, wait=3.0):
    """启动一个程序、截它的窗口、收掉。返回 ([截图路径…], 退出码或 None)"""
    home = os.path.join(OUT, 'homes', app)
    shutil.rmtree(home, ignore_errors=True)
    shutil.copytree(os.path.join(ROOT, 'home'), home, symlinks=True)
    os.makedirs(os.path.join(OUT, 'log'), exist_ok=True)
    log = open(os.path.join(OUT, 'log', app + '.log'), 'w')
    cmd = [os.path.join(HERE, 'run.sh'), '/usr/bin/env', 'HOME=' + home, os.path.join(PREFIX, 'bin', app)] + list(args)
    p = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, env=ENV, start_new_session=True, cwd=home)
    time.sleep(wait)
    shots = []
    for i, (v, _w, _h) in enumerate(windows(app)):
        path = os.path.join(SHOTS, '%s_%d.png' % (app, i))
        subprocess.run(['import', '-window', v, path], env=ENV, capture_output=True, timeout=20)
        if os.path.exists(path):
            shots.append(path)
    rc = p.poll()
    for sig in (signal.SIGTERM, signal.SIGKILL):
        try: os.killpg(p.pid, sig)
        except OSError: pass
        time.sleep(0.4)
    p.wait()
    log.close()
    shutil.rmtree(home, ignore_errors=True)
    return shots, rc


def sheets(items):
    """拼总览。items: [(标签, 图片路径或 None)]；返回张数"""
    fontfile = sh('fc-match', '-f', '%{file}', 'Noto Sans CJK SC').strip() or None
    font = ImageFont.truetype(fontfile, 18) if fontfile else ImageFont.load_default()
    n = 0
    for start in range(0, len(items), PER_SHEET):
        chunk = items[start:start + PER_SHEET]
        rows = (len(chunk) + COLS - 1) // COLS
        sheet = Image.new('RGB', (COLS * CELL_W, rows * CELL_H), (40, 40, 40))
        draw = ImageDraw.Draw(sheet)
        for i, (label, path) in enumerate(chunk):
            cx, cy = (i % COLS) * CELL_W, (i // COLS) * CELL_H
            draw.text((cx + 8, cy + 2), label, fill=(255, 255, 0), font=font)
            if not path:
                draw.text((cx + 8, cy + 30), '没有截到窗口', fill=(255, 80, 80), font=font)
                continue
            im = Image.open(path).convert('RGB')
            k = min((CELL_W - 12) / im.width, (CELL_H - 28) / im.height, 2.0)
            im = im.resize((max(1, int(im.width * k)), max(1, int(im.height * k))), Image.LANCZOS)
            sheet.paste(im, (cx + 6, cy + 24))
        n += 1
        sheet.save(os.path.join(OUT, 'sheet_%d.png' % n))
    return n


def main():
    if not os.path.isdir(os.path.join(ROOT, 'home')):
        print('tour.py：找不到沙箱的 HOME 副本 %s（先 tests/gui/sim.sh start）' % os.path.join(ROOT, 'home'), file=sys.stderr)
        return 2
    os.makedirs(SHOTS, exist_ok=True)
    plan = [a.split('|') for a in sys.argv[1:]]
    items = []
    if os.environ.get('K1_TOUR_COMPOSE'):
        for spec in plan:                                   # 只按已有的截图重拼总览
            app = spec[0]
            got = sorted(f for f in os.listdir(SHOTS) if f.startswith(app + '_') and f[len(app) + 1:-4].isdigit())
            if not got:
                items.append((app + '：没有截到窗口', None))
            items += [(app if i == 0 else '%s 窗口 %d' % (app, i + 1), os.path.join(SHOTS, f)) for i, f in enumerate(got[:3])]
    else:
        for spec in plan:
            app, args = spec[0], spec[1:]
            t0 = time.time()
            try:
                shots, rc = tour(app, args)
            except Exception as e:                          # 启动失败也要接着看下一个
                shots, rc = [], '异常 %r' % (e,)
            tag = '%s（%d 个窗口，%.0f 秒%s）' % (app, len(shots), time.time() - t0, '' if rc is None else '，已退出 rc=%s' % rc)
            print(tag, flush=True)
            if not shots:
                items.append((tag, None))
            items += [(tag if i == 0 else '%s 窗口 %d' % (app, i + 1), path) for i, path in enumerate(shots[:3])]
    print('总览 %d 张，在 %s' % (sheets(items), OUT), flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
