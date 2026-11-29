#!/usr/bin/env python3
# tests/gui/latency.py — 交互延迟基准门禁（仅 :95）：从「输入」到「画面上看得见」的时间
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
# Modifications written with GLM-5.4 (Z.ai)（2026-11-29：像素探针改为握手就位，不再靠固定 60 毫秒）
#
# ┌─ What : 对三个最基本的交互计时——K 菜单弹出、桌面右键菜单弹出、程序窗口出现——
# │        每个都量两个时刻：① 窗口被映射（xdotool 轮询可见窗口数）② 画面上真的出现了
# │        （像素探针轮询交互将出现位置上的那一点），以 ② 为「用户看到」的延迟。
# │        任何一项的中位数超过上限即失败。
# │ Why  : 用户在真机上反馈过「刷新好慢，菜单点击啥的都要过一会才出来」。合成器的每帧耗时
# │        统计（regression.py 的 t_compositor）只说明合成本身快不快，不说明「点了到看见」
# │        之间的整条链路（面板响应 → 弹出窗映射 → 画内容 → 合成上屏）快不快；这条链路上
# │        任何一环退化（事件被节流、暴露重填延迟、绘制被合并掉）只有端到端计时能发现。
# │        没有期望输出可比对，属于性能基准类测试：断言的是「不超过上限」这个不变量。
# │ Who  : 维护者改动合成器、kpanel、kwm、TQt 事件/绘制路径之后运行；发版前运行。
# │ When : 沙箱会话已启动（sim.sh start）之后；虚拟屏上没有别的窗口与弹出菜单。
# │ Where: 虚拟屏 :95。像素由 xprobe.c（Xlib，取根窗 1×1）在独立进程里轮询——不能用
# │        ImageMagick 的 import：它截屏时抓住 X 服务器（实测轮询期间其它客户端的往返
# │        从 20 毫秒涨到 170 毫秒），会把被测程序的绘制饿住，量出来的延迟是观测者效应
# │        （本脚本的首版本就是这样误报的）。窗口映射由 xdotool 轮询（约 10 毫秒一次，
# │        不抓服务器）。时钟统一用 CLOCK_MONOTONIC：探针与测试进程在同一台机器上，
# │        探针报告自己的启动时刻，两边相减即得延迟。
# │        上限（菜单 400 毫秒、程序窗口 2500 毫秒）留有余量：程序窗口量的是「启动 → 画面」，
# │        含进程启动、字体打开、KApplication 初始化本身，所以上限宽；目的是拦住「过一会才出来」
# │        这种量级的退化，不是做毫秒级调优；调优请看合成器统计行。
# │ How  : 伪代码（每个交互）：
# │            记下基准：可见的同类窗口数 n0
# │            启动探针 xprobe wait，等它的握手行 ready <t0>（读到起始像素后才打印）——就位才发输入
# │            发出输入，t_click = 现在
# │            轮询直到窗口数 > n0 → t_map
# │            探针报告「启动时刻 + 到像素改变的毫秒数」→ 换算成 t_paint（用户看到）；
# │              变化早于点击（差值为负）说明探针看到的是别的画面变化，这一测量作废；
# │              探针启动时刻晚于点击同样作废
# │            收尾（Esc / 关窗），等画面恢复
# └────────────────────────────────────────────────────────────────────────────
import os
import select
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import battery as B

PREFIX = os.environ.get('K1T_PREFIX', '/usr/kde1')
ROOTDIR = os.environ.get('K1T_ROOT', '/tmp/k1sim')
XPROBE = os.path.join(ROOTDIR, 'tools', 'xprobe')
LIMIT_MENU = 0.40             # 秒：菜单从点击到画面出现
LIMIT_WIN = 2.5               # 秒：程序从启动到窗口画面出现（含进程启动本身，所以上限宽）
REPEAT = int(os.environ.get('K1T_LAT_REPEAT', '5'))


def now():
    return time.clock_gettime(time.CLOCK_MONOTONIC)


def ensure_xprobe():
    """现场编译像素探针（源码 tests/gui/xprobe.c）；已编译且不旧于源码则直接用"""
    src = os.path.join(HERE, 'xprobe.c')
    if os.path.exists(XPROBE) and os.path.getmtime(XPROBE) >= os.path.getmtime(src):
        return True
    os.makedirs(os.path.dirname(XPROBE), exist_ok=True)
    r = subprocess.run(['gcc', '-O2', '-Wall', '-o', XPROBE, src, '-lX11'], capture_output=True)
    return r.returncode == 0


