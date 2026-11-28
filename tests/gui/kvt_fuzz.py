#!/usr/bin/env python3
# tests/gui/kvt_fuzz.py — 终端 kvt 的转义序列 / 畸形 UTF-8 模糊测试（仅 :95）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 往 kvt 里灌随机生成的字节流——合法与非法的 CSI/OSC/DCS 转义序列、超大参数、
# │        8 位 C1 控制码、随机控制字符、超长行、以及各种畸形 UTF-8（孤立续字节、过长编码、
# │        截断的多字节序列）——随后在同一个终端里发 reset（ESC c）、清屏、打印一行固定的
# │        中英混排文本（画面一）；再模拟用户键入一行命令，终端把它读进去后再次 reset、清屏、
# │        打印带这行内容的标记行（画面二）。两个画面都与「干净启动的 kvt 走同一流程」
# │        的画面逐像素比较。
# │ Why  : kvt 是基于 xvt 的自绘终端，转义序列解析与 UTF-8 解码都是本项目为 UTF-8 融合改写过的
# │        代码（目标 8）。1999 年的解析器面对恶意/畸形输入可能越界、死循环、把终端留在损坏的
# │        状态（字符集错位、属性残留），也可能把后续输出整个吞掉。期望输出无从给出，所以用
# │        「蜕变」思路：无论之前灌了什么，reset 之后同样的输入必须产生同样的画面；进程必须
# │        还活着；终端必须还能接收键盘输入。首个版本就靠这条不变量查出了 OSC 不认 ST 终止符、
# │        reset 后仍被吞输出、DECCOLM 把文字区缩小、滚动区外越界等缺陷。
# │ Who  : 维护者改动 kvt 的 screen.c / xsetup.c / command.c 之后运行。
# │ When : 沙箱会话已启动之后。
# │ Where: 虚拟屏 :95；每轮新开一个 kvt 窗口（标题 K1TFUZZ），结束后关闭。
# │ How  : 伪代码：
# │          生成语料（K1T_FUZZ_N 份，默认 24 份，每份约 16KB；随机种子固定，可复现）
# │          参考流程（不灌语料）→ 取画面一 ref1、画面二 ref2
# │          for 每份语料：
# │            kvt -e sh -c 'cat 语料; 画面一的命令序列; : > done1;
# │                           read x;   画面二的命令序列（打印 K1T-OK-$x）; : > done2; sleep'
# │            等 done1 出现（子进程确已把画面一的命令全部写进 pty）→ 轮询截图到画面稳定
# │              → 与 ref1 比较（屏蔽滚动条：语料灌满了回滚缓冲，滚动条滑块位置天然不同）
# │            模拟键入「echo 1234567890」回车 → 等 done2 → 画面稳定 → 与 ref2 比较
# │          断言：三步里进程始终存活；两个画面都与参考一致（差异像素占比 ≤ 0.5%）
# │          同步靠子进程落地的标记文件，不靠定时等待：kvt 处理语料要多久都能等到，
# │          超时（缺省 10 秒）才判失败并如实报告「卡在哪一步」。
# └────────────────────────────────────────────────────────────────────────────
import os
import random
import re
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import battery as B
from PIL import Image, ImageChops

PREFIX = os.environ.get('K1T_PREFIX', '/usr/kde1')
ROOTDIR = os.environ.get('K1T_ROOT', '/tmp/k1sim')
N = int(os.environ.get('K1T_FUZZ_N', '24'))
SEED = int(os.environ.get('K1T_FUZZ_SEED', '20261128'))
LIMIT_DIFF = 0.005
SETTLE_LIMIT = float(os.environ.get('K1T_FUZZ_SETTLE', '10'))   # 秒：等一个画面稳定的上限
SBAR_MASK = 20                                                  # 像素：条带右侧滚动条区域不参与比较
LINE = 'K1T-就绪-中文-ABCD 123'
TYPED = 'echo 1234567890'


