#!/usr/bin/env python3
# tests/gui/smoke.py — KDE1 全部程序的冒烟巡检 + 随机交互（猴子）测试（仅 :95）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 遍历被测安装树 bin/ 下的全部可执行程序，逐个在沙箱会话里启动：
# │          冒烟：进程存活、建出窗口、stderr 不含失效信号/槽、不崩溃；
# │          猴子：对冒烟通过的图形程序做 N 秒随机点击/按键（拉菜单、点菜单项、
# │                回车、Esc、点客户区），全程盯进程是否崩溃、stderr 是否报错。
# │ Why  : 底座从 Qt1 换到 TQt3 后，最大的一类遗留问题是「信号/槽签名对不上 →
# │        静默失效」与「按值/按引用语义变化 → 悬垂/空指针崩溃」。它们只在运行期
# │        显形，静态检查抓不全；而 123 个程序手工逐个点一遍不可重复、不可回归。
# │        猴子测试是模糊测试在 GUI 层的对应物：菜单/对话框代码只在被打开时才执行。
# │        断言全部是「不变量」而非期望输出：进程不该死、Qt 不该报连接失败——
# │        不存在 oracle 问题。
# │ Who  : 维护者发版前跑；CI 可跑（需 Xvfb）。
# │ When : `sim.sh start` 之后运行。
# │ Where: 被测树由 K1T_PREFIX 指定（缺省 /usr/kde1）；日志在 $K1T_ROOT/log/smoke/。
# │ How  : 伪代码——
# │          对每个程序 b（跳过会话本体/危险工具，见 SKIP）：
# │            记下现有客户窗集合 → 经 run.sh 以独立进程组启动 b → 等 3.5 秒
# │            分类：
# │              崩溃   = 已退出且退出码为信号（<0 或 ≥128）
# │              无窗   = 存活但没有新窗口（再等 3 秒仍无 → 记为 NOWIN）
# │              即退   = 退出码 0 且没建过窗口（一次性工具，记为 EXIT0 供人工甄别）
# │              通过   = 存活且有窗口
# │            对「通过」且在猴子名单内的程序：随机交互 MONKEY 秒，期间每步之后查存活
# │            收 stderr：No such signal / No such slot / SocketNotifier / X Error / Assert
# │            结束：杀整个进程组 + 清掉它带起的其它沙箱程序
# │          汇总：每程序一行结论；任一「崩溃/失效信号」→ 退出码 1
# └────────────────────────────────────────────────────────────────────────────
# 用法：smoke.py [--no-monkey] [--only 子串,子串] [--monkey-秒 N] [--wait 秒 N]
import os, sys, time, signal, random, subprocess, argparse
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import battery as B

ROOT = os.environ['K1T_ROOT']
PREFIX = os.environ.get('K1T_PREFIX', '/usr/kde1')
LOGDIR = os.path.join(ROOT, 'log', 'smoke')

# 不单独启动：会话本体（已由 startkde 拉起，再起会抢位）、显示管理器、锁屏/注销、
# 提权/格式化/口令校验这类有副作用或需要特权的目标
SKIP = {
    'kfm', 'kwm', 'kpanel', 'krootwm', 'kbgndwm', 'kcompmgr', 'kaudioserver', 'kwmsound', 'maudio',
    'kdm', 'klock', 'kstart', 'kcheckpass1', 'kmkdosfs', 'kfdformat', 'kfloppy1',
    'kioslave', 'kfmexec', 'kfmclient1', 'kwmcom', 'kfmwarn', 'krdb1', 'kde1-screenlockinvoker',
    'kcminit', 'kreadconf',
    # 需要专用环境：kfm 的内嵌网页视图（参数是宿主窗口的 XID）、依赖 /etc/printcap 的打印机工具
    'kde1-webview', 'kljettool',
}
# 个别程序需要附加参数才能在沙箱里冒烟：kspectacle 不带参数启动即进入全屏选区并独占指针/键盘；
# 屏幕保护程序（*.kss1）不带参数会因缺少宿主窗口号而以退出码 1 结束，-setup 打开其设置对话框
EXTRA = {'kspectacle': ['-l']}
# 只冒烟不做随机交互：会对外发起动作（拨号/收发邮件/杀进程/装全局键盘钩子）
NO_MONKEY = {
    'kppp', 'kmail1', 'korn', 'kbiff', 'knu', 'krn', 'ksirc', 'kfinger', 'karchie', 'kppplogview',
    'kpm', 'ktop', 'kikbd', 'kcontrol', 'kcmdisplay', 'kdmconfig', 'kmenuedit1',
    # 默认启动即进入全屏选区并独占指针/键盘：交给回归电池的 t_kspectacle_* 逐步验证
    'kspectacle',
}
# 期望「没有窗口也正常」的纯命令行/一次性工具（不计缺陷）
CLI_OK = set()
STDERR_BAD = ['No such signal', 'No such slot', 'Incompatible sender/receiver', 'Segmentation fault',
              'Aborted', 'ASSERT:', 'QSocketNotifier: Invalid socket', 'QSocketNotifier: Internal error']