def visible(classname):
    """当前可见的该类名窗口数"""
    r = B.sh('xdotool', 'search', '--onlyvisible', '--classname', classname)
    return len(r.stdout.split())


def wait_count(classname, n0, t0, limit, more=True):
    """等到可见窗口数大于 n0（more）或回到 n0（否）；返回自 t0 起的秒数，超时 None"""
    while now() - t0 < limit:
        n = visible(classname)
        if (n > n0) if more else (n == n0):
            return now() - t0
    return None


def start_probe(x, y, timeout_ms, ready_limit=3.0):
    """启动像素探针并等它就位（连上显示、读到起始像素），返回 (进程, 探针启动时刻 t0)；就位失败返回 (None, None)。
    ┌─ What : 读到探针的握手行「ready <t0>」才返回——t0 是探针读到起始像素的 CLOCK_MONOTONIC 毫秒时刻
    │  Why  : [KDE1 Revival 2026-11] 以前只睡固定的 60 毫秒就当探针就位、接着发输入。机器繁忙时探针可能在
    │         点击之后才读到起始像素：菜单已画出则「没有变化」→ 超时 → 该样本 None → 整项 FAIL（误报）；
    │         恰在画到一半时启动则测得偏小（误判通过）。握手让「探针先于输入就位」成为事实而不是假设
    │  When : 每次测量前；How  : 伪代码：Popen 探针 → select 等 stdout 可读（至多 ready_limit 秒）→ 读一行，
    │         形如「ready <整数>」→ 返回 (进程, 整数/1000)；进程提前退出 / 超时 / 格式不对 → (None, None)
    └────────────────────────────────────────────────────────────────────────"""
    pr = subprocess.Popen([XPROBE, 'wait', str(x), str(y), str(timeout_ms)],
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
    deadline = now() + ready_limit
    line = None
    while now() < deadline:
        r, _, _ = select.select([pr.stdout], [], [], 0.05)
        if r:
            line = pr.stdout.readline()
            break
        if pr.poll() is not None:
            break
    if not line:
        pr.kill()
        return None, None
    parts = line.split()
    if len(parts) != 2 or parts[0] != 'ready' or not parts[1].lstrip('-').isdigit():
        pr.kill()
        return None, None
    return pr, int(parts[1]) / 1000.0


def probe_result(pr, t_click, t_probe):
    """读探针输出，换算为「自 t_click 起到像素改变的秒数」；超时或测量无效返回 None。
    探针在点击之前就启动了：它若在点击之前看到像素变化（指针掠过、光标闪烁），差值是负数——
    那不是这次交互的画面，不能当成「0 毫秒」算通过；探针启动时刻晚于点击（t_probe > t_click）
    同样作废——它读到的起始像素可能已经是点击后的画面"""
    out = pr.communicate(timeout=12)[0].split()
    if len(out) == 1 and out[0].lstrip('-').isdigit():
        t = t_probe + int(out[0]) / 1000.0 - t_click
        return t if -0.005 <= t and t_probe <= t_click else None
    return None


def measure_menu(name, button, x, y, probe, classname, results):
    """在 (x,y) 点击弹出菜单，在 probe 点探测画面；记下 (名称, 映射延迟, 上屏延迟)，超时记 None"""
    B.sync_screen()
    B.key('Escape'); B.mv(B.W - 60, B.H // 2); time.sleep(0.5)
    n0 = visible(classname)
    pr, tp = start_probe(probe[0], probe[1], 3000)
    if pr is None:
        print('   像素探针没有就位（%s）：本次测量作废' % name)
    t0 = now()
    B.sh('xdotool', 'mousemove', str(x), str(y), 'click', button)
    t_map = wait_count(classname, n0, t0, 3.0)
    results.append((name, t_map, probe_result(pr, t0, tp) if pr is not None else None))
    B.key('Escape')
    wait_count(classname, n0, now(), 3.0, more=False)
    B.mv(B.W - 60, B.H // 2); time.sleep(0.3)


def fmt(sec):
    return '%.0f 毫秒' % (sec * 1000) if sec is not None else '超时'


def main():
    B.sync_screen()
    if not ensure_xprobe():
        print('== 延迟门禁：无法编译像素探针 xprobe（需要 gcc 与 libx11-dev）')
        return 2
    results = []
    print('== 交互延迟基准（虚拟屏 %dx%d，每项重复 %d 次取中位数）' % (B.W, B.H, REPEAT))
    for i in range(REPEAT):
        # K 菜单：点面板左下角的 K 按钮；菜单固定出现在左上角（y 330 起），探测点取菜单内部
        measure_menu('K 菜单', '1', 22, B.H - 14, (70, 400), 'kpanel', results)
        # 桌面右键菜单：在桌面空白处右键；菜单左上角就在点击处，探测点取其内部
        measure_menu('桌面右键菜单', '3', B.W // 2 + 300, B.H // 2 - 100, (B.W // 2 + 320, B.H // 2 - 70),
                     'krootwm', results)
    ok = True
    by = {}
    for name, tm, tp in results:
        by.setdefault(name, []).append((tm, tp))
    for name, rows in by.items():
        print('   %-12s 各次（映射/上屏）：%s' % (name, '  '.join('%s/%s' % (fmt(tm), fmt(tp)) for tm, tp in rows)))
        paints = sorted(tp for tm, tp in rows if tp is not None)
        maps = sorted(tm for tm, tp in rows if tm is not None)
        med_p = paints[len(paints) // 2] if paints else None
        med_m = maps[len(maps) // 2] if maps else None
        good = len(paints) == len(rows) and med_p <= LIMIT_MENU
        ok = ok and good
        print('   %-12s 映射(含轮询开销) 中位 %s   上屏 中位 %s   最慢 %s   %s' % (
            name, fmt(med_m), fmt(med_p), fmt(paints[-1]) if paints else '—',
            'PASS' if good else 'FAIL（上限 %d 毫秒）' % (LIMIT_MENU * 1000)))

    # 程序窗口：先试跑一次取得 kcalc 窗口出现的位置（没有别的窗口时 kwm 的放置是确定的），
    # 之后每次测量在启动前就把探针放在窗口中心，量「启动 → 画面出现」（见头注）
    def launch_kcalc():
        return subprocess.Popen([os.path.join(HERE, 'run.sh'), os.path.join(PREFIX, 'bin', 'kcalc1')],
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True,
                                env=dict(os.environ, K1T_PREFIX=PREFIX))

    def kcalc_center():
        w = B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kcalc1').stdout.split()
        if not w:
            return None
        g = B.sh('xdotool', 'getwindowgeometry', '--shell', w[-1]).stdout
        d = dict(l.split('=', 1) for l in g.splitlines() if '=' in l)
        return int(d['X']) + int(d['WIDTH']) // 2, int(d['Y']) + int(d['HEIGHT']) // 2

    def close_kcalc(p):
        try:
            os.killpg(p.pid, 15)
        except Exception:
            pass
        time.sleep(0.6)

    B.mv(B.W - 60, B.H // 2); time.sleep(0.3)
    p = launch_kcalc()
    wait_count('kcalc1', 0, now(), 8.0)
    time.sleep(0.4)
    center = kcalc_center()
    close_kcalc(p)
    gaps = []
    runs = 0
    if center:
        for i in range(3):
            B.mv(B.W - 60, B.H // 2); time.sleep(0.5)
            pr, tp = start_probe(center[0], center[1], 8000)
            if pr is None:
                print('   像素探针没有就位（程序窗口）：本次测量作废')
            t0 = now()
            p = launch_kcalc()
            runs += 1
            t_map = wait_count('kcalc1', 0, t0, 8.0)
            t_paint = probe_result(pr, t0, tp) if pr is not None else None
            if t_paint is not None:
                gaps.append(t_paint)         # 启动 → 画面出现（t_map 受轮询进程启动开销影响，不作基准）
            close_kcalc(p)
    else:
        print('   （kcalc 试跑没有建出窗口，跳过程序窗口一项）')
    gaps.sort()
    med = gaps[len(gaps) // 2] if gaps else None
    good = runs == 3 and len(gaps) == 3 and med <= LIMIT_WIN
    ok = ok and good
    print('   %-12s 启动→上屏 中位 %s   最慢 %s   %s' % (
        '程序窗口', fmt(med), fmt(gaps[-1]) if gaps else '—',
        'PASS' if good else 'FAIL（上限 %d 毫秒）' % (LIMIT_WIN * 1000)))
    # 上下文：合成器最近一段的运行统计（若会话以 K1T_STATS 启动）
    try:
        s = open(os.path.join(ROOTDIR, 'log', 'session.log'), errors='replace').read()
        line = [l for l in s.splitlines() if 'kcompmgr: 统计' in l]
        if line:
            print('   合成器统计：%s' % line[-1].split('kcompmgr: ', 1)[-1][:160])
    except OSError:
        pass
    print('\n== 延迟门禁：%s' % ('通过' if ok else '失败'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