def gen_corpus(rnd, size=16000):
    """一份语料：多种「成分」按权重随机拼接"""
    out = bytearray()
    comps = []
    comps += [lambda: b'\x1b[' + rnd.choice([b'', b'0', b'38;5;', b'38;2;1;2;3;', b'999999999;', b';;;', b'?' + str(rnd.randint(0, 9999)).encode()])
              + rnd.choice([b'm', b'H', b'J', b'K', b'A', b'B', b'C', b'D', b'S', b'T', b'h', b'l', b'@', b'P', b'M', b'L', b'X', b'a', b'b', b'g'])]
    comps += [lambda: b'\x1b]' + rnd.choice([b'0;', b'1;', b'2;', b'52;c;', b'8;;', b'10;?', b'4;']) + bytes(rnd.randint(32, 126) for _ in range(rnd.randint(0, 40))) + rnd.choice([b'\x07', b'\x1b\\', b''])]
    comps += [lambda: b'\x1bP' + bytes(rnd.randint(32, 126) for _ in range(rnd.randint(0, 30))) + rnd.choice([b'\x1b\\', b''])]
    comps += [lambda: b'\x1b' + bytes([rnd.choice(b'()#%*+-./=><78:DEHMNOPTXZ\\]^_`abcdefhi jklmnopqrstuvwxyz{|}~')])]
    comps += [lambda: bytes([rnd.randint(0x80, 0x9F)])]                                   # 8 位 C1
    comps += [lambda: bytes(rnd.randint(0x80, 0xBF) for _ in range(rnd.randint(1, 6)))]   # 孤立续字节
    comps += [lambda: bytes([0xC0 | rnd.randint(0x1C, 0x1F)]) ]                            # 非法前导字节
    comps += [lambda: '中文测试😀é'.encode('utf-8')[:rnd.randint(1, 8)]]                    # 截断的多字节序列
    comps += [lambda: bytes(rnd.randint(0, 31) for _ in range(rnd.randint(1, 8)))]        # 控制字符
    comps += [lambda: bytes(rnd.randint(32, 126) for _ in range(rnd.randint(1, 200)))]    # 普通文本
    comps += [lambda: '中文测试éß'.encode('utf-8') * rnd.randint(1, 20)]
    comps += [lambda: b'\r\n' * rnd.randint(1, 40), lambda: b'\t' * rnd.randint(1, 100), lambda: b'\x08' * rnd.randint(1, 50)]
    comps += [lambda: bytes([rnd.randint(0, 255) for _ in range(rnd.randint(1, 12))])]    # 完全随机
    while len(out) < size:
        out += rnd.choice(comps)()
    return bytes(out[:size])


def client_geometry(win):
    """客户区在屏幕上的位置与尺寸（xwininfo 的绝对坐标——不含窗口边框和标题栏）。
    不能用 xdotool getwindowgeometry：它给出的原点带着边框偏移，会把裁剪区域整体挪低 24 像素"""
    out = B.sh('xwininfo', '-id', win).stdout
    g = [re.search(r + r':\s+(-?\d+)', out) for r in (r'Absolute upper-left X', r'Absolute upper-left Y',
                                                        r'\bWidth', r'\bHeight')]
    return tuple(int(m.group(1)) for m in g)


def window_pid(win):
    """窗口的 _NET_WM_PID（没有该属性则 -1）。不能用 xdotool search --pid：它与 --onlyvisible
    --classname 合用时并不按进程号过滤，会把沙箱会话自带的终端窗口混进来"""
    out = B.sh('xprop', '-id', win, '_NET_WM_PID').stdout
    m = re.search(r'= (\d+)', out)
    return int(m.group(1)) if m else -1


def kill_leftovers():
    """清掉沙箱里遗留的测试终端（命令行带 K1T 的 kvt 实例）——它们会被误认成本轮的新窗口"""
    for pid in os.listdir('/proc'):
        if not pid.isdigit():
            continue
        try:
            if open('/proc/%s/comm' % pid).read().strip() != 'kvt':
                continue
            env = open('/proc/%s/environ' % pid, 'rb').read()
            cmd = open('/proc/%s/cmdline' % pid, 'rb').read()
        except OSError:
            continue
        if b'DISPLAY=:95' in env and b'K1T' in cmd:
            try:
                os.kill(int(pid), signal.SIGTERM)
            except OSError:
                pass
    time.sleep(0.5)


def strip_of(win, height=48):
    """窗口顶部条带（菜单栏 + 首行文字的上半部分）的图像"""
    x, y, w, h = client_geometry(win)
    B.shot('kvt_fuzz_shot')
    im = Image.open(os.path.join(B.S, 'kvt_fuzz_shot.png')).convert('RGB')
    return im.crop((x, y, x + w, y + height))


def wait_done(marker, limit=SETTLE_LIMIT):
    """等子进程落地的完成标记出现；超时返回 False"""
    t0 = time.time()
    while time.time() - t0 < limit:
        if os.path.exists(marker):
            return True
        time.sleep(0.05)
    return False


def settle(win, target=None, limit=SETTLE_LIMIT):
    """等画面稳定：target 给定时，一旦与它一致（差异 ≤ LIMIT_DIFF）立即返回；
    否则等连续三次截图相同。返回 (条带, 已与目标一致?, 耗时秒)"""
    t0 = time.time()
    last = None
    same = 0
    while True:
        im = strip_of(win)
        if target is not None and im.size == target.size and diff_ratio(im, target) <= LIMIT_DIFF:
            return im, True, time.time() - t0
        same = same + 1 if (last is not None and ImageChops.difference(im, last).getbbox() is None) else 0
        if same >= 2:
            return im, False, time.time() - t0
        if time.time() - t0 > limit:
            return im, False, time.time() - t0
        last = im
        time.sleep(0.15)