STDERR_NOTE = ['X Error', 'QPixmap', 'QImage', 'Could not', 'kdebug']

def clients():
    """当前客户窗：{窗口id: (x,y,w,h,cls,name)}"""
    r = {}
    out = B.sh(os.path.join(HERE, 'clients.sh')).stdout
    for l in out.splitlines():
        p = l.split()
        if len(p) < 8: continue
        x, y = p[1].split('+'); w, h = p[2].split('x')
        if 'dec=0x500' in l and 'class=kfm' in l: continue
        r[p[0]] = (int(x), int(y), int(w), int(h), p[6].split('=')[1], ' '.join(p[7:]))
    return r

CORE = {'kwm', 'kpanel', 'kfm', 'krootwm', 'kbgndwm', 'kcompmgr', 'kwmsound', 'kaudioserver',
        'maudio', 'fcitx5', 'Xvfb', 'dbus-daemon', 'dbus-launch', 'startkde', 'sh', 'im-launch'}

def kill_apps():
    """清掉沙箱里除会话本体之外的一切用户进程（只认环境 DISPLAY=:95）"""
    me = os.getpid()
    for pid in os.listdir('/proc'):
        if not pid.isdigit() or int(pid) == me: continue
        try:
            env = open(f'/proc/{pid}/environ', 'rb').read().split(b'\0')
            if f'DISPLAY={B.D}'.encode() not in env: continue
            comm = open(f'/proc/{pid}/comm').read().strip()
            if comm in CORE: continue
            exe = os.readlink(f'/proc/{pid}/exe')
            if not exe.startswith(PREFIX + '/'): continue
            os.kill(int(pid), signal.SIGKILL)
        except Exception:
            pass
    time.sleep(0.3)

def classify(name, wait, monkey_sec, rnd):
    os.makedirs(LOGDIR, exist_ok=True)
    before = clients()
    log = open(os.path.join(LOGDIR, name + '.log'), 'w')
    p = subprocess.Popen([os.path.join(HERE, 'run.sh'), os.path.join(PREFIX, 'bin', name)] + (EXTRA.get(name) or (['-setup'] if name.endswith('.kss1') else [])),
                         stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    time.sleep(wait)
    result = {'name': name, 'rc': None, 'crash': False, 'win': False, 'phase': 'smoke'}
    new = {}
    def poll_new():
        cur = clients()
        return {k: v for k, v in cur.items() if k not in before}
    new = poll_new()
    if p.poll() is None and not new:
        time.sleep(wait)          # 慢启动的再给一倍时间
        new = poll_new()
    alive = p.poll() is None
    result['win'] = bool(new)
    if not alive:
        rc = p.returncode
        result['rc'] = rc
        # 子进程被信号终止时 Popen.returncode 为负；经 shell 包装时为 128+n
        if rc is None:
            pass
        else:
            rc = rc if rc >= 0 else 128 - rc
            result['crash'] = (rc >= 128) and rc not in (143,)
            result['exit'] = rc
    if alive and new and name not in NO_MONKEY and monkey_sec > 0:
        result['phase'] = 'monkey'
        monkey(name, p, new, monkey_sec, rnd, result)
        alive = p.poll() is None
        if not alive:
            rc = p.returncode if p.returncode is not None and p.returncode >= 0 else 128 - (p.returncode or 0)
            result['crash'] = (rc >= 128) and rc != 143
            result['exit'] = rc
    # 收场：杀进程组，再清它带起的其它程序
    try:
        os.killpg(p.pid, signal.SIGTERM)
    except Exception:
        pass
    time.sleep(0.3)
    try:
        os.killpg(p.pid, signal.SIGKILL)
    except Exception:
        pass
    kill_apps()
    log.close()
    text = open(os.path.join(LOGDIR, name + '.log'), errors='replace').read()
    result['bad'] = sorted({w for w in STDERR_BAD if w in text})
    result['note'] = sorted({w for w in STDERR_NOTE if w in text})
    if result['crash']:
        kind = 'CRASH'
    elif result['bad']:
        kind = 'BADSIG'          # 失效的信号/槽、SocketNotifier 报错
    elif result['win']:
        kind = 'PASS'
    elif 'exit' in result:
        kind = 'EXIT0' if result['exit'] == 0 else 'EXIT'
    else:
        kind = 'NOWIN'
    result['kind'] = kind
    return result

def monkey(name, p, wins, sec, rnd, result):
    """对窗口做随机交互：拉菜单 → 点菜单项 / Esc / 方向 / 回车；点客户区。
    每步之后查进程存活；崩溃时把触发序列记进 result['seq']。"""
    win = list(wins.values())[0]
    x, y, w, h = win[:4]
    result['seq'] = []
    t_end = time.time() + sec
    B.sh('xdotool', 'key', 'Escape')
    while time.time() < t_end:
        x, y, w, h = win[:4]
        act = rnd.random()
        if act < 0.45:                     # 拉一个菜单并点其中一项
            mx = rnd.randint(x + 8, x + max(9, w - 8))
            my = y + rnd.randint(4, min(20, max(4, h - 4)))
            step = f'menu({mx},{my})'
            B.sh('xdotool', 'mousemove', str(mx), str(my), 'mousedown', '1', 'mouseup', '1')
            time.sleep(0.35)
            r = rnd.random()
            if r < 0.5:
                iy = my + rnd.randint(14, 220)
                step += f'item({mx},{iy})'
                B.sh('xdotool', 'mousemove', str(mx + rnd.randint(-4, 60)), str(iy), 'click', '1')
            elif r < 0.7:
                k = rnd.choice(['Down', 'Down', 'Up', 'Right', 'Return'])
                step += f'key({k})'
                B.sh('xdotool', 'key', k)
            else:
                step += 'key(Escape)'
                B.sh('xdotool', 'key', 'Escape')
        elif act < 0.60:                   # 点客户区
            cx = rnd.randint(x + 4, x + max(5, w - 4)); cy = rnd.randint(y + 24, y + max(25, h - 4))
            btn = rnd.choice(['1', '1', '1', '3'])
            step = f'click({btn}@{cx},{cy})'
            B.sh('xdotool', 'mousemove', str(cx), str(cy), 'click', btn)
        elif act < 0.70:                   # 回车：确认当前对话框
            step = 'key(Return)'
            B.sh('xdotool', 'key', 'Return')
        else:                              # Esc 收起菜单/对话框
            step = 'key(Escape)'
            B.sh('xdotool', 'key', 'Escape')
        result['seq'].append(step)
        if len(result['seq']) > 12: result['seq'].pop(0)
        time.sleep(0.25)
        if p.poll() is not None:
            return
        # 窗口可能被关掉/移动了：重新定位（同名同类的窗口）
        cur = clients()
        same = [v for v in cur.values() if v[4] == win[4] and v[5] == win[5]]
        if not same:
            # 主窗口没了（可能被回车/Esc 关掉）：进程若还活着就算通过，结束猴子
            return
        win = same[0]
    B.sh('xdotool', 'key', 'Escape')

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--no-monkey', action='store_true')
    ap.add_argument('--only', default='')
    ap.add_argument('--monkey-sec', dest='monkey_sec', type=int, default=6)
    ap.add_argument('--wait', type=float, default=3.5)
    ap.add_argument('--seed', type=int, default=20261127)
    a = ap.parse_args()
    B.sync_screen()
    rnd = random.Random(a.seed)
    names = []
    for f in sorted(os.listdir(os.path.join(PREFIX, 'bin'))):
        path = os.path.join(PREFIX, 'bin', f)
        if not os.path.isfile(path) or not os.access(path, os.X_OK): continue
        if f in SKIP or f.startswith('tq') or f in ('tqmoc', 'tquic', 'tqmake', 'tqtfindtr', 'tqtrename140'):
            continue
        try:
            if open(path, 'rb').read(4) != b'\x7fELF': continue
        except Exception:
            continue
        names.append(f)
    if a.only:
        keys = [s for s in a.only.split(',') if s]
        names = [n for n in names if any(k in n for k in keys)]
    print(f'冒烟巡检：{len(names)} 个程序（猴子 {0 if a.no_monkey else a.monkey_sec} 秒，随机种子 {a.seed}）', flush=True)
    fails = []; rows = []
    for i, n in enumerate(names, 1):
        r = classify(n, a.wait, 0 if a.no_monkey else a.monkey_sec, rnd)
        tag = {'PASS': 'ok', 'CRASH': 'CRASH', 'BADSIG': 'BADSIG', 'NOWIN': 'nowin',
               'EXIT0': 'exit0', 'EXIT': 'exit'}.get(r['kind'], r['kind'])
        line = f"[{i:3d}/{len(names)}] {tag:6s} {n}"
        if r['kind'] in ('CRASH', 'EXIT'): line += f"  rc={r.get('exit')}"
        if r.get('win'): line += f"  {len(r.get('seq', [])) and '猴子后存活' or '有窗口'}"
        if r.get('bad'): line += f"  ✗{';'.join(r['bad'])}"
        if r.get('note') and r['kind'] != 'PASS': line += f"  注:{';'.join(r['note'])[:80]}"
        print(line, flush=True)
        rows.append(r)
        if r['kind'] in ('CRASH', 'BADSIG', 'EXIT'):
            fails.append(r)
    print('\n== 汇总 ==')
    from collections import Counter
    c = Counter(r['kind'] for r in rows)
    print('  ' + '  '.join(f'{k}={v}' for k, v in sorted(c.items())))
    for r in rows:
        if r['kind'] in ('CRASH', 'EXIT'):
            print(f"  崩溃/异常退出: {r['name']} rc={r.get('exit')} 阶段={r['phase']} 末尾操作={r.get('seq')}")
    for r in rows:
        if r.get('bad'):
            print(f"  失效信号/报错: {r['name']} {r['bad']}")
    nowin = [r['name'] for r in rows if r['kind'] == 'NOWIN']
    if nowin: print('  无窗口（需人工甄别）: ' + ' '.join(nowin))
    return 1 if fails else 0

if __name__ == '__main__':
    sys.exit(main())