def diff_ratio(a, b):
    """两条带的差异像素占比（右侧滚动条区域不参与）"""
    w = min(a.size[0], b.size[0]) - SBAR_MASK
    h = min(a.size[1], b.size[1])
    d = ImageChops.difference(a.crop((0, 0, w, h)), b.crop((0, 0, w, h))).convert('L').point(lambda v: 255 if v > 24 else 0)
    return sum(1 for v in d.getdata() if v) / float(w * h)


def launch(name, corpus):
    """开一个 kvt 跑完整流程，返回 (进程, 完成标记 1, 完成标记 2)。corpus 为 None 即参考流程"""
    tag = 'ref' if corpus is None else os.path.basename(corpus).replace('.bin', '')
    d1 = os.path.join(ROOTDIR, 'fuzz', 'done_%s_1' % tag)
    d2 = os.path.join(ROOTDIR, 'fuzz', 'done_%s_2' % tag)
    for d in (d1, d2):
        if os.path.exists(d):
            os.unlink(d)
    # 画面一：reset → 清屏 → 固定行 → 多打两个换行把光标移出比对条带（光标闪烁会让比对抖动）
    step1 = "printf '\\033c'; clear; printf '%s\\n\\n\\n'" % LINE
    step2 = "printf '\\033c'; clear; printf 'K1T-OK-%s\\n' \"$x\""       # 画面二：标记行
    # 关掉行规程回显：语料里的查询序列（DA 等）会让终端往 pty 回应答，行规程会把应答回显到屏幕上，
    # 而回显由内核异步送达，可能晚于其后的 clear 才落地——那是 tty 的行为，不是终端的缺陷
    # （真实程序发查询前都会先关回显）。键入前再把滞留在输入队列里的应答排空，免得混进 read 读到的那一行
    drain = "stty -icanon min 0 time 1; dd bs=4096 count=1 >/dev/null 2>&1; stty icanon min 1 time 0"
    if corpus:
        cmd = ("stty -echo; cat '%s'; %s; : > '%s'; %s; IFS= read -r x; %s; : > '%s'; sleep 300"
               % (corpus, step1, d1, drain, step2, d2))
    else:
        cmd = ("stty -echo; cat /dev/null; %s; : > '%s'; %s; IFS= read -r x; %s; : > '%s'; sleep 300"
               % (step1, d1, drain, step2, d2))
    p = subprocess.Popen([os.path.join(HERE, 'run.sh'), os.path.join(PREFIX, 'bin', 'kvt'), '-T', name, '-e',
                          'sh', '-c', cmd], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                         start_new_session=True, env=dict(os.environ, K1T_PREFIX=PREFIX))
    return p, d1, d2


def find_window(p, before):
    """找到本进程自己建的窗口：按 _NET_WM_PID 核对（只按类名差集会把会话自带的终端或
    上一轮遗留的窗口当成本轮的新窗口）。等窗口几何稳定后返回窗口号，超时 None"""
    win = None
    for i in range(60):
        time.sleep(0.2)
        cur = set(B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kvt').stdout.split())
        for w in cur - before:
            if window_pid(w) == p.pid:
                win = w
                break
        if win:
            break
    if win is None:
        return None
    # 等窗口几何稳定：kvt 映射后还会按字体自适应改窗口尺寸，期间量到的几何会让裁剪区错位
    last = None
    same = 0
    for i in range(32):
        g = client_geometry(win)
        same = same + 1 if g == last else 0
        if same >= 3:
            break
        last = g
        time.sleep(0.25)
    return win


def close(p):
    try:
        os.killpg(p.pid, signal.SIGTERM)
    except Exception:
        pass
    time.sleep(0.3)
    try:
        os.killpg(p.pid, signal.SIGKILL)
    except Exception:
        pass


def run_flow(name, corpus, want1=None, want2=None):
    """跑一遍完整流程。返回 (结果字典)：p1/p2 两个条带、ok1/ok2、alive、note。
    want1/want2 给定（参考画面）时，画面一只在稳定后比较；画面二在键入之后比较"""
    p, d1, d2 = launch(name, corpus)
    before = set(B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kvt').stdout.split())
    win = find_window(p, before)
    res = dict(p=None, p1=None, p2=None, ok1=False, ok2=False, alive=False, note='', t1=0.0, t2=0.0)
    if win is None:
        res['note'] = '窗口没有出现'
        close(p)
        return res
    res['p'] = p
    res['win'] = win
    if not wait_done(d1):
        res['note'] = '画面一：子进程 %.0f 秒内没有走到完成标记（输出被吞或终端卡死）' % SETTLE_LIMIT
        res['alive'] = p.poll() is None
        close(p)
        return res
    # 画面一：等稳定；有参考就直接等到与参考一致
    im1, ok1, t1 = settle(win, want1)
    res['p1'], res['ok1'], res['t1'] = im1, ok1, t1
    if want1 is not None and im1.size != want1.size:
        res['note'] = '窗口尺寸变了 %s（参考 %s）' % (im1.size, want1.size)
        close(p)
        return res
    # 键入一行命令：指针进窗口（焦点跟随鼠标）→ 键入 → 回车
    x, y, w, h = client_geometry(win)
    B.mv(x + w // 2, y + h // 2, 0.15)
    B.sh('xdotool', 'windowfocus', '--sync', win)
    B.sh('xdotool', 'type', '--delay', '5', TYPED)
    B.sh('xdotool', 'key', 'Return')
    if not wait_done(d2):
        res['note'] = '画面二：键入后子进程 %.0f 秒内没有读到这一行（终端不再响应输入）' % SETTLE_LIMIT
        res['alive'] = p.poll() is None
        close(p)
        return res
    im2, ok2, t2 = settle(win, want2)
    res['p2'], res['ok2'], res['t2'] = im2, ok2, t2
    res['alive'] = p.poll() is None
    close(p)
    return res


def main():
    B.sync_screen()
    kill_leftovers()
    rnd = random.Random(SEED)
    corpus_dir = os.path.join(ROOTDIR, 'fuzz')
    os.makedirs(corpus_dir, exist_ok=True)
    for i in range(N):
        open(os.path.join(corpus_dir, 'corpus_%02d.bin' % i), 'wb').write(gen_corpus(rnd))
    print('== kvt 模糊测试：%d 份语料，每份约 16KB（种子 %d）' % (N, SEED))
    # 参考画面：不灌语料走同一流程
    ref = run_flow('K1TREF', None)
    if ref['p1'] is None or not ref['alive']:
        print('   参考流程没走通：%s' % (ref['note'] or '进程中途退出'))
        return 2
    ref['p1'].save(os.path.join(B.S, 'kvt_fuzz_ref1.png'))
    ref['p2'].save(os.path.join(B.S, 'kvt_fuzz_ref2.png'))
    crashes = 0; mismatches = 0; deaf = 0
    slowest1 = slowest2 = 0.0
    for i in range(N):
        f = os.path.join(corpus_dir, 'corpus_%02d.bin' % i)
        r = run_flow('K1TFUZZ', f, ref['p1'], ref['p2'])
        if r['p'] is None:
            crashes += 1; print('   #%02d %s' % (i, r['note'])); continue
        if not r['alive']:
            crashes += 1; print('   #%02d 进程已退出，退出码 %s' % (i, r['p'].returncode)); continue
        if r['p2'] is None:
            if '画面二' in r['note']:
                deaf += 1
            else:
                mismatches += 1
            print('   #%02d %s' % (i, r['note']))
            continue
        slowest1 = max(slowest1, r['t1']); slowest2 = max(slowest2, r['t2'])
        bad = False
        if not r['ok1']:
            mismatches += 1; bad = True
            r['p1'].save(os.path.join(B.S, 'kvt_fuzz_bad_%02d_1.png' % i))
            print('   #%02d reset 后画面与参考不一致：差异 %.2f%%' % (i, diff_ratio(r['p1'], ref['p1']) * 100))
        if not r['ok2']:
            deaf += 1; bad = True
            r['p2'].save(os.path.join(B.S, 'kvt_fuzz_bad_%02d_2.png' % i))
            print('   #%02d 键入一行后的画面与参考不一致：差异 %.2f%%（终端没有正确收到/处理输入）' % (
                i, diff_ratio(r['p2'], ref['p2']) * 100))
        if bad:
            # 落盘失败语料，便于单份复现
            import shutil
            shutil.copy(f, os.path.join(corpus_dir, 'fail_%02d.bin' % i))
    print('   崩溃 %d，reset 后画面不一致 %d，键入后画面不一致 %d（共 %d 份）' % (crashes, mismatches, deaf, N))
    if N:
        print('   画面稳定最慢：reset 后 %.2f 秒，键入后 %.2f 秒' % (slowest1, slowest2))
    ok = crashes == 0 and mismatches == 0 and deaf == 0
    print('\n== 模糊测试：%s' % ('通过' if ok else '失败'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
