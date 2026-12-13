#!/usr/bin/env python3
# tests/gui/regression.py — KDE1 回归电池（仅 :95）：每个修过的缺陷一条永久回归测试
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 把历次修过的缺陷逐条变成可重复执行的断言：启动期日志、各进程存活、菜单交互、
# │        残影不变量、kfm 崩溃自愈、kvt 设置生效、截图统计……全部自动判定。
# │ Why  : 「修复每个 BUG 后写重现代码测试」——否则同类问题回归时无人知晓（本项目的
# │        kcminfo/kcmkfm 崩溃、K 菜单全瘫、kvt 设置失灵都是用户先撞上才发现）。
# │        断言一律是不变量/关系（残影=0、进程仍活、像素亮度翻转），不依赖期望输出。
# │ Who  : 维护者发版前跑；每修一个 BUG 往这里加一条。
# │ When : `sim.sh start` 之后运行（会话须用 K1T_STATS=4 启动，以便取到合成器统计）。
# │ Where: 虚拟屏 :95；日志在 $K1T_ROOT/log。
# │ How  : 用 battery.Report 收集断言；全部打印 PASS/FAIL；任一失败退出码 1。
# └────────────────────────────────────────────────────────────────────────────
# 用法：regression.py [--only 子串]
import os, sys, re, time, signal, shlex, stat, subprocess, argparse, random, shutil, glob, socket, struct, threading
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import battery as B
from PIL import Image

ROOT = os.environ['K1T_ROOT']
PREFIX = os.environ.get('K1T_PREFIX', '/usr/kde1')
REPO = os.path.dirname(os.path.dirname(HERE))
LOG = os.path.join(ROOT, 'log')
D = B.D

def procs(name):
    """沙箱里（环境 DISPLAY=:95）名为 name 的进程 pid 列表"""
    out = []
    for pid in os.listdir('/proc'):
        if not pid.isdigit(): continue
        try:
            if open(f'/proc/{pid}/comm').read().strip() != name: continue
            env = open(f'/proc/{pid}/environ', 'rb').read()
            if f'DISPLAY={D}'.encode() in env: out.append(int(pid))
        except Exception:
            pass
    return out

def zombies():
    """沙箱会话进程的僵尸子进程数（会话本体进程，环境为 :95）"""
    out = B.sh('ps', '-eo', 'pid,ppid,stat,comm').stdout
    z = 0
    for l in out.splitlines()[1:]:
        p = l.split()
        if len(p) >= 4 and p[2].startswith('Z'):
            try:
                env = open(f'/proc/{p[1]}/environ', 'rb').read()
            except Exception:
                continue
            # 僵尸的 environ 为空，改查父进程
            try:
                penv = open(f'/proc/{p[1]}/status').read()
            except Exception:
                continue
            ppid = [x for x in penv.splitlines() if x.startswith('PPid:')]
            if ppid:
                try:
                    penv2 = open(f'/proc/{int(ppid[0].split()[1])}/environ', 'rb').read()
                    if f'DISPLAY={D}'.encode() in penv2: z += 1
                except Exception:
                    pass
    return z

def launch(*args, logname):
    """在沙箱环境里启动一个程序（独立进程组），返回 Popen；stderr 记到 log/<logname>"""
    os.makedirs(LOG, exist_ok=True)
    log = open(os.path.join(LOG, logname), 'w')
    p = subprocess.Popen([os.path.join(HERE, 'run.sh')] + list(args),
                         stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    return p, log

def stop(p, log):
    try: os.killpg(p.pid, signal.SIGTERM)
    except Exception: pass
    time.sleep(0.3)
    try: os.killpg(p.pid, signal.SIGKILL)
    except Exception: pass
    log.close()

def alive_after(p, sec):
    """等 sec 秒后进程是否仍活着（没崩溃）。崩溃返回 (False, 退出码)"""
    t0 = time.time()
    while time.time() - t0 < sec:
        if p.poll() is not None:
            rc = p.returncode if p.returncode >= 0 else 128 - p.returncode
            return False, rc
        time.sleep(0.1)
    return True, None

def lum(im, x, y):
    r, g, b = im.getpixel((x, y))[:3]
    return (r * 299 + g * 587 + b * 114) // 1000

def read(path):
    try: return open(path, errors='replace').read()
    except Exception: return ''

# ──────────────────────────── 各项回归 ────────────────────────────

def t_login(R):
    """登录期：无 kfm 拉起风暴；会话本体进程齐全"""
    s = read(os.path.join(LOG, 'session.log'))
    n = s.count('KFM is already running')
    R.check('登录期无 kfm 拉起风暴', n == 0, f'出现 {n} 次')
    for name in ('kwm', 'kpanel', 'kfm', 'krootwm', 'kbgndwm'):
        R.check(f'会话进程 {name} 在运行', len(procs(name)) >= 1)
    R.check('kfm 只有一个实例', len(procs('kfm')) == 1, f'{len(procs("kfm"))} 个')
    R.check('会话进程无僵尸子进程', zombies() == 0, f'{zombies()} 个')

def t_compositor(R):
    """合成器：在运行；统计行显示每帧请求数很少、进程耗时为微秒级"""
    R.check('kcompmgr 在运行', len(procs('kcompmgr')) >= 1)
    line = []
    for i in range(60):                      # 统计按周期输出：至多等 12 秒
        s = read(os.path.join(LOG, 'session.log'))
        line = [l for l in s.splitlines() if 'kcompmgr: 统计' in l]
        if line: break
        time.sleep(0.2)
    R.check('合成器输出过运行统计', bool(line), '（会话须以 K1T_STATS=<秒> 启动）')
    if line:
        import re
        m = re.search(r'每帧请求 (\d+)', line[-1]); req = int(m.group(1)) if m else -1
        R.check('合成器每帧请求数 ≤ 12', 0 <= req <= 12, f'每帧 {req} 个请求')
        m = re.search(r'本进程耗时 均 (\d+)\.(\d+)', line[-1])
        avg_ms = int(m.group(1)) + int(m.group(2)) / 1000.0 if m else -1
        R.check('合成器每帧耗时 ≤ 2 毫秒', 0 <= avg_ms <= 2, f'均 {avg_ms} 毫秒')

def t_residue(R):
    """残影不变量：菜单开/关、拖窗前后画面与参考帧一致（操作结束后状态恢复）"""
    B.sync_screen(); W, H = B.W, B.H
    B.key('Escape'); B.mv(W - 60, H // 2)
    B.sh('xdotool', 'key', 'Escape'); time.sleep(0.3)
    ref = B.shot('ref')
    B.mv(22, H - 14); B.click(); time.sleep(0.6); B.shot('reg_kmenu_open'); B.key('Escape'); time.sleep(0.6)
    B.shot('reg_after_kmenu')
    R.check('K 菜单关闭后无残影', B.cmp('reg_after_kmenu', ref) == 0)
    B.mv(W // 2 - 60, H // 2); B.click(3); time.sleep(0.6); B.shot('reg_rmenu_open'); B.key('Escape'); time.sleep(0.6)
    B.shot('reg_after_rmenu')
    R.check('桌面右键菜单关闭后无残影', B.cmp('reg_after_rmenu', ref) == 0)
    B.shot('ref2')
    # 拖动一个真实窗口（kcalc）
    p, log = launch(os.path.join(PREFIX, 'bin', 'kcalc1'), logname='reg_kcalc.log')
    w = None
    for i in range(40):
        time.sleep(0.25); w = B.find_win('kcalc')
        if w: break
    R.check('kcalc 启动并建出窗口', w is not None)
    if w:
        x, y, ww, hh = w[:4]
        B.drag(x + 60, y - 12, x + 420, y + 260)
        w2 = B.find_win('kcalc')
        moved = w2 and (w2[0] != x or w2[1] != y)
        R.check('拖动窗口后窗口位置改变', bool(moved))
        B.shot('reg_dragged')
        B.drag(w2[0] + 60, w2[1] - 12, x + 60, y - 12)
        B.shot('reg_dragback')
        # 窗口回到原位 → 画面应与拖动前一致（时钟区已屏蔽）
        R.check('窗口拖回原位后画面恢复', B.cmp('reg_dragback', f'{B.S}/ref2.png') == 0)
    stop(p, log); time.sleep(0.8)
    B.mv(W - 60, H // 2); time.sleep(0.3)
    B.shot('reg_closed')
    R.check('关闭窗口后画面恢复', B.cmp('reg_closed', ref) == 0)

def t_kfm_heal(R):
    """kfm 崩溃自愈：SIGSEGV 后 1~4 秒内重启为单实例，且经它启动程序仍然可用"""
    before = procs('kfm')
    if not before:
        R.check('kfm 崩溃自愈（前置：kfm 在运行）', False); return
    for pid in before: os.kill(pid, signal.SIGSEGV)
    t0 = time.time(); new = []
    while time.time() - t0 < 6:
        cur = [p for p in procs('kfm')]
        if cur and not set(cur) & set(before):
            new = cur; break
        time.sleep(0.1)
    dt = time.time() - t0
    R.check('kfm 崩溃后自动重启', bool(new), f'{dt:.1f} 秒')
    R.check('kfm 重启耗时 ≤ 4 秒', bool(new) and dt <= 4, f'{dt:.1f} 秒')
    time.sleep(2)
    R.check('kfm 重启后仍是单实例', len(procs('kfm')) == 1, f'{len(procs("kfm"))} 个')
    # 只认「这次新启动的」kvt：会话恢复出来的终端本来就在，只看「有没有 kvt 窗口」会让断言空过；
    # 收尾也只杀自己启动的那个，不动会话自带的终端
    before = set(procs('kvt'))
    p, log = launch(os.path.join(PREFIX, 'bin', 'kfmclient1'), 'exec',
                    'file:' + os.path.join(PREFIX, 'share/applnk/Utilities/kvt.kdelnk'), logname='reg_kfmclient.log')
    try: p.wait(timeout=10)
    except Exception: pass
    log.close()
    new_kvt = []
    for i in range(24):
        time.sleep(0.25)
        new_kvt = [pid for pid in procs('kvt') if pid not in before]
        if new_kvt: break
    R.check('重启后的 kfm 能经 IPC 启动程序', bool(new_kvt))
    for pid in new_kvt: os.kill(pid, signal.SIGTERM)

def t_kcm_survive(R):
    """控制中心各页：打开即崩的模块必须存活（kcminfo/kcmkfm/kcmsyssound/kcmkpanel/kcmkwm）"""
    for name in ('kcminfo', 'kcmkfm', 'kcmsyssound', 'kcmkpanel', 'kcmkwm', 'kcmdisplay', 'kcmbell', 'kcmkeys'):
        p, log = launch(os.path.join(PREFIX, 'bin', name), logname=f'reg_{name}.log')
        ok, rc = alive_after(p, 3.0)
        R.check(f'{name} 打开后存活 3 秒', ok, f'退出码 {rc}' if not ok else '')
        stop(p, log); time.sleep(0.2)

def t_apps_survive(R):
    """冒烟巡检抓到的崩溃程序：kwrite（空文档）等"""
    for name in ('kwrite1', 'kedit', 'kjots1', 'kmines1', 'kcalc1', 'kdvi1', 'kghostview1', 'kbiff', 'kfinger', 'ktop'):
        p, log = launch(os.path.join(PREFIX, 'bin', name), logname=f'reg_{name}.log')
        ok, rc = alive_after(p, 3.5)
        R.check(f'{name} 启动后存活 3.5 秒', ok, f'退出码 {rc}' if not ok else '')
        stop(p, log); time.sleep(0.2)

def t_kvt_settings(R):
    """kvt 设置：选项菜单各项生效（菜单项缺省标识=条目序号这一 Qt1 语义已由 tqt3 补丁 009 恢复）"""
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'regkvt', '-e', 'sh', '-c', 'sleep 600',
                    logname='reg_kvt.log')
    w = None
    for i in range(40):
        time.sleep(0.25); w = B.find_win('regkvt')
        if w: break
    R.check('kvt 启动并建出窗口', w is not None)
    if not w:
        stop(p, log); return
    x, y, ww, hh = w[:4]
    B.mv(x + ww - 40, y + hh - 40); B.click()        # 聚焦
    # 菜单栏：文件(F) 编辑(E) 选项(O) 帮助(H)。「编辑」菜单加入后「选项」与它的弹出菜单右移了 OX 像素
    OX = 72
    def open_options():
        # 弹出菜单贴着菜单项左缘展开：下面各子菜单/菜单项的横坐标都含 OX
        B.mv(x + 165, y + 16); B.sh('xdotool', 'click', '1'); time.sleep(0.5)   # 「选项(O)」的正中
    # 坐标为窗口客户区左上角起的像素偏移（1920x992、zh_CN、默认字体下实测）
    def pick_color(item_dy):
        open_options(); B.mv(x + OX + 180, y + 163); time.sleep(0.8)       # 「颜色(C)」子菜单
        B.mv(x + OX + 264, y + item_dy); time.sleep(0.3); B.sh('xdotool', 'click', '1'); time.sleep(0.9)
    B.shot('reg_kvt0'); l0 = lum(Image.open(f'{B.S}/reg_kvt0.png'), x + 300, y + 250)
    pick_color(215)                                                     # 「白/黑(W)」
    B.shot('reg_kvt1'); l1 = lum(Image.open(f'{B.S}/reg_kvt1.png'), x + 300, y + 250)
    R.check('kvt 颜色方案切换生效（背景变暗）', l0 > 128 and l1 < 64, f'前 {l0} 后 {l1}')
    # 「字体大小」子菜单：「超大」后窗口应变大，「普通」后变回
    def pick_size(item_dy):
        open_options(); B.mv(x + OX + 144, y + 149); time.sleep(0.9)
        B.mv(x + OX + 242, y + item_dy); time.sleep(0.3); B.sh('xdotool', 'click', '1'); time.sleep(1.5)
    pick_size(279)
    big = B.find_win('regkvt'); B.shot('reg_kvt_big')
    pick_size(151)
    back = B.find_win('regkvt')
    R.check('kvt 字号切换生效（变大后能变回）',
            bool(big) and bool(back) and big[2] > ww + 100 and abs(back[2] - ww) <= 2,
            f'原 {ww} 超大 {big[2] if big else None} 普通 {back[2] if back else None}')
    # 「终端...」打开对话框（选项菜单第 7 项）
    open_options(); B.mv(x + OX + 180, y + 231); time.sleep(0.3); B.sh('xdotool', 'click', '1'); time.sleep(1.2)
    dlg = B.find_win('终端选项')
    R.check('kvt「终端...」打开终端选项对话框', dlg is not None)
    if dlg:
        B.mv(dlg[0] + dlg[2] - 110, dlg[1] + dlg[3] - 36); B.click(); time.sleep(0.6)   # 取消
        R.check('kvt 终端选项对话框可关闭', B.find_win('终端选项') is None)
    ok, rc = alive_after(p, 1.0)
    R.check('kvt 操作后仍存活', ok)
    stop(p, log); time.sleep(0.3)

def t_minicli(R):
    """kwm 迷你命令行（Alt+F2）：弹得出、无失效连接告警、能启动程序（端到端）。
    迷你命令行是 kwm 自绘的无装饰小窗（没有 WM_STATE，clients.sh 列不到），用屏幕中央
    的像素变化判定它是否出现：出现前后该区域「近白像素数」显著增加。"""
    B.sync_screen(); W, H = B.W, B.H
    def white_count(tag):
        im = Image.open(B.shot(f'reg_minicli_{tag}')).convert('RGB')
        box = im.crop((W // 2 - 200, H // 2 - 20, W // 2 + 200, H // 2 + 18))
        return sum(1 for p in box.getdata() if p[0] > 235 and p[1] > 235 and p[2] > 235)
    B.mv(W - 60, H // 2); time.sleep(0.3)
    s0 = len(read(os.path.join(LOG, 'session.log')))
    w0 = white_count('before')
    B.sh('xdotool', 'key', 'alt+F2'); time.sleep(1.5)
    w1 = white_count('open')
    R.check('Alt+F2 弹出迷你命令行', w1 - w0 > 3000, f'近白像素 前 {w0} 后 {w1}')
    for pid in procs('kcalc1'): os.kill(pid, signal.SIGTERM)
    time.sleep(0.3)
    B.sh('xdotool', 'type', '--delay', '60', 'kcalc1'); time.sleep(0.4)
    B.sh('xdotool', 'key', 'Return'); time.sleep(2.5)
    R.check('迷你命令行能启动程序（kcalc）', B.find_win('kcalc') is not None)
    for pid in procs('kcalc1'): os.kill(pid, signal.SIGTERM)
    time.sleep(0.5)
    s = read(os.path.join(LOG, 'session.log'))[s0:]
    bad = [l for l in s.splitlines() if 'No such signal' in l or 'No such slot' in l
           or 'Incompatible sender' in l]
    R.check('迷你命令行无失效连接告警', not bad, bad[0][-90:] if bad else '')

# ─────────────────────── 译文查找 / 截图工具 kspectacle ───────────────────────

def proc_env(pid):
    """取沙箱里某进程的环境变量（经 run.sh 启动的程序自带完整沙箱环境：私有 dbus、:95）"""
    out = {}
    try:
        for kv in open(f'/proc/{pid}/environ', 'rb').read().split(b'\0'):
            if b'=' in kv:
                k, v = kv.split(b'=', 1)
                out[k.decode()] = v.decode('utf-8', 'surrogateescape')
    except Exception:
        pass
    return out

def t_i18n_multibyte(R):
    """KDE1 自带 gettext：msgid 含非 ASCII 字节时也必须查到译文（哈希函数有符号 char 缺陷的回归）"""
    bin_ = os.path.join(PREFIX, 'bin', 'kspectacle')
    flags = os.path.join(REPO, 'kdebase', 'build', 'kspectacle', 'CMakeFiles', 'kspectacle.dir', 'flags.make')
    src = os.path.join(HERE, 'i18nprobe.cpp')
    exe = os.path.join(ROOT, 'tools', 'i18nprobe')
    R.check('现场编译译文探针（需要构建树与 kspectacle）', os.path.exists(bin_) and os.path.exists(flags),
            '' if os.path.exists(flags) else '构建树里没有 flags.make')
    if not (os.path.exists(bin_) and os.path.exists(flags)):
        return
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    fl = dict(re.findall(r'^(CXX_\w+) = (.*)$', read(flags), re.M))
    cmd = ['g++', '-o', exe, src] + shlex.split(fl['CXX_FLAGS']) + shlex.split(fl['CXX_DEFINES']) \
          + shlex.split(fl['CXX_INCLUDES']) + [f'-L{PREFIX}/lib', f'-L{PREFIX}/tqt3/lib',
          '-lkdecore', '-lkdeui', '-ltqt-mt', f'-Wl,-rpath,{PREFIX}/lib', f'-Wl,-rpath,{PREFIX}/tqt3/lib']
    r = subprocess.run(cmd, capture_output=True, text=True)
    R.check('译文探针编译通过', r.returncode == 0, r.stderr[-200:])
    if r.returncode != 0:
        return
    p, log = launch(exe, logname='reg_i18nprobe.log')
    ok, rc = alive_after(p, 15); rc = p.poll() if ok else rc
    log.flush()
    out = read(os.path.join(LOG, 'reg_i18nprobe.log'))
    stop(p, log)
    pairs = dict(re.findall(r'^\[(.*)\] -> \[(.*)\]$', out, re.M))
    R.check('译文探针有输出', bool(pairs), out[-120:])
    for mid, note in (('Edit…', '含省略号'), ('Save As…', '含省略号'), ('About Spectacle…', '含省略号'),
                      ('Copy Location', '纯 ASCII 对照'), ('New Screenshot', '纯 ASCII 对照')):
        R.check(f'译文查得到：{note} "{mid}"', pairs.get(mid, mid) != mid, f'得到 "{pairs.get(mid, "")}"')

def probe_pairs(env_extra=None):
    """运行译文探针，返回 {原文: 译文}；env_extra 为追加的环境变量（覆盖沙箱会话的取值）"""
    exe = os.path.join(ROOT, 'tools', 'i18nprobe')
    if not os.path.exists(exe):
        return None
    e = dict(os.environ)
    e.pop('DISPLAY', None)
    for k, v in (env_extra or {}).items():
        if v is None:
            e.pop(k, None)          # 值为 None 表示“不设置这个变量”
        else:
            e[k] = v
    r = subprocess.run([os.path.join(HERE, 'run.sh'), exe], capture_output=True, text=True, errors='replace', env=e, timeout=20)
    return dict(re.findall(r'^\[(.*)\] -> \[(.*)\]$', r.stdout, re.M))

def with_kderc(value):
    """在沙箱 HOME 的 ~/.kderc 里写入 [Locale] Language=<值>；值为 None 表示删掉这个键所在的文件"""
    path = os.path.join(ROOT, 'home', '.kderc')
    backup = path + '.reg-bak'
    if os.path.exists(path) and not os.path.exists(backup):
        os.replace(path, backup)
    if value is not None:
        with open(path, 'w', encoding='utf-8') as f:
            f.write('[Locale]\nLanguage=%s\n' % value)
    return path, backup

def restore_kderc(pair):
    path, backup = pair
    if os.path.exists(path):
        os.remove(path)
    if os.path.exists(backup):
        os.replace(backup, path)

def t_language(R):
    """界面语言是可选项：跟随登录语言（LANG）；KDE_LANG 优先于 LANG；控制中心写出的配置优先于两者；
    旧版控制中心写出的 C:C:C 不再盖掉登录语言；默认值 default 跟随登录语言"""
    zh = '新建截图'          # 译文对齐当今 KDE 的 Spectacle（「新建截图」，不带省略号）；改译文时同步改这里
    en = 'New Screenshot'
    pair = with_kderc(None)
    try:
        p = probe_pairs({'LANG': 'en_US.UTF-8', 'LANGUAGE': 'en_US', 'LC_ALL': 'en_US.UTF-8', 'KDE_LANG': None})
        R.check('前置：译文探针可运行', p is not None, '（需构建树现场编译）')
        if p is None:
            return
        R.check('登录语言为英文 → 界面英文（跟随登录语言）', p.get('New Screenshot') == en, repr(p.get('New Screenshot')))
        R.check('登录语言为英文时含省略号的条目也是英文', p.get('Edit…') == 'Edit…')
        p = probe_pairs({'LANG': 'zh_CN.UTF-8', 'LANGUAGE': 'zh_CN', 'LC_ALL': 'zh_CN.UTF-8', 'KDE_LANG': None})
        R.check('登录语言为中文 → 界面中文', p.get('New Screenshot') == zh, repr(p.get('New Screenshot')))
        p = probe_pairs({'LANG': 'en_US.UTF-8', 'LANGUAGE': 'en_US', 'LC_ALL': 'en_US.UTF-8', 'KDE_LANG': 'zh_CN.UTF-8'})
        R.check('KDE_LANG=zh_CN 优先于英文登录语言', p.get('New Screenshot') == zh, repr(p.get('New Screenshot')))
        p = probe_pairs({'LANG': 'zh_CN.UTF-8', 'LANGUAGE': 'zh_CN', 'LC_ALL': 'zh_CN.UTF-8', 'KDE_LANG': 'C'})
        R.check('KDE_LANG=C 时英文登录语言', p.get('New Screenshot') == en, repr(p.get('New Screenshot')))
    finally:
        restore_kderc(pair)
    env_en = {'LANG': 'en_US.UTF-8', 'LANGUAGE': 'en_US', 'LC_ALL': 'en_US.UTF-8', 'KDE_LANG': None}
    env_zh = {'LANG': 'zh_CN.UTF-8', 'LANGUAGE': 'zh_CN', 'LC_ALL': 'zh_CN.UTF-8', 'KDE_LANG': None}
    for value, note in (('zh_CN.UTF-8:C', '控制中心选简体中文'), ('zh_CN.GB2312:C', '旧编码标签 zh_CN.GB2312 也能命中')):
        pair = with_kderc(value)
        try:
            p = probe_pairs(env_en)
            R.check(f'{note} → 即使登录语言为英文也出中文', p.get('New Screenshot') == zh, repr(p.get('New Screenshot')))
        finally:
            restore_kderc(pair)
    pair = with_kderc('en:C')
    try:
        p = probe_pairs(env_zh)
        R.check('控制中心选 English → 即使登录语言为中文也出英文', p.get('New Screenshot') == en, repr(p.get('New Screenshot')))
    finally:
        restore_kderc(pair)
    for value, note in (('default', 'default（默认语言）'), ('C:C:C', '旧版控制中心写出的 C:C:C'), ('C', '旧版写出的 C')):
        pair = with_kderc(value)
        try:
            p = probe_pairs(env_zh)
            R.check(f'{note} 跟随中文登录语言', p.get('New Screenshot') == zh, repr(p.get('New Screenshot')))
            p = probe_pairs(env_en)
            R.check(f'{note} 跟随英文登录语言', p.get('New Screenshot') == en, repr(p.get('New Screenshot')))
        finally:
            restore_kderc(pair)

def t_kcmlocale(R):
    """控制中心「区域设置」：窗口按当前语言显示标题；选择 English 并应用 → 配置写 en:C；
    选回「默认语言」并应用 → 配置写 default（跟随登录语言）"""
    kderc = os.path.join(ROOT, 'home', '.kderc')
    backup = kderc + '.reg-bak2'
    if os.path.exists(kderc) and not os.path.exists(backup):
        os.replace(kderc, backup)
    p, log = launch(os.path.join(PREFIX, 'bin', 'kcmlocale'), logname='reg_kcmlocale.log')
    try:
        w = None
        for i in range(40):
            time.sleep(0.25); w = B.find_win('kcmlocale')
            if w: break
        R.check('区域设置模块打开', w is not None)
        if not w:
            return
        x, y, ww, hh = w[:4]
        R.check('中文会话下窗口标题为中文', w[5].find('区域设置') >= 0, w[5])   # kcmlocale 的标题：对齐现代 KDE 的「区域设置」
        B.shot('reg_kcmlocale')
        # 下拉框在「界面语言」一行；按钮行在最底部，第 4 个是「应用」
        # 下拉框中心在客户区坐标 (+298, +101)；弹出列表里当前项是「默认语言」，按一次 Down 即 English
        B.mv(x + 298, y + 101); B.click(); time.sleep(0.7)
        B.key('Down'); time.sleep(0.3); B.shot('reg_kcmlocale_list')
        B.key('Return'); time.sleep(0.4)
        B.mv(x + ww - 137, y + hh - 24); B.click(); time.sleep(1.0)       # 「应用」（按钮行第 4 个）
        B.key('Return'); time.sleep(0.5)                                    # 关掉「只对新启动的程序生效」提示
        cfg = read(kderc)
        R.check('选 English 并应用 → ~/.kderc 写入 en:C', 'Language=en:C' in cfg, cfg.strip()[-60:])
        B.mv(x + 298, y + 101); B.click(); time.sleep(0.7)
        B.key('Home'); time.sleep(0.3); B.key('Return'); time.sleep(0.4)
        B.mv(x + ww - 137, y + hh - 24); B.click(); time.sleep(1.0)
        B.key('Return'); time.sleep(0.5)
        cfg = read(kderc)
        R.check('选「默认语言」并应用 → ~/.kderc 写入 default', 'Language=default' in cfg, cfg.strip()[-60:])
        bad = [l for l in read(os.path.join(LOG, 'reg_kcmlocale.log')).splitlines()
               if 'No such slot' in l or 'No such signal' in l or 'Incompatible sender' in l]
        R.check('区域设置模块日志无失效连接告警', not bad, bad[0][-100:] if bad else '')
    finally:
        stop(p, log)
        if os.path.exists(kderc):
            os.remove(kderc)
        if os.path.exists(backup):
            os.replace(backup, kderc)

def compile_probe(name):
    """用 kspectacle 的编译参数现场编译一个探针源码 tests/gui/<name>.cpp → $ROOT/tools/<name>；返回可执行文件路径或 None"""
    src = os.path.join(HERE, name + '.cpp')
    exe = os.path.join(ROOT, 'tools', name)
    flags = os.path.join(REPO, 'kdebase', 'build', 'kspectacle', 'CMakeFiles', 'kspectacle.dir', 'flags.make')
    if not os.path.exists(flags):
        return None
    if os.path.exists(exe) and os.path.getmtime(exe) >= os.path.getmtime(src):
        return exe
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    fl = dict(re.findall(r'^(CXX_\w+) = (.*)$', read(flags), re.M))
    cmd = ['g++', '-o', exe, src] + shlex.split(fl['CXX_FLAGS']) + shlex.split(fl['CXX_DEFINES']) \
          + shlex.split(fl['CXX_INCLUDES']) + [f'-L{PREFIX}/lib', f'-L{PREFIX}/tqt3/lib',
          '-lkdecore', '-lkdeui', '-ltqt-mt', f'-Wl,-rpath,{PREFIX}/lib', f'-Wl,-rpath,{PREFIX}/tqt3/lib']
    r = subprocess.run(cmd, capture_output=True, text=True)
    return exe if r.returncode == 0 else None

def t_no_zombie_after_launch(R):
    """kpanel 启动菜单项走的 KShellProcess/DontCare 路径：连续启动短命令后不留僵尸子进程，
    且 SIGCHLD 回收处理已安装（真机会话曾在 kpanel 名下见过僵尸）"""
    exe = compile_probe('launchprobe')
    R.check('现场编译启动探针（需要构建树）', exe is not None)
    if not exe:
        return
    p, log = launch(exe, logname='reg_launchprobe.log')
    ok, rc = alive_after(p, 15); rc = p.poll() if ok else rc
    out = read(os.path.join(LOG, 'reg_launchprobe.log'))
    stop(p, log)
    m = re.search(r'sigchld=(\d) zombies=(\d+)', out)
    R.check('启动探针有输出', bool(m), out[-120:])
    if m:
        R.check('启动外部程序后 SIGCHLD 回收处理已安装', m.group(1) == '1', out.strip()[-60:])
        R.check('启动外部程序后没有僵尸子进程', m.group(2) == '0', '僵尸 %s 个' % m.group(2))
    for pid in procs('kpanel'):
        z = len([1 for l in B.sh('ps', '-eo', 'stat,ppid').stdout.splitlines()[1:]
                 if l.split()[0].startswith('Z') and l.split()[1] == str(pid)])
        R.check('面板进程名下没有僵尸子进程', z == 0, f'{z} 个')

def t_desktop_switch(R):
    """切虚拟桌面后的层序：两个重叠窗口，切到桌面 2 再切回桌面 1，重叠处仍应是在上面的那个窗口
    （kwm 切桌面时自底向上逐个 XMapWindow——不抬升；合成器若把每次映射都当成置顶，层序会整个颠倒）"""
    from PIL import Image
    B.sync_screen()
    term = B.sh('which', 'xterm').stdout.strip()
    R.check('前置：沙箱里有 xterm（第二个窗口用）', bool(term))
    if not term:
        return
    p1, l1 = launch(term, '-geometry', '+400+250', logname='reg_ds_xterm.log')
    p2, l2 = launch(os.path.join(PREFIX, 'bin', 'kcalc1'), logname='reg_ds_kcalc.log')
    a = b = None
    for i in range(40):
        time.sleep(0.25)
        a = a or B.find_win('xterm'); b = b or B.find_win('kcalc')
        if a and b: break
    R.check('两个窗口都已建出', a is not None and b is not None)
    if not (a and b):
        stop(p1, l1); stop(p2, l2); return
    # 把 kcalc 拖到 xterm 上方并重叠（点标题栏拖动：kcalc 因这次点击被抬到最上）
    kx, ky = a[0] + 60, a[1] + 40
    B.drag(b[0] + 60, b[1] - 12, kx, ky, steps=20, dt=0.03)
    time.sleep(0.6)
    b = B.find_win('kcalc')
    # 抓取点是 kcalc 标题栏上的 (b[0]+60, b[1]-12)，拖完后该点应落在 (kx, ky) 附近
    R.check('kcalc 已被拖到与 xterm 重叠的位置', b is not None and abs((b[0] + 60) - kx) < 40 and abs((b[1] - 12) - ky) < 40,
            '' if b is None else 'kcalc 现在在 (%d,%d)' % (b[0], b[1]))
    def probe(name):
        B.shot(name)
        im = Image.open(f'{B.S}/{name}.png').convert('RGB')
        x, y, w, h = b[:4]
        return im.getpixel((x + w // 2, y + h // 2)), im.getpixel((x + 20, y + h // 2))
    before = probe('reg_ds_before')
    def current_desktop():
        out = B.sh('xprop', '-root', 'KWM_CURRENT_DESKTOP').stdout
        m = re.search(r'= 0x(\w+)', out)
        return int(m.group(1), 16) if m else -1
    def switch_desktop(n):
        B.mv(B.W - 60, B.H // 2); time.sleep(0.2)       # 指针离开窗口，避免焦点跟随鼠标干扰
        B.sh('xdotool', 'key', 'ctrl+F%d' % n); time.sleep(1.2)
    switch_desktop(2)                     # kwm 缺省快捷键：Ctrl+F<n> 切到桌面 n
    R.check('已切到桌面 2', current_desktop() == 2, '当前桌面 %d' % current_desktop())
    time.sleep(0.5)
    R.check('切到桌面 2 后两个窗口都不见了', B.find_win('xterm') is None and B.find_win('kcalc') is None)
    fx2 = panel_fixtures()
    R.check('切到桌面 2 后面板与任务栏仍在（粘滞，不随桌面收起）',
            len(fx2) >= 1 and all(kwm_sticky(f[0]) == 1 for f in fx2), str(fx2))
    switch_desktop(1)
    R.check('已切回桌面 1', current_desktop() == 1, '当前桌面 %d' % current_desktop())
    a2 = B.find_win('xterm'); b2 = B.find_win('kcalc')
    R.check('切回桌面 1 后两个窗口都回来了', a2 is not None and b2 is not None)
    if a2 and b2:
        b = b2
        after = probe('reg_ds_after')
        R.check('切回后重叠处仍是 kcalc（层序没有颠倒）', after == before, '前 %s 后 %s' % (before, after))
    B.shot('reg_ds_end')
    # 收尾
    for pp, ll in ((p1, l1), (p2, l2)):
        stop(pp, ll)
    time.sleep(0.4)

def kwm_root_int(atom):
    """根窗上 KWM 的整数属性（KWM_CURRENT_DESKTOP / KWM_NUMBER_OF_DESKTOPS）"""
    out = B.sh('xprop', '-root', atom).stdout
    m = re.search(r'= 0x(\w+)', out)
    return int(m.group(1), 16) if m else -1

def kwm_sticky(wid):
    """窗口的 KWM_WIN_STICKY 属性（1 = 所有虚拟桌面可见；读不到为 -1）"""
    out = B.sh('xprop', '-id', str(wid), 'KWM_WIN_STICKY').stdout
    m = re.search(r'= 0x(\w+)', out)
    return int(m.group(1), 16) if m else -1

def panel_fixtures():
    """面板的可见顶层窗口 [(id, w, h)]：类名 kpanel、宽度 ≥ 半屏、高度 ≤ 80——主面板与独立任务栏
    （隐藏面板用的手柄只有 12 像素宽，不算）"""
    res = []
    for wid in B.sh('xdotool', 'search', '--onlyvisible', '--class', 'kpanel').stdout.split():
        g = B.sh('xdotool', 'getwindowgeometry', '--shell', wid).stdout
        d = dict(l.split('=', 1) for l in g.splitlines() if '=' in l)
        try:
            w, h = int(d['WIDTH']), int(d['HEIGHT'])
        except KeyError:
            continue
        if w >= B.W // 2 and h <= 80:
            res.append((int(wid), w, h))
    return res

def x_tree_children(win):
    """xwininfo -tree 的子窗结构：{父窗 id: [(子窗 id, x, y, w, h), …]}（x/y 为屏幕绝对坐标）"""
    tree = {}
    stack = []                               # stack[d] = 深度 d 的最近一个节点
    # 行形如「     0x10001e3 (has no name): ()  43x43+455+1  +455+948」：相对几何与绝对几何的坐标都带正负号
    pat = re.compile(r'^(\s*)(0x[0-9a-f]+)\s.*?:\s.*?(\d+)x([1-9]\d*)\+([+-]?\d+)\+([+-]?\d+)\s+([+-]?\d+)\+([+-]?\d+)\s*$')
    for l in B.sh('xwininfo', '-id', str(win), '-tree').stdout.splitlines():
        m = pat.match(l)
        if not m:
            continue
        depth = (len(m.group(1)) - 5) // 3
        if depth < 0:
            continue
        node = (int(m.group(2), 16), int(m.group(7)), int(m.group(8)), int(m.group(3)), int(m.group(4)))
        stack = stack[:depth] + [node]
        if depth > 0:
            tree.setdefault(stack[depth - 1][0], []).append(node)
    return tree

def t_desktop_buttons(R):
    """面板的虚拟桌面切换按钮：点哪个切到哪个；切换后面板与任务栏仍在；点当前桌面的按钮进入内联重命名、
    Esc 退出；按钮上的名字撑满格子。
    ┌─ Why  : 用户真机报障 2026-11-29「点桌面按钮必崩」。根因是面板/任务栏没有粘滞声明，切到别的桌面
    │        就被 kwm 收起——用户看不到任务栏、回不到原桌面，只能注销；另有桌面名的汉字小得认不出。
    │        判定不靠图像比对：窗口的映射状态、KWM_WIN_STICKY、根窗的 KWM_CURRENT_DESKTOP 都是协议级真值。
    │ How  : 伪代码：找面板顶层窗（须带粘滞标记）→ 在主面板的子窗树里找「N 个等大子窗」的容器
    │        （N = 桌面数，即桌面按钮组）→ 截图量每个按钮里的字：有墨迹、上下不贴边、竖向连续墨迹 ≥ 2 像素
    │        → 逐个点：桌面切过去、面板顶层窗一个不少且都粘滞、会话进程一个没死
    │        → 点当前桌面的按钮：按钮组里多出一个内联重命名框 → Esc → 框消失、桌面不变 → 切回原桌面
    └────────────────────────────────────────────────────────────────────────────"""
    from PIL import Image
    B.sync_screen()
    fx = panel_fixtures()
    R.check('前置：面板可见（主面板与独立任务栏）', len(fx) >= 1, str(fx))
    if not fx:
        return
    R.check('面板与任务栏带粘滞标记（所有虚拟桌面可见）', all(kwm_sticky(f[0]) == 1 for f in fx),
            str([(f[0], kwm_sticky(f[0])) for f in fx]))
    main = max(fx, key=lambda t: t[2])[0]          # 最高的那个是主面板
    tree = x_tree_children(main)
    ndesk = kwm_root_int('KWM_NUMBER_OF_DESKTOPS')
    group_id = group = None
    for pid, kids in tree.items():
        if len(kids) == ndesk and len({(k[3], k[4]) for k in kids}) == 1:
            # xwininfo -tree 按叠放次序列子窗（最上面的在前），不是桌面号次序；按钮按「列、行」的阅读
            # 顺序创建（kpanel.C：第 i 个桌面按钮在第 i/2 列、第 i%2 行），据此排回桌面号次序
            group_id, group = pid, sorted(kids, key=lambda k: (k[1], k[2]))
            break
    R.check('前置：找到桌面切换按钮（桌面数 = 按钮数）', group is not None and ndesk >= 2,
            f'桌面数 {ndesk}，候选容器 {[ (p, len(k)) for p, k in tree.items() ]}'[:200])
    if not group:
        return
    alive0 = {n: len(procs(n)) for n in ('kpanel', 'kwm', 'kfm', 'krootwm', 'kbgndwm')}
    orig = kwm_root_int('KWM_CURRENT_DESKTOP')
    cur = lambda: kwm_root_int('KWM_CURRENT_DESKTOP')

    def still_there(tag):
        vis = panel_fixtures()
        R.check(f'{tag}：面板与任务栏仍在且粘滞', len(vis) >= len(fx) and all(kwm_sticky(f[0]) == 1 for f in vis), str(vis))
        alive = {n: len(procs(n)) for n in alive0}
        R.check(f'{tag}：会话进程一个没死', alive == alive0, str(alive))

    # 名字是否撑满格子：指针挪开（别让提示窗盖上来）后整屏截图，逐按钮量墨迹
    B.mv(B.W // 2, B.H // 2)
    time.sleep(0.4)
    B.shot('reg_dbtn')
    im = Image.open(f'{B.S}/reg_dbtn.png').convert('L')
    for i, (wid, x, y, w, h) in enumerate(group):
        box = im.crop((x + 3, y + 3, x + w - 3, y + h - 3))      # 内缩 3 像素：避开按钮的边框（按下态 2 像素黑边 + 1 像素过渡）
        bw, bh = box.size
        px = box.load()
        xs = []; ys = []; run_best = 0
        for xx in range(bw):
            run = 0
            for yy in range(bh):
                if px[xx, yy] < 110:                              # 墨迹：明显深于背景与格子的浅色棋盘底
                    run += 1; xs.append(xx); ys.append(yy); run_best = max(run_best, run)
                else:
                    run = 0
        if xs:
            note = (f'墨迹 {min(xs)}..{max(xs)} × {min(ys)}..{max(ys)}（格子 {bw}×{bh}），最粗竖向笔画 {run_best} 像素')
            # 纵向贴边 = 字被格子裁掉（离边框不足 1 像素）；横向不查——名字本来就靠左画（离左边 3 像素）
            ok = min(ys) > 0 and max(ys) < bh - 1 and run_best >= 2
        else:
            note, ok = f'格子里没有墨迹（{bw}×{bh}）', False
        R.check(f'桌面 {i + 1} 按钮上的名字上下不贴边、笔画 ≥ 2 像素', ok, note)

    for i, (wid, x, y, w, h) in enumerate(group):
        if cur() == i + 1:
            continue
        B.mv(x + w // 2, y + h // 2)
        B.click()
        got = B.wait_until(lambda: cur() == i + 1, timeout=3)
        R.check(f'点桌面 {i + 1} 的按钮 → 切到桌面 {i + 1}', got, f'当前桌面 {cur()}')
        still_there(f'切到桌面 {i + 1} 后')

    # 当前桌面的按钮：进入内联重命名
    d = cur()
    wid, x, y, w, h = group[d - 1]
    B.mv(x + w // 2, y + h // 2)
    B.click()
    time.sleep(0.4)
    R.check('点当前桌面的按钮 → 按钮组里出现内联重命名框',
            len(x_tree_children(main).get(group_id, [])) == ndesk + 1, '')
    B.key('Escape')
    R.check('Esc 退出重命名：框消失、桌面不变',
            len(x_tree_children(main).get(group_id, [])) == ndesk and cur() == d, f'当前桌面 {cur()}')

    if cur() != orig:                                             # 收尾：切回原桌面，不影响后面的测试
        wid, x, y, w, h = group[orig - 1]
        B.mv(x + w // 2, y + h // 2)
        B.click()
        B.wait_until(lambda: cur() == orig, timeout=3)
    B.mv(B.W // 2, B.H // 2)
    still_there('收尾')

def spec_windows():
    """kspectacle 的可见顶层窗口：[(id, x, y, w, h, name)]"""
    r = B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kspectacle')
    res = []
    for wid in r.stdout.split():
        g = B.sh('xdotool', 'getwindowgeometry', '--shell', wid).stdout
        d = dict(l.split('=', 1) for l in g.splitlines() if '=' in l)
        n = B.sh('xdotool', 'getwindowname', wid).stdout.strip()
        try:
            res.append((int(wid), int(d['X']), int(d['Y']), int(d['WIDTH']), int(d['HEIGHT']), n))
        except Exception:
            pass
    return res

def wait_overlay(timeout=6):
    """等选区覆盖层（与屏幕同尺寸的 kspectacle 窗口）出现；返回其几何或 None"""
    B.sync_screen()
    t0 = time.time()
    while time.time() - t0 < timeout:
        for w in spec_windows():
            if w[3] == B.W and w[4] == B.H:
                return w
        time.sleep(0.15)
    return None

def png_size(path):
    try:
        from PIL import Image
        return Image.open(path).size
    except Exception:
        return None

def t_kspectacle_cli(R):
    """kspectacle 命令行后台模式：全屏/活动窗口/选区(-k)/剪贴板/错误路径/帮助文案"""
    B.sync_screen()
    bin_ = os.path.join(PREFIX, 'bin', 'kspectacle')
    tmpd = os.path.join(ROOT, 'spec'); os.makedirs(tmpd, exist_ok=True)
    for f in os.listdir(tmpd):
        os.remove(os.path.join(tmpd, f))
    R.check('kspectacle 可执行文件存在', os.access(bin_, os.X_OK))
    R.check('K 菜单里有 Spectacle 入口', os.path.exists(os.path.join(PREFIX, 'share', 'applnk', 'Graphics', 'kspectacle.kdelnk')))

    # 全屏：文件尺寸 = 屏幕尺寸；画面不是一片纯色
    f1 = os.path.join(tmpd, 'full.png')
    p, log = launch(bin_, '-b', '-n', '-f', '-o', f1, logname='reg_spec_full.log')
    ok, rc = alive_after(p, 8); rc = p.poll() if ok else rc
    R.check('后台全屏截图正常退出', rc == 0, f'退出码 {rc}')
    sz = png_size(f1)
    R.check('全屏截图尺寸等于屏幕尺寸', sz == (B.W, B.H), f'{sz} / 屏幕 {(B.W, B.H)}')
    if sz:
        from PIL import Image
        im = Image.open(f1).convert('RGB')
        colors = {im.getpixel((x, y)) for x in range(0, B.W, 97) for y in range(0, B.H, 89)}
        R.check('全屏截图不是空白画面', len(colors) > 20, f'抽样只有 {len(colors)} 种颜色')
    stop(p, log)

    # 活动窗口：先起 kcalc 并激活，截图尺寸应等于该窗口尺寸（含装饰）
    kp, klog = launch(os.path.join(PREFIX, 'bin', 'kcalc1'), logname='reg_spec_kcalc.log')
    w = None
    for i in range(40):
        time.sleep(0.25); w = B.find_win('kcalc')
        if w: break
    R.check('活动窗口测试前置：kcalc 已建出窗口', w is not None)
    if w:
        # 点 kwm 标题栏（客户区上方 28px）激活——不能点客户区：kcalc 左上角的按钮会切换模式并改窗口大小
        B.mv(w[0] + w[2] // 2, w[1] - 12); B.click(1, 0.1); time.sleep(0.5)
        w2 = B.find_win('kcalc')
        if w2: w = w2                                                # 窗口若有变化以当前几何为准
        B.mv(w[0] + w[2] // 2, w[1] + w[3] // 2, 0.2)
        f2 = os.path.join(tmpd, 'active.png')
        p, log = launch(bin_, '-b', '-n', '-a', '-o', f2, logname='reg_spec_active.log')
        ok, rc = alive_after(p, 8); rc = p.poll() if ok else rc
        R.check('后台活动窗口截图正常退出', rc == 0, f'退出码 {rc}')
        sz = png_size(f2)
        R.check('活动窗口截图尺寸不小于客户区且不超出屏幕', sz is not None and sz[0] >= w[2] and sz[1] >= w[3]
                and sz[0] <= B.W and sz[1] <= B.H, f'{sz} / 客户区 {(w[2], w[3])}')
        stop(p, log)
    stop(kp, klog); time.sleep(0.4)

    # 选区（-k 松开即截）：后台进程等待选区 → 拖出 500x400 → 进程退出、图像尺寸与选区一致
    f3 = os.path.join(tmpd, 'region.png')
    p, log = launch(bin_, '-b', '-n', '-r', '-k', '-o', f3, logname='reg_spec_region.log')
    ov = wait_overlay(6)
    R.check('后台选区模式弹出覆盖层', ov is not None)
    if ov:
        B.drag(400, 300, 899, 699, steps=12, dt=0.03)
        ok, rc = alive_after(p, 6); rc = p.poll() if ok else rc
        R.check('选区松开后后台进程退出', rc == 0, f'退出码 {rc}（覆盖层选区后应结束）')
        sz = png_size(f3)
        R.check('选区截图尺寸与拖出的选区一致', sz is not None and abs(sz[0] - 500) <= 1 and abs(sz[1] - 400) <= 1, f'{sz}')
    else:
        stop(p, log)
    stop(p, log)

    # 剪贴板：进程保持存活并持有 CLIPBOARD；能被第三方工具读出一张与屏幕同尺寸的图
    B.sh('xdotool', 'key', 'Escape')
    p, log = launch(bin_, '-b', '-n', '-c', '-f', logname='reg_spec_clip.log')
    time.sleep(2.0)
    R.check('复制到剪贴板后进程仍存活（持有剪贴板）', p.poll() is None)
    data = subprocess.run(['xclip', '-selection', 'clipboard', '-t', 'image/png', '-o'],
                         capture_output=True, env={**os.environ, 'DISPLAY': D}).stdout
    pngsig = data[:8] == b'\x89PNG\r\n\x1a\n' if data else False
    R.check('剪贴板里能读到 PNG 图像', pngsig, f'{len(data or b"")} 字节')
    if pngsig:
        import io
        from PIL import Image
        sz = Image.open(io.BytesIO(data)).size
        R.check('剪贴板图像尺寸等于屏幕尺寸', sz == (B.W, B.H), f'{sz}')
    stop(p, log)

    # 帮助：全部中文（含多字节 msgid 的用法行）；错误路径：非零退出并给出中文原因
    r = B.sh(os.path.join(HERE, 'run.sh'), bin_, '--help', env={**os.environ, 'K1T_PREFIX': PREFIX})
    R.check('--help 输出以中文用法行开头', r.stdout.startswith('用法：'), r.stdout[:40])
    R.check('--help 没有残留英文选项说明', 'Capture the' not in r.stdout and 'Show this help' not in r.stdout)
    r = B.sh(os.path.join(HERE, 'run.sh'), bin_, '--bogus', env={**os.environ, 'K1T_PREFIX': PREFIX})
    R.check('未知选项 → 非零退出', r.returncode != 0, f'退出码 {r.returncode}')
    R.check('未知选项的报错是中文', '未知选项' in (r.stdout + r.stderr), (r.stdout + r.stderr)[-60:])
    r = B.sh(os.path.join(HERE, 'run.sh'), bin_, '-b', '-n', '-f', '-o', '/nonexistent-dir/x.png',
             env={**os.environ, 'K1T_PREFIX': PREFIX})
    R.check('保存到不存在的目录 → 非零退出', r.returncode != 0, f'退出码 {r.returncode}')

def t_kspectacle_gui(R):
    """kspectacle 默认启动（矩形区域）→ 拖选 → 双击接受 → 主窗口显示结果；Esc 取消 → 空界面；-E 打开已有图"""
    bin_ = os.path.join(PREFIX, 'bin', 'kspectacle')
    p, log = launch(bin_, logname='reg_spec_gui.log')
    try:
        ov = wait_overlay(8)
        R.check('默认启动先出现选区覆盖层', ov is not None)
        if not ov: return
        B.drag(400, 300, 1000, 700, steps=14, dt=0.03)
        time.sleep(0.5)
        B.shot('reg_spec_sel')
        B.mv(700, 500, 0.2); B.click(1, 0.15); time.sleep(0.12); B.click(1, 0.15)     # 双击接受
        t0 = time.time(); main = None
        while time.time() - t0 < 5:
            main = B.find_win('Spectacle')
            if main: break
            time.sleep(0.2)
        R.check('接受选区后主窗口重新出现', main is not None)
        ov2 = wait_overlay(1)
        R.check('接受选区后覆盖层消失', ov2 is None)
        if main:
            x, y, ww, hh = main[:4]
            from PIL import Image
            # 「主窗口已映射」不等于「截图已画上」：等到画幅里真的出现非单色内容（至多 5 秒）再判定，
            # 不赌一段固定的 sleep——全量电池里负载一变，抓到的就是还没画完的空白窗
            def sampled():
                B.shot('reg_spec_result')
                im = Image.open(f'{B.S}/reg_spec_result.png').convert('RGB')
                return {im.getpixel((x + xx, y + yy)) for xx in range(320, ww - 260, 37) for yy in range(60, hh - 120, 31)}
            def painted():
                c = sampled()
                return c if len(c) > 10 else None
            colors = B.wait_until(painted, timeout=5) or sampled()
            R.check('主窗口画幅里显示了截图（非单色）', len(colors) > 10, f'抽样 {len(colors)} 种颜色')
        bad = [l for l in read(os.path.join(LOG, 'reg_spec_gui.log')).splitlines()
               if 'No such slot' in l or 'No such signal' in l or 'Incompatible sender' in l]
        R.check('主窗口日志无失效连接告警', not bad, bad[0][-100:] if bad else '')
        R.check('接受选区后进程仍存活', p.poll() is None)
    finally:
        stop(p, log)
    # Esc 取消：回到空界面
    p, log = launch(bin_, '-r', logname='reg_spec_esc.log')
    try:
        ov = wait_overlay(8)
        R.check('按 -r 启动出现选区覆盖层', ov is not None)
        B.key('Escape')
        t0 = time.time(); main = None
        while time.time() - t0 < 5:
            main = B.find_win('Spectacle')
            if main: break
            time.sleep(0.2)
        R.check('Esc 取消选区后回到主窗口', main is not None)
        R.check('Esc 取消后覆盖层消失', wait_overlay(1) is None)
        R.check('Esc 取消后进程仍存活', p.poll() is None)
    finally:
        stop(p, log)
    # -E：打开已有截图
    src = os.path.join(ROOT, 'spec', 'full.png')
    if os.path.exists(src):
        p, log = launch(bin_, '-i', '-E', src, logname='reg_spec_edit.log')
        try:
            t0 = time.time(); main = None
            while time.time() - t0 < 6:
                main = B.find_win('Spectacle')
                if main: break
                time.sleep(0.2)
            R.check('-E 打开已有截图并显示主窗口', main is not None)
            R.check('-E 打开后进程仍存活', p.poll() is None)
        finally:
            stop(p, log)

def t_kspectacle_dbus(R):
    """DBus：-s 模式取得 org.kde.Spectacle 属主权 → FullScreen 调用 → ScreenshotTaken 信号带文件路径 → 退出"""
    bin_ = os.path.join(PREFIX, 'bin', 'kspectacle')
    # dbus 工具一律用沙箱会话的私有总线（取自沙箱 kpanel 的环境）。不能「取不到就用调用方环境」：
    # 那样在沙箱没起来时会回落到开发者真机会话的总线上去查询、去调 org.kde.Spectacle
    env = proc_env_of_session()
    has_bus = bool(env and env.get('DBUS_SESSION_BUS_ADDRESS'))
    R.check('沙箱会话的私有 D-Bus 可用', has_bus,
            '' if has_bus else ('沙箱没起来' if not env else 'kpanel 环境里没有 DBUS_SESSION_BUS_ADDRESS'))
    if not env:
        return
    r = B.sh('dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.DBus', '/org/freedesktop/DBus',
             'org.freedesktop.DBus.NameHasOwner', 'string:org.kde.Spectacle', env=env)
    pre = 'boolean true' in r.stdout
    p, log = launch(bin_, '-s', logname='reg_spec_dbus.log')
    try:
        t0 = time.time(); owned = False
        while time.time() - t0 < 6 and not owned and p.poll() is None:
            r = B.sh('dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.DBus', '/org/freedesktop/DBus',
                     'org.freedesktop.DBus.NameHasOwner', 'string:org.kde.Spectacle', env=env)
            owned = 'boolean true' in r.stdout
            time.sleep(0.2)
        R.check('-s 模式取得 org.kde.Spectacle 属主权', owned and not pre, '已有属主' if pre else r.stderr[-80:])
        mon = subprocess.Popen(['dbus-monitor', '--session', "type='signal',interface='org.kde.Spectacle'"],
                               stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env)
        r = B.sh('dbus-send', '--session', '--print-reply', '--dest=org.kde.Spectacle', '/',
                 'org.kde.Spectacle.FullScreen', 'int32:0', env=env)
        R.check('FullScreen 调用得到应答', r.returncode == 0, r.stderr[-80:])
        ok, rc = alive_after(p, 8); rc = p.poll() if ok else rc
        R.check('DBus 截图后进程退出', rc == 0, f'退出码 {rc}（在跑则属主未退出）')
        try:
            out = mon.communicate(timeout=3)[0].decode('utf-8', 'replace')
        except subprocess.TimeoutExpired:
            mon.kill(); out = mon.communicate()[0].decode('utf-8', 'replace')
        R.check('总线上出现 ScreenshotTaken 信号', 'ScreenshotTaken' in out, out[-160:])
        m = re.search(r'string "([^"]+\.png)"', out)
        path = m.group(1) if m else ''
        R.check('ScreenshotTaken 带出的文件存在', bool(path) and os.path.exists(path), path or '未解析到路径')
    finally:
        stop(p, log)

def t_kspectacle_print(R):
    """Print 键 → kwm 全局快捷键拉起 kspectacle（矩形区域）→ Esc 取消后主窗口仍在"""
    for pid in procs('kspectacle'):
        try: os.kill(pid, signal.SIGKILL)
        except Exception: pass
    time.sleep(0.4)
    B.key('Print')
    ov = wait_overlay(6)
    R.check('按 Print 键拉起截图（出现选区覆盖层）', ov is not None)
    if ov:
        B.key('Escape')
        t0 = time.time(); main = None
        while time.time() - t0 < 5:
            main = B.find_win('Spectacle')
            if main: break
            time.sleep(0.2)
        R.check('Esc 取消后截图主窗口仍在', main is not None)
    for pid in procs('kspectacle'):
        try: os.kill(pid, signal.SIGTERM)
        except Exception: pass

def proc_env_of_session():
    """沙箱会话环境：取自沙箱 kpanel 的 environ（含私有 dbus 地址与 :95）"""
    for pid in procs('kpanel'):
        return proc_env(pid)
    return None

# ──────────────────────── kvt：转义序列解析 / 键盘 / 颜色 / 粘贴 / 鼠标 ────────────────────────
# 这一组是终端模糊测试（kvt_fuzz.py）查出的缺陷的永久回归：OSC 不认 ST 终止符、reset 后输出仍被吞、
# 滚动区外行移动越界、DECCOLM 缩小文字区、参数溢出，以及对齐现代 xterm 的新能力（256 色、
# xterm-256color 键序、括号粘贴、SGR 鼠标、IUTF8）。判定尽量不靠图像：用「向终端询问光标位置」
# （DSR，ESC[6n）和「子进程在 raw 模式下收下的原始输入」做无视觉的精确判据。

def kvt_win_of(pid, timeout=8):
    """按进程号找到该 kvt 自己建的窗口（_NET_WM_PID），等几何稳定；返回 (win, x, y, w, h) 或 None。
    不能只按类名或标题找：沙箱会话自带的终端、被输出改写的标题都会干扰"""
    win = None
    t0 = time.time()
    while time.time() - t0 < timeout and win is None:
        for w in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kvt').stdout.split():
            if re.search(r'= %d\s' % pid, B.sh('xprop', '-id', w, '_NET_WM_PID').stdout + ' '):
                win = w
                break
        if win is None:
            time.sleep(0.2)
    if win is None:
        return None
    def geom():
        m = re.search(r'Absolute upper-left X:\s+(-?\d+)\s+Absolute upper-left Y:\s+(-?\d+)'
                      r'.*?Width:\s+(\d+).*?Height:\s+(\d+)', B.sh('xwininfo', '-id', win).stdout, re.S)
        return tuple(int(v) for v in m.groups()) if m else None
    last = None; same = 0; g = geom()
    for i in range(24):
        g = geom()
        same = same + 1 if g == last else 0
        if same >= 2:
            break
        last = g
        time.sleep(0.25)
    return (win,) + g if g else None

def wait_file(path, timeout):
    """等文件出现；超时返回 False"""
    t0 = time.time()
    while time.time() - t0 < timeout:
        if os.path.exists(path) and os.path.getsize(path) >= 0:
            return True
        time.sleep(0.05)
    return False

def kvt_probe(tag, seq, extra_env=None):
    """让一个新 kvt 吃掉原始字节 seq，随后发 DSR（ESC[6n）问光标位置。子进程在 raw 模式下把应答
    收进文件并落完成标记。返回 dict：pos=(行,列) 或 None、alive、size=(行数,列数)、geom=(x,y,w,h)、
    log=进程输出。DSR 应答证明「询问之前的所有输出都已处理完」——不靠定时等待"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    seqf, outf, done = (os.path.join(d, tag + s) for s in ('.bin', '.out', '.done'))
    open(seqf, 'wb').write(seq)
    for f in (outf, done):
        if os.path.exists(f): os.unlink(f)
    body = ("stty -echo; cat '%s'; stty raw -echo; printf '\\033[6n'; dd bs=64 count=1 of='%s' 2>/dev/null; : > '%s'; sleep 60"
            % (seqf, outf, done))
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', body, logname='reg_kvtparser.log')
    w = kvt_win_of(p.pid)
    got = wait_file(done, 8)
    data = open(outf, 'rb').read() if os.path.exists(outf) else b''
    alive = p.poll() is None
    stop(p, log)
    m = re.search(rb'\x1b\[(\d+);(\d+)R', data)
    return dict(pos=(int(m.group(1)), int(m.group(2))) if m else None, alive=alive, got=got,
                geom=w[1:] if w else None, raw=data, log=read(os.path.join(LOG, 'reg_kvtparser.log')))

def end_raw_reader(pidf):
    """结束 kvt_raw_input 的读取进程：按 <tag>.pid 里记下的进程号发 SIGTERM（timeout 会把信号转给它
    带的 cat）。发之前核对 /proc 里确实是 timeout——进程号是子进程 shell 刚写下的，核对只为防万一
    它已经退出、进程号被别的进程复用。返回是否发出了信号"""
    try:
        pid = int(open(pidf).read().strip())
        comm = open(f'/proc/{pid}/comm').read().strip()
    except (OSError, ValueError):
        return False
    if comm != 'timeout':
        return False
    try:
        os.kill(pid, signal.SIGTERM)
    except OSError:
        return False
    return True

def kvt_raw_input(tag, setup, actions, cap=60):
    """开一个 kvt：子进程按 setup（发给终端的转义序列）设置模式后进入 raw 读（把收到的原始输入
    写进文件）；actions(win, geom) 里用 xdotool 发键盘/鼠标。返回 (收到的字节, 子进程写出的附注文件
    内容字典, 进程是否存活, 日志文本)。
    ┌─ What : 「输入发完 → 结束读取 → 落完成标记」靠标记同步，不靠定时：读取进程带 60 秒兜底上限
    │        （cap）启动，并把自己的进程号写进 <tag>.pid；actions() 返回后由本函数结束它，再等
    │        子进程落地的 <tag>.done
    │  Why  : 此前是「固定读 3 秒」——13 个按键发完本身就要 2.5 秒左右，机器一忙最后一个键就落在
    │        窗口之外，断言收到的字节序列被截断（2026-11-29 实测，回归电池因此偶发失败）
    │  How  : 伪代码：清掉本标签的旧文件 → 子进程 shell：发 setup → stty raw → 写附注文件
    │          → 后台起「timeout --foreground cap cat > 文件」并把 $! 写进 <tag>.pid → 等它结束
    │          → 落完成标记 <tag>.done → sleep（终端保持活着，等测试收场）
    │          本函数：等窗口出现 → 等读取进程就位 → 发输入 → 结束读取进程 → 等 <tag>.done
    │          → 读收到的字节
    └─────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    base = os.path.join(d, tag)
    outf, pidf, done, notef = base + '.in', base + '.pid', base + '.done', base + '.note'
    for f in os.listdir(d):
        if f.startswith(tag + '.'):
            os.unlink(os.path.join(d, f))
    # 附注文件：setup 之后、进入 raw 读之前把 TERM 等写出来
    # timeout 必须加 --foreground：缺省它把 cat 放进后台进程组，cat 一读终端就拿到 EIO 退出，什么也收不到。
    # 读取进程作为后台作业启动，stdin 必须显式接回 /dev/tty——不开作业控制的 shell 给后台作业的
    # 标准输入是 /dev/null（POSIX 规定），不接回来 cat 立刻读到文件尾退出。这里的 sh -c 不开作业控制，
    # 后台起的 timeout/cat 仍在终端的前台进程组里，读取正常。
    body = ("printf '%s'; stty raw -echo; printf '%%s' \"$TERM\" > '%s'; "
            "timeout --foreground %d cat < /dev/tty > '%s' & echo $! > '%s'; wait \"$(cat '%s')\"; : > '%s'; sleep 60"
            % (setup, notef, int(cap), outf, pidf, pidf, done))
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', body, logname='reg_kvtinput.log')
    w = kvt_win_of(p.pid)
    if w:
        win, x, y, ww, hh = w
        B.mv(x + ww // 2, y + hh // 2, 0.15)
        B.sh('xdotool', 'windowfocus', '--sync', win)
        wait_file(pidf, 5)        # 读取进程已就位；比它早到的输入也留在终端的原始输入缓冲里，不会丢
        actions(win, (x, y, ww, hh))
    end_raw_reader(pidf)          # 输入发完：结束读取，子进程随即落完成标记
    got_done = wait_file(done, 10)
    data = open(outf, 'rb').read() if os.path.exists(outf) else b''
    note = read(notef)
    alive = p.poll() is None
    stop(p, log)
    return data, note, alive and got_done, read(os.path.join(LOG, 'reg_kvtinput.log'))

def t_kvt_parser(R):
    """kvt 转义序列解析：OSC 终止、RIS、滚动区、DECCOLM、参数上限、备用屏、序列内的控制字符"""
    # 先量屏幕行列：光标移到不存在的远端位置会被钳到右下角
    s = kvt_probe('size', b'\x1b[999;999H')
    if not (s['pos'] and s['alive']):
        R.check('kvt 解析探针可用（DSR 应答）', False, s['log'][-160:])
        return
    rows, cols = s['pos']
    R.check('kvt 解析探针可用（DSR 应答）', rows >= 10 and cols >= 40, f'屏幕 {rows} 行 × {cols} 列')
    E = b'\x1b'
    cases = [
        # (名称, 原始字节, 期望光标 (行, 列))
        ('OSC 以 ST（ESC \\）终止，其后的文字照常上屏', E + b']2;TITLE' + E + b'\\ABC', (1, 4)),
        ('OSC 以 BEL 终止，其后的文字照常上屏', E + b']2;TITLE\x07ABC', (1, 4)),
        ('没终止的 OSC 被 ESC c 取消：reset 生效', E + b']2;TITLE' + E + b'c' + E + b'[5;10HXYZ', (5, 13)),
        ('没终止的 OSC 被 ESC 取消，转义序列照常处理', E + b']0;x' + E + b'[7;3HOK', (7, 5)),
        ('RIS 清掉挂起的自动换行：第一个字符留在首行', E + b'[1;%dHX' % cols + E + b'cA', (1, 2)),
        ('滚动区（1–5 行）之下、末行发 ESC D：停在最末行', E + b'[1;5r' + E + b'[%d;1H' % rows + E + b'D', (rows, 1)),
        ('滚动区（1–5 行）上边距处发 ESC D：下移一行而不是下卷', E + b'[1;5r' + E + b'[1;1H' + E + b'D', (2, 1)),
        ('滚动区（6–10 行）之上、首行发 ESC M：停在首行', E + b'[6;10r' + E + b'[1;1H' + E + b'M', (1, 1)),
        ('参数远超 int：钳到右下角，不崩溃', E + b'[99999999999999999999;99999999999999999999H', (rows, cols)),
        ('ESC[999M：删到屏底不崩溃', E + b'[999M' + E + b'[2;2H', (2, 2)),
        ('DECCOLM 开关一轮：屏幕行列不变', E + b'[?3h' + E + b'[?3l' + E + b'[999;999H', (rows, cols)),
        ('序列中间的换行被执行、序列继续解析', E + b'[\n5;5H', (5, 5)),
        ('ESC[s / ESC[u 保存恢复光标', E + b'[s' + E + b'[9;9H' + E + b'[u', (1, 1)),
        ('备用屏 1049：切过去光标归位，切回来恢复原位', E + b'[3;3H' + E + b'[?1049h' + E + b'[%d;%dH' % (rows, cols)
         + E + b'[?1049l', (3, 3)),
        ('reset 之后的 DECOM：光标按绝对坐标走', E + b'[?6h' + E + b'c' + E + b'[4;4H', (4, 4)),
    ]
    for i, (name, seq, want) in enumerate(cases):
        r = kvt_probe('c%02d' % i, seq)
        R.check(name, r['alive'] and r['pos'] == want,
                f'光标 {r["pos"]}（期望 {want}）' + ('' if r['alive'] else ' 进程已退出'))

def t_kvt_keys(R):
    """kvt 键盘序列对齐 terminfo xterm-256color：Home/End/Insert/Delete、F1–F5/F12、光标键两种模式；
    子进程拿到的 TERM"""
    E = b'\x1b'
    keys = [('Home', E + b'OH'), ('End', E + b'OF'), ('Insert', E + b'[2~'), ('Delete', E + b'[3~'),
            ('F1', E + b'OP'), ('F2', E + b'OQ'), ('F3', E + b'OR'), ('F4', E + b'OS'), ('F5', E + b'[15~'),
            ('F12', E + b'[24~'), ('Up', E + b'[A'), ('Down', E + b'[B'), ('Prior', E + b'[5~'), ('Next', E + b'[6~')]
    def press_all(win, g):
        for k, _ in keys:
            B.sh('xdotool', 'key', k); time.sleep(0.12)
    data, note, ok, log = kvt_raw_input('keys', '', press_all)
    want = b''.join(v for _, v in keys)
    R.check('Home/End/Insert/Delete、F1–F5/F12、光标/翻页键发出 xterm 序列', ok and data == want,
            f'收到 {data!r}' if data != want else '')
    data, note, ok, log = kvt_raw_input('appkeys', E.decode('latin1') + '[?1h',
                                       lambda win, g: (B.sh('xdotool', 'key', 'Up'), time.sleep(0.12),
                                                       B.sh('xdotool', 'key', 'Left'), time.sleep(0.12)))
    R.check('ESC[?1h 应用光标键模式：方向键发 ESC OA / ESC OD', ok and data == E + b'OA' + E + b'OD', f'收到 {data!r}')
    R.check('子进程的 TERM 是 xterm-256color', note.strip() in ('xterm-256color', 'xterm') and 'xterm' in note,
            f'TERM={note.strip()!r}')

def t_kvt_color(R):
    """kvt 颜色：256 色调色板的背景色、ANSI 亮色前景、真彩色就近归并；未知 SGR 不往输出刷屏"""
    E = b'\x1b'
    # 第一行：背景色——调色板红 196 / 绿 46 / 蓝 21、真彩色 (0,0,255)、调色板橙 208、ANSI 普通红背景 41
    # 第二行：前景色——ANSI 亮红 91、粗体 + 调色板橙、调色板绿、真彩色 (0,255,0)
    seq = (E + b'H' + E + b'[48;5;196m  ' + E + b'[0m' + E + b'[48;5;46m  ' + E + b'[0m' + E + b'[48;5;21m  ' + E + b'[0m'
           + E + b'[48;2;0;0;255m  ' + E + b'[0m' + E + b'[48;5;208m  ' + E + b'[0m' + E + b'[41m  ' + E + b'[0m\r\n'
           + E + b'[91mX' + E + b'[0m ' + E + b'[1;38;5;208mO' + E + b'[0m ' + E + b'[38;5;46mZ' + E + b'[0m ' + E + b'[38;2;0;255;0mW'
           + E + b'[0m ' + E + b'[3;9mI' + E + b'[0m ' + E + b'[58;5;196;4mU' + E + b'[0m\r\n'
           + E + b'[>4;1mN' + E + b'[0m')
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    seqf = os.path.join(d, 'color.bin'); open(seqf, 'wb').write(seq)
    done = os.path.join(d, 'color.done')
    if os.path.exists(done): os.unlink(done)
    # 字号用大号：字形笔画足够粗，才有「纯色」像素可查（小字号全是抗锯齿过渡色）
    body = "stty -echo; cat '%s'; : > '%s'; sleep 60" % (seqf, done)
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-vt_size', 'large', '-e', 'sh', '-c', body,
                    logname='reg_kvtcolor.log')
    w = kvt_win_of(p.pid)
    ok = wait_file(done, 6) and w is not None
    time.sleep(0.6)
    if w:
        win, x, y, ww, hh = w
        B.shot('reg_kvtcolor')
        im = Image.open(f'{B.S}/reg_kvtcolor.png').convert('RGB').crop((x, y, x + ww, y + hh))
        W2, H2 = im.size
        def near(c, t=14):
            return sum(1 for q in im.getdata() if abs(q[0]-c[0]) <= t and abs(q[1]-c[1]) <= t and abs(q[2]-c[2]) <= t)
        n_red, n_grn, n_blu, n_org = near((255,0,0)), near((0,255,0)), near((0,0,255)), near((255,135,0))
        n_cd = near((205,0,0))                    # 缺省配色方案的 ANSI 普通红（作背景时用）
        # 前景色只看第二行文字所在的行带。字形经抗锯齿后没有纯色像素，取「离白色最远」的像素归类。
        # 不能在全窗口范围内取最饱和的像素——那全是第一行的纯色背景块，字形像素排不进样本
        rows1 = [yy for yy in range(H2) if any(q in ((255,0,0),(0,255,0),(0,0,255),(205,0,0)) for q in im.crop((0, yy, W2, yy+1)).getdata())]
        y0 = min(rows1) if rows1 else 0
        y1 = y0
        for yy in sorted(rows1):
            if yy == y1 + 1:
                y1 = yy
            elif yy > y1 + 1:
                break
        band = list(im.crop((0, y1 + 2, W2, y1 + 2 + (y1 - y0 + 1) + 4)).getdata()) if rows1 else []
        cand = [q for q in band if (max(q) - min(q)) > 60]
        sat = sorted(cand, key=lambda q: -(max(q) - min(q)))[:600]
        def has(pred):
            return any(pred(q) for q in sat)
        # kvt 的配色方案：前景色一律取亮色变体，背景色取普通色（缺省类型：前景 #ff0000 / 背景 #cd0000；
        # Linux 控制台类型：前景 #ff5555 / 背景 #b21818；ANSI 类型两者同为 #ff0000）
        bright_red = has(lambda q: q[0] >= 240 and q[1] <= 90 and abs(q[1] - q[2]) <= 8 and q[1] < q[0] - 150)
        green_fg = has(lambda q: q[1] >= 240 and q[0] <= 40 and q[2] <= 40)
        orange_fg = has(lambda q: q[0] >= 230 and 95 <= q[1] <= 175 and q[2] <= 60)
        n_fg = len(cand)
    else:
        n_red = n_grn = n_blu = n_org = n_cd = 0; bright_red = green_fg = orange_fg = False; n_fg = 0
    alive = p.poll() is None
    stop(p, log)
    txt = read(os.path.join(LOG, 'reg_kvtcolor.log'))
    R.check('256 色调色板背景色：红 196 / 绿 46 / 蓝 21 / 橙 208 都上了屏',
            n_red >= 60 and n_grn >= 60 and n_blu >= 60 and n_org >= 60, f'红 {n_red} 绿 {n_grn} 蓝 {n_blu} 橙 {n_org} 像素')
    # 真彩色 (0,0,255) 应归到 21 号蓝：蓝色背景块至少有两块（调色板 + 真彩色）
    R.check('真彩色 ESC[48;2;0;0;255m 就近归到调色板蓝（蓝块面积是单块的两倍）', n_blu >= 2 * n_red * 0.8,
            f'蓝 {n_blu} 红 {n_red}')
    R.check('ANSI 普通红作背景 ESC[41m：缺省方案用 #cd0000（ANSI 方案与调色板红同为 #ff0000，红块翻倍）',
            n_cd >= 60 or n_red >= 1.8 * n_grn, f'#cd0000 像素 {n_cd}，红 {n_red} 绿 {n_grn}')
    R.check('ANSI 亮色前景 ESC[91m：亮红上了屏', bright_red, f'前景样本 {n_fg} 像素')
    R.check('粗体 + 调色板前景 ESC[1;38;5;208m：保持橙色，不被换成别的颜色', orange_fg, f'前景样本 {n_fg} 像素')
    R.check('256 色前景 ESC[38;5;46m 与真彩色前景 ESC[38;2;0;255;0m 都是纯绿', green_fg, f'前景样本 {n_fg} 像素')
    R.check('未识别的 SGR / CSI 不再往输出刷屏', 'unkown sgr' not in txt and 'unknown CSI' not in txt, txt[-160:])
    R.check('灌完颜色序列后 kvt 仍存活', alive and ok)

def t_kvt_paste(R):
    """kvt 粘贴：括号粘贴模式（ESC[?2004h）、pty 的 IUTF8（canonical 模式下退格按字符删）"""
    def clip(text):
        # xclip 读完标准输入后派生一个常驻子进程持有选区：它的输出必须丢开，不能继承本进程的——
        # 本进程的输出接的是管道时（… | tail），下游会一直等这个子进程关闭管道
        subprocess.run(['xclip', '-selection', 'clipboard', '-i'], input=text.encode('utf-8'),
                       env=dict(os.environ, DISPLAY=B.D), check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(0.3)
    # ① 程序开了括号粘贴：收到的内容两端必须有 ESC[200~ / ESC[201~
    def do_paste(win, g):
        B.sh('xdotool', 'key', 'shift+Insert'); time.sleep(0.5)
    clip('line1\nline2')
    data, note, ok, log = kvt_raw_input('paste', b'\x1b[?2004h'.decode('latin1'), do_paste)
    E = b'\x1b'
    R.check('括号粘贴模式：Shift+Insert 粘贴的内容两端带 ESC[200~ … ESC[201~',
            ok and data == E + b'[200~line1\rline2' + E + b'[201~', f'收到 {data!r}')
    data, note, ok, log = kvt_raw_input('paste0', '', do_paste)
    R.check('没开括号粘贴时照旧原样粘贴', ok and data == b'line1\rline2', f'收到 {data!r}')
    # ② IUTF8：canonical 模式的 read。粘一个「中」再退格：退格必须删掉整个字符
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    out = os.path.join(d, 'iutf8.out'); done = os.path.join(d, 'iutf8.done')
    for f in (out, done):
        if os.path.exists(f): os.unlink(f)
    body = ("stty -echo; IFS= read -r x; printf '%%s' \"$x\" | od -An -tx1 > '%s'; : > '%s'; sleep 60" % (out, done))
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', body, logname='reg_kvtiutf8.log')
    w = kvt_win_of(p.pid)
    clip('中')
    if w:
        win, x, y, ww, hh = w
        B.mv(x + ww // 2, y + hh // 2, 0.15)
        B.sh('xdotool', 'windowfocus', '--sync', win); time.sleep(0.4)
        B.sh('xdotool', 'key', 'ctrl+shift+v'); time.sleep(0.6)       # 粘贴「中」
        B.sh('xdotool', 'key', 'BackSpace'); time.sleep(0.3)          # 退格应删掉整个字
        B.sh('xdotool', 'type', '--delay', '40', 'ab'); B.sh('xdotool', 'key', 'Return')
    ok = wait_file(done, 8)
    got = open(out).read().split() if ok else []
    alive = p.poll() is None
    stop(p, log)
    R.check('Ctrl+Shift+V 粘贴 + IUTF8：退格删掉整个汉字，程序读到的是 ab',
            ok and got == ['61', '62'], f'读到 {got}')
    R.check('粘贴后 kvt 仍存活', alive)

def t_kvt_mouse(R):
    """kvt SGR 鼠标上报（ESC[?1006h）：按下/松开各报一次，坐标是 1 起的列、行"""
    def click(win, g):
        x, y, ww, hh = g
        B.sh('xdotool', 'mousemove', str(x + 200), str(y + 150)); time.sleep(0.2)
        B.sh('xdotool', 'click', '1'); time.sleep(0.4)
    data, note, ok, log = kvt_raw_input('mouse', b'\x1b[?1000h\x1b[?1006h'.decode('latin1'), click)
    ms = re.findall(rb'\x1b\[<(\d+);(\d+);(\d+)([Mm])', data)
    good = (len(ms) == 2 and ms[0][0] == ms[1][0] == b'0' and ms[0][1:3] == ms[1][1:3]
            and ms[0][3] == b'M' and ms[1][3] == b'm' and int(ms[0][1]) > 1 and int(ms[0][2]) > 1)
    R.check('SGR 鼠标：按下 ESC[<0;列;行M、松开 ESC[<0;列;行m，坐标一致', ok and bool(good), f'收到 {data!r}')
def t_kvt_cells(R):
    """kvt 字符单元格：汉字/表情占 2 列、零宽字符不占列、畸形字节按替换符计 1 列；到列宽才折行；
    鼠标选区复制出来是原样的 UTF-8（此前屏幕缓冲「一字节一格」，汉字被记成 3 列，
    80 列的终端一行只放得下 26 个汉字）"""
    E = b'\x1b'
    cjk = '汉'.encode()
    cases = [
        ('2 个汉字后光标在第 5 列（每字 2 列）', '中文'.encode() + E + b'[6n', (1, 5)),
        ('4 个汉字后光标在第 9 列', '中文测试'.encode() + E + b'[6n', (1, 9)),
        ('27 个汉字（54 列）不折行', cjk * 27 + E + b'[6n', (1, 55)),
        ('40 个汉字正好占满 80 列', cjk * 40 + E + b'[6n', (1, 80)),
        ('混排 ab汉cd：光标在第 7 列', b'ab\xe6\xb1\x89cd' + E + b'[6n', (1, 7)),
        ('表情（4 字节 UTF-8）占 2 列', b'\xf0\x9f\x98\x80ab' + E + b'[6n', (1, 5)),
        ('NFD 的 e + 组合重音只占 1 列', b'e\xcc\x81x' + E + b'[6n', (1, 3)),
        ('孤立续字节算 1 个替换符', b'\x80\xe4\xb8\xad' + E + b'[6n', (1, 4)),
        ('被控制字符打断的半个汉字算 1 个替换符', b'\xe4\xb8' + E + b'c' + E + b'6n', (1, 2)),
        ('右移 3 列再左移 1 列', cjk * 10 + E + b'[3C' + E + b'[D' + E + b'[6n', (1, 23)),
        ('定位到宽字符中间时退回它的第一格', cjk * 10 + E + b'[10G' + E + b'[6n', (1, 9)),
        ('宽字符后面退格：回到该字第一格', cjk * 3 + E + b'[D' + E + b'[6n', (1, 5)),
        ('宽字符在最后一列放不下：留空折到下一行', cjk * 39 + E + b'[1;80H' + cjk + E + b'[6n', (2, 3)),
    ]
    for i, (name, seq, want) in enumerate(cases):
        r = kvt_probe('cell%02d' % i, seq)
        R.check(name, r['alive'] and r['pos'] == want,
                f'光标 {r["pos"]}（期望 {want}）' + ('' if r['alive'] else ' 进程已退出'))
    # 鼠标选区复制：拖选一行「中文ABC混排123」（14 列）→ 剪贴板里应是原样的 UTF-8
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    done = os.path.join(d, 'sel.done')
    if os.path.exists(done): os.unlink(done)
    body = "stty -echo; printf '\\033c中文ABC混排123\\r\\n'; : > '%s'; sleep 60" % done
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', body, logname='reg_kvtsel.log')
    w = kvt_win_of(p.pid)
    got = ''
    if w and wait_file(done, 6):
        time.sleep(0.5)
        win, x, y, ww, hh = w
        # 文字区在客户区 (1, 33) 起，四周留白 MARGIN=4；缺省字号每格 7×20 像素
        cx = lambda c: x + 1 + 4 + c * 7 + 3
        cy = lambda r_: y + 33 + 4 + r_ * 20 + 10
        B.drag(cx(0), cy(0), cx(13), cy(0), steps=14, dt=0.05)
        time.sleep(0.4)
        r = subprocess.run(['xclip', '-selection', 'clipboard', '-o'], capture_output=True,
                           env=dict(os.environ, DISPLAY=B.D), timeout=10)
        got = r.stdout.decode('utf-8', 'replace')
    alive = p.poll() is None
    stop(p, log)
    R.check('鼠标拖选「中文ABC混排123」→ 剪贴板是原样的 UTF-8', got == '中文ABC混排123', f'剪贴板 {got!r}')
    R.check('选区操作后 kvt 仍存活', alive)
# ──────────────────────── StatusNotifierItem 托盘（kpanel 的 SNI host/watcher） ────────────────────────
# 这一组是「托盘重做」的永久回归：按现代 StatusNotifierItem / StatusNotifierWatcher / dbusmenu 规范，
# 用仿 ZCode 形态的假指示器（sni_fake_item.py）验证面板格子的出现、随信号更新、状态显隐、菜单交互、
# 退出回收、两个 watcher 名、多条目与溢出、XEmbed 路径不回归。判定靠协议级真值（窗口属性、
# 中心像素颜色、假指示器收到的 DBus 调用日志），不做图像黄金比对。

SNI_ITEM_ATOM = '_KDE1_SNI_ITEM'
SNI_OVERFLOW_ATOM = '_KDE1_SNI_OVERFLOW'

def _geom_line_re():
    return re.compile(r'^\s*(0x[0-9a-f]+)\s.*?:\s.*?(\d+)x(\d+)\+[+-]?\d+\+[+-]?\d+\s+\+([+-]?\d+)\+([+-]?\d+)\s*$')

def sni_tray_windows(atom=SNI_ITEM_ATOM, want_size=True):
    """面板托盘里带指定 X 属性、且已映射的窗口 [(win, x, y, w, h, value)]（x/y 为屏幕绝对坐标）。
    候选只取 24x24 / 16x16 的窗口（格子尺寸），再逐个 xprop，避免对几百个窗口逐个查属性"""
    res = []
    for l in B.sh('xwininfo', '-root', '-tree').stdout.splitlines():
        m = _geom_line_re().match(l)
        if not m:
            continue
        # 正则分组：1=窗口 2=宽 3=高 4=绝对 x 5=绝对 y。格子高 24 或 16；宽通常等于高，
        # 带 XAyatanaLabel 文字的条目更宽，所以只限制高度并给宽度一个上限
        w, h = int(m.group(2)), int(m.group(3))
        if want_size and (h not in (24, 16) or not (16 <= w <= 400)):
            continue
        wid = m.group(1)
        val = B.sh('xprop', '-id', wid, atom).stdout
        if '=' not in val:
            continue
        state = B.sh('xwininfo', '-id', wid).stdout
        if 'Map State: IsViewable' not in state:
            continue
        res.append((wid, int(m.group(4)), int(m.group(5)), w, h, val.split('=', 1)[1].strip().strip('"')))
    return res

def sni_fake(name, color=''):
    return dict(key=name + '/StatusNotifierItem', name=name, color=color)

def sni_dbus(env, dest, method, *args, path='/StatusNotifierItem'):
    """对假指示器的控制接口 org.kde1.FakeItem 调方法（path：该进程里哪个指示器对象）；返回 dbus-send 的输出"""
    return B.sh('dbus-send', '--session', '--print-reply', f'--dest={dest}', path,
                f'org.kde1.FakeItem.{method}', *args, env=env)

def sni_log(env, dest, path='/StatusNotifierItem'):
    """假指示器某个对象的交互日志 [str]"""
    out = sni_dbus(env, dest, 'GetLog', path=path).stdout
    return [s.strip().strip('"') for s in re.findall(r'string "([^"]*)"', out)]

def sni_launch_fake(fid, color, zcode=True, getall=False, extra=()):
    """启动一个假指示器，等它打印出总线名；返回 (proc, log, dict)。
    extra：同一进程再导出的 SNI 对象 [(路径, 颜色)]（菜单对象在 <路径>/dbusmenu）"""
    logname = f'reg_sni_fake_{fid}.log'
    p, log = launch('python3', os.path.join(HERE, 'sni_fake_item.py'), '--id', str(fid), '--color', color,
                    *( ['--zcode'] if zcode else [] ), *( ['--getall'] if getall else [] ),
                    *( [f'--extra={ep}:{c}' for ep, c in extra] ), logname=logname)
    name = None
    def got_name():
        nonlocal name
        m = re.search(r'(org\.freedesktop\.StatusNotifierItem-\d+-\d+) registered', read(os.path.join(LOG, logname)))
        if m:
            name = m.group(1)
        return bool(m)
    B.wait_until(got_name, timeout=10)
    return p, log, sni_fake(name or '', color)

def sni_popup_windows():
    """当前可见的、类名 kpanel 的小窗口（菜单 / 溢出面板）[(win, x, y, w, h)]——排除面板自身几种固定尺寸的窗口"""
    res = []
    for wid in B.sh('xdotool', 'search', '--onlyvisible', '--class', 'kpanel').stdout.split():
        g = B.sh('xdotool', 'getwindowgeometry', '--shell', wid).stdout
        d = dict(l.split('=', 1) for l in g.splitlines() if '=' in l)
        try:
            x, y, w, h = int(d['X']), int(d['Y']), int(d['WIDTH']), int(d['HEIGHT'])
        except KeyError:
            continue
        if 40 <= w <= 600 and 20 <= h <= 600 and not (w >= B.W // 2) and not (w <= 12):
            res.append((wid, x, y, w, h))
    return res

def sni_center_pixel(x, y, w, h):
    im = Image.open(B.shot('reg_sni_px')).convert('RGB')
    return im.getpixel((x + w // 2, y + h // 2))

def t_sni_tray(R):
    """StatusNotifierItem 托盘：kpanel 同时是 watcher（两个总线名）与 host。
    ┌─ Why  : 原实现只认 ≤256 像素的像素图（Electron 应用只给 1024x1024 → 空格子）、不订阅指示器信号、
    │        右键在界面线程阻塞、托盘宽度写死只放得下 3 个图标——zcode / workbuddy 不显示的直接原因。
    │ How  : 伪代码（全部用 wait_until 等画面/协议真值，不赌固定 sleep）——
    │        ① 注册 → 面板出现带 _KDE1_SNI_ITEM 属性的格子，中心像素 = 假指示器颜色
    │        ② SetColor → NewIcon → 中心像素变新颜色
    │        ③ Status=Passive → 格子消失；Active → 恢复
    │        ④ 右键 → 出现 dbusmenu 生成的菜单；打开期间 PokeMenu（LayoutUpdated / ItemsPropertiesUpdated）
    │           不崩；Down+Return → 假指示器收到 Event(1,clicked)；Down×3+Right+Down+Return 惰性子菜单 → Event(5)
    │           禁用项 Down×2+Return 不产生 Event(2)
    │        ④b 假指示器 AboutToShow/GetLayout 各慢 600ms（SetMenuDelay）；先让 15 个别的格子各挂一个慢会话把分配器里
    │           会话尺寸的空闲块排空（地址复用才确定），再对目标格子连点两次右键：第二击销毁在途的旧会话 → 其 AboutToShow
    │           应答不得再触发 GetLayout（日志 GetLayout:0:-1 恰 1 次）、菜单高度与单击相同（条目不翻倍）、
    │           Down×i+Return 的 Event 序列 == 布局可点条目顺序 [1, 6, 7]
    │        ⑤ 第二个假指示器走 GetAll 路径也能显示；左/中/滚轮分别到达 Activate/SecondaryActivate/Scroll
    │        ⑤c 同一进程导出两个 SNI 对象（/StatusNotifierItem=A、/ItemB=B，各带 dbusmenu 对象）：信号按
    │           （发送者, 对象路径）归属——对 B SetColor/SetStatus/SetLabel 只有 B 的格子变、A 不动；
    │           右键 B 弹 B 自己的菜单，poke 后选中 → Event 记在 B 的日志（原 host 只按发送者取第一个命中，
    │           B 的信号全记到 A 头上，B 永不更新）
    │        ⑥ Quit → 格子消失，kpanel 仍活
    │        ⑦ 两个 watcher 总线名都由 kpanel 持有；RegisteredStatusNotifierItems 含「服务名/StatusNotifierItem」；
    │           IsStatusNotifierHostRegistered=true、ProtocolVersion=0
    │        ⑧ 同时注册 12 个 → 全部可见（各格中心像素=各自颜色）或溢出按钮可用（点开有含其余图标的弹出面板）
    │        ⑨ XEmbed 不回归：nm-applet（真实 GTK XEmbed 客户端）嵌入面板、退出后槽位回收
    └────────────────────────────────────────────────────────────────────────────"""
    B.sync_screen()         # 面板区域的判定要用虚拟屏真实高度
    env = proc_env_of_session()
    has_bus = bool(env and env.get('DBUS_SESSION_BUS_ADDRESS'))
    R.check('前置：沙箱会话的私有 D-Bus 可用', has_bus, '' if has_bus else '沙箱没起来')
    if not has_bus:
        return
    started = []            # 本次启动的 (进程, 日志) 句柄，finally 里统一收场
    def start(*a, **k):
        p, log, info = sni_launch_fake(*a, **k)
        started.append((p, log))
        return info
    def win_of(key):
        hits = [w for w in sni_tray_windows() if w[5] == key]
        return hits[0] if hits else None
    try:
        # ① 注册 → 格子出现、颜色正确（ZCode 形态：GetAll 报错、IconName 报错、仅一张 1024x1024 像素图）
        a = start(1, 'FF00FF', zcode=True)
        R.check('① 注册后面板出现该指示器的格子', bool(B.wait_until(lambda: win_of(a['key']), timeout=10)), a['name'])
        w = win_of(a['key'])
        if w:
            R.check('① 格子中心像素 = 假指示器的颜色（1024x1024 像素图缩放合成）',
                    B.wait_until(lambda: sni_center_pixel(*w[1:5]) == (255, 0, 255), timeout=6),
                    str(sni_center_pixel(*w[1:5])))
        # ② NewIcon
        sni_dbus(env, a['name'], 'SetColor', 'string:00FF00')
        R.check('② SetColor → NewIcon → 格子随之换色',
                B.wait_until(lambda: (w := win_of(a['key'])) and sni_center_pixel(*w[1:5]) == (0, 255, 0), timeout=8))
        # ③ Passive / Active
        sni_dbus(env, a['name'], 'SetStatus', 'string:Passive')
        R.check('③ Status=Passive → 格子消失', B.wait_until(lambda: win_of(a['key']) is None, timeout=6))
        sni_dbus(env, a['name'], 'SetStatus', 'string:Active')
        R.check('③ Status=Active → 格子恢复', B.wait_until(lambda: win_of(a['key']) is not None, timeout=6))
        sni_dbus(env, a['name'], 'SetStatus', 'string:NeedsAttention')
        wa = B.wait_until(lambda: win_of(a['key']), timeout=6)
        R.check('③ Status=NeedsAttention → 格子仍显示（无 Attention 图时沿用普通图标）',
                bool(wa) and B.wait_until(lambda: sni_center_pixel(*wa[1:5]) == (0, 255, 0), timeout=4))
        sni_dbus(env, a['name'], 'SetStatus', 'string:Active')
        # XAyatanaLabel（Ayatana 扩展）：经 PropertiesChanged 通知，图标右侧画出文字 → 格子变宽；清空后恢复
        w0 = win_of(a['key'])
        sni_dbus(env, a['name'], 'SetLabel', 'string:abc')
        wl = B.wait_until(lambda: (win_of(a['key']) or (0, 0, 0, 0, 0, 0))[3] > w0[3] + 8, timeout=6)
        R.check('⑤ XAyatanaLabel：PropertiesChanged 后图标右侧画出文字（格子变宽）', bool(wl), str(win_of(a['key'])))
        sni_dbus(env, a['name'], 'SetLabel', 'string:')
        R.check('⑤ XAyatanaLabel 清空后格子恢复原宽', B.wait_until(lambda: (win_of(a['key']) or (0, 0, 0, 0, 0, 0))[3] == w0[3], timeout=6))
        # ④ 右键 → dbusmenu 菜单；打开期间 poke；键盘选中。每一步都等菜单真正出现/消失再按键
        def popups():
            return sni_popup_windows()
        def open_menu():
            base = set(p[0] for p in popups())
            w = win_of(a['key'])
            B.mv(w[1] + w[3] // 2, w[2] + w[4] // 2)
            B.sh('xdotool', 'click', '3')
            return B.wait_until(lambda: [p for p in popups() if p[0] not in base and p[3] >= 100 and p[4] >= 60], timeout=8)
        def keys(seq, dt=0.4):
            for k in seq:
                B.sh('xdotool', 'key', k); time.sleep(dt)
        menu = open_menu()
        R.check('④ 右键弹出由 DBusMenu 生成的菜单', bool(menu), str(menu))
        if menu:
            sni_dbus(env, a['name'], 'PokeMenu')
            time.sleep(0.5)
            keys(['Down', 'Return'])
            R.check('④ 菜单打开期间收到 LayoutUpdated/ItemsPropertiesUpdated 后 Down+Return → Event(1,clicked)',
                    B.wait_until(lambda: 'Event:1:clicked' in sni_log(env, a['name']), timeout=5), str(sni_log(env, a['name'])[-3:]))
            R.check('④ 菜单打开期间 kpanel 没崩', len(procs('kpanel')) >= 1)
            B.wait_until(lambda: not popups(), timeout=4)
            # 禁用项不可选中：Down×2 到 "Disabled item"，Return 不应产生 Event:2（菜单也不会关，用 Esc 收场）
            open_menu()
            keys(['Down', 'Down', 'Return'])
            time.sleep(0.5)
            R.check('④ 禁用项（enabled=false）Return 不回发 Event', 'Event:2:clicked' not in sni_log(env, a['name']))
            B.sh('xdotool', 'key', 'Escape')
            B.wait_until(lambda: not popups(), timeout=4)
            # 惰性子菜单：Down×3 到 "Lazy submenu" → 子菜单打开时才 AboutToShow(4)+GetLayout(4,1) 填充 → Right 进入 → Down → Return → Event:5
            # 根菜单拉取时不带子项（惰性）：高亮到 "Lazy submenu" 时才预取 AboutToShow(4)+GetLayout(4,1)
            R.check('④ 惰性子菜单的子项不在根菜单拉取时请求', 'GetLayout:4:1' not in sni_log(env, a['name']),
                    str([x for x in sni_log(env, a['name']) if x.startswith('GetLayout')]))
            open_menu()
            keys(['Down', 'Down', 'Down'])
            lazy_open = B.wait_until(lambda: 'GetLayout:4:1' in sni_log(env, a['name']), timeout=8)
            R.check('④ 惰性子菜单：高亮/打开时才 AboutToShow(4)+GetLayout(4,1) 填充', lazy_open,
                    str([x for x in sni_log(env, a['name']) if x.startswith('GetLayout')]))
            keys(['Right'], 0.8)
            R.check('④ 惰性子菜单弹出为第二个菜单窗口', B.wait_until(lambda: len(popups()) >= 2, timeout=5), str(popups()))
            keys(['Down', 'Return'])
            R.check('④ 选中惰性子菜单的子项 → Event(5,clicked)',
                    B.wait_until(lambda: 'Event:5:clicked' in sni_log(env, a['name']), timeout=5),
                    str([x for x in sni_log(env, a['name']) if x.startswith('Event')]))
            B.sh('xdotool', 'key', 'Escape')
            B.wait_until(lambda: not popups(), timeout=4)
        R.check('④ 菜单交互全部结束后 kpanel 仍存活', len(procs('kpanel')) >= 1)
        # ④b 慢应答 + 连点两次右键：菜单会话销毁必须连带作废它在途的 AboutToShow/GetLayout。
        #     缺陷形态：假指示器把 AboutToShow/GetLayout 各延迟 600ms；第一击的会话还在等 AboutToShow 应答时第二击
        #     到来 → 旧会话被删、新会话落在同一堆地址 → 旧应答按地址命中新会话 → GetLayout 发了两次、菜单条目
        #     翻倍（高度 166→328）。修法：待处理调用按单调递增的会话代号归属，销毁统一走 destroyMenuSession 作废。
        #     确定性做法：「旧会话的地址被新会话复用」取决于分配器状态（glibc 的 tcache 满不满），单凭两击时有时无
        #     （沙箱实测未修的 host 约 4 成概率翻倍）。所以先对另外 15 个格子各点一次右键、让 15 个慢会话（延迟 8s，
        #     超过 host 的 5s 超时，菜单永远不会弹出）都挂着——它们把会话对象那个尺寸级的空闲块占满排空；再对目标
        #     格子连点两击（间隔 150ms）：第一击的会话释放后必被第二击原址复用，未修的 host 必现翻倍（沙箱实测 4/4）。
        #     不变量（tail = 自排空起目标对象自己的日志尾部；参照高度取同一延迟下单击右键打开的菜单——相对量，不靠固定坐标）：
        #       I1 两击都到达：AboutToShow:0 恰 2 条——证明确实形成了「旧会话在途时被销毁」的前置条件，否则本组断言无意义
        #       I2 只请求一次布局：GetLayout:0:-1 恰 1 条——旧会话的 AboutToShow 应答不得再触发第二次 GetLayout
        #       I3 条目不翻倍：连点后打开的菜单高度 == 单击参照高度
        #       I4 逐个触发：键盘「向下 i 次 + 回车」的 Event id 序列 == 布局里可点条目的顺序 [1, 6, 7]
        #          （2 禁用、3 分隔线、4 惰性子菜单不可「点」；TQt3 键盘导航跳过分隔线但不跳过禁用项，落点顺序 1,2,4,6,7）
        #     注：键盘落点 = (按下次数−1) mod 可聚焦项数，翻倍菜单的可聚焦项数恰为两倍、落点不变——I4 只证明菜单可用
        #     且顺序正确，翻倍由 I2/I3 判定
        drain_paths = ['/%s' % chr(ord('B') + i) for i in range(15)]
        d16 = start(80, 'FF00FF', zcode=True, extra=[(p, '00FF00') for p in drain_paths])
        tgt = d16['key']                                     # 目标格子：主对象 /StatusNotifierItem
        drains = [d16['name'] + p for p in drain_paths]
        R.check('④b 前置：16 个格子的假指示器全部出现',
                bool(B.wait_until(lambda: {w[5] for w in sni_tray_windows()} >= {tgt, *drains}, timeout=15)), d16['name'])
        def cell(key):
            hits = [w for w in sni_tray_windows() if w[5] == key]
            return (hits[0][1] + hits[0][3] // 2, hits[0][2] + hits[0][4] // 2) if hits else None
        def rclick(key, repeat=1, delay=None):
            c = cell(key)
            if not c:
                return False
            B.mv(*c, t=0.05)
            B.sh('xdotool', 'click', *(['--repeat', str(repeat)] + (['--delay', str(delay)] if delay else [])), '3')
            return True
        def tgt_log():
            return sni_log(env, d16['name'])
        def events_in(tail):
            return [int(s.split(':')[1]) for s in tail if s.startswith('Event:') and s.endswith(':clicked')]
        def menu_open():
            return [p for p in popups() if p[3] >= 100 and p[4] >= 60]
        for p in drain_paths:
            sni_dbus(env, d16['name'], 'SetMenuDelay', 'int32:8000', path=p)
        sni_dbus(env, d16['name'], 'SetMenuDelay', 'int32:600')      # 目标对象慢 600ms
        try:
            # 参照：单击一次目标格子（同样慢应答）
            rclick(tgt)
            ref = B.wait_until(menu_open, timeout=8)
            h_ref = ref[0][4] if ref else None
            B.sh('xdotool', 'key', 'Escape'); B.wait_until(lambda: not popups(), timeout=4); time.sleep(0.5)
            # 排空：15 个别的格子各点一次（会话都挂着等应答），紧接着对目标格子连点两击（间隔 150ms ≪ 600ms 应答延迟）
            n1 = len(tgt_log())
            for k in drains:
                rclick(k); time.sleep(0.04)
            rclick(tgt, repeat=2, delay=150)
            dbl = B.wait_until(menu_open, timeout=8)
            tail = tgt_log()[n1:]
            R.check('④b 连点两次右键：两击都到达假指示器（AboutToShow:0 ×2，前置条件成立）',
                    tail.count('AboutToShow:0') == 2, str(tail))
            R.check('④b 连点两次右键：只请求一次布局（GetLayout:0:-1 ×1——旧会话的应答未错路由进新会话）',
                    bool(dbl) and tail.count('GetLayout:0:-1') == 1, f'{dbl} 日志 {tail}')
            # 高度要在第二份布局（若有）填进来之后再量：菜单刚出现时只有第一份，TQt3 把可见弹出菜单的改尺寸推到下一轮事件循环
            time.sleep(1.0)
            dbl2 = menu_open()
            R.check('④b 连点两次右键：菜单高度与单击参照相同（条目不翻倍）',
                    bool(dbl2) and h_ref is not None and dbl2[0][4] == h_ref,
                    f'单击高 {h_ref} 连点高 {dbl2[0][4] if dbl2 else None}')
            # I4：连点打开的菜单上 Down+Return → 1；再单击两次分别 Down×4+Return → 6、Down×5+Return → 7
            seq = []
            n_ev = len(tgt_log())
            keys(['Down', 'Return'])
            B.wait_until(lambda: not popups(), timeout=4)
            seq += events_in(tgt_log()[n_ev:])
            for downs in (4, 5):
                rclick(tgt)
                B.wait_until(menu_open, timeout=8)
                n_ev = len(tgt_log())
                keys(['Down'] * downs)
                keys(['Return'])
                B.wait_until(lambda: not popups(), timeout=4)
                seq += events_in(tgt_log()[n_ev:])
            R.check('④b 连点后的菜单可用：向下 i 次 + 回车的 Event 序列 == 布局可点条目顺序 [1, 6, 7]（无重复）',
                    seq == [1, 6, 7], str(seq))
        finally:
            sni_dbus(env, d16['name'], 'Quit')
            B.sh('xdotool', 'key', 'Escape'); time.sleep(0.3)
            B.wait_until(lambda: not popups(), timeout=4)
            B.wait_until(lambda: not [w for w in sni_tray_windows() if w[5] in [tgt] + drains], timeout=8)
        # ⑤ GetAll 路径的第二个指示器 + 左/中/滚轮
        b = start(2, '00FFFF', zcode=False, getall=True)
        R.check('⑤ GetAll 路径的指示器也出现格子', bool(B.wait_until(lambda: win_of(b['key']), timeout=10)), b['name'])
        wb = win_of(b['key'])
        if wb:
            R.check('⑤ 其中心像素 = 自身颜色', B.wait_until(lambda: sni_center_pixel(*wb[1:5]) == (0, 255, 255), timeout=6))
            cx, cy = wb[1] + wb[3] // 2, wb[2] + wb[4] // 2
            B.mv(cx, cy); B.sh('xdotool', 'click', '1'); time.sleep(0.5)
            B.sh('xdotool', 'click', '2'); time.sleep(0.5)
            B.mv(cx, cy); B.sh('xdotool', 'click', '4'); time.sleep(0.6)
            lg = sni_log(env, b['name'])
            act = [s for s in lg if s.startswith('Activate:')]
            R.check('⑤ 左键 → Activate(x,y)（根坐标）', bool(act) and all(abs(int(v) - c) <= 3 for v, c in zip(act[-1].split(':')[1:], (cx, cy))), str(lg[-3:]))
            R.check('⑤ 中键 → SecondaryActivate(x,y)', any(s.startswith('SecondaryActivate:') for s in lg), str(lg[-3:]))
            R.check('⑤ 滚轮 → Scroll(delta,"vertical")', any(s.startswith('Scroll:') and s.endswith(':vertical') for s in lg), str(lg[-3:]))
            # 工具提示：悬停出现（ToolTip 的标题/描述），移开消失
            base = set(p[0] for p in sni_popup_windows())
            # TQt3 的工具提示靠无按键的 MouseMove 唤醒：先进去再微动一下
            B.mv(cx, cy, t=0.3); B.mv(cx + 1, cy + 1, t=0.3); B.mv(cx, cy, t=0.3)
            tip = B.wait_until(lambda: [p for p in sni_popup_windows() if p[0] not in base], timeout=8)
            R.check('⑤ 悬停显示工具提示', bool(tip), str(tip))
            B.mv(B.W // 2, B.H // 2, t=0.3)
            R.check('⑤ 移开后工具提示消失', B.wait_until(lambda: not [p for p in sni_popup_windows() if p[0] not in base], timeout=8))
        # ⑤c 同一进程导出两个 SNI 对象（/StatusNotifierItem=A 红、/ItemB=B 蓝，各带自己的 dbusmenu 对象）：
        #     信号必须按（发送者, 对象路径）归属。原 host 只按发送者取第一个命中——B 的 NewIcon/NewStatus/
        #     PropertiesChanged 全被记到 A 头上，对 B 换色后 host 去重取的是 A 的属性，B 永远不更新
        d = start(3, 'FF0000', zcode=True, extra=[('/ItemB', '0000FF')])
        kb = d['name'] + '/ItemB'
        R.check('⑤c 同一进程的第二个对象（/ItemB）也出现格子', bool(B.wait_until(lambda: win_of(kb), timeout=10)), kb)
        wd, wb2 = win_of(d['key']), win_of(kb)
        if wd and wb2:
            R.check('⑤c 第二个格子的中心像素 = 其自身颜色（蓝）',
                    B.wait_until(lambda: (w := win_of(kb)) and sni_center_pixel(*w[1:5]) == (0, 0, 255), timeout=6),
                    str(sni_center_pixel(*wb2[1:5])))
            sni_dbus(env, d['name'], 'SetColor', 'string:00FF00', path='/ItemB')
            R.check('⑤c 对第二个对象 SetColor → NewIcon → 第二个格子换色（不串到第一个）',
                    B.wait_until(lambda: (w := win_of(kb)) and sni_center_pixel(*w[1:5]) == (0, 255, 0), timeout=8),
                    str(sni_center_pixel(*win_of(kb)[1:5])))
            R.check('⑤c 第一个格子不受影响（仍是红色）', sni_center_pixel(*wd[1:5]) == (255, 0, 0),
                    str(sni_center_pixel(*wd[1:5])))
            sni_dbus(env, d['name'], 'SetStatus', 'string:Passive', path='/ItemB')
            R.check('⑤c 第二个对象 NewStatus=Passive → 第二个格子消失', B.wait_until(lambda: win_of(kb) is None, timeout=6))
            R.check('⑤c 第一个格子仍在', win_of(d['key']) is not None)
            sni_dbus(env, d['name'], 'SetStatus', 'string:Active', path='/ItemB')
            R.check('⑤c 第二个对象 NewStatus=Active → 第二个格子恢复', B.wait_until(lambda: win_of(kb) is not None, timeout=6))
            # PropertiesChanged 同样按路径归属：对 B 设标签 → 只有 B 的格子变宽
            wa_, wb3 = win_of(d['key']), win_of(kb)
            sni_dbus(env, d['name'], 'SetLabel', 'string:xyz', path='/ItemB')
            def only_b_widened():
                fa, fb = win_of(d['key']), win_of(kb)
                return bool(fa and fb and fb[3] > wb3[3] + 8 and fa[3] == wa_[3])
            R.check('⑤c 第二个对象 PropertiesChanged → 只有第二个格子变宽', B.wait_until(only_b_widened, timeout=6),
                    f'A={win_of(d["key"])} B={win_of(kb)}')
            sni_dbus(env, d['name'], 'SetLabel', 'string:', path='/ItemB')
            B.wait_until(lambda: (w := win_of(kb)) and w[3] == wb3[3], timeout=6)
            # 菜单：B 有自己的 dbusmenu 对象（/ItemB/dbusmenu）——右键 B 弹菜单，打开期间对 B PokeMenu
            # （LayoutUpdated/ItemsPropertiesUpdated 从 B 的菜单路径发出）不崩，选中项的 Event 回到 B 的日志
            def open_menu_of(key):
                base = set(p[0] for p in popups())
                w = win_of(key)
                B.mv(w[1] + w[3] // 2, w[2] + w[4] // 2)
                B.sh('xdotool', 'click', '3')
                return B.wait_until(lambda: [p for p in popups() if p[0] not in base and p[3] >= 100 and p[4] >= 60], timeout=8)
            menu_b = open_menu_of(kb)
            R.check('⑤c 右键第二个格子弹出它自己的 dbusmenu 菜单', bool(menu_b), str(menu_b))
            if menu_b:
                sni_dbus(env, d['name'], 'PokeMenu', path='/ItemB')
                time.sleep(0.5)
                keys(['Down', 'Return'])
                R.check('⑤c 第二个对象的菜单：poke 后选中 → Event(1,clicked) 记在 B 的日志里，kpanel 仍活',
                        B.wait_until(lambda: 'Event:1:clicked' in sni_log(env, d['name'], path='/ItemB'), timeout=5)
                        and len(procs('kpanel')) >= 1, str(sni_log(env, d['name'], path='/ItemB')[-3:]))
                B.wait_until(lambda: not popups(), timeout=4)
        sni_dbus(env, d['name'], 'Quit')
        R.check('⑤c 进程退出后两个格子都消失',
                B.wait_until(lambda: win_of(kb) is None and win_of(d['key']) is None, timeout=8))
        # ⑥ 退出 → 格子消失
        sni_dbus(env, b['name'], 'Quit')
        R.check('⑥ 指示器退出后格子消失', B.wait_until(lambda: win_of(b['key']) is None, timeout=8))
        R.check('⑥ 指示器退出后 kpanel 仍存活', len(procs('kpanel')) >= 1)
        # ⑦ watcher 名与属性
        for n in ('org.kde.StatusNotifierWatcher', 'org.freedesktop.StatusNotifierWatcher'):
            out = B.sh('dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.DBus', '/org/freedesktop/DBus',
                       'org.freedesktop.DBus.GetNameOwner', f'string:{n}', env=env).stdout
            owner = re.search(r'string "(:1\.\d+)"', out)
            pid_out = ''
            if owner:
                pid_out = B.sh('dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.DBus', '/org/freedesktop/DBus',
                               'org.freedesktop.DBus.GetConnectionUnixProcessID', f'string:{owner.group(1)}', env=env).stdout
            m = re.search(r'uint32 (\d+)', pid_out)
            R.check(f'⑦ watcher 总线名 {n.split(".")[1]} 由 kpanel 持有', bool(m) and int(m.group(1)) in procs('kpanel'),
                    pid_out.strip().splitlines()[-1] if pid_out.strip() else '无属主')
        out = B.sh('dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.StatusNotifierWatcher', '/StatusNotifierWatcher',
                   'org.freedesktop.DBus.Properties.Get', 'string:org.kde.StatusNotifierWatcher', 'string:RegisteredStatusNotifierItems', env=env).stdout
        R.check('⑦ RegisteredStatusNotifierItems 含「服务名/StatusNotifierItem」', a['key'] in out, out[-200:])
        out = B.sh('dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.StatusNotifierWatcher', '/StatusNotifierWatcher',
                   'org.freedesktop.DBus.Properties.GetAll', 'string:org.kde.StatusNotifierWatcher', env=env).stdout
        R.check('⑦ IsStatusNotifierHostRegistered=true、ProtocolVersion=0',
                'IsStatusNotifierHostRegistered' in out and 'boolean true' in out and 'ProtocolVersion' in out and re.search(r'int32 0\b', out) is not None)
        # ⑧ 12 个同时注册
        many = [start(10 + i, '%02X%02X%02X' % (200, i * 20, 255 - i * 20), zcode=(i % 2 == 0), getall=(i % 2 == 1)) for i in range(12)]
        def all_present():
            wins = sni_tray_windows()
            return all(any(w[5] == f['key'] for w in wins) for f in many)
        ob = lambda: [w for w in sni_tray_windows(SNI_OVERFLOW_ATOM, want_size=False) if w[2] >= B.H - 60]
        visible = B.wait_until(all_present, timeout=20)
        R.check('⑧ 同时注册 12 个：全部可见，或溢出按钮可用', visible or bool(ob()), f'可见={visible} 溢出按钮={bool(ob())}')
        wins = sni_tray_windows()
        bykey = {w[5]: w for w in wins}
        colors_ok = all(sni_center_pixel(*bykey[f['key']][1:5]) == tuple(int(f['color'][i:i + 2], 16) for i in (0, 2, 4))
                        for f in many if f['key'] in bykey)
        R.check('⑧ 面板上每个格子的中心像素都是各自指示器的颜色', colors_ok,
                str([(f['key'][-2:], sni_center_pixel(*bykey[f['key']][1:5])) for f in many if f['key'] in bykey][:4]))
        if ob():
            obw = ob()[0]
            base = set(p[0] for p in sni_popup_windows())
            B.mv(obw[1] + obw[3] // 2, obw[2] + obw[4] // 2); B.sh('xdotool', 'click', '1'); time.sleep(1.0)
            popup = [p for p in sni_popup_windows() if p[0] not in base]
            inx = [w for w in sni_tray_windows() if w[5] in {f['key'] for f in many} and not (w[2] >= B.H - 60)]
            R.check('⑧ 点击溢出按钮弹出含其余图标的面板', bool(popup) and len(inx) >= 1, f'弹窗={popup} 其中条目={len(inx)}')
            B.sh('xdotool', 'key', 'Escape'); time.sleep(0.5)
        R.check('⑧ 12 个条目下 kpanel 仍存活', len(procs('kpanel')) >= 1)
        # ⑨ XEmbed：nm-applet 是真实的 GTK XEmbed 托盘客户端
        nm = None
        for pid in procs('nm-applet'):
            try: os.kill(pid, signal.SIGKILL)
            except Exception: pass
        # GApplication 单实例：上一个实例（沙箱里遗留的）彻底退出后再启动，否则新进程只是激活旧实例
        B.wait_until(lambda: not procs('nm-applet'), timeout=5)
        if os.path.exists('/usr/bin/nm-applet'):
            nm, nmlog = launch('nm-applet', logname='reg_sni_nmapplet.log')
            started.append((nm, nmlog))
            def docked():
                for l in B.sh('xwininfo', '-root', '-tree').stdout.splitlines():
                    m = _geom_line_re().match(l)
                    if m and 'nm-applet' in l and int(m.group(3)) <= 64 and int(m.group(5)) >= B.H - 60:
                        return (m.group(1), int(m.group(4)), int(m.group(5)), int(m.group(2)), int(m.group(3)))
                return None
            dw = B.wait_until(docked, timeout=20)
            R.check('⑨ XEmbed 客户端（nm-applet）嵌入面板托盘', bool(dw), str(dw))
            if dw:
                state = B.sh('xwininfo', '-id', dw[0]).stdout
                R.check('⑨ 嵌入的 XEmbed 窗口已映射可见', 'Map State: IsViewable' in state)
                stop(nm, nmlog)
                started.remove((nm, nmlog))
                R.check('⑨ XEmbed 客户端退出后槽位回收（DestroyNotify）', B.wait_until(lambda: not docked(), timeout=8))
                R.check('⑨ XEmbed 客户端退出后 SNI 条目一个不少', all_present())
                R.check('⑨ XEmbed 客户端退出后 kpanel 仍存活', len(procs('kpanel')) >= 1)
        else:
            R.check('⑨ XEmbed 路径：沙箱所在系统没有 nm-applet，未测（说明）', True, '缺少 XEmbed 客户端')
    finally:
        for p, log in started:
            stop(p, log)
        B.sh('xdotool', 'key', 'Escape')
        time.sleep(0.5)

# ──────────────── 主面板任务条（[kpanel] ShowTasksInPanel） ────────────────
PTASK_ATOM = '_KDE1_PANEL_TASK'   # 主面板里每个任务按钮的窗口挂此属性，值 = 任务窗口 id 的十进制
PMORE_ATOM = '_KDE1_TASK_MORE'    # 「更多任务」按钮（只在有任务放不下时映射）

def panel_children(win):
    """某窗口的直接子窗 [(id, x, y, w, h)]（屏幕绝对坐标）。xwininfo -tree 把直接子窗与 "N children:" 行画成
    同一缩进（5 个空格），x_tree_children 的深度口径由此浅一级（它只记「有孩子的窗」→ 其孩子），所以这里单独解析；
    输出的首行是窗口自身，按 id 跳过"""
    res = []
    for l in B.sh('xwininfo', '-id', str(win), '-tree').stdout.splitlines():
        if not l.startswith('     0x') or l.startswith('      '):
            continue
        m = _geom_line_re().match(l)
        if not m:
            continue
        wid = int(m.group(1), 16)
        if wid == win:
            continue
        res.append((wid, int(m.group(4)), int(m.group(5)), int(m.group(2)), int(m.group(3))))
    return res

def panel_main_window():
    """主面板顶层窗 id：直接子窗里有「更多任务」按钮（_KDE1_TASK_MORE，kpanel 启动时无条件创建、平时不映射）的
    可见 kpanel 类窗口——独立任务栏在任务多时会增高成多行，按「最高的 kpanel 窗口」认主面板会认错；没有则 None"""
    for wid in B.sh('xdotool', 'search', '--onlyvisible', '--class', 'kpanel').stdout.split():
        for c in panel_children(int(wid)):
            if '=' in B.sh('xprop', '-id', str(c[0]), PMORE_ATOM).stdout:
                return int(wid)
    return None

def panel_task_strip():
    """主面板任务条：{任务窗口 id(str): (按钮窗 id, x, y, w, h, 已映射)}，坐标为屏幕绝对坐标。
    按钮经 _KDE1_PANEL_TASK 属性定位（xwininfo 子窗树 + xprop），不靠固定坐标"""
    main = panel_main_window()
    if main is None:
        return {}
    res = {}
    for wid, x, y, w, h in panel_children(main):
        v = B.sh('xprop', '-id', str(wid), PTASK_ATOM).stdout
        if '=' not in v:
            continue
        vis = 'Map State: IsViewable' in B.sh('xwininfo', '-id', str(wid)).stdout
        res[v.split('=', 1)[1].strip().strip('"')] = (wid, x, y, w, h, vis)
    return res

def panel_more_button():
    """主面板任务条末尾的「更多任务」按钮 (x, y, w, h, 已映射, 按钮窗 id)；没有则 None"""
    main = panel_main_window()
    if main is None:
        return None
    for wid, x, y, w, h in panel_children(main):
        if '=' in B.sh('xprop', '-id', str(wid), PMORE_ATOM).stdout:
            return (x, y, w, h, 'Map State: IsViewable' in B.sh('xwininfo', '-id', str(wid)).stdout, wid)
    return None

def panel_dock_area():
    """主面板托盘区（kpanel 的 dock_area）(窗 id, x, y, w, h)，屏幕绝对坐标，下标与任务按钮条目一致（x=[1] y=[2] w=[3] h=[4]）；
    托盘为空（dock_area 隐藏）则 None。
    ┌─ What : 取托盘区的 X 几何，作为「任务条右缘不得越过」的锚点——不靠固定坐标
    │  Why  : 任务条右缘锚在 dock_area->x()（竖直为 y()）；dock_area 是 TQFrame 子控件，托盘里有 SNI 条目时
    │        它必然是原生窗口（条目控件是它的子窗口、各挂 _KDE1_SNI_ITEM），于是「主面板直接子窗里的、某个条目
    │        窗口的父窗」就是它。几何沿用 panel_children 的 xwininfo 绝对坐标解析：本机 xdotool
    │        getwindowgeometry 对子窗口会把偏移算两遍（dock_area 在 1805 报成 3610），不能用
    │  How  : 伪代码：主面板直接子窗表 → 对每个已映射条目用 xwininfo -tree 读其父窗 id → 父窗在子窗表里的
    │        即 dock_area（溢出面板里的条目父窗不是主面板子窗，自然排除）→ 返回其 (id, x, y, w, h)"""
    main = panel_main_window()
    if main is None:
        return None
    kids = {k[0]: k for k in panel_children(main)}
    for it in sni_tray_windows():
        m = re.search(r'Parent window id: (0x[0-9a-f]+)', B.sh('xwininfo', '-id', it[0], '-tree').stdout)
        if m and int(m.group(1), 16) in kids:
            return kids[int(m.group(1), 16)]
    return None

def kwm_active_window():
    """kwm 当前活动窗口 id（根窗 KWM_ACTIVE_WINDOW）；没有则 None"""
    m = re.search(r'= 0x([0-9a-f]+)', B.sh('xprop', '-root', 'KWM_ACTIVE_WINDOW').stdout)
    return str(int(m.group(1), 16)) if m else None

def wm_state(wid):
    """窗口的 WM_STATE（Normal / Iconic）；读不到则 None"""
    m = re.search(r'window state: (\w+)', B.sh('xprop', '-id', str(wid), 'WM_STATE').stdout)
    return m.group(1) if m else None

def set_panel_tasks_config(value):
    """把 HOME 副本 kpanelrc 的 [kpanel] ShowTasksInPanel 改成 value（on/off）；返回原值（没有键则 None）。
    按字节逐行改写：kpanelrc 里有历史 Latin-1 / UTF-8 混杂的内容，不能解码后重存"""
    rc = os.path.join(ROOT, 'home', '.kde', 'share', 'config', 'kpanelrc')
    old = None
    out = []
    in_group = False
    inserted = False
    for line in open(rc, 'rb').read().split(b'\n'):
        if line.startswith(b'['):
            if in_group and old is None and not inserted:
                out.append(b'ShowTasksInPanel=' + value.encode()); inserted = True
            in_group = (line == b'[kpanel]')
        elif in_group and line.startswith(b'ShowTasksInPanel='):
            old = line.split(b'=', 1)[1].decode()
            line = b'ShowTasksInPanel=' + value.encode()
            inserted = True
        out.append(line)
    if old is None and not inserted:
        out.insert(0, b'[kpanel]', b'ShowTasksInPanel=' + value.encode())
    open(rc, 'wb').write(b'\n'.join(out))
    return old

def restart_kpanel(logname='reg_pt_kwmcom.log'):
    """让沙箱里的 kpanel 重启（kwmcom kpanel:restart——设置模块「应用」走的就是这条命令）。
    等到新面板起来的凭据之一：主面板换了新的顶层窗，或会话日志里又出现一行托盘上线（setupSystemTray 的输出）；
    返回是否等到"""
    before = panel_main_window()
    marker = 'kpanel: system tray manager online'
    n0 = read(os.path.join(LOG, 'session.log')).count(marker)
    p, l = launch('kwmcom', 'kpanel:restart', logname=logname)
    try:
        p.wait(timeout=10)
    except Exception:
        pass
    l.close()
    return B.wait_until(lambda: panel_main_window() not in (None, before)
                        or read(os.path.join(LOG, 'session.log')).count(marker) > n0, timeout=25)

def xterm_windows(prefix):
    """标题以 prefix 开头的可见 xterm：[(窗口 id, 标题)]"""
    res = []
    for wid in B.sh('xdotool', 'search', '--onlyvisible', '--class', 'xterm').stdout.split():
        name = B.sh('xdotool', 'getwindowname', wid).stdout.strip()
        if name.startswith(prefix):
            res.append((str(int(wid)), name))
    return res

def pt_popup_at(more, horiz):
    """从「更多任务」按钮弹出的列表：可见的 kpanel 类窗口里贴着按钮弹出的那个 → (win, x, y, w, h)；没有则 None。
    水平面板：下缘贴着按钮顶（菜单在上方）且横向与按钮重叠；竖直面板：左缘贴着按钮右且纵向重叠。
    不要求左缘对齐——菜单比屏幕剩余空间宽时 TQt3 会把它整体挪回屏内（实测右缘贴住屏幕右缘、左缘离开按钮）；
    也不靠尺寸猜：悬停时的工具提示也是 kpanel 类小窗"""
    for wid in B.sh('xdotool', 'search', '--onlyvisible', '--class', 'kpanel').stdout.split():
        g = B.sh('xdotool', 'getwindowgeometry', '--shell', wid).stdout
        d = dict(l.split('=', 1) for l in g.splitlines() if '=' in l)
        try:
            x, y, w, h = int(d['X']), int(d['Y']), int(d['WIDTH']), int(d['HEIGHT'])
        except KeyError:
            continue
        if w >= B.W // 2 or w <= 12 or h < 15:
            continue
        if horiz and abs((y + h) - more[1]) <= 3 and x <= more[0] + more[2] and x + w >= more[0]:
            return (int(wid), x, y, w, h)
        if not horiz and abs(x - (more[0] + more[2])) <= 3 and y <= more[1] + more[3] and y + h >= more[1]:
            return (int(wid), x, y, w, h)
    return None

def t_panel_tasks(R):
    """主面板任务条（面板设置「在面板中显示任务」，[kpanel] ShowTasksInPanel）。
    ┌─ Why  : 用户报障「面板无法显示运行的任务信息，只能靠独立的任务栏显示」。做成开关，缺省关（行为不变）；
    │        打开后主面板里一个窗口一个按钮，位于启动器之后、托盘/时钟之前；放不下的进「更多任务」按钮，不得丢失。
    │ How  : 伪代码（定位全靠按钮窗口上的 X 属性与 xwininfo 子窗树的绝对坐标，水平/竖直面板都按主轴判断）——
    │        ① 关闭态：改 HOME 副本 kpanelrc 为 off → kwmcom kpanel:restart → 主面板里没有任务按钮、没有「更多」，
    │           独立任务栏（若显示）的按钮照旧
    │        ② 打开：改 on → 重启 → 开 N 个 xterm → 出现 N 个按钮且宽度相等、不重叠、全部位于启动器之后、右侧区段之前
    │           → 点非活动窗口的按钮 → 它成为活动窗口 → 再点 → 最小化 → 再点 → 恢复并成为活动窗口 → 关窗 → 按钮消失
    │        ②b 任务挤满：长标题（自然宽度远大于可用宽度/任务数）+ 任务数 K ∈ {1, 2, 5, 7, 9} → 任务条最右像素（含「更多」）
    │           严格在托盘区左缘之左（max(x+w) ≤ dock_area.x，托盘几何经 SNI 条目窗口的父窗取）；K = 7、9 另核对按钮
    │           宽 == (avail − (K−1)) / K，证明确实落在「按钮填满」区间——原排布 w = avail/n 在此区间末按钮压托盘 1..n−1 像素
    │        ③ 开窗口直到「更多任务」按钮出现（上限 60 个）→ 被收起的任务 > 0 且测试窗口一个不少 → 点「更多」→ 弹出列表 →
    │           选第一项 → 活动窗口正是某个被收起的任务（它的按钮没有映射）→ 菜单关闭；显示出来的按钮仍等宽；
    │           「更多」按钮末端 ≤ 托盘区左缘
    │        ④ 全程会话进程一个没死；收尾：关掉全部测试窗口，kpanelrc 改回原值，重启 kpanel
    └────────────────────────────────────────────────────────────────────────────"""
    B.sync_screen()
    term = B.sh('which', 'xterm').stdout.strip()
    R.check('前置：沙箱里有 xterm', bool(term))
    if not term:
        return
    for w, _ in xterm_windows('PTask'):          # 上一轮异常退出留下的窗口
        B.sh('xdotool', 'windowclose', w)
    original = None
    procs_ = []
    try:
        # ① 关闭态
        original = set_panel_tasks_config('off')
        R.check('① 关闭：kpanel 重启成功', restart_kpanel())
        time.sleep(1.5)
        R.check('① 关闭：主面板里没有任务按钮', panel_task_strip() == {}, str(panel_task_strip())[:120])
        more = panel_more_button()
        R.check('① 关闭：主面板里没有「更多任务」按钮或它未映射', more is None or not more[4], str(more))
        # 独立任务栏照旧：任务栏顶层窗（kpanel 类、34 像素高）里的按钮组仍有子窗（恢复的 kvt）
        tb = [int(w) for w in B.sh('xdotool', 'search', '--onlyvisible', '--class', 'kpanel').stdout.split()
              if 'HEIGHT=34' in B.sh('xdotool', 'getwindowgeometry', '--shell', w).stdout]
        tb_ok = False
        for t in tb:
            kids = x_tree_children(t)
            tb_ok = tb_ok or any(len(v) > 0 for pid, v in kids.items() if pid != t)
        R.check('① 关闭：独立任务栏（若显示）里仍有任务按钮', (not tb) or tb_ok, f'任务栏窗 {tb}，按钮组有子窗 {tb_ok}')

        # ② 打开
        set_panel_tasks_config('on')
        R.check('② 打开：kpanel 重启成功', restart_kpanel())
        time.sleep(1.5)
        more = panel_more_button()
        R.check('② 打开：「更多任务」按钮存在，但任务放得下时不显示', more is not None and not more[4], str(more))
        N = 5
        for i in range(N):
            p, l = launch(term, '-title', f'PTask {i:02d}', '-geometry', f'+{300 + i * 40}+{160 + i * 30}',
                          logname=f'reg_pt_xterm_{i}.log')
            procs_.append((p, l))
        got = B.wait_until(lambda: len([w for w in xterm_windows('PTask') if w[0] in panel_task_strip()]) >= N, timeout=15)
        strip = panel_task_strip()
        xt = xterm_windows('PTask')
        R.check(f'② 打开：{N} 个窗口 → 主面板里出现它们的 {N} 个任务按钮',
                got and len(xt) == N and all(w[0] in strip for w in xt), f'按钮 {len(strip)}，xterm {len(xt)}')
        R.check('② 打开：任务按钮全部已映射', all(v[5] for v in strip.values()), str({k: v[5] for k, v in strip.items()}))
        # 面板朝向：主面板宽 > 高即水平；主轴位置/尺寸随之取 x/w 或 y/h
        main = panel_main_window()
        mg = dict(l.split('=', 1) for l in B.sh('xdotool', 'getwindowgeometry', '--shell', str(main)).stdout.splitlines() if '=' in l)
        mw, mh = int(mg['WIDTH']), int(mg['HEIGHT'])
        mx, my = int(mg['X']), int(mg['Y'])
        horiz = mw > mh
        pos = lambda g: g[1] if horiz else g[2]
        size = lambda g: g[3] if horiz else g[4]
        kids = panel_children(main)
        more = panel_more_button()
        task_ids = {v[0] for v in strip.values()} | ({more[5]} if more else set())
        # 启动器按钮：紧贴面板内沿（cross 轴离面板边 1 像素）、cross 轴尺寸 = 面板 cross − 2；右侧区段（托盘/时钟）cross 尺寸 = 面板 cross − 6
        launchers = [k for k in kids if k[0] not in task_ids and
                     ((k[2] - my == 1 and k[4] == mh - 2) if horiz else (k[1] - mx == 1 and k[3] == mw - 2))]
        right = [k for k in kids if k[0] not in task_ids and ((k[4] == mh - 6) if horiz else (k[3] == mw - 6))]
        widths = {size(v) for v in strip.values()}
        R.check('② 打开：任务按钮等宽', len(widths) == 1, f'宽度集合 {sorted(widths)}')
        ps_ = sorted(pos(v) for v in strip.values())
        sz = size(next(iter(strip.values()))) if strip else 0
        R.check('② 打开：任务按钮沿主轴不重叠、间距 1 像素',
                len(ps_) >= 2 and all(ps_[i + 1] - ps_[i] == sz + 1 for i in range(len(ps_) - 1)), f'位置 {ps_} 宽 {sz}')
        R.check('② 打开：任务按钮都在启动器之后', bool(launchers) and min(ps_) >= max(pos(k) + size(k) for k in launchers),
                f'启动器末端 {max((pos(k) + size(k) for k in launchers), default=None)}，任务起点 {min(ps_) if ps_ else None}')
        R.check('② 打开：任务按钮都在右侧区段（托盘/时钟）之前',
                bool(right) and max(ps_) + sz <= min(pos(k) for k in right),
                f'右侧区段起点 {min((pos(k) for k in right), default=None)}，任务终点 {max(ps_) + sz if ps_ else None}')
        # 点击：激活 → 最小化 → 恢复 → 关窗
        def btn_of(wid):
            return panel_task_strip().get(wid)
        def click_btn(wid):
            b = btn_of(wid)
            if not b:
                return False
            B.mv(b[1] + b[3] // 2, b[2] + b[4] // 2)
            B.click()
            return True
        target = None
        for wid, _ in xterm_windows('PTask'):
            if wid != kwm_active_window():
                target = wid
                break
        R.check('② 点击：有一个非活动的测试窗口可点', target is not None, f'活动 {kwm_active_window()}')
        if target:
            click_btn(target)
            R.check('② 点击：点非活动窗口的按钮 → 它成为活动窗口',
                    B.wait_until(lambda: kwm_active_window() == target, timeout=4), f'活动 {kwm_active_window()} 目标 {target}')
            click_btn(target)
            R.check('② 点击：再点 → 最小化', B.wait_until(lambda: wm_state(target) == 'Iconic', timeout=4), str(wm_state(target)))
            R.check('② 点击：最小化后按钮仍在', btn_of(target) is not None and btn_of(target)[5], str(btn_of(target)))
            click_btn(target)
            R.check('② 点击：再点 → 恢复并成为活动窗口',
                    B.wait_until(lambda: wm_state(target) == 'Normal' and kwm_active_window() == target, timeout=4),
                    f'{wm_state(target)} 活动 {kwm_active_window()}')
            B.sh('xdotool', 'windowclose', target)
            R.check('② 关窗 → 对应按钮消失', B.wait_until(lambda: btn_of(target) is None, timeout=5), str(btn_of(target)))

        # ②b 任务挤满时任务条右缘不压托盘。缺陷形态：原排布 w = avail / n 把 n−1 个 1 像素间距也分进了宽度，
        #     任务挤满（w 未被 natural 封顶）时末按钮右缘 = edge + (n−1) − (avail mod n)，压在托盘上 1..n−1 像素；
        #     修法先扣间距再均分 w = (avail − (n−1)) / n。
        #     不变量（任务数 K ∈ {1, 2, 5, 7, 9}，全部长标题使 natural 远大于 avail/K）：任务条最右像素严格在托盘区
        #     左缘之左，即 max(x + w)（含「更多」按钮，若映射）≤ dock_area.x；托盘由一个假 SNI 条目钉住，
        #     dock_area 必然可见、几何经其子窗口（条目）的父窗取——不靠固定坐标。K = 7、9 另核对确实落在
        #     「按钮填满任务条」区间：按钮宽 == (avail − (K−1)) / K（若被 natural 封顶则宽更小、测不到该区间）
        fp, flog, finfo = sni_launch_fake(90, '0000FF', zcode=True)
        procs_.append((fp, flog))
        R.check('②b 前置：托盘里有一个 SNI 条目（钉住托盘区）',
                bool(B.wait_until(lambda: [w for w in sni_tray_windows() if w[5] == finfo['key']], timeout=10)), finfo['name'])
        for w_, _ in xterm_windows('PTask'):
            B.sh('xdotool', 'windowclose', w_)
        B.wait_until(lambda: not [w for w in xterm_windows('PTask') if w[0] in panel_task_strip()], timeout=8)
        time.sleep(0.5)
        LONG = 'PTask Long-title window for the squeezed-taskbar regression check '
        for K in (1, 2, 5, 7, 9):
            n0 = len(panel_task_strip())            # 含会话恢复的 kvt 等非测试任务
            for j in range(K - n0):
                p, l = launch(term, '-title', f'{LONG}{K}-{j} ' + 'W' * 60,
                              '-geometry', f'+{400 + (j % 8) * 30}+{200 + (j % 5) * 30}', logname=f'reg_pt_xlong_{K}_{j}.log')
                procs_.append((p, l))
                B.wait_until(lambda: len(panel_task_strip()) == n0 + j + 1, timeout=6)
            time.sleep(0.5)                           # 结算：窗口映射后的标题 / 几何稳定
            strip = panel_task_strip()
            more = panel_more_button()
            dock = panel_dock_area()
            vis = [v for v in strip.values() if v[5]]
            ends = [pos(v) + size(v) for v in vis]
            if more and more[4]:
                ends.append(pos(more) + size(more))
            strip_end = max(ends) if ends else None
            R.check(f'②b K={K}：任务条最右像素在托盘区左缘之左（末端 {strip_end} ≤ 托盘起点 {pos(dock) if dock else None}）',
                    dock is not None and strip_end is not None and strip_end <= pos(dock),
                    f'按钮 {len(vis)}（总 {len(strip)}） 更多 {bool(more and more[4])} 托盘 {dock}')
            if K in (7, 9):
                w_ = size(vis[0]) if vis else 0
                avail = (pos(dock) - min(pos(v) for v in vis)) if (dock and vis) else 0
                R.check(f'②b K={K}：按钮填满任务条（宽 {w_} == (avail − (K−1)) / K = {(avail - (K - 1)) // K}，未被标题自然宽度封顶）',
                        len(vis) == K and w_ == (avail - (K - 1)) // K, f'avail {avail} 宽 {w_} 显示 {len(vis)}')
        # 收尾：关掉长标题窗口，③ 从头开窗（假 SNI 条目留到 finally——③ 还要用托盘几何）
        for w_, _ in xterm_windows('PTask'):
            B.sh('xdotool', 'windowclose', w_)
        B.wait_until(lambda: not [w for w in xterm_windows('PTask') if w[0] in panel_task_strip()], timeout=8)

        # ③ 溢出：一直开窗口直到「更多任务」出现
        more = panel_more_button()
        for i in range(60):
            if more and more[4]:
                break
            n = len(xterm_windows('PTask'))
            p, l = launch(term, '-title', f'PTask {100 + i}', '-geometry', f'+{200 + (i % 10) * 30}+{120 + (i % 7) * 30}',
                          logname=f'reg_pt_xterm_{i}.log')
            procs_.append((p, l))
            B.wait_until(lambda: len(xterm_windows('PTask')) > n, timeout=4)
            more = panel_more_button()
        strip = panel_task_strip()
        visible = [k for k, v in strip.items() if v[5]]
        hidden = [k for k, v in strip.items() if not v[5]]
        xt = xterm_windows('PTask')
        R.check('③ 溢出：窗口够多时出现「更多任务」按钮', more is not None and more[4], f'窗口 {len(xt)}，更多 {more}')
        R.check('③ 溢出：任务分成「显示出来的」和「收进更多的」两组，测试窗口一个不少',
                more is not None and more[4] and len(hidden) > 0 and len(visible) > 0 and all(w[0] in strip for w in xt),
                f'显示 {len(visible)} 收起 {len(hidden)} 测试窗口 {len(xt)}')
        # 溢出分支同样不得越过托盘：「更多」按钮是任务条最右的控件，其末端 ≤ dock_area 起点（②b 不变量的收不下的那一半）
        dock3 = panel_dock_area()
        R.check('③ 溢出：「更多任务」按钮末端在托盘区左缘之左',
                dock3 is not None and pos(more) + size(more) <= pos(dock3),
                f'更多末端 {pos(more) + size(more) if more else None} 托盘起点 {pos(dock3) if dock3 else None}')
        if more and more[4]:
            B.mv(more[0] + more[2] // 2, more[1] + more[3] // 2)
            B.click()
            popup = B.wait_until(lambda: pt_popup_at(more, horiz), timeout=5)
            R.check('③ 溢出：点「更多任务」→ 贴着按钮弹出列表', popup is not None, str(popup))
            if popup:
                B.shot('reg_pt_more')
                _, x, y, ww, hh = popup
                B.mv(x + ww // 2, y + hh // 4)       # 第一项（菜单项高约 25 像素）
                B.click()
                act = kwm_active_window()
                R.check('③ 溢出：选列表里的一项 → 活动窗口正是某个被收起的任务',
                        act in hidden and wm_state(act) == 'Normal', f'活动 {act} 收起 {hidden}')
                R.check('③ 溢出：选完菜单关闭', pt_popup_at(more, horiz) is None, str(pt_popup_at(more, horiz)))
        widths = {size(v) for k, v in strip.items() if v[5]}
        R.check('③ 溢出：显示出来的按钮仍等宽', len(widths) == 1, str(sorted(widths)))

        # ④
        alive = {n: len(procs(n)) for n in ('kpanel', 'kwm', 'kfm')}
        R.check('④ 全程会话进程一个没死', alive['kwm'] >= 1 and alive['kfm'] >= 1 and alive['kpanel'] >= 1, str(alive))
    finally:
        for w, _ in xterm_windows('PTask'):
            B.sh('xdotool', 'windowclose', w)
        for p, l in procs_:
            stop(p, l)
        time.sleep(0.8)
        set_panel_tasks_config(original if original is not None else 'off')
        restart_kpanel(logname='reg_pt_kwmcom_end.log')
        time.sleep(1.0)

def t_sandbox_isolation(R):
    """沙箱与真机的隔离：提示音进空输出设备（用户的音频服务器上挂的 module-null-sink）、打印命令是
    只落盘的桩、HOME 副本里没有指向真机路径的书签/最近文档——冒烟巡检的随机点击不能波及真机"""
    env = proc_env_of_session() or {}
    home = os.path.join(ROOT, 'home')
    if os.environ.get('K1T_AUDIO'):
        R.check('音频：K1T_AUDIO=1，本会话不静音（人工听提示音）', True)
    else:
        sink = env.get('PULSE_SINK', '')
        mods = B.sh('pactl', 'list', 'short', 'modules').stdout        # 查的是调用方（真机）的音频服务器
        R.check('沙箱会话的音频流进空输出设备（PULSE_SINK + module-null-sink）',
                bool(sink) and ('sink_name=%s' % sink) in mods, f'PULSE_SINK={sink!r}')
    if os.environ.get('K1T_REAL_PRINT'):
        R.check('打印：K1T_REAL_PRINT=1，本会话走系统 CUPS（验收打印用）', True)
    else:
        lpr = B.sh('sh', '-c', 'command -v lpr', env=env).stdout.strip()
        R.check('会话里的 lpr 是沙箱打印桩（作业只落盘）', lpr == os.path.join(ROOT, 'bin', 'lpr'), f'lpr={lpr!r}')
    bm = os.path.join(home, '.kde', 'share', 'apps', 'kfm', 'bookmarks')
    bm_clear = (not os.path.exists(bm)) or (os.path.isdir(bm) and not os.listdir(bm))
    recent = [dp for dp, dn, fn in os.walk(home) if os.path.basename(dp) == 'Recent' and dp.count(os.sep) - home.count(os.sep) <= 4]
    R.check('HOME 副本里没有 kfm 书签条目', bm_clear, bm)
    R.check('HOME 副本里没有「最近文档」目录', not recent, str(recent[:3]))
def t_session_restore(R):
    """会话恢复：kwm 按 kwmrc 里的任务清单拉起的 kvt（命令行带 -restore）必须有一个合理的窗口尺寸。
    前提由沙箱铺好（sim.sh 的 seed_session_tasks）：HOME 副本的 kwmrc 里固定有一条 kvt 恢复任务、却没有
    对应的 kvtrc.<会话号>（用户没走正常注销时的常见状态）。kvt 原实现只要是「恢复」就跳过缺省尺寸，
    摆出一个 160×32767 的窗口，每次登录都冒出一根细高条。前提不能靠照搬真机的清单——真机上注销一次
    没开终端的会话，清单里就没有 kvt 了（2026-11-29 实测，本测试因此误报失败）"""
    found = 0
    for pid in procs('kvt'):
        try:
            cmd = open(f'/proc/{pid}/cmdline', 'rb').read()
        except OSError:
            continue
        if b'-restore' not in cmd:
            continue
        found += 1
        for w in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kvt').stdout.split():
            if str(pid) not in B.sh('xprop', '-id', w, '_NET_WM_PID').stdout:
                continue
            g = re.search(r'Absolute upper-left X:\s+(-?\d+)\s+Absolute upper-left Y:\s+(-?\d+)'
                          r'.*?Width:\s+(\d+).*?Height:\s+(\d+)', B.sh('xwininfo', '-id', w).stdout, re.S)
            x, y, ww, hh = (int(v) for v in g.groups())
            R.check('会话恢复的终端窗口尺寸合理（不是没被设定过的 160×32767）',
                    ww >= 300 and 200 <= hh <= B.H and ww <= B.W, f'{ww}×{hh}，位置 ({x},{y})')
    R.check('本次会话里有被恢复的终端（kwmrc 的任务清单生效）', found > 0, f'{found} 个')

# ──────────────── 第二十九批：崩溃级 / 高影响修复的永久回归（kvt / kfm / kwm / kspectacle / kdehelp） ────────────────
# 这一组是 kdebase 稳定性排查（2026-11-29/30）修过的缺陷的永久回归：kvt 的空剪贴板粘贴、选区越界、粘贴忙等、
# 半个转义序列冻结 GUI、代理对字符窄进、Linux 配色粗体亮色；kfm 的空 Exec、占位符二次替换、IPC 消息头；
# kwm 的 Alt+Tab 悬垂解引用与对话框抓取自旋；kspectacle 后台模式的轮询；dehelp 的 CGI 命令注入与 MANSECT
# 溢出；kioslave 对不可进入目录的列表。判定靠进程存活、CPU 时间、/proc 的上下文切换计数、剪贴板内容、
# DSR 应答、文件落地标记与 X 窗口几何，不做图像黄金比对。

def proc_ticks(pid):
    """进程 CPU 时间（utime+stime，单位 tick，通常 10ms）；进程不在返回 None。
    ┌─ What : 读 /proc/<pid>/stat 第 14、15 字段（括号之后的第 12、13 项）
    │  Why  : 「不忙等」类不变量（粘贴排队、IPC 续读、抓取重试、后台截图）的判据是 CPU 时间不增长——
    │        比「画面没动」精确，也不受调度抖动影响（忙等时每秒涨约 100）
    │  When : 各测试在「应当空闲」的窗口前后各取一次，比较差值（见 idle_ticks）
    └────────────────────────────────────────────────────────────────"""
    try:
        f = open(f'/proc/{pid}/stat').read()
        rest = f[f.rindex(')') + 2:].split()
        return int(rest[11]) + int(rest[12])
    except (OSError, ValueError, IndexError):
        return None

def proc_ctxt(pid):
    """进程的自愿上下文切换次数（/proc/<pid>/status 的 voluntary_ctxt_switches）；进程不在返回 None。
    轮询式等待（sleep 几十毫秒再查一次）每次睡眠都 +1；阻塞在 poll()/select() 上等事件则不增长——
    区分「事件驱动」与「轮询」比量 CPU 时间更灵敏（每秒 20–50 次唤醒的 CPU 时间常被 tick 粒度吞掉）"""
    try:
        for l in open(f'/proc/{pid}/status'):
            if l.lower().startswith('voluntary_ctxt_switches:'):
                return int(l.split()[1])
    except (OSError, ValueError):
        pass
    return None

def idle_window(pid, sec, fn):
    """量进程在接下来的 sec 秒内 fn(pid) 的增量（CPU tick 或自愿上下文切换）；进程中途退出返回 None。
    这是「测量窗口」而不是「等某件事发生」：被测程序在这段时间里本就该静止，所以只能定时取两次样"""
    v0 = fn(pid)
    time.sleep(sec)
    v1 = fn(pid) if v0 is not None else None
    return None if (v0 is None or v1 is None) else v1 - v0

def clipboard_text(timeout=10):
    """CLIPBOARD 选区的文本（xclip -o）；没有属主返回 ''"""
    r = subprocess.run(['xclip', '-selection', 'clipboard', '-o'], capture_output=True,
                       env=dict(os.environ, DISPLAY=D), timeout=timeout)
    return r.stdout.decode('utf-8', 'replace') if r.returncode == 0 else ''

def clipboard_owner_holds_text():
    """让一个后台 xclip 持有 CLIPBOARD（内容 'x'）再退出，使剪贴板「有过属主再失去」；返回是否找到该 xclip 进程。
    xclip 读完标准输入后 fork 成后台进程持有选区——不能 capture_output：后台子进程继承着管道的写端，
    communicate() 会一直等不到 EOF"""
    holder = subprocess.Popen(['xclip', '-selection', 'clipboard', '-i'], stdin=subprocess.PIPE,
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                              env=dict(os.environ, DISPLAY=D), start_new_session=True)
    holder.stdin.write(b'x'); holder.stdin.close()
    try: holder.wait(timeout=5)
    except Exception: pass
    return bool(B.wait_until(lambda: bool(procs('xclip')), timeout=5))

def t_kvt_paste_empty(R):
    """kvt 空剪贴板粘贴不崩（kvt_get_selection 对空 TQString 的 ascii()==NULL）。
    ┌─ What : 剪贴板没有属主时，Shift+Insert / Ctrl+Shift+V / 窗口中键三种粘贴都不崩、不往 pty 写任何字节
    │  Why  : 原 kvt_get_selection 返回 strdup(TQString::ascii())——TQt3 对空串 ascii() 返回 NULL，
    │        strdup(NULL) 当即段错误、终端窗口消失；复制过一次但属主程序已退出是桌面常态
    │  Who  : kvt 的全部粘贴路径（键盘快捷键、中键、菜单）
    │  When : 用户在剪贴板为空时按粘贴
    │  Where: kdebase/kvt/main.C kvt_get_selection
    │  How  : 伪代码：让短命 xclip 持有再释放剪贴板 → 核对 xclip -o 报「无属主」→ 开 kvt（子进程 raw 读）→
    │        三种粘贴各发一次 → 结束读取 → 收到的字节必须为空、kvt 存活、子进程正常落了完成标记
    └────────────────────────────────────────────────────────────────"""
    held = clipboard_owner_holds_text()
    for pid in procs('xclip'):
        try: os.kill(pid, signal.SIGTERM)
        except OSError: pass
    time.sleep(0.3)
    r = subprocess.run(['xclip', '-selection', 'clipboard', '-o'], capture_output=True,
                       env=dict(os.environ, DISPLAY=D), timeout=10)
    R.check('前置：剪贴板没有属主（xclip -o 读不到任何东西）', held and r.returncode != 0 and not r.stdout,
            f'rc={r.returncode} {r.stdout[:40]!r}')
    def pastes(win, g):
        x, y, ww, hh = g
        B.sh('xdotool', 'key', 'shift+Insert'); time.sleep(0.5)
        B.sh('xdotool', 'key', 'ctrl+shift+v'); time.sleep(0.5)
        B.mv(x + ww // 2, y + hh // 2, 0.2); B.sh('xdotool', 'click', '2'); time.sleep(0.5)
    data, note, ok, log = kvt_raw_input('pasteempty', '', pastes)
    R.check('空剪贴板：Shift+Insert / Ctrl+Shift+V / 中键三种粘贴后 kvt 仍存活', ok, log[-160:])
    R.check('空剪贴板：三种粘贴都没有往 pty 写字节', ok and data == b'', f'收到 {data!r}')

def t_kvt_paste_flood(R):
    """kvt 向暂时不读 stdin 的程序粘贴大段文本：不忙等、不丢字（send_string 的 EAGAIN 排队 + 可写续发）。
    ┌─ What : 100 KB 多行文本粘到「先睡几秒再读」的程序：子进程读之前 kvt 的 CPU 时间不增长；
    │        子进程开始读之后拿到的内容与原文逐字节相同
    │  Why  : pty 以 O_NDELAY 打开，原 send_string 对 write 返回 -1 既不 break 也不等待——tty 输入队列
    │        （4096 字节）满后 GUI 线程在 while 里死循环：窗口冻结、CPU 100%、无法取消（shell 正忙、
    │        vim 里 :!sleep、ssh 网络停顿时粘贴即触发）。修法：剩余字节入队，pty 可写时续发
    │  Who  : send_string 的全部调用方（键盘、粘贴、鼠标上报）
    │  When : 粘贴的字节数超过 tty 输入队列、且子进程暂时不读
    │  Where: kdebase/kvt/command.c send_string / kvt_flush_pending
    │  How  : 伪代码：xclip 灌入 N 字节文本（保持持有）→ 开 kvt 跑「stty -echo; sleep 5; head -c N > got; 落标记」
    │        → 等窗口、聚焦 → Shift+Insert → 0.5 秒后量 kvt 1.5 秒内的 CPU tick（子进程还在睡，必须 ≤ 5）
    │        → 等标记 → got 与原文逐字节相同 → kvt 存活 → 收掉 xclip
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    lines = []
    while sum(len(l) + 1 for l in lines) < 100 * 1024:
        lines.append('line %06d the quick brown fox jumps over the lazy dog 0123456789\n' % len(lines))
    text = ''.join(lines).encode()               # 整行、以 \n 结尾：canonical 模式下不完整的行不会投递给读者
    got, done = os.path.join(d, 'flood.got'), os.path.join(d, 'flood.done')
    for f in (got, done):
        if os.path.exists(f): os.unlink(f)
    env = dict(os.environ, DISPLAY=D)
    holder = subprocess.Popen(['xclip', '-selection', 'clipboard', '-i'], stdin=subprocess.PIPE, env=env, start_new_session=True)
    holder.stdin.write(text); holder.stdin.close()
    try:
        R.check('前置：xclip 持有剪贴板（100 KB 文本）', B.wait_until(lambda: bool(procs('xclip')), timeout=5))
        body = "stty -echo; sleep 5; head -c %d > '%s'; : > '%s'; sleep 60" % (len(text), got, done)
        p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', body, logname='reg_kvtflood.log')
        w = kvt_win_of(p.pid)
        R.check('kvt 启动并建出窗口', w is not None)
        if not w:
            stop(p, log); return
        win, x, y, ww, hh = w
        B.mv(x + ww // 2, y + hh // 2, 0.15)
        B.sh('xdotool', 'windowfocus', '--sync', win); time.sleep(0.3)
        B.sh('xdotool', 'key', 'shift+Insert')
        time.sleep(0.5)
        ticks = idle_window(p.pid, 1.5, proc_ticks)     # 子进程仍在 sleep：这段时间 kvt 应当静止
        R.check('子进程不读 stdin 期间 kvt 不忙等（1.5 秒内 CPU tick ≤ 5）', ticks is not None and ticks <= 5, f'{ticks} ticks')
        ok = wait_file(done, 25)
        same = ok and os.path.exists(got) and open(got, 'rb').read() == text
        R.check('子进程开始读后拿到的内容与原文逐字节相同（不丢字）', same,
                f'标记 {ok}，{os.path.getsize(got) if os.path.exists(got) else None}/{len(text)} 字节')
        R.check('大段粘贴后 kvt 仍存活', p.poll() is None)
        stop(p, log)
    finally:
        for pid in procs('xclip'):
            try: os.kill(pid, signal.SIGTERM)
            except OSError: pass
        try: holder.wait(timeout=5)
        except Exception: pass

def t_kvt_slack_band(R):
    """kvt 窗口底部余量带内的鼠标选区不越界（鼠标换算的行列钳到字符网格内）。
    ┌─ What : 窗口高度不是行高整数倍时，字符网格之下、vt_win 底边之上有一条余量带；在带内单击 / 双击 / 三击、
    │        按下后拖进文本区、拖出窗口左右侧，kvt 都不崩；双击 / 三击选中的是末行的内容
    │  Why  : 鼠标坐标换算出的 row == cheight（拖出窗口时还有负行列）原来直接拿去索引屏幕缓冲：
    │        scr_word_selection / scr_set_clr_sel / scr_word_expand / kvt_selection_text 越界读写
    │        （ASan：heap-buffer-overflow；最大化、切菜单栏、拖边框都会产生余量带）
    │  Who  : scr_start_selection（按下）、scr_extend_selection（拖动）
    │  When : 鼠标在 vt_win 内、字符网格之外的区域操作
    │  Where: kdebase/kvt/screen.c kvt_clamp_cell 及其调用处
    │  How  : 伪代码：开 kvt，子进程每收到一个触发键就把末行写成整行 w 并回 DSR 应答（光标先定位到右下角，
    │        应答即行列数）→ 二分改窗口高度找到行数跳变的两处高度 H1、H2（行高 fh = H2 − H1）→ 高度设为
    │        H2−1（余量最大）→ 带内：单击 + Ctrl+Shift+C、双击、三击、按下拖进文本区、拖出窗口左右侧 →
    │        每步 kvt 存活；双击 / 三击后剪贴板恰为 cols 个 w，拖出后剪贴板只含 w → 再触发一次仍能拿到 DSR 应答
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    tag = 'slack'; base = os.path.join(d, tag)
    for f in os.listdir(d):
        if f.startswith(tag + '.'):
            os.unlink(os.path.join(d, f))
    ready = base + '.ready'
    # 子进程：raw 模式；每收到 1 个触发字节 → 把末行写成整行 w（DECAWM 关，免得折行滚动）→ 光标定位右下角发 DSR
    # → 一次 read 收回应答写到 .r.<n> → 从应答里记下列数供下次写 w 用 → 落 .r.<n>.ok
    body = ("stty raw -echo; printf '\\033c\\033[2J\\033[H'; : > '%s'; i=0; cols=200; "
            "while [ $i -lt 400 ]; do i=$((i+1)); "
            "dd bs=1 count=1 of='%s.t' 2>/dev/null || continue; "
            "printf '\\033[?7l\\033[999;1H%%s\\033[?7h' \"$(printf '%%*s' $cols | tr ' ' w)\"; "
            "printf '\\033[999;999H\\033[6n'; dd bs=64 count=1 of='%s.r.'$i 2>/dev/null; "
            "r=$(tr -d '\\\\0033' < '%s.r.'$i); c=${r##*;}; c=${c%%[!0-9]*}; [ -n \"$c\" ] && cols=$c; "
            ": > '%s.r.'$i.ok; done; sleep 60" % ((ready,) + (base,) * 4))
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', body, logname='reg_kvtslack.log')
    w = kvt_win_of(p.pid)
    R.check('kvt 启动并建出窗口', w is not None)
    if not w:
        stop(p, log); return
    win, x, y, ww, hh = w
    B.mv(x + ww // 2, y + hh // 2, 0.15)
    B.sh('xdotool', 'windowfocus', '--sync', win)
    if not wait_file(ready, 5):
        R.check('余量带测试前置：子进程就位', False, read(os.path.join(LOG, 'reg_kvtslack.log'))[-160:])
        stop(p, log); return
    state = {'n': 0}
    def ask():
        """发一个触发键，等子进程落 DSR 应答；返回 (rows, cols) 或 None"""
        state['n'] += 1
        rp = '%s.r.%d' % (base, state['n'])
        B.sh('xdotool', 'key', 'a')
        if not wait_file(rp + '.ok', 5):
            return None
        m = re.search(rb'\x1b\[(\d+);(\d+)R', open(rp, 'rb').read())
        return (int(m.group(1)), int(m.group(2))) if m else None
    def client_size():
        m = re.search(r'Width:\s+(\d+).*?Height:\s+(\d+)', B.sh('xwininfo', '-id', win).stdout, re.S)
        return (int(m.group(1)), int(m.group(2))) if m else (None, None)
    cw, ch = client_size()
    def rows_at(h):
        """把客户区高度设为 h（等 kvt 收到 ConfigureNotify 并重排），返回此时的行列数"""
        B.sh('xdotool', 'windowsize', win, str(cw), str(h)); time.sleep(0.4)
        return ask()
    r0 = rows_at(ch)
    R.check('余量带测试前置：DSR 应答可用', r0 is not None and r0[0] >= 5, str(r0))
    if not (r0 and r0[0] >= 5):
        stop(p, log); return
    R0 = r0[0]
    def first_height_above(lo, r):
        """二分找最小的高度 H ∈ (lo, …] 使行数 > r；先按步长把上界探到行数确实跳变，再二分"""
        hi = lo
        step = 24
        while True:
            hi = hi + step; step = min(step * 2, 200)
            g = rows_at(hi)
            if g is None:
                return None
            if g[0] > r:
                break
        while hi - lo > 1:
            mid = (lo + hi) // 2
            g = rows_at(mid)
            if g is None:
                return None
            if g[0] > r: hi = mid
            else: lo = mid
        return hi
    H1 = first_height_above(ch, R0)
    H2 = first_height_above(H1, R0 + 1) if H1 else None
    R.check('找到行数跳变的两处高度（行高 = H2 − H1）', H1 is not None and H2 is not None and 8 <= H2 - H1 <= 60, f'H1={H1} H2={H2}')
    if not (H1 and H2):
        stop(p, log); return
    fh = H2 - H1
    g = rows_at(H2 - 1)
    rows, cols = g if g else (0, 0)
    R.check('高度设为 H2−1 后行数为原行数 + 1（余量带 = 行高 − 1 像素）', g is not None and rows == R0 + 1, f'{g} 期望行数 {R0 + 1}')
    Hc = H2 - 1
    bx, by = x + cw // 2, y + H1 + fh // 2          # 余量带中部（客户区坐标 H1 + fh/2）：一定落在末行之下
    def alive():
        return p.poll() is None
    B.mv(bx, by); B.click(1, 0.3)
    B.sh('xdotool', 'key', 'ctrl+shift+c'); time.sleep(0.4)
    R.check('余量带内单击 + Ctrl+Shift+C 后 kvt 存活', alive())
    # 选到非折行行的行尾时 kvt 补一个换行（kvt_selection_text 的 1999 原有规则），整行选区 = cols 个 w + \n
    want = 'w' * cols + '\n'
    B.sh('xdotool', 'click', '--repeat', '2', '--delay', '150', '1'); time.sleep(0.5)
    got = clipboard_text()
    R.check(f'余量带内双击选中的是末行该列的词（整行 {cols} 个 w + 换行）', alive() and got == want,
            f'剪贴板 {got[:30]!r}（{len(got)} 字符）')
    B.sh('xdotool', 'click', '--repeat', '3', '--delay', '150', '1'); time.sleep(0.5)
    got = clipboard_text()
    R.check('余量带内三击选中的是末行整行', alive() and got == want, f'剪贴板 {got[:30]!r}（{len(got)} 字符）')
    B.drag(bx, by, bx, y + H1 - fh // 2, steps=8, dt=0.05)        # 带内按下，拖进末行文字
    R.check('余量带内按下再拖进文本区后 kvt 存活', alive())
    for side, ex in (('左', x - 40), ('右', x + cw + 40)):
        B.drag(bx, by, ex, by, steps=10, dt=0.05)                   # 拖出窗口左 / 右侧（负列 / 超宽列）
        got = clipboard_text()
        R.check(f'从余量带拖出窗口{side}侧后 kvt 存活、选区只含末行的字符（钳到行首 / 行尾，不含越界读到的字节）',
                alive() and set(got) <= {'w', '\n'} and got.count('\n') <= 1, f'剪贴板 {got[:12]!r}…（{len(got)} 字符）')
    last = ask()
    R.check('余量带操作之后终端仍应答 DSR（行列不变）', alive() and last == (rows, cols), f'{last}（期望 {(rows, cols)}）')
    stop(p, log)

def kvt_probe_cmd(tag, cmd, timeout=8, title=False):
    """kvt_probe 的变体：子进程先执行 shell 命令 cmd（可含 sleep 把一个序列拆成几块输出）再发 DSR 问光标位置。
    返回 dict：win=窗口 id、pos=(行,列) 或 None、alive、title=收场前的窗口标题（title=True 时）、log；
    DSR 应答证明询问之前的输出都已处理完"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    outf, done = os.path.join(d, tag + '.out'), os.path.join(d, tag + '.done')
    for f in (outf, done):
        if os.path.exists(f): os.unlink(f)
    body = "stty -echo; %s; stty raw -echo; printf '\\033[6n'; dd bs=64 count=1 of='%s' 2>/dev/null; : > '%s'; sleep 60" % (cmd, outf, done)
    p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', body, logname='reg_kvtparser.log')
    w = kvt_win_of(p.pid)
    got = wait_file(done, timeout)
    data = open(outf, 'rb').read() if os.path.exists(outf) else b''
    name = B.sh('xdotool', 'getwindowname', w[0]).stdout.strip() if (title and w) else ''
    alive = p.poll() is None
    stop(p, log)
    m = re.search(rb'\x1b\[(\d+);(\d+)R', data)
    return dict(win=w[0] if w else None, pos=(int(m.group(1)), int(m.group(2))) if m else None, alive=alive and got,
                title=name, log=read(os.path.join(LOG, 'reg_kvtparser.log')))

def t_kvt_parser_noblock(R):
    """kvt 解析器不在 GUI 线程里等数据：半个转义序列不冻结终端；跨块到达的序列照常解析。
    ┌─ What : 程序停在半个序列上（ESC G T 1;2;3;4;999 要再读 999 字节）时键盘输入仍能送到子进程；
    │        OSC / CSI 分两三块到达（中间 sleep）也按一个完整序列解析
    │  Why  : 解析器内部原来用 get_com_char(0) 读后续字节，缓冲区一空就在 GUI 线程里 select 最长 1 秒：
    │        N=999 冻 17 分钟、任何 CSI / OSC 跨块到达都顿一下；现在序列完整（kvt_sequence_complete 空扫）
    │        才解析，不完整把 ESC 退回缓冲区等下一块
    │  Who  : get_token 的 ESC 分支；所有输出转义序列的程序
    │  When : 子进程的输出在转义序列中间被切成两块（管道 / 网络 / sleep 分次 printf）
    │  Where: kdebase/kvt/command.c get_token / kvt_sequence_complete / kvt_fill_com_buf
    │  How  : 伪代码：① kvt_raw_input：子进程先打 BEFORE 与半个序列再进 raw 读 → 测试敲一个键 →
    │          子进程必须收到它（GUI 冻结时 X 事件得不到处理，收不到）② kvt_probe_cmd：分块输出 OSC 0 标题、
    │          分三块的 CSI 定位、私有前缀跨块的 DECTCEM → 窗口标题、DSR 光标与一次写完的结果相同
    └────────────────────────────────────────────────────────────────"""
    E = b'\x1b'
    def type_x(win, g):
        B.sh('xdotool', 'key', 'x'); time.sleep(0.3)
    setup = 'BEFORE\n' + E.decode('latin1') + 'GT1;2;3;4;999'
    data, note, ok, log = kvt_raw_input('noblock', setup, type_x)
    R.check('半个转义序列（ESC G T 1;2;3;4;999）挂起时键盘输入仍送到子进程（GUI 不冻结）', ok and data == b'x',
            f'收到 {data!r}' + ('' if ok else '（子进程没等到输入 / 没落完成标记）'))
    r = kvt_probe_cmd('xosc', "(printf '\\033]0;PART'; sleep .5; printf 'IAL\\007'); sleep .3", title=True)
    R.check('OSC 分两块到达：标题仍设为 PARTIAL', r['alive'] and r['title'].endswith('PARTIAL'), f'标题 {r["title"]!r}')
    r = kvt_probe_cmd('xcsi', "printf '\\033['; sleep .5; printf '2;3'; sleep .5; printf 'HX'; sleep .3")
    R.check('CSI 分三块到达：ESC [ 2;3 H 仍定位到 2;3 并上屏 X', r['alive'] and r['pos'] == (2, 4), f'光标 {r["pos"]}')
    r = kvt_probe_cmd('xdec', "printf '\\033[?25'; sleep .5; printf 'l\\033[5;5HOK'; sleep .3")
    R.check('私有前缀序列跨块：ESC [ ? 25 l 之后的定位与文字照常', r['alive'] and r['pos'] == (5, 7), f'光标 {r["pos"]}')

def t_kvt_astral(R):
    """kvt 代理对字符（4 字节 UTF-8，码点 > 0xFFFF）占两格：光标按两格前进（kvt_put_char 的宽进位与写入一致）。
    ┌─ What : musical symbol G clef 等 4 字节字符后光标前进 2 列，后续字符不被吃掉、整行不错位
    │  Why  : 两格写入时宽进位只按 1 格算（wcwidth 对这些码点返回 -1 被当成 1），后一个字符盖掉代理对的后半格
    │  Who  : kvt_put_char；任何输出 4 字节 UTF-8 的程序（emoji、音乐符号、部分 CJK 扩展区汉字）
    │  When : 收到前导字节 0xF0 的字符
    │  Where: kdebase/kvt/screen.c kvt_put_char
    │  How  : 伪代码：DSR 探针——打印 1 个 / 2 个 4 字节字符再接 ab，问光标列（期望 5 / 7）
    └────────────────────────────────────────────────────────────────"""
    E = b'\x1b'
    for i, (name, seq, want) in enumerate([
            ('1 个 4 字节字符（𝄞）+ ab：光标在第 5 列', b'\xf0\x9d\x84\x9e' + b'ab', (1, 5)),
            ('2 个 4 字节字符 + ab：光标在第 7 列', b'\xf0\x9d\x84\x9e\xf0\x9f\x87\xa8' + b'ab', (1, 7))]):
        r = kvt_probe('astral%d' % i, seq + E + b'[6n')
        R.check(name, r['alive'] and r['pos'] == want, f'光标 {r["pos"]}（期望 {want}）' + ('' if r['alive'] else ' 进程已退出'))

def t_kvt_linux_bold(R):
    """kvt Linux 控制台配色（选项里的「Console」）下粗体 + SGR 90–97 亮色前景取亮色本身，不落到未分配的调色板槽。
    ┌─ What : Linux 配色打印 ESC[1;91mBB / ESC[1;92mGG：字必须是亮红 #ff5555 / 亮绿 #55ff55，不是像素 0（黑）
    │  Why  : Linux 模式「粗体 = 再亮一档」取 pixel_colors[fore+8]；SGR 90–97 映射到 10–17 号（已是亮色），
    │        +8 落到 18–25 号槽——这些槽只在真正用 256 色时才分配，未分配时像素值 0，粗体亮色字画成黑色
    │        （ls --color、vim 语法高亮在 Linux 配色下大片消失）
    │  Who  : scr_add_lines 的像素选择分支
    │  When : Linux 配色 + 粗体 + SGR 90–97
    │  Where: kdebase/kvt/screen.c COLOR_TYPE_Linux 的 RS_BOLD 分支
    │  How  : 伪代码：颜色模式由 kvtrc 的 [kvt] colormode 决定（启动时 do_some_stuff 读它，会覆盖 -linux 命令行）——
    │        备份 HOME 副本的 kvtrc、写入 colormode=Console → -vt_size large 开 kvt 打印「粗体亮红 BB / 亮红 BR /
    │        粗体亮绿 GG」→ 截图 → 窗口范围内近 #ff5555 / #55ff55 的像素各 ≥ 60，且红色像素（两段）≥ 1.5 倍绿色像素
    │        （一段）→ 收掉 kvt、恢复 kvtrc
    └────────────────────────────────────────────────────────────────"""
    E = b'\x1b'
    seq = E + b'[H' + E + b'[1;91mBB' + E + b'[0m ' + E + b'[91mBR' + E + b'[0m ' + E + b'[1;92mGG' + E + b'[0m' + E + b'[K\r\n'
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    seqf, done = os.path.join(d, 'linuxbold.bin'), os.path.join(d, 'linuxbold.done')
    open(seqf, 'wb').write(seq)
    if os.path.exists(done): os.unlink(done)
    rc = os.path.join(ROOT, 'home', '.kde', 'share', 'config', 'kvtrc')
    backup = rc + '.reg-bak'
    if os.path.exists(rc) and not os.path.exists(backup):
        os.replace(rc, backup)
    with open(rc, 'w', encoding='utf-8') as f:
        f.write('[kvt]\ncolormode=Console\n')
    try:
        p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-vt_size', 'large',
                        '-e', 'sh', '-c', "stty -echo; cat '%s'; : > '%s'; sleep 60" % (seqf, done), logname='reg_kvtlinux.log')
        w = kvt_win_of(p.pid)
        ok = wait_file(done, 6) and w is not None
        time.sleep(0.6)
        if w:
            win, x, y, ww, hh = w
            B.shot('reg_kvtlinux')
            im = Image.open(f'{B.S}/reg_kvtlinux.png').convert('RGB').crop((x, y, x + ww, y + hh))
            def near(c, t=14):
                return sum(1 for q in im.getdata() if abs(q[0]-c[0]) <= t and abs(q[1]-c[1]) <= t and abs(q[2]-c[2]) <= t)
            n_red, n_grn = near((255, 85, 85)), near((85, 255, 85))
        else:
            n_red = n_grn = 0
        alive = p.poll() is None
        stop(p, log)
    finally:
        if os.path.exists(rc):
            os.remove(rc)
        if os.path.exists(backup):
            os.replace(backup, rc)
    R.check('-linux：粗体 + ESC[1;92m 亮绿前景是 #55ff55 而非像素 0（黑）', n_grn >= 60, f'亮绿像素 {n_grn}')
    R.check('-linux：粗体亮红 BB 与非粗体亮红 BR 同为 #ff5555（红像素 ≈ 绿像素的两倍）',
            n_red >= 60 and n_red >= 1.5 * n_grn, f'亮红像素 {n_red} 亮绿像素 {n_grn}')
    R.check('灌完序列后 kvt 仍存活', alive and ok)

def t_kvt_grid_render(R):
    """kvt 逐格对齐渲染：字形落在自己的格子里，DEC 图形字符、制表符、「…」「—」这类字符不再让后面的内容偏移。
    ┌─ What : ① 一行里出现制表符 / 中文标点 / 替换符 / 希腊字母 / DEC 图形字符 / 汉字之后，后面的内容仍与纯 ASCII 行
    │        在同一列；② Unicode 方框上下两条横线、左右两条竖线都是连贯的；③ 孤立的 ESC 之后再来的 reset
    │        （ESC c）仍然执行（跨两次输出到达、或紧挨着到达都一样）；④ 一屏乱码之后 reset + 清屏，屏幕与
    │        「从一开始就干净」的画面逐像素相同（网格之外的余量带也不留残影）
    │  Why  : 中文系统上 fontconfig 的缺省等宽字体是 Noto Sans Mono CJK，它把制表符、「…」「—」等「东亚宽度：
    │        暧昧」的字符画成两格宽，而宽度模型（与 wcwidth 一致）与全屏程序都按 1 列算；U+FFFD 没有字形，
    │        缺字符方框也是两格宽；原实现把一段窄字符整串交给 Xft 紧排——每过一个这种字符，后面的字右移一格，
    │        画到最后一列时越过网格画进余量带（那片像素不属于任何格子，之后永远不被重画）。DEC 图形字符集
    │        （ncurses 类全屏程序画框用的字符集）在 Xft 字体下没有字形，全是方框。另：缓冲区末尾留着半个 ESC
    │        时，紧接的「ESC c」被当成「ESC + ESC」丢了第二个 ESC，reset 整个丢失（终端模糊测试 24 份 1 份失败）
    │  Who  : screen_refresh 的 Xft 绘制分支、kvt_draw_box、kvt_xft_narrow_font、kvt_sequence_complete
    │  When : 任何含上述字符的输出；全屏程序退出、reset、clear
    │  Where: kdebase/kvt/screen.c、xsetup.c、command.c
    │  How  : 伪代码：每项各开一个 kvt，子进程把字节序列（可分两块输出、中间 sleep 0.4 秒）打进终端后落完成标记，
    │          截整窗 → ① 七行正文各 11 列，行尾接亮绿「|0123456789|」：七行绿像素的最左 x 相差 ≤ 1 像素
    │          ② 三行方框：上横线所在的那一行像素从左竖线到右竖线全黑，两条竖线从上横线到下横线全黑
    │          ③ 开反显、留一个孤立 ESC、再发 reset：窗口底色是浅色（反显已关）；对照项（没有孤立 ESC）相同
    │          ④ 灌 8000 字节伪随机乱码（含中文、非法 UTF-8、控制序列）、末尾留孤立 ESC、reset + 清屏 + 一行字：
    │          与「只印这一行字」的参考画面相比，文字区多出的暗像素 = 0
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    E = b'\x1b'
    GREEN, RST = E + b'[92m', E + b'[0m'
    NL = b'\r\n\r\n'                                   # 每行正文之间空一行
    def run(tag, payload, pause_at=None):
        """开 kvt 把 payload 打进终端后截整窗。pause_at 给定时在 payload[:pause_at] 之后停 0.4 秒再输出余下的
        （模拟序列跨两次输出到达）。返回截图（RGB）；没走通返回 None"""
        base = os.path.join(d, 'grid_' + tag)
        done = base + '.done'
        for suf in ('.a', '.b', '.done'):
            if os.path.exists(base + suf): os.unlink(base + suf)
        if pause_at is None:
            open(base + '.a', 'wb').write(payload); open(base + '.b', 'wb').write(b'')
            cmd = "stty -echo; cat '%s.a'; : > '%s'; sleep 60" % (base, done)
        else:
            open(base + '.a', 'wb').write(payload[:pause_at]); open(base + '.b', 'wb').write(payload[pause_at:])
            cmd = "stty -echo; cat '%s.a'; sleep 0.4; cat '%s.b'; : > '%s'; sleep 60" % (base, base, done)
        p, log = launch(os.path.join(PREFIX, 'bin', 'kvt'), '-T', 'kvtreg', '-e', 'sh', '-c', cmd, logname='reg_kvtgrid.log')
        w = kvt_win_of(p.pid)
        if not (w and wait_file(done, 8)):
            stop(p, log); return None
        time.sleep(0.8)
        win, x, y, ww, hh = w
        B.shot('reg_kvtgrid')
        im = Image.open(f'{B.S}/reg_kvtgrid.png').convert('RGB').crop((x, y, x + ww, y + hh))
        alive = p.poll() is None
        stop(p, log)
        return im if alive else None
    def lum(q): return (q[0] * 299 + q[1] * 587 + q[2] * 114) // 1000
    def is_green(q): return q[1] > 150 and q[1] - max(q[0], q[2]) > 60
    def rows_of(im, pred):
        """满足 pred 的像素按 y 聚成一行行：返回 [(y 起, y 止含)]"""
        ys = sorted({y for y in range(im.size[1]) for x in range(im.size[0]) if pred(im.getpixel((x, y)))})
        out, start, prev = [], None, None
        for y in ys:
            if prev is None or y - prev > 3:
                if prev is not None: out.append((start, prev))
                start = y
            prev = y
        if prev is not None: out.append((start, prev))
        return out
    def band(im, y0, y1, pred):
        """[y0, y1] 这几行像素里满足 pred 的 (x, y) 列表"""
        return [(x, y) for y in range(y0, y1 + 1) for x in range(im.size[0]) if pred(im.getpixel((x, y)))]

    # ┌─ 网格几何：绿标记用「█0123456789█」——█ 是终端自己画的实心块，占满整格，所以绿像素的
    #   左缘 = 标记首格左缘、右缘 = 末格右缘、上下缘 = 格子的上下缘。列宽、行高、格子中线都由此精确算出，
    #   不必在截图里搜索暗像素（窗口边框、光标都会干扰）
    # ── ① 每个字符画在自己的格子里：七行正文（各 11 列）行尾接绿标记，标记在同一列，且 11 个格子每格都有墨迹
    #      （字形漂移时字被推到右边的格子、后面的字被标记盖掉，就会有空格子——只量标记的位置发现不了）
    # 每行正文 = 行号 + 10 个各占 1 列的字符（汉字行是 5 个各占 2 列的汉字），共 11 列
    bodies = [
        ('ASCII', '1', list('AAAAAAAAAA')),
        ('Unicode 制表符', '2', list('─│┌┐└┘├┤┬┴')),
        ('中文标点与符号', '3', list('…—“”·→°€™§')),
        ('替换符', '4', list('a�b�c�d���')),
        ('希腊字母', '5', list('αβγδεζηθικ')),
        ('DEC 图形字符', '6', list('lqqqqqqqqk')),        # 图形字符集下的 ┌ ─×8 ┐
        ('汉字', '7', list('中中中中中')),
    ]
    marker = GREEN + '█0123456789█'.encode() + RST
    seq = b''
    for name, head, cells in bodies:
        if sum(2 if 0x4E00 <= ord(c) <= 0x9FFF else 1 for c in cells) != 10:    # 汉字占 2 列
            R.check(f'用例数据：{name}一行应占 10 列', False, f'实际 {len(cells)} 个字符'); return
        if name.startswith('DEC'):
            line = head.encode() + E + b'(0' + ''.join(cells).encode() + E + b'(B'
        else:
            line = (head + ''.join(cells)).encode('utf-8')
        seq += line + marker + NL
    im = run('align', seq)
    R.check('对齐测试前置：kvt 灌完序列后存活', im is not None)
    def cell(im, a, b):
        """绿标记（█…█，12 格）的几何：(首格左缘 x, 列宽, 格顶 y, 行高)"""
        xs = [x for x, y in band(im, a, b, is_green)]
        return min(xs), (max(xs) - min(xs) + 1) // 12, a, b - a + 1
    if im is not None:
        found = rows_of(im, is_green)
        geo = [cell(im, a, b) for a, b in found]
        xs = [g[0] for g in geo]
        names = [n for n, _, _ in bodies]
        detail = ' '.join('%s=%d' % (n[:4], x) for n, x in zip(names, xs)) if len(xs) == len(bodies) else f'认出 {len(xs)} 行绿标记（期望 {len(bodies)}）'
        R.check('七行正文（各 11 列）行尾的绿标记在同一列',
                len(xs) == len(bodies) and max(xs) - min(xs) <= 1, detail)
        if len(xs) == len(bodies):
            gaps = []
            for name, (mx, fw, ytop, fh) in zip(names, geo):
                x0 = mx - 11 * fw                          # 第 1 格左缘
                empty = [k for k in range(11)              # 每格去掉左右各 1 像素的边，余下部分里找墨迹
                         if not any(lum(im.getpixel((x, y))) < 140
                                    for y in range(ytop + 1, ytop + fh - 1)
                                    for x in range(x0 + k * fw + 1, x0 + (k + 1) * fw - 1))]
                if empty:
                    gaps.append(f'{name} 第 {",".join(str(k + 1) for k in empty)} 格空')
            R.check('七行正文每一格都有墨迹：制表符 / 中文标点 / 替换符 / 希腊字母 / DEC 图形字符 / 汉字都画在自己的格子里，不漂移、不互相挤压',
                    not gaps, f'列宽 {fw} 像素，11 格逐格有墨迹' if not gaps else '；'.join(gaps))

    # ── ② 方框闭合连贯：Unicode 制表符与 DEC 图形字符集（ncurses 类全屏程序画框用的字符集）各画一次
    #      三行方框（各 11 列）行尾接绿标记：上一行格子中线处的横线从左竖线到右竖线全是暗像素，
    #      下一行同理，左右两条竖线（第 1 列、第 11 列的中线）从上横线到下横线全是暗像素
    dec = lambda text: E + b'(0' + text.encode('utf-8') + E + b'(B'
    frames = [
        ('Unicode 制表符', [l.encode('utf-8') for l in ('┌─────────┐', '│ 中文  A │', '└─────────┘')]),
        # 图形字符集下的 ┌ ─×9 ┐、│ 中文  A │、└ ─×9 ┘（拼出来，免得手数错列数）
        ('DEC 图形字符集', [dec('l' + 'q' * 9 + 'k'), dec('x 中文  A x'), dec('m' + 'q' * 9 + 'j')]),
    ]
    for fi, (fname, rows) in enumerate(frames):
        im = run('box%d' % fi, b''.join(r + marker + b'\r\n' for r in rows[:-1]) + rows[-1] + marker + E + b'[?25l')
        ok_top = ok_side = False
        note = '没走通'
        if im is not None:
            lines = rows_of(im, is_green)
            if len(lines) == 1:
                # 三行紧挨着：占满整格的实心块标记上下相接，被并成了一整条——按行高均分成三行
                a, b = lines[0]
                h3 = (b - a + 1) // 3
                lines = [(a + i * h3, a + (i + 1) * h3 - 1) for i in range(3)]
            if len(lines) == 3:
                dark = lambda q: lum(q) < 110
                (_, fw, ta, fh), (mx, _, tb, _), (_, _, tc, _) = [cell(im, a, b) for a, b in lines]
                x0 = mx - 11 * fw                                  # 以中间一行的标记为基准
                xl, xr = x0 + fw // 2, x0 + 10 * fw + fw // 2     # 左右竖线：第 1 列、第 11 列的中线
                ya, yb = ta + fh // 2, tc + fh // 2                # 上下横线：上一行、下一行格子的中线
                across = lambda y: all(dark(im.getpixel((x, y))) for x in range(xl, xr + 1))
                along = lambda x: all(dark(im.getpixel((x, y))) for y in range(ya, yb + 1))
                ok_top = across(ya) and across(yb)
                ok_side = along(xl) and along(xr)
                note = f'列宽 {fw} 行高 {fh}，横线 y={ya}/{yb}，竖线 x={xl}/{xr}'
            else:
                note = f'认出 {len(lines)} 行绿标记（期望 3）'
        R.check(f'{fname}方框：左右两条竖线上下贯通', ok_side, note)
        R.check(f'{fname}方框：上下两条横线从左竖线到右竖线连贯', ok_top, note)

    # ── ③ 孤立的 ESC 之后再来的 reset 仍然执行
    on = E + b'[?5h' + b'REVERSE-ON ' * 4
    cases = [
        ('跨两次输出：块尾留孤立 ESC，下一块以 ESC c 开头', on + E, len(on) + 1),
        ('紧挨着到达：ESC ESC c', on + E + E + b'c', None),
        ('对照：没有孤立 ESC', on + E + b'c', None),
    ]
    for i, (name, payload, pause) in enumerate(cases):
        im = run('ris%d' % i, payload + b'AFTER-RESET\r\n', pause_at=pause)
        light = None
        if im is not None:
            q = [im.getpixel((x, y)) for y in range(im.size[1] * 2 // 3, im.size[1] - 8, 3)
                 for x in range(8, im.size[0] - 24, 3)]
            light = sum(1 for v in q if lum(v) > 200) / float(len(q))
        R.check('反显之下 %s：reset 执行，底色恢复浅色' % name, light is not None and light > 0.95,
                '没走通' if light is None else '浅色像素占比 %.2f' % light)

    # ── ④ 一屏乱码之后 reset + 清屏：与从一开始就干净的画面相同
    rnd = random.Random(20261130)
    garbage = bytearray()
    while len(garbage) < 8000:
        garbage += bytes(rnd.getrandbits(8) for _ in range(rnd.randint(1, 40)))
        garbage += rnd.choice(['中文测试', 'é的', '汉字，。', '…—“”', 'αβγδ', '─│┌┐']).encode('utf-8')
        garbage += bytes([rnd.choice((7, 8, 9, 10, 13, 27))]) + bytes(rnd.getrandbits(8) for _ in range(rnd.randint(1, 6)))
    clear_line = E + b'[2J' + E + b'[H' + 'K1T-就绪-中文-ABCD 123\n\n\n'.encode('utf-8') + E + b'[?25l'
    test = run('clean', bytes(garbage) + E + E + b'c' + clear_line, pause_at=len(garbage) + 1)
    ref = run('cleanref', E + b'c' + clear_line)
    n = None
    if test is not None and ref is not None and test.size == ref.size:
        dark = lambda q: lum(q) < 128
        w, h = test.size
        n = sum(1 for y in range(h) for x in range(w - 18) if dark(test.getpixel((x, y))) and not dark(ref.getpixel((x, y))))
    R.check('乱码（末尾留孤立 ESC）之后 reset + 清屏：文字区与参考画面逐像素相同，没有残影', n is not None and n <= 6,
            '没走通' if n is None else '多出的暗像素 %d 个' % n)

def kfm_dialogs():
    """kfm 弹出的受管对话框 [(x, y, w, h, cls, name)]：类名 kfm、尺寸小于半屏、标题不是 URL 的可见窗口。
    文件窗口的标题就是它的 URL（形如 name="file:/path/"），桌面图标没有装饰（clients.sh 已排除），两者都不算——
    把文件窗口当对话框去点一下再按回车，等于打开里面选中的条目"""
    def is_dialog(w):
        title = w[5].split('name=', 1)[-1].strip('"')
        return w[4] == 'kfm' and w[2] < B.W // 2 and w[3] < B.H // 2 and '://' not in title
    return [w for w in B.wins() if is_dialog(w)]

def dismiss_kfm_dialogs(R, tag, timeout=3):
    """若有 kfm 对话框弹着：等到它出现（至多 timeout 秒）、聚焦后按 Return 关掉并等它消失；返回是否见到对话框"""
    dlg = B.wait_until(lambda: kfm_dialogs()[:1], timeout=timeout, step=0.2)
    if not dlg:
        return False
    x, y, w, h = dlg[0][:4]
    B.mv(x + w // 2, y + h // 2, 0.1); B.click(1, 0.2)
    B.sh('xdotool', 'key', 'Return')
    gone = B.wait_until(lambda: not kfm_dialogs(), timeout=5)
    R.check(f'{tag}：弹出的 kfm 错误框能用 Return 关掉', gone, str(kfm_dialogs())[:120])
    return True

def run(*a, timeout=30):
    """在调用方环境里跑一个维护命令（只用于整理 $K1T_ROOT 下的测试文件，不碰显示）"""
    return subprocess.run(a, capture_output=True, text=True, timeout=timeout)

def write_kdelnk(path, exec_, name, extra=''):
    """写一份 [KDE Desktop Entry]（Type=Application）；exec_ 原样写在 Exec= 之后"""
    with open(path, 'w', encoding='utf-8') as f:
        f.write('[KDE Desktop Entry]\nType=Application\nExec=%s\nName=%s\n%s' % (exec_, name, extra))

def write_argdump(script, out):
    """写一个「把收到的参数逐行落到 out、再落 out.done」的脚本。
    输出路径写死在脚本里：脚本是 kfm fork 出来的，拿不到测试进程的环境变量"""
    with open(script, 'w', encoding='utf-8') as f:
        f.write('#!/bin/sh\n# 回归电池：把收到的参数逐行写到文件，再落 .done 标记\nout=%s\n: > "$out"\n'
                'for a in "$@"; do printf "%%s\\n" "$a" >> "$out"; done\n: > "$out.done"\n' % shlex.quote(out))
    os.chmod(script, 0o755)

def argdump_args(out, timeout):
    """等 argdump 脚本落标记，返回它记下的参数列表；没等到返回 None"""
    if not wait_file(out + '.done', timeout):
        return None
    return open(out, encoding='utf-8').read().split('\n')[:-1]

def t_kfm_exec_blank(R):
    """kfm 执行空命令不崩（runCmd 分词为空 / 占位符展开后为空 / 引号未闭合）。
    ┌─ What : kfmclient1 exec 一个 Exec 只有空格、Exec=%u（无参数时展开为空）、Exec 以单个 " 结尾的 kdelnk：
    │        桌面进程 kfm 存活且 pid 不变，前两种弹出的错误框能关掉，第三种引号后的路径仍被当作程序调用
    │  Why  : 原 runCmd 直接 strcpy(cmd, args.getFirst())——空表时 getFirst()==0 → strcpy(NULL)，kfm 当即
    │        SIGSEGV（startkde 守护拉起、桌面闪断、全部 IPC 失效）；引号未闭合时 *p2++=0 使 p/p2 越过
    │        结尾 NUL 继续越界读
    │  Who  : runCmd 字符串版的全部调用方（菜单 / 双击 / 拖放 / 打开方式）
    │  When : kdelnk 的 Exec 缺失、只有空白，或只含占位符而当前没有参数
    │  Where: kdebase/kfm/kbind.cpp runCmd / runAsApplication
    │  How  : 伪代码：记下 kfm 的 pid 集合 → 逐个 exec 三份 kdelnk（kfmclient1 各自须正常退出）→ 每次之后
    │        kfm pid 集合不变、若有 kfm 对话框用 Return 关掉并确认消失 → 第三份指向 argdump 脚本：它被调用且收到 0 个参数
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    before = set(procs('kfm'))
    R.check('前置：kfm 在运行', bool(before))
    if not before:
        return
    argdump, out = os.path.join(d, 'argdump_blank.sh'), os.path.join(d, 'exec2.args')
    write_argdump(argdump, out)
    for f in (out, out + '.done'):
        if os.path.exists(f): os.unlink(f)
    cases = [('Exec 只有三个空格', '   ', 'Blank'),
             ('Exec=%u（无参数时展开为空）', '%u', 'OnlyU'),
             ('Exec 以未闭合的引号结尾', '"%s' % argdump, 'Unterm')]
    for i, (note, exec_, name) in enumerate(cases):
        lnk = os.path.join(d, 'exec%d.kdelnk' % i)
        write_kdelnk(lnk, exec_, name)
        p, log = launch(os.path.join(PREFIX, 'bin', 'kfmclient1'), 'exec', 'file:' + lnk, logname='reg_kfmexec%d.log' % i)
        try:
            p.wait(timeout=10); rc = p.returncode
        except Exception:
            rc = None
        log.close()
        dismiss_kfm_dialogs(R, f'{note}')
        same = set(procs('kfm')) == before
        R.check(f'kfm 执行「{note}」的 kdelnk 后存活且 pid 不变', same and rc == 0, f'kfm {sorted(before)} → {sorted(procs("kfm"))}，kfmclient1 退出码 {rc}')
    args = argdump_args(out, 3)
    R.check('未闭合引号：引号后的路径仍被当作可执行程序调用（收到了 0 个参数）', args == [], f'参数 {args!r}')

def t_kfm_exec_placeholders(R):
    """kfm Exec 占位符单遍展开：替换进去的文本里的 % 序列不再被当成占位符（原实现二次替换 / 无限扩张）。
    ┌─ What : kdelnk 的 Exec="argdump.sh" "a\\"b" %c、Name=%u：argdump 收到参数 a"b 与字面 %u
    │  Why  : 原 while(find("%x"))+replace 链每轮从串首重找：Name 里的 "%u" 替换进 %c 后又被 %u 那一轮命中，
    │        被替换成 URL / 空串；文件名含 "%u"/"%f" 时替换文本反复命中自己，字符串指数扩张直至 kfm OOM 卡死
    │  Who  : KMimeBind::runBinding、KDELnkMimeType::runAsApplication、openWithOldApplication
    │  When : 组装命令行时
    │  Where: kdebase/kfm/utils.cpp expandExecPlaceholders
    │  How  : 伪代码：写 argdump 脚本（把参数逐行落到文件）与 kdelnk → kfmclient1 exec → 等脚本落标记 →
    │        参数恰为 [a"b, %u] → kfm pid 不变。（拖放文件名含 %u 的无限扩张形态无法用 xdotool 模拟，
    │        见 README 的说明；此处覆盖的是同一函数的「替换文本不回扫」性质）
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    before = set(procs('kfm'))
    R.check('前置：kfm 在运行', bool(before))
    if not before:
        return
    argdump, out = os.path.join(d, 'argdump_ph.sh'), os.path.join(d, 'ph.args')
    write_argdump(argdump, out)
    for f in (out, out + '.done'):
        if os.path.exists(f): os.unlink(f)
    lnk = os.path.join(d, 'ph.kdelnk')
    write_kdelnk(lnk, '"%s" "a\\"b" %%c' % argdump, '%u')
    p, log = launch(os.path.join(PREFIX, 'bin', 'kfmclient1'), 'exec', 'file:' + lnk, logname='reg_kfmph.log')
    try: p.wait(timeout=10)
    except Exception: pass
    log.close()
    args = argdump_args(out, 8)
    R.check('占位符展开：Name=%u 经 %c 进入命令行后保持字面 %u，引号内的 a"b 原样', args == ['a"b', '%u'], f'参数 {args!r}')
    R.check('占位符展开后 kfm 存活且 pid 不变', set(procs('kfm')) == before)
    dismiss_kfm_dialogs(R, '占位符展开')

def kfm_ipc_socket(pid):
    """kfm 的 IPC 套接字路径：/tmp/kfm_<uid>_<pid><主机名>_<显示号>.0（kfmserver_ipc.cpp KfmIpcServer 构造器里
    idir.sprintf(_PATH_TMP"/kfm_%i_%i%s", uid, pid, displayName())），按前缀 glob 再核对确实是套接字；找不到返回 None"""
    import glob
    for path in glob.glob('/tmp/kfm_%d_%d*' % (os.getuid(), pid)):
        try:
            if stat.S_ISSOCK(os.stat(path).st_mode):
                return path
        except OSError:
            pass
    return None

def kfm_ipc_msg(name, *args):
    """一条 kfm IPC 消息的 body：每个串写成「长度 空格 内容」，消息头是 body 长度加空格"""
    b = b'%d %s' % (len(name), name.encode())
    for a in args:
        a = a.encode(); b += b'%d %s' % (len(a), a)
    return b, b'%d ' % len(b)

def kfm_responsive(marker, timeout=6):
    """kfm 是否还在处理 IPC：经 kfmclient1 exec 一个 touch 标记文件的 kdelnk，等标记出现"""
    d = os.path.join(ROOT, 'kvtreg')
    if os.path.exists(marker): os.unlink(marker)
    lnk = os.path.join(d, 'touch.kdelnk')
    write_kdelnk(lnk, '/bin/touch %s' % marker, 'Touch')
    p, log = launch(os.path.join(PREFIX, 'bin', 'kfmclient1'), 'exec', 'file:' + lnk, logname='reg_kfmtouch.log')
    try: p.wait(timeout=timeout)
    except Exception: pass
    log.close()
    return wait_file(marker, timeout)

def t_kfm_ipc_header(R):
    """kfm IPC 消息头：超长 body 直接拒绝、只发头不发 body 不阻塞 GUI 线程、分块到达的 body 完整处理。
    ┌─ What : 向 kfm 的套接字发 "999999999 "（body 长度 1GB）→ 会话日志出现 Invalid header、kfm 存活且仍能
    │        处理其它 IPC；只发 "500 " 并保持连接 → kfm 仍能处理其它 IPC、CPU 不增长；一条 copy 消息分三块
    │        发送（头 / 前半 body / 后半 body，中间停顿）→ 文件确实被复制
    │  Why  : bodyLen 来自对端，原码对最多 10 位数字直接 malloc(bodyLen+1) 不查结果（本地一个连接就让桌面进程
    │        申请 1GB）；读 body 用阻塞的 read(fd, pBody, 剩余长度)——对端只发了头时 GUI 线程阻塞直到对端再写
    │        或关闭，整桌面冻结
    │  Who  : KfmServIpc / KioservIpc 的全部连接（kpanel、kfmclient1、kioslave 都走这条）
    │  When : 解析完消息头时；每次 socket 可读
    │  Where: kdebase/kfm/kfmserver_ipc.cpp、kioserver_ipc.cpp readEvent
    │  How  : 伪代码：找到 kfm 套接字 → ① 连接 A 发 "999999999 " 不关 → 等日志出现 Invalid header → 期间 kfm
    │        仍能处理 exec（标记文件出现）→ A 已被 kfm 关闭（读到 EOF）→ 关闭 A 后 kfm CPU 不增长
    │        ② 连接 B 只发 "500 " 不关 → kfm 仍能处理 exec、2 秒内 CPU tick ≤ 5 → 关 B
    │        ③ 新连接先发 auth（与 kfmclient1 相同：口令取 HOME 副本的 kfm/magic 首行），再把 copy 消息的
    │        头、body 前半、body 后半分三块发送 → 目标文件出现且内容相同
    └────────────────────────────────────────────────────────────────"""
    import socket
    pids = procs('kfm')
    R.check('前置：kfm 在运行', bool(pids))
    if not pids:
        return
    pid = pids[0]
    path = kfm_ipc_socket(pid)
    R.check('前置：找到 kfm 的 IPC 套接字', path is not None, f'pid {pid} 的套接字：{path}')
    if not path:
        return
    s0 = len(read(os.path.join(LOG, 'session.log')))
    marker = os.path.join(ROOT, 'kvtreg', 'ipc_marker')
    # ① 超长头
    a = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); a.settimeout(3); a.connect(path)
    a.sendall(b'999999999 ')
    logged = B.wait_until(lambda: 'Invalid header (bodyLen=999999999)' in read(os.path.join(LOG, 'session.log'))[s0:], timeout=4)
    R.check('超长消息头（bodyLen=999999999）：kfm 记录 Invalid header 而不是分配 1GB', logged)
    resp = kfm_responsive(marker)
    R.check('超长头之后（连接仍开着）kfm 仍能处理其它 IPC', resp)
    try:
        eof = a.recv(1) == b''
    except socket.timeout:
        eof = False
    R.check('超长头之后 kfm 主动关闭了该连接', eof)
    a.close()
    ticks = idle_window(pid, 2, proc_ticks)
    R.check('断开异常连接后 kfm 不忙等（2 秒内 CPU tick ≤ 5）', ticks is not None and ticks <= 5, f'{ticks} ticks')
    # ② 只发头不发 body、保持连接
    b = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); b.settimeout(3); b.connect(path)
    b.sendall(b'500 ')
    time.sleep(0.5)
    ticks = idle_window(pid, 2, proc_ticks)
    R.check('只发消息头不发 body（连接保持）：kfm 不忙等（2 秒内 CPU tick ≤ 5）', ticks is not None and ticks <= 5, f'{ticks} ticks')
    resp = kfm_responsive(marker)
    R.check('只发消息头不发 body（连接保持）：kfm 的 GUI 线程没有被阻塞，仍能处理其它 IPC', resp)
    b.close()
    time.sleep(0.5)
    # ③ 分块到达的 body：copy 消息。kfmclient1 的做法照搬：先发 auth（口令 = HOME 副本里 kfm/magic 的一行，
    #    含换行），kfm 才会把后续命令的信号接到真正的槽上
    magic = open(os.path.join(ROOT, 'home', '.kde', 'share', 'apps', 'kfm', 'magic')).readline()
    src = os.path.join(ROOT, 'kvtreg', 'ipc_src.txt'); dst = os.path.join(ROOT, 'kvtreg', 'ipc_dst.txt')
    with open(src, 'w') as f: f.write('chunked ipc body\n' * 50)
    if os.path.exists(dst): os.unlink(dst)
    abody, ahdr = kfm_ipc_msg('auth', magic)
    body, hdr = kfm_ipc_msg('copy', 'file:' + src, 'file:' + dst)
    c = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); c.settimeout(3); c.connect(path)
    c.sendall(ahdr + abody); time.sleep(0.5)
    c.sendall(hdr); time.sleep(0.6)
    c.sendall(body[:10]); time.sleep(0.6)
    c.sendall(body[10:])
    # 复制由 kioslave 异步执行：目标文件先建出来、内容随后才写完——等到内容与源文件相同为止（预算仍是
    # 6 秒）。文件一出现就比内容的话，机器负载高时会读到写了一半的，误报失败
    def copied_same(timeout=6):
        t0 = time.time()
        while True:
            try:
                if open(dst).read() == open(src).read(): return True
            except OSError:
                pass
            if time.time() - t0 >= timeout: return False
            time.sleep(0.1)
    same = copied_same()
    R.check('copy 消息的头与 body 分三块到达：消息仍被完整处理（目标文件出现且内容相同）', same)
    c.close()
    R.check('IPC 消息头测试后 kfm 存活且 pid 不变', set(procs('kfm')) == set(pids))

def kwm_alive_same(before):
    return set(procs('kwm')) == set(before) and bool(before)

def managed_windows():
    """clients.sh 的原始行 → [(id, x, y, w, h, cls, name)]。battery.wins() 不带窗口 id，而关窗 / 改尺寸都要用 id"""
    r = []
    for l in B.sh(os.path.join(HERE, 'clients.sh')).stdout.splitlines():
        p_ = l.split()
        if len(p_) < 8 or 'dec=0x500' in l or 'class=kpanel' in l:
            continue
        x, y = p_[1].split('+'); w, h = p_[2].split('x')
        try:
            r.append((int(p_[0], 16), int(x), int(y), int(w), int(h), p_[6].split('=')[1], ' '.join(p_[7:])))
        except ValueError:
            pass
    return r

def kfm_window_of_title(substr):
    """可见的、类名 kfm、标题含 substr、尺寸不小于 200x150 的受管窗口（排除桌面图标）→ (id, x, y, w, h, cls, name) 或 None"""
    for w in managed_windows():
        if w[5] == 'kfm' and substr in w[6] and w[3] >= 200 and w[4] >= 150:
            return w
    return None

def close_kfm_window(R, win, tag, limit=1.0):
    """经 kwm 关闭一个 kfm 文件窗口：点一下窗口内部取得焦点 → Alt+F4（kwm 发 WM_DELETE）→ 等窗口消失。
    返回 (是否消失, 耗时秒)。kwm 不支持 _NET_ACTIVE_WINDOW，xdotool windowactivate 无效，只能用点击给焦点：
    点在「位置」输入框上（客户区顶部约 74 像素处）——那是 kfm 自己的部件，既不触发任何动作，也不会落到
    新内核的 plug（另一个进程的窗口）上"""
    _, x, y, w, h = win[:5]
    B.mv(x + w // 2, y + 74, 0.1); B.click(1, 0.2)
    t0 = time.time()
    B.sh('xdotool', 'key', 'alt+F4')
    # 消失判定直接问 xwininfo（几毫秒一次）；clients.sh 要遍历全部窗口，一次半秒，量不出真实的关窗耗时
    gone = B.wait_until(lambda: 'Window id' not in B.sh('xwininfo', '-id', str(win[0])).stdout, timeout=limit + 0.6, step=0.02)
    return bool(gone), time.time() - t0

def t_kioslave_ro_dir(R):
    """kioslave 列出不可进入的目录、kfm 打开悬空链接的属性框：不崩（stat 失败与 localtime 返回 NULL 的防护）。
    ┌─ What : 目录可读不可进入（chmod 444，里面有文件）：kfm 打开它，kioslave 存活且 pid 不变；
    │        对一个悬空符号链接 openProperties：kfm 存活且 pid 不变，属性框能关掉
    │  Why  : file.cpp OpenDir 对 lstat 失败的目录项继续拿栈上的垃圾 struct stat 喂 localtime，返回 NULL 后解引用
    │        ——kioslave 段错误；kfmprops.cpp 两处 struct stat 未清零、localtime 未判空
    │  Who  : kioslave 的 file 协议（OpenDir）、kfm 的属性对话框
    │  When : 目录权限不允许进入其内条目、文件在打开属性框前被删、时间戳超出 time_t 范围
    │  Where: kdebase/kfm/kioslave/file.cpp、kdebase/kfm/kfmprops.cpp
    │  How  : 伪代码：建目录与文件 → chmod 444 → kfmclient1 openURL → 窗口出现时与 0.5 秒后采样 kioslave 的 pid
    │        （空闲的 kioslave 10 秒后即被回收，事前集合常常为空，只能这样抓「服务这一次列表的那个」）→ 2 秒后它们
    │        都还在、kfm pid 不变 → 关窗 → chmod 回 755 → 建悬空链接 → kfmclient1 openProperties →
    │        等属性框出现 → Esc 关掉 → kfm pid 不变
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    ro = os.path.join(d, 'ro_dir')
    run('rm', '-rf', ro); os.makedirs(ro)
    with open(os.path.join(ro, 'a.txt'), 'w') as f: f.write('x')
    link = os.path.join(d, 'dangling')
    if os.path.lexists(link): os.unlink(link)
    os.symlink('/nonexistent/kde1-regression-target', link)
    before = set(procs('kfm'))
    R.check('前置：kfm 在运行', bool(before))
    if not before:
        return
    os.chmod(ro, 0o444)
    try:
        # 空闲超过 10 秒的 kioslave 会被 kfm 回收（KIOServer::slotTimer），所以「事前」集合常常是空的：
        # 要抓的是「为这次列表服务的那一个」——窗口出现时与 0.5 秒后各采样一次取并集，它们在 2 秒后必须都还活着
        slaves = set()
        p, log = launch(os.path.join(PREFIX, 'bin', 'kfmclient1'), 'openURL', 'file:' + ro, logname='reg_kioslave_ro.log')
        try: p.wait(timeout=10)
        except Exception: pass
        log.close()
        win = B.wait_until(lambda: kfm_window_of_title('ro_dir'), timeout=8)
        R.check('kfm 打开了不可进入的目录窗口', win is not None, str(win))
        slaves |= set(procs('kioslave'))
        time.sleep(0.5)
        slaves |= set(procs('kioslave'))
        R.check('列出不可进入的目录时有一个 kioslave 在服务', bool(slaves), '窗口出现前后都没有 kioslave 进程')
        time.sleep(2.0)
        still = slaves <= set(procs('kioslave'))
        R.check('列出不可进入的目录后服务它的 kioslave 没有崩溃（pid 仍在）', still, f'{sorted(slaves)} → {sorted(procs("kioslave"))}')
        R.check('列出不可进入的目录后 kfm 存活且 pid 不变', set(procs('kfm')) == before)
        if win:
            gone, _ = close_kfm_window(R, win, 'ro_dir')
            R.check('目录窗口能关闭', gone)
        dismiss_kfm_dialogs(R, '不可进入的目录', timeout=1)
    finally:
        os.chmod(ro, 0o755)
        run('rm', '-rf', ro)
    p, log = launch(os.path.join(PREFIX, 'bin', 'kfmclient1'), 'openProperties', 'file:' + link, logname='reg_kfmprops.log')
    try: p.wait(timeout=10)
    except Exception: pass
    log.close()
    dlg = B.wait_until(lambda: kfm_dialogs()[:1], timeout=6)
    R.check('悬空符号链接的属性框弹出', bool(dlg), str(kfm_dialogs())[:120])
    if dlg:
        x, y, w, h = dlg[0][:4]
        B.mv(x + w // 2, y + h // 2, 0.1); B.click(1, 0.2)
        B.sh('xdotool', 'key', 'Escape')
        R.check('属性框能用 Esc 关掉', B.wait_until(lambda: not kfm_dialogs(), timeout=5), str(kfm_dialogs())[:120])
    R.check('属性框之后 kfm 存活且 pid 不变', set(procs('kfm')) == before)

def kfm_webview_geometry():
    """新内核 plug（类名 kde1-webview 的窗口）与其父窗（kfm 侧的 XEmbed socket）：(plug_w, plug_h, sock_w, sock_h, plug 已映射)；
    plug 还没出现返回 None"""
    ids = B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kde1-webview').stdout.split()
    if not ids:
        return None
    pi = B.sh('xwininfo', '-id', ids[0]).stdout                 # 几何与映射状态
    pt = B.sh('xwininfo', '-id', ids[0], '-tree').stdout        # 父窗 id 只在 -tree 的头部打印
    m = re.search(r'Width:\s+(\d+).*?Height:\s+(\d+)', pi, re.S)
    parent = re.search(r'Parent window id: (0x[0-9a-f]+)', pt)
    si = B.sh('xwininfo', '-id', parent.group(1)).stdout if parent else ''
    ms = re.search(r'Width:\s+(\d+).*?Height:\s+(\d+)', si, re.S)
    if not (m and ms):
        return None
    return (int(m.group(1)), int(m.group(2)), int(ms.group(1)), int(ms.group(2)), 'Map State: IsViewable' in pi)

def t_kfm_webengine(R):
    """kfm 新内核（WebKit，XEmbed）：plug 跟随视图尺寸；开着新内核关窗不再等 2 秒。
    ┌─ What : Ctrl+Shift+W 开启新内核后 kde1-webview 的 plug 嵌入 kfm 窗口且已映射、与 socket 同尺寸；xdotool 改窗口
    │        尺寸后 socket 与 plug 跟随视图尺寸且仍相等；此时 Alt+F4 关窗：窗口 1 秒内消失、kde1-webview 随之退出、kfm 不变
    │  Why  : 原实现没有 resizeEvent——socket 保持开启时的尺寸，窗口放大后网页只占左上一角；析构里 100×20ms 轮询
    │        waitpid / SIGKILL，关一扇开着新内核的窗口要卡 2 秒；GtkPlug 停在未映射态，嵌入方须按 XEMBED 规范主动映射
    │  Who  : KfmGui::slotWebEngine / resizeEvent / webEngineStop、~KfmGui
    │  When : 文件窗口开启 / 调整 / 关闭新内核
    │  Where: kdebase/kfm/kfmgui.cpp、kdebase/kfmweb/kde1-webview.c
    │  How  : 伪代码：openURL 一个含 index.html 的目录 → 找到 kfm 窗口 → 点内部取焦点 → Ctrl+Shift+W → 等 plug 出现
    │        （已映射、plug 尺寸 == socket 尺寸）→ windowsize 900x560 → 等 plug 尺寸改变且仍 == socket 尺寸 →
    │        Alt+F4 → 窗口 1.0 秒内消失 → kde1-webview 退出 → kfm pid 不变
    └────────────────────────────────────────────────────────────────"""
    B.sync_screen()
    before = set(procs('kfm'))
    R.check('前置：kfm 在运行', bool(before))
    if not before:
        return
    for pid in procs('kde1-webview'):
        try: os.kill(pid, signal.SIGKILL)
        except OSError: pass
    stale = kfm_window_of_title('webengine')               # 上一轮异常退出留下的同题窗口
    if stale:
        close_kfm_window(R, stale, 'webengine 残留', limit=3)
    d = os.path.join(ROOT, 'kvtreg', 'webengine'); os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, 'index.html'), 'w') as f:
        f.write('<html><body><h1>kde1 regression</h1></body></html>\n')
    p, log = launch(os.path.join(PREFIX, 'bin', 'kfmclient1'), 'openURL', 'file:' + d, logname='reg_kfmweb.log')
    try: p.wait(timeout=10)
    except Exception: pass
    log.close()
    win = B.wait_until(lambda: kfm_window_of_title('webengine'), timeout=8)
    R.check('kfm 打开了测试目录的窗口', win is not None, str(win))
    if not win:
        return
    try:
        _, x, y, w, h = win[:5]
        B.mv(x + w // 2, y + 74, 0.1); B.click(1, 0.2)
        B.sh('xdotool', 'key', '--clearmodifiers', 'ctrl+shift+w')
        g0 = B.wait_until(kfm_webview_geometry, timeout=15)
        R.check('开启新内核后 kde1-webview 的 plug 嵌入 kfm 窗口（已映射、与 socket 同尺寸）',
                bool(g0) and g0[4] and g0[0] == g0[2] and g0[1] == g0[3], str(g0))
        B.sh('xdotool', 'windowsize', str(win[0]), '900', '560')
        def resized():
            g = kfm_webview_geometry()
            return g if (g and (g[0], g[1]) != (g0[0], g0[1])) else None
        g1 = B.wait_until(resized, timeout=5)
        R.check('窗口改成 900x560 后 plug 跟随视图尺寸、仍与 socket 同尺寸',
                bool(g1) and g1[4] and g1[0] == g1[2] and g1[1] == g1[3] and g1[0] > g0[0] and g1[1] > g0[1], f'之前 {g0} 之后 {g1}')
        gone, dt = close_kfm_window(R, win, 'webengine', limit=1.0)
        R.check('开着新内核关窗：窗口 1 秒内消失（析构里不再 100×20ms 轮询 waitpid）', gone and dt <= 1.0, f'{dt:.2f} 秒')
        R.check('窗口关闭后 kde1-webview 随之退出（2 秒内）', bool(B.wait_until(lambda: not procs('kde1-webview'), timeout=2)))
    finally:
        for pid in procs('kde1-webview'):
            try: os.kill(pid, signal.SIGTERM)
            except OSError: pass
        win = kfm_window_of_title('webengine')
        if win:
            close_kfm_window(R, win, 'webengine 收尾', limit=3)
        dismiss_kfm_dialogs(R, '新内核', timeout=1)
    R.check('新内核测试后 kfm 存活且 pid 不变', set(procs('kfm')) == before)

def t_kwm_alttab_destroy(R):
    """kwm：Alt+Tab 高亮着的窗口在松开 Alt 之前被销毁，kwm 不解引用已释放的客户结构。
    ┌─ What : 按住 Alt 按 Tab 高亮窗口 A → 杀掉 A（XKillClient）→ 松开 Alt：kwm 存活、pid 不变；随后正常的
    │        Alt+Tab 仍能切换活动窗口
    │  Why  : handleKeyRelease 松 Alt 时直接解引用 infoBoxClient——A 已销毁时它是悬垂指针（MALLOC_PERTURB_ 下
    │        malloc_consolidate: unaligned fastbin chunk → SIGABRT）；修法先用 hasClient 做纯指针比对确认仍在受管链表里
    │  Who  : kwm main.C handleKeyRelease
    │  When : Alt+Tab 切换期间被高亮的窗口自行退出 / 被杀
    │  Where: kdebase/kwm/main.C
    │  How  : 伪代码：开两扇 xterm A/B → 重复 3 轮：激活 B → keydown alt → Tab（高亮 A）→ windowkill A →
    │        等 0.3 秒 → keyup alt → kwm pid 不变 → 重开 A → 正常 Alt+Tab 后 KWM_ACTIVE_WINDOW 变化 → 收尾
    └────────────────────────────────────────────────────────────────"""
    B.sync_screen()
    term = B.sh('which', 'xterm').stdout.strip()
    R.check('前置：沙箱里有 xterm', bool(term))
    if not term:
        return
    before = set(procs('kwm'))
    def spawn(title, geo):
        p, l = launch(term, '-title', title, '-geometry', geo, logname=f'reg_alttab_{title}.log')
        return p, l
    def win_of(title):
        hits = [w for w in B.sh('xdotool', 'search', '--onlyvisible', '--class', 'xterm').stdout.split()
                if B.sh('xdotool', 'getwindowname', w).stdout.strip() == title]
        return hits[0] if hits else None
    def geom(wid):
        g = dict(l.split('=', 1) for l in B.sh('xdotool', 'getwindowgeometry', '--shell', wid).stdout.splitlines() if '=' in l)
        return int(g['X']), int(g['Y']), int(g['WIDTH']), int(g['HEIGHT'])
    def activate(wid):
        """用点击激活窗口：kwm 是 click-to-focus，真实的 ButtonPress 才会更新它的活动窗口与 KWM_ACTIVE_WINDOW
        （xdotool windowfocus 只改 X 焦点，kwm 的根属性不跟着变，Alt+Tab 的「上一个活动窗口」也就不确定）"""
        x, y, w, h = geom(wid)
        B.mv(x + w // 2, y + h // 2, 0.1); B.click(1, 0.3)
        return B.wait_until(lambda: kwm_active_window() == wid, timeout=3)
    procs_ = []
    try:
        pa, la = spawn('AltTabA', '+300+300'); procs_.append((pa, la))
        pb, lb = spawn('AltTabB', '+600+400'); procs_.append((pb, lb))
        A = B.wait_until(lambda: win_of('AltTabA'), timeout=10); Bwin = B.wait_until(lambda: win_of('AltTabB'), timeout=10)
        R.check('两扇测试窗口都已建出', A is not None and Bwin is not None)
        for rnd in range(3):
            if A is None or Bwin is None:
                break
            activate(A); activate(Bwin)                     # 上一个活动窗口 = A：Alt+Tab 高亮的就是它
            B.sh('xdotool', 'keydown', 'alt'); time.sleep(0.15); B.sh('xdotool', 'key', 'Tab'); time.sleep(0.3)
            B.sh('xdotool', 'windowkill', A); time.sleep(0.3)
            B.sh('xdotool', 'keyup', 'alt'); time.sleep(0.5)
            R.check(f'第 {rnd + 1} 轮：Alt+Tab 高亮期间窗口被销毁，松开 Alt 后 kwm 存活且 pid 不变', kwm_alive_same(before))
            try: pa.wait(timeout=3)
            except Exception: pass
            procs_.remove((pa, la)); la.close()
            pa, la = spawn('AltTabA', '+300+300'); procs_.append((pa, la))
            A = B.wait_until(lambda: win_of('AltTabA'), timeout=10)
        if A is not None and Bwin is not None:
            activate(A); activate(Bwin)
            B.sh('xdotool', 'key', 'alt+Tab')
            switched = B.wait_until(lambda: kwm_active_window() == A, timeout=3)
            R.check('之后的正常 Alt+Tab 仍切回上一个活动窗口', kwm_alive_same(before) and switched, f'活动 {kwm_active_window()}（期望 A={A}）')
    finally:
        for p, l in procs_:
            stop(p, l)
        B.sh('xdotool', 'keyup', 'alt')
        time.sleep(0.5)

def ensure_xgrab():
    """现场编译键盘抓取辅助程序（源码 tests/gui/xgrab.c）到 $ROOT/tools/xgrab；已编译且不旧于源码则直接用"""
    src = os.path.join(HERE, 'xgrab.c')
    exe = os.path.join(ROOT, 'tools', 'xgrab')
    if os.path.exists(exe) and os.path.getmtime(exe) >= os.path.getmtime(src):
        return exe
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    r = subprocess.run(['gcc', '-O2', '-Wall', '-o', exe, src, '-lX11'], capture_output=True, text=True)
    return exe if r.returncode == 0 else None

def t_kwm_grab_retry(R):
    """kwm 弹迷你命令行时键盘被别的客户抓着：不无限自旋（最多 50 次 × 10ms 后放弃抓取继续显示）。
    ┌─ What : 辅助客户 xgrab 持有键盘抓取 5 秒，期间用 KWM_COMMAND commandLine 唤起迷你命令行：
    │        这 3 秒里 kwm 的 CPU tick ≤ 10（原实现无休眠 while 重试，每秒约 100），对话框照常出现，
    │        抓取释放后 Esc 能关掉它
    │  Why  : showMinicli / showWarning / showTask 的 while(!do_grabbing()) 没有上限也没有休眠——
    │        另一个客户（锁屏、通知、输入法）抓着键盘时 kwm 100% CPU 直到对方释放
    │  Who  : kwm 的三个对话框弹出路径
    │  When : 对话框弹出前抓键盘失败
    │  Where: kdebase/kwm/main.C kwmGrabDialogWithRetry
    │  How  : 伪代码：编译 xgrab → 起 xgrab 5（等它报告 GrabSuccess）→ 记 kwm tick → kwmcom commandLine →
    │        等 1 秒（重试上限 0.5 秒后对话框出现）→ 量 2 秒内 tick → 等抓取释放（xgrab 退出）→ Esc → 对话框消失
    └────────────────────────────────────────────────────────────────"""
    B.sync_screen(); W, H = B.W, B.H
    exe = ensure_xgrab()
    R.check('现场编译键盘抓取辅助程序（需要 gcc 与 libx11-dev）', exe is not None)
    if not exe:
        return
    before = set(procs('kwm'))
    def white_count(tag):
        im = Image.open(B.shot(f'reg_grab_{tag}')).convert('RGB')
        box = im.crop((W // 2 - 200, H // 2 - 20, W // 2 + 200, H // 2 + 18))
        return sum(1 for p in box.getdata() if p[0] > 235 and p[1] > 235 and p[2] > 235)
    B.mv(W - 60, H // 2); time.sleep(0.3)
    w0 = white_count('before')
    gp, glog = launch(exe, '5', logname='reg_xgrab.log')
    try:
        grabbed = B.wait_until(lambda: 'XGrabKeyboard -> 0' in read(os.path.join(LOG, 'reg_xgrab.log')), timeout=5)
        R.check('前置：辅助客户抓到了键盘', grabbed)
        if not grabbed:
            return
        p, l = launch('kwmcom', 'commandLine', logname='reg_kwmcom_grab.log')
        try: p.wait(timeout=10)
        except Exception: pass
        l.close()
        time.sleep(1.0)
        ticks = idle_window((list(before)[0] if before else 0), 2, proc_ticks)   # xgrab 还抓着（共 5 秒）
        R.check('键盘被别的客户抓着时唤起迷你命令行：kwm 不自旋（2 秒内 CPU tick ≤ 10）', ticks is not None and ticks <= 10, f'{ticks} ticks')
        w1 = white_count('open')
        R.check('放弃抓取后迷你命令行照常显示（重试上限 0.5 秒）', w1 - w0 > 3000, f'近白像素 前 {w0} 后 {w1}')
        released = B.wait_until(lambda: gp.poll() is not None, timeout=8)
        R.check('辅助客户按时释放了键盘', bool(released))
        B.sh('xdotool', 'key', 'Escape'); time.sleep(0.6)
        w2 = white_count('closed')
        R.check('抓取释放后 Esc 关掉迷你命令行', w2 < w0 + 3000 and abs(w2 - w0) < 3000, f'近白像素 前 {w0} 开 {w1} 关 {w2}')
        R.check('整个过程 kwm 存活且 pid 不变', kwm_alive_same(before))
    finally:
        stop(gp, glog)
        B.sh('xdotool', 'key', 'Escape')

def t_kspectacle_idle(R):
    """kspectacle 后台模式不轮询：复制到剪贴板的保活改为事件驱动；等待点击改为阻塞在 X 连接上。
    ┌─ What : -b -c -n：截图后进程保活期间自愿上下文切换不增长（原每 50ms 一次 X 往返），别的程序接管剪贴板
    │        后 3 秒内退出（原要等 1 小时）；-b -w -n -o：等待点击期间不增长，点一下 3 秒内退出并产出文件
    │  Why  : 原实现每 50ms XGetSelectionOwner 轮询 1 小时（Print 键连按几次就是多个进程各 20 次/秒的往返），
    │        且 QTime::secsTo 跨午夜为负使超时失效；等待点击每 20ms 查一次事件队列（每秒 50 次唤醒）
    │  Who  : kspectacle main 的后台路径与 waitForTrigger
    │  When : 后台截图（Print 键 / 脚本）之后
    │  Where: kdebase/kspectacle/kspectacle.cpp
    │  How  : 伪代码：① -b -c -n -f 启动 → 等 xclip 能读到 PNG（本进程已是剪贴板属主）→ 量 2 秒内自愿上下文
    │        切换增量 ≤ 10 → xclip -i 接管剪贴板 → 进程 3 秒内退出 → ② -b -w -n -o 文件 → 量 2 秒内增量 ≤ 10 →
    │        屏幕中央单击 → 3 秒内退出、文件尺寸 = 屏幕尺寸
    └────────────────────────────────────────────────────────────────"""
    B.sync_screen()
    bin_ = os.path.join(PREFIX, 'bin', 'kspectacle')
    env = dict(os.environ, DISPLAY=D)
    for pid in procs('kspectacle'):
        try: os.kill(pid, signal.SIGKILL)
        except OSError: pass
    p, log = launch(bin_, '-b', '-n', '-c', '-f', logname='reg_spec_idle.log')
    holder = None
    try:
        def owns():
            r = subprocess.run(['xclip', '-selection', 'clipboard', '-t', 'image/png', '-o'], capture_output=True, env=env, timeout=5)
            return r.stdout[:8] == b'\x89PNG\r\n\x1a\n'
        R.check('后台复制：进程成为剪贴板属主', bool(B.wait_until(owns, timeout=8)))
        time.sleep(1.0)                                   # 属主落定、事件循环进入静止
        sw = idle_window(p.pid, 2, proc_ctxt)
        R.check('后台复制：保活期间不轮询（2 秒内自愿上下文切换增量 ≤ 10）', sw is not None and sw <= 10, f'{sw} 次')
        holder = subprocess.Popen(['xclip', '-selection', 'clipboard', '-i'], stdin=subprocess.PIPE, env=env, start_new_session=True)
        holder.stdin.write(b'taken over'); holder.stdin.close()
        exited = B.wait_until(lambda: p.poll() is not None, timeout=3)
        R.check('别的程序接管剪贴板后保活进程 3 秒内退出', bool(exited), f'退出码 {p.returncode}' if exited else '仍在运行')
    finally:
        stop(p, log)
        for pid in procs('xclip'):
            try: os.kill(pid, signal.SIGTERM)
            except OSError: pass
        if holder is not None and holder.poll() is None:
            try: holder.wait(timeout=5)
            except Exception: pass
    f = os.path.join(ROOT, 'spec', 'waitclick.png')
    if os.path.exists(f): os.unlink(f)
    p, log = launch(bin_, '-b', '-n', '-w', '-f', '-o', f, logname='reg_spec_wait.log')
    try:
        time.sleep(1.5)                                   # 进入 waitForTrigger（抓着键盘与指针）
        sw = idle_window(p.pid, 2, proc_ctxt)
        R.check('等待点击：等待期间不轮询（2 秒内自愿上下文切换增量 ≤ 10）', sw is not None and sw <= 10, f'{sw} 次')
        B.mv(B.W // 2, B.H // 2, 0.1); B.click(1, 0.2)
        exited = B.wait_until(lambda: p.poll() is not None, timeout=3)
        R.check('单击后等待点击的后台进程 3 秒内退出', bool(exited), f'退出码 {p.returncode}' if exited else '仍在运行')
        sz = png_size(f)
        R.check('单击后产出全屏截图', sz == (B.W, B.H), f'{sz} / 屏幕 {(B.W, B.H)}')
    finally:
        stop(p, log)

def t_kdehelp_cgi(R):
    """kdehelp 的 CGI 路径：合法脚本照常可用；路径里带 shell 元字符 / 越出 cgi-bin 的脚本不再经 /bin/sh 执行。
    ┌─ What : kdehelp "file:$KDEDIR/cgi-bin/helpindex?KDE" 存活并显示索引；"file:/x/cgi-bin/a;touch 标记;?q"
    │        与 "file:$KDEDIR/cgi-bin/../../../etc/passwd?q" 存活、标记文件不存在
    │  Why  : 原 runScript 用 popen("/bin/sh -c 拼接串") 执行 URL 里的脚本路径——帮助浏览器一条 URL 即可执行
    │        任意命令；上一轮的路径前缀判断又在 KDEDIR 含符号链接时把合法脚本全判成 404 并 SIGSEGV
    │  Who  : kdehelp 的 cgi: / file:…/cgi-bin/ URL 处理
    │  When : 打开指向 cgi-bin 的帮助 URL
    │  Where: kdebase/kdehelp/cgi.cpp runScript
    │  How  : 伪代码：逐条以命令行参数启动 kdehelp → 等窗口 → 存活 3 秒 → 标记文件不存在 → 收掉
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    marker = os.path.join(d, 'pwned')
    bin_ = os.path.join(PREFIX, 'bin', 'kdehelp')
    for f in os.listdir(d):
        if f.startswith('pwned'): os.unlink(os.path.join(d, f))
    cases = [
        ('合法 CGI：helpindex?KDE（KDEDIR 经 realpath 规范化后匹配）', 'file:%s/cgi-bin/helpindex?KDE' % PREFIX),
        ('注入：路径里带 ;touch 标记;', 'file:/x/cgi-bin/a;touch %s;?q' % marker),
        ('越出 cgi-bin：符号链接 / .. 穿越到 /etc/passwd', 'file:%s/cgi-bin/../../../etc/passwd?q' % PREFIX),
    ]
    for i, (note, url) in enumerate(cases):
        if os.path.exists(marker): os.unlink(marker)
        p, log = launch(bin_, url, logname='reg_kdehelp_cgi%d.log' % i)
        ok, rc = alive_after(p, 3.0)
        w = B.find_win('kdehelp')
        R.check(f'{note}：kdehelp 打开后存活 3 秒并建出窗口', ok and w is not None, f'退出码 {rc}' if not ok else ('' if w else '没有窗口'))
        R.check(f'{note}：没有产生命令执行（标记文件不存在）', not os.path.exists(marker), marker)
        stop(p, log); time.sleep(0.5)

def t_kdehelp_man(R):
    """kdehelp 的 man 路径：MANSECT 超长 / 段数超限不崩；临时文件用 mkstemp。
    ┌─ What : MANSECT=1:1:…（60 段）下 kdehelp 'man:ls' 打开后存活并建出窗口；正常环境下同样存活；
    │        退出后 /tmp 下不留 kdehelp 的临时文件
    │  Why  : 原 MANSECT 拷贝用 strcpy 进 80 字节栈缓冲（超过 79 字符即溢出）、段数不设上限写越界，
    │        stdFile/errFile 用可预测名字的 mktemp；rman 不在 PATH 时所有 man 页显示错误文本
    │  Who  : kdehelp man: URL 处理
    │  When : 打开 man 页
    │  Where: kdebase/kdehelp/man.cpp、helpwin.cpp
    │  How  : 伪代码：记下 /tmp 里 kdehelp* 的集合 → env MANSECT=… kdehelp man:ls → 存活 3 秒有窗口 → 收掉 →
    │        再以正常环境打开 → 存活 → 收掉 → /tmp 里 kdehelp* 没有新增
    └────────────────────────────────────────────────────────────────"""
    bin_ = os.path.join(PREFIX, 'bin', 'kdehelp')
    def kdehelp_tmp():
        return set(fn for fn in os.listdir('/tmp') if fn.startswith('kdehelp'))
    tmp0 = kdehelp_tmp()
    for note, args in (('MANSECT 含 60 段（超过 79 字符与段数上限）', ['/usr/bin/env', 'MANSECT=' + '1:' * 60, bin_, 'man:ls']),
                       ('正常环境', [bin_, 'man:ls'])):
        p, log = launch(*args, logname='reg_kdehelp_man.log')
        ok, rc = alive_after(p, 3.0)
        w = B.find_win('kdehelp')
        R.check(f'man:ls（{note}）：kdehelp 打开后存活 3 秒并建出窗口', ok and w is not None, f'退出码 {rc}' if not ok else ('' if w else '没有窗口'))
        stop(p, log); time.sleep(0.6)
    R.check('kdehelp 退出后 /tmp 下没有残留临时文件', kdehelp_tmp() == tmp0, str(sorted(kdehelp_tmp() - tmp0)))

def proc_win(pid, inst, timeout=8):
    """按进程号找到某个程序自己建的窗口（WM_CLASS 实例名 = inst、_NET_WM_PID = pid），等几何稳定；
    返回 (win, x, y, w, h) 或 None。与 kvt_win_of 同一套判定，只是窗口类名由调用方给出；
    timeout=0 时只查一遍、不等待"""
    win = None
    t0 = time.time()
    while True:
        for w in B.sh('xdotool', 'search', '--onlyvisible', '--classname', inst).stdout.split():
            if re.search(r'= %d\s' % pid, B.sh('xprop', '-id', w, '_NET_WM_PID').stdout + ' '):
                win = w
                break
        if win is not None or time.time() - t0 >= timeout:
            break
        time.sleep(0.2)
    if win is None:
        return None
    def geom():
        m = re.search(r'Absolute upper-left X:\s+(-?\d+)\s+Absolute upper-left Y:\s+(-?\d+)'
                      r'.*?Width:\s+(\d+).*?Height:\s+(\d+)', B.sh('xwininfo', '-id', win).stdout, re.S)
        return tuple(int(v) for v in m.groups()) if m else None
    last = None; same = 0; g = geom()
    for i in range(24):
        g = geom()
        same = same + 1 if g == last else 0
        if same >= 2:
            break
        last = g
        time.sleep(0.25)
    return (win,) + g if g else None

def t_app_crash_guards(R):
    """图形与工具模块的崩溃防护：常见操作不再让程序无声消失。
    ┌─ What : ① 十六进制编辑器在空文档里敲十六进制键、连按翻页与下移；② 计算器带参数启动（kcalc1 x）；
    │        ③ kghostview 没打开文档时按 Ctrl+P，关掉提示框后继续存活；④ kiconedit 剪贴板里是纯文本时按 Ctrl+V
    │  Why  : ① HexData 的读写不查下标，空文档的缓冲区是空指针（空指针解引用）；② 参数循环多走一轮读到
    │          argv[argc]（NULL）；③ print() 直接取文档与页表指针；④ 粘贴先对空指针做透明处理
    │  Who  : khexdit / kcalc / kghostview / kiconedit
    │  When : 相应的按键、启动参数
    │  Where: kdeutils/khexdit/hexdata.h、kdeutils/kcalc/kcalc.cpp、kdegraphics/kghostview/kghostview.cpp、
    │          kdegraphics/kiconedit/kicongrid.cpp
    │  How  : 伪代码：对每一项——启动程序 → 按进程号等到它的窗口 → 鼠标点进窗口取得焦点 → 发按键
    │        → 程序必须仍存活、窗口还在 → 收掉
    └────────────────────────────────────────────────────────────────"""
    def bin_(name):
        return os.path.join(PREFIX, 'bin', name)
    def focus(w):
        win, x, y, ww, hh = w
        B.mv(x + ww // 2, y + hh // 2, 0.15); B.click(); time.sleep(0.3)   # 点进窗口：取得键盘焦点
    def still(p, inst):
        """程序活着，且它名下还有可见窗口"""
        return alive_after(p, 1.2)[0] and proc_win(p.pid, inst, timeout=0) is not None

    # ① khexdit：不带文件启动即是空文档
    p, log = launch(bin_('khexdit'), logname='reg_guard_khexdit.log')
    w = proc_win(p.pid, 'khexdit')
    R.check('khexdit 不带文件启动后建出窗口', w is not None)
    if w:
        focus(w)
        B.sh('xdotool', 'type', '--delay', '60', 'af05')
        B.sh('xdotool', 'key', 'Next', 'Next', 'Next')                        # 在底行连按翻页
        B.sh('xdotool', 'key', 'Down', 'Down', 'Down', 'Down', 'Down', 'Down')
        B.sh('xdotool', 'key', 'Tab'); B.sh('xdotool', 'type', '--delay', '60', 'xy')   # 右侧 ASCII 区直接改字节
    R.check('khexdit 空文档里敲键、连按翻页与下移后仍存活', still(p, 'khexdit'))
    stop(p, log); time.sleep(0.4)

    # ② kcalc：带一个非选项的参数启动
    p, log = launch(bin_('kcalc1'), 'x', logname='reg_guard_kcalc.log')
    ok, rc = alive_after(p, 3.5)
    R.check('kcalc 带参数启动（kcalc1 x）后存活 3.5 秒', ok, f'退出码 {rc}' if not ok else '')
    stop(p, log); time.sleep(0.4)

    # ③ kghostview：没有打开文档就按打印快捷键
    ok1 = False
    p, log = launch(bin_('kghostview1'), logname='reg_guard_kghostview.log')
    w = proc_win(p.pid, 'kghostview')
    R.check('kghostview 启动后建出窗口', w is not None)
    if w:
        focus(w)
        B.sh('xdotool', 'key', 'ctrl+p'); time.sleep(1.0)     # 弹「没有装入文档」的提示框
        ok1 = still(p, 'kghostview')
        B.sh('xdotool', 'key', 'Return'); time.sleep(0.6)     # 关掉提示框
    R.check('kghostview 没打开文档时按 Ctrl+P 后仍存活', ok1)
    R.check('关掉提示框后 kghostview 仍存活、窗口还在', still(p, 'kghostview'))
    stop(p, log); time.sleep(0.4)

    # ④ kiconedit：剪贴板的属主是个文本，不是图像（xclip 的常驻子进程不继承输出，理由见 t_kvt_paste 的 clip）
    subprocess.run(['xclip', '-selection', 'clipboard', '-i'], input=b'plain text',
                   env=dict(os.environ, DISPLAY=B.D), check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(0.3)
    p, log = launch(bin_('kiconedit1'), logname='reg_guard_kiconedit.log')
    w = proc_win(p.pid, 'kiconedit')
    R.check('kiconedit 启动后建出窗口', w is not None)
    if w:
        focus(w)
        B.sh('xdotool', 'key', 'ctrl+v'); time.sleep(0.8)
    R.check('kiconedit 剪贴板是纯文本时按 Ctrl+V 后仍存活、窗口还在', still(p, 'kiconedit'))
    stop(p, log); time.sleep(0.4)

def t_kdvi_missing_font(R):
    """kdvi 打开文档：字体缺失的 DVI 不让程序退出或崩溃。
    ┌─ What : 打开一个像素字体（PK）找不到的最小 DVI——kdvi 建出窗口并弹报错框，关掉框、按 - / + 改变缩放
    │        （字形表重建）、再改窗口大小之后仍存活、窗口还在；stderr 里没有 kpathsea 的致命报错
    │  Why  : ① initDVI 把程序名写死成 "xdvi" 交给 kpathsea 定位程序目录，现代 kpathsea 找不到这个
    │          文件就 exit(1)——打开任何 DVI 都是窗口还没出来就退出；
    │        ② 字体结构只清零一部分：字体文件缺失时 glyph 是垃圾值却被当成「已加载」遍历，一改缩放即崩溃
    │  Who  : kdvi（dviWindow::initDVI / setShrink / drawDVI，dvi_init.c 的字体表）
    │  When : 带文件名启动、之后重画与缩放
    │  Where: kdegraphics/kdvi/dviwin.cpp、dvi_init.c
    │  How  : 伪代码：按 DVI 格式（tex.web 的前后导区定义）手造文件——一页、字体 cmr10、画一个字符，
    │          本机没有 TeX 的像素字体 → kdvi1 文件 → 按进程号等窗口 → 存活 → 回车关掉报错框 →
    │          按 - 缩小 → 存活 → 按 + 放大、窗口改大再改小 → 存活、窗口还在 → 收掉 → 查 stderr
    └────────────────────────────────────────────────────────────────"""
    def be4(v): return int(v).to_bytes(4, 'big')
    def be2(v): return int(v).to_bytes(2, 'big')
    num = den = be4(2); mag = be4(1000); big = be4(0x1000000)
    fdef = bytes([243, 0]) + be4(0) + be4(655360) * 2 + bytes([0, 5]) + b'cmr10'   # fnt_def_1：字体号 0
    pre = bytes([247, 2]) + num + den + mag + bytes([0])                          # pre：识别字节 2、注释长度 0
    bop_off = len(pre)
    bop = bytes([139]) + be4(1) + bytes(32) + be4(0)                              # 第 1 页、前一个 bop 的指针为 0
    page = fdef + bytes([173, 65, 141])                                           # 定义字体、选中 0 号、画 'A'、eop
    post_off = bop_off + len(bop) + len(page)
    post = bytes([248]) + be4(bop_off) + num + den + mag + big + big + be2(1) + be2(1) + fdef
    post_post = bytes([249]) + be4(post_off) + bytes([2]) + bytes([223]) * 4     # q、识别字节、四个 223
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    dvi = os.path.join(d, 'nofont.dvi')
    open(dvi, 'wb').write(pre + bop + page + post + post_post)

    p, log = launch(os.path.join(PREFIX, 'bin', 'kdvi1'), dvi, logname='reg_guard_kdvi.log')
    w = proc_win(p.pid, 'kdvi1')
    ok = alive_after(p, 2.5)[0]
    R.check('kdvi 打开缺字体的 DVI 后建出窗口并存活', w is not None and ok, f'退出码 {p.poll()}' if not ok else '')
    ok1 = False
    if w:
        win, x, y, ww, hh = w
        B.mv(x + ww // 2, y + hh // 2, 0.15); B.click(); time.sleep(0.3)
        B.sh('xdotool', 'key', 'Return'); time.sleep(0.8)        # 关掉报错框
        B.sh('xdotool', 'key', 'minus'); time.sleep(1.2)         # 缩小：字形表重建
        ok1 = alive_after(p, 1.0)[0]
        B.sh('xdotool', 'key', 'plus'); time.sleep(0.8)          # 放大
        B.sh('xdotool', 'windowsize', win, '900', '700'); time.sleep(1.2)
        B.sh('xdotool', 'windowsize', win, '500', '400'); time.sleep(1.2)
    ok = alive_after(p, 1.2)[0]
    R.check('kdvi 缺字体报错之后按 - 缩小（字形表重建）仍存活', ok1)
    R.check('再按 + 放大、改窗口大小后 kdvi 仍存活、窗口还在',
            ok and proc_win(p.pid, 'kdvi1', timeout=0) is not None)
    stop(p, log); time.sleep(0.4)
    txt = open(os.path.join(LOG, 'reg_guard_kdvi.log'), errors='replace').read()
    R.check('kdvi 的 stderr 里没有 kpathsea 的致命报错', "Can't get directory of program name" not in txt, txt[-200:])

def t_ark_extract(R):
    """ark 解压缩：tar.gz 里的中文文件名——解「选中的文件」只落下选中的一项，解「全部文件」到手输的新目录
    （目录名可以含中文和空格），正常退出后不留在 /tmp 里的临时目录。
    ┌─ What : ① 打开含中文文件名的 tar.gz，选中 你好.txt → 解压缩至（Ctrl+E）→ 目标里只有它、内容正确；
    │        ② 再解一次「全部文件」到含中文和空格的新目录 → 压缩文件内容齐全；③ Ctrl+Q 退出后 ark 的临时目录已删除
    │  Why  : 外部命令的参数拼装、目标目录名、对话框取值是 ark 最容易出错的三处——成员名被 shell / tar 当成选项或
    │        通配符、目标目录按错误编码交给 mkdir、对话框把临时对象的内部指针当字符串返回；
    │        子代理改写进程层与解压流程后，这一条是唯一从界面走到落盘的验证
    │  Who  : ark（TarArch::unarchFile / extractTo、ExtractDlg、ArkWidget::extractZip）
    │  When : 用户在 ark 里解压缩、退出
    │  Where: kdeutils/ark/{arkwidget,extractdlg,tar}.cc
    │  How  : 伪代码：用系统 tar 打一个压缩文件（你好.txt、子目录/第二个文件.txt、readme.txt）→ ark 打开它 →
    │        点 你好.txt 那一行（它成为当前条目；ark 沿用 KDE 1 的习惯，条目一高亮就用查看器 kedit 打开它）
    │        → 点列标题把焦点交回 ark → Ctrl+E → 对话框里清空目标框、输入目录 A、选「选中的文件」、确定 →
    │        等 A/你好.txt 出现 → A 里只有它 → 再 Ctrl+E → 输入目录 B → 回车 → 等 B 下三个文件出现 →
    │        ark 存活 → Ctrl+Q → /tmp 下没有新出现的 ark 临时目录；收掉这次开出来的查看器
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    base = os.path.join(d, 'ark'); shutil.rmtree(base, ignore_errors=True)
    src = os.path.join(base, 'src'); os.makedirs(os.path.join(src, '子目录'))
    open(os.path.join(src, '你好.txt'), 'w').write('hello ark\n')
    open(os.path.join(src, '子目录', '第二个文件.txt'), 'w').write('second file\n')
    open(os.path.join(src, 'readme.txt'), 'w').write('third\n')
    arc = os.path.join(base, '测试压缩文件.tar.gz')
    subprocess.run(['tar', 'czf', arc, '.'], cwd=src, check=True)
    dest_a = os.path.join(base, '只解选中'); dest_b = os.path.join(base, '输出 目录')
    def wait_for(paths, timeout=10):
        """等这些路径都存在（解压是异步的）"""
        t0 = time.time()
        while time.time() - t0 < timeout:
            if all(os.path.exists(x) for x in paths): return True
            if p.poll() is not None: return False
            time.sleep(0.2)
        return all(os.path.exists(x) for x in paths)
    def ark_tmp():
        return set(fn for fn in os.listdir('/tmp') if fn.startswith('ark'))
    tmp0 = ark_tmp()
    p, log = launch(os.path.join(PREFIX, 'bin', 'ark'), arc, logname='reg_ark_extract.log')
    w = proc_win(p.pid, 'ark')
    R.check('ark 打开含中文文件名的 tar.gz 后建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
    kedit0 = set(procs('kedit'))      # 点条目会开查看器（kedit）：收尾只收这次新开的
    ok_view = ok_sel = contents_a = ok_all = alive = False
    if w:
        win, x, y, ww, hh = w
        def focus_ark():
            """把键盘焦点交回 ark 主窗口：点它的列标题——点列表里的行会触发「一高亮就用查看器打开」"""
            B.mv(x + 300, y + 76, 0.15); B.click(); time.sleep(0.3)
        def open_dialog():
            focus_ark()
            B.sh('xdotool', 'key', 'ctrl+e'); time.sleep(1.5)
            for v in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'ark').stdout.split():
                if v != win: return v
            return None
        def geom(v):
            g = dict(l.split('=', 1) for l in B.sh('xdotool', 'getwindowgeometry', '--shell', v).stdout.splitlines())
            return int(g['X']), int(g['Y'])
        # 对话框里各控件的位置是窗口客户区左上角起的像素偏移（沙箱 1920x992、zh_CN、默认字体下实测：
        # 对话框 348×307）——字体变了要重新标定
        FIELD, RADIO_SELECTED, BUTTON_OK = (85, 36), (190, 74), (98, 255)
        def type_dest(dlg, text):
            dx, dy = geom(dlg)
            B.mv(dx + FIELD[0], dy + FIELD[1], 0.1); B.click(); time.sleep(0.3)   # 目标目录输入框
            # 这个输入框里 Ctrl+A 不是「全选」：先回到行首，再选中到行尾删除
            B.sh('xdotool', 'key', 'Home', 'shift+End', 'BackSpace'); time.sleep(0.2)
            B.sh('xdotool', 'type', '--delay', '20', text); time.sleep(0.3)
            return dx, dy
        # 第 4 行是 你好.txt（600×400 的窗口里行高约 27 像素）：点它 → 它成为当前条目，kedit 同时为它开窗
        B.mv(x + 150, y + 182, 0.15); B.click()
        # 查看器由 kfm 另起进程打开，机器负载高时要好几秒：等到它的窗口出现为止（至多 6 秒）
        ok_view = B.wait_until(lambda: B.find_win('你好.txt') is not None, timeout=6)
        dlg = open_dialog()
        ok_dlg = dlg is not None
        if dlg:
            dx, dy = type_dest(dlg, dest_a)
            B.mv(dx + RADIO_SELECTED[0], dy + RADIO_SELECTED[1], 0.1); B.click(); time.sleep(0.3)   # 「选中的文件」
            B.mv(dx + BUTTON_OK[0], dy + BUTTON_OK[1], 0.1); B.click()                            # 确定
            ok_sel = wait_for([os.path.join(dest_a, '你好.txt')])
            if ok_sel:
                got = sorted(os.listdir(dest_a))
                contents_a = (got == ['你好.txt']
                              and open(os.path.join(dest_a, '你好.txt')).read() == 'hello ark\n')
        alive = alive_after(p, 0.5)[0]
        dlg = open_dialog() if alive else None
        if dlg:
            type_dest(dlg, dest_b)
            B.sh('xdotool', 'key', 'Return')
            ok_all = wait_for([os.path.join(dest_b, '你好.txt'), os.path.join(dest_b, 'readme.txt'),
                               os.path.join(dest_b, '子目录', '第二个文件.txt')])
        alive = alive and alive_after(p, 0.5)[0]
        if alive:
            focus_ark()
            B.sh('xdotool', 'key', 'ctrl+q')
            try: p.wait(timeout=5)
            except Exception: pass
    for pid in set(procs('kedit')) - kedit0:            # 收掉点条目时开出来的查看器
        try: os.kill(pid, signal.SIGTERM)
        except Exception: pass
    R.check('ark 点 你好.txt 一行：它成为当前条目（查看器为它开窗）', ok_view)
    R.check('ark 解压「选中的文件」：只有 你好.txt 落到手输的目标目录、内容正确', ok_sel and contents_a,
            f'解压对话框 {"已" if ok_dlg else "未"}弹出；目录内容 {os.listdir(dest_a) if os.path.isdir(dest_a) else "（目录不存在）"}')
    R.check('ark 解压「全部文件」到含中文和空格的新目录：压缩文件内容齐全', ok_all,
            str(os.listdir(dest_b)) if os.path.isdir(dest_b) else '（目录不存在）')
    R.check('两次解压之后 ark 仍存活', alive)
    stop(p, log); time.sleep(0.6)
    R.check('ark 正常退出后 /tmp 下没有残留临时目录', ark_tmp() == tmp0, str(sorted(ark_tmp() - tmp0)))

def set_clipboard(text):
    """让一个后台 xclip 持有 CLIPBOARD（文本按 UTF-8）；xclip 的常驻子进程不继承本进程的输出，理由见 t_kvt_paste 的 clip"""
    subprocess.run(['xclip', '-selection', 'clipboard', '-i'], input=text.encode('utf-8'),
                   env=dict(os.environ, DISPLAY=B.D), check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(0.3)

def t_ksavefile(R):
    """安全保存 KSaveFile：先写同目录的临时文件，写全了再改名覆盖。
    ┌─ What : 现场编译无头探针 ksavefileprobe，在一个临时目录里做保存实验并逐项核对
    │  Why  : kwrite、kedit、kjots、khexdit、knotes 的保存都改走 KSaveFile——1999 年的保存一打开就把文件
    │          截成 0 字节，写到一半失败只剩残缺的前半截。四件事要有证据：内容写对（中文文件名与内容、
    │          新内容比旧的短、1 MB）、写一半失败原文件原封不动（RLIMIT_FSIZE 模拟磁盘满）、权限保持、
    │          该退回直接写的场合（硬链接、目录不可写）确实退回了
    │  Who  : t_ksavefile；被测对象 kdelibs/kdecore/ksavefile.cpp
    │  When : 回归电池；需要构建树（探针借用 kspectacle 的编译参数）
    │  Where: tests/gui/ksavefileprobe.cpp
    │  How  : 伪代码：compile_probe 编译探针 → 在 $ROOT/kvtreg/ksavefile 下运行 → 每个实验一行
    │          「[名称] -> [PASS]」→ 逐项 check；清单里有的实验一个都不能少
    └──────────────────────────────────────────────"""
    exe = compile_probe('ksavefileprobe')
    R.check('现场编译安全保存探针（需要构建树与 kspectacle）', exe is not None, '编译失败或没有构建树')
    if exe is None:
        return
    d = os.path.join(ROOT, 'kvtreg', 'ksavefile')
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    r = subprocess.run([exe, d], capture_output=True, text=True)
    R.check('安全保存探针正常退出', r.returncode == 0, f'退出码 {r.returncode}：{r.stderr[-200:]}')
    got = dict(re.findall(r'^\[(.*)\] -> \[(.*)\]$', r.stdout, re.M))
    for name, note in (('new_file', '新文件：中文目录名 / 文件名 / 内容，权限 = 0666 去掉 umask'),
                       ('new_file_no_leftover', '新文件：目录里没有残留的临时文件'),
                       ('replace_shorter_keep_mode', '覆盖已有文件：新内容更短、权限 0600 保持'),
                       ('abort_keeps_original', '写到一半放弃：原文件原封不动'),
                       ('write_failure_keeps_original', '写入失败（文件大小上限）：原文件原封不动'),
                       ('write_failure_no_leftover', '写入失败：临时文件已删掉'),
                       ('symlink_writes_target', '目标是符号链接：写它指向的文件，链接仍是链接'),
                       ('hardlink_falls_back', '有硬链接：退回直接写，两个链接都是新内容'),
                       ('readonly_dir_falls_back', '目录不可写、文件可写：退回直接写，照样存得上'),
                       ('set_mode', 'setMode(0755)：新文件权限就是 0755'),
                       ('finalize_once', 'finalize 只生效一次'),
                       ('one_megabyte', '1 MB 的内容逐字节一致'),
                       ('missing_dir_fails', '目录不存在：open 失败，不在别处留下东西')):
        R.check(f'安全保存：{note}', got.get(name) == 'PASS', got.get(name, '没有这一项的结果'))
    shutil.rmtree(d, ignore_errors=True)

# ─────────────────────── ksirtet 联机协议（TCP 字节流） ───────────────────────

KS_MAIN_SIZE = (410, 384)      # ksirtet 主窗口的客户区尺寸（多人游戏对话框不是这个尺寸）

def ks_windows():
    """ksirtet 的可见窗口：[(窗口号, x, y, 宽, 高)]，按类名找；坐标是客户区的绝对左上角
    （取法与 proc_win 相同——xdotool getwindowgeometry 对 kwm 这种重定向父窗口的边框报的是
    「边框原点 + 客户区在边框里的偏移」，照它点击会偏出按钮）"""
    out = []
    for v in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'ksirtet').stdout.split():
        m = re.search(r'Absolute upper-left X:\s+(-?\d+)\s+Absolute upper-left Y:\s+(-?\d+)'
                      r'.*?Width:\s+(\d+).*?Height:\s+(\d+)', B.sh('xwininfo', '-id', v).stdout, re.S)
        if m:
            out.append((v,) + tuple(int(x) for x in m.groups()))
    return out

def ks_dialog(timeout=10):
    """等多人游戏对话框出现：类名 ksirtet、尺寸不是主窗口尺寸的那个可见窗口；等几何稳定"""
    t0 = time.time()
    last = None; same = 0
    while time.time() - t0 < timeout:
        cur = [w for w in ks_windows() if (w[3], w[4]) != KS_MAIN_SIZE]
        cur = cur[0] if cur else None
        if cur is not None and cur == last:
            same += 1
            if same >= 3:
                return cur
        else:
            same = 0
        last = cur
        time.sleep(0.2)
    return last

def ks_type_field(d, cx, cy, text):
    """把对话框里 (cx, cy) 处的输入框内容换成 text：点进去 → 全选 → 键入"""
    cur = ks_dialog(3) or d
    B.mv(cur[1] + cx, cur[2] + cy, 0.15); B.click(t=0.3)
    # 这些输入框里 Ctrl+A 不是全选（会接在原文字后面）：Home、Shift+End、BackSpace 清空
    B.key('Home', 0.1); B.key('shift+End', 0.1); B.key('BackSpace', 0.2)
    B.sh('xdotool', 'type', '--delay', '40', text); time.sleep(0.2)

def ks_launch_and_open():
    """启动 ksirtet → 文件(F) → 多人游戏(M) → (进程, 日志, 对话框窗口元组)"""
    p, log = launch(os.path.join(PREFIX, 'bin', 'ksirtet'), logname='reg_ksirtet_net.log')
    w = proc_win(p.pid, 'ksirtet')
    R = None
    if w:
        win, x, y, ww, hh = w
        B.mv(x + ww // 2, y + hh // 2, 0.15); B.click(t=0.3)
        B.key('alt+f', 0.7)
        B.key('m', 1.0)
        d = ks_dialog()
        if d:
            return p, log, d
    return p, log, None

def free_port(low=7001, high=9999):
    """找一个空闲的本地端口。ksirtet 的端口输入框最多只能敲 4 位（1999 年的定式），
    系统临时端口段（32768 以上）敲不进去，所以只在 7001–9999 里找"""
    for port in range(low, high):
        sk = socket.socket()
        try:
            sk.bind(('127.0.0.1', port)); sk.close(); return port
        except OSError:
            sk.close()
    raise IOError('%d–%d 之间找不到空闲端口' % (low, high))

def recv_exact(conn, n, what, timeout=8):
    """收满 n 字节；对方先断了抛 IOError"""
    conn.settimeout(timeout)
    buf = b''
    while len(buf) < n:
        d = conn.recv(4096)
        if not d:
            raise IOError('%s：只收到 %d/%d 字节对方就断了' % (what, len(buf), n))
        buf += d
    return buf

def pad10(text):
    """协议里的 char[10] 名字字段（UTF-8，不足补 NUL）"""
    return text.encode('utf-8')[:9].ljust(10, b'\0')

class FakeKsServer(threading.Thread):
    """假服务器：接受一个 ksirtet 客户端，把每条消息拆开、隔着比客户端定时周期还长的时间发出去"""
    def __init__(self, rounds=10):
        threading.Thread.__init__(self, daemon=True)
        self.sock = socket.socket(); self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.port = free_port(); self.sock.bind(('127.0.0.1', self.port)); self.sock.listen(1)
        self.rounds = rounds
        self.name_got = None; self.ready = False; self.got = []; self.error = None
        self.done = threading.Event()

    def run(self):
        try:
            self.sock.settimeout(40)
            conn, _addr = self.sock.accept()
            conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            buf = b''
            while b'\0' not in buf:
                d = conn.recv(256)
                if not d:
                    raise IOError('客户端还没报名字就断了')
                buf += d
            self.name_got = buf.split(b'\0')[0]
            # 开局消息（play + 两个定长名字）：先发 3 字节，隔 0.7 秒（大于客户端 400 毫秒的定时周期）再发其余
            msg = b'play' + pad10('甲') + pad10('乙')
            conn.sendall(msg[:3]); time.sleep(0.7); conn.sendall(msg[3:])
            self.ready = recv_exact(conn, 5, '等 ready') == b'ready'
            for r in range(self.rounds):
                # lines 恒为 0：上一家送的赠行数，送 nonzero 的话客户端的棋盘几轮就堆到顶、提前散场
                smsg = struct.pack('<iii10s10sB', 3 + r % 7, 2 + r % 5, 0, pad10('甲'), pad10('乙'), 0) + b'\0' * 3
                # 每帧拆成两段，中间隔 0.6 秒
                cut = 5 + r % 20
                conn.sendall(smsg[:cut]); time.sleep(0.6); conn.sendall(smsg[cut:])
                self.got.append(struct.unpack('<iii', recv_exact(conn, 12, '第 %d 轮等客户端状态' % r)))
            conn.sendall(b'end')
            time.sleep(0.3)
        except Exception as e:      # 任何异常都只记下来，由主线程判定
            self.error = '%s: %s' % (type(e).__name__, e)
        finally:
            self.done.set()

class FakeKsClient(threading.Thread):
    """假客户端：连上 ksirtet 服务器，名字与 ready 都拆开发"""
    def __init__(self, port, name, rounds=8):
        threading.Thread.__init__(self, daemon=True)
        self.port = port; self.rounds = rounds; self.name_ = name
        self.got = []; self.error = None; self.done = threading.Event(); self.connected = threading.Event()

    def run(self):
        try:
            conn = None
            t0 = time.time()
            while time.time() - t0 < 20:
                try:
                    conn = socket.create_connection(('127.0.0.1', self.port), timeout=2); break
                except OSError:
                    time.sleep(0.2)
            if conn is None:
                raise IOError('连不上 ksirtet 的服务器端口 %d' % self.port)
            conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            self.connected.set()
            # 名字 + 终止符拆成两段，中间隔 0.7 秒（大于服务器 500 毫秒的定时周期）
            nm = self.name_.encode('utf-8') + b'\0'
            conn.sendall(nm[:2]); time.sleep(0.7); conn.sendall(nm[2:])
            head = recv_exact(conn, 24, '等开局消息', timeout=30)
            self.got.append(('play', head[:4], head[4:14], head[14:24]))
            conn.sendall(b'rea'); time.sleep(0.5); conn.sendall(b'dy')
            for r in range(self.rounds):
                cmsg = struct.pack('<iii', 4 + r % 5, 0, 0)
                conn.sendall(cmsg[:5]); time.sleep(0.45); conn.sendall(cmsg[5:])
                frame = recv_exact(conn, 36, '第 %d 轮等服务器广播' % r, timeout=15)
                h0, h1, lines, prev, nxt, _win = struct.unpack_from('<iii10s10sB', frame)
                self.got.append(('round', h0, h1, lines, prev.split(b'\0')[0], nxt.split(b'\0')[0]))
            conn.sendall(b'end')
            time.sleep(0.3)
        except Exception as e:
            self.error = '%s: %s' % (type(e).__name__, e)
        finally:
            self.done.set()

def t_ksirtet_net_client(R):
    """ksirtet 联机（客户端一侧）：一条消息分几次到达也要读全再处理。
    ┌─ What : 假服务器把开局消息与每一帧对手状态都拆成两段、隔着 0.6–0.7 秒发（大于客户端 400 毫秒的定时周期），
    │        ksirtet 客户端要照常开局、每轮回一份自己的状态、收到 end 才散场
    │  Why  : TCP 是字节流，不保留消息边界。原实现每条消息只 read 一次：后半截还没到就报「未知数据」散场，
    │        整个流从此错位。拆开发送是旧实现必然失败、新实现必然成功的判定
    │  Who  : kdegames/ksirtet/net.cpp（ClientNetObject 的 fillMessage 调用处）
    │  When : 回归电池；需要沙箱会话
    │  Where: 虚拟屏 :95 + 127.0.0.1 上的一个临时端口
    │  How  : 伪代码：起假服务器 → ksirtet → 文件 → 多人游戏 → 客户端模式 → 填名字 / 地址 / 端口 → 连接 →
    │        等假服务器做完 10 轮 → 核对：收到的名字 == 发出的名字、ready 到位、10 轮状态帧齐全且 end 字段为 0 → 收掉
    └──────────────────────────────────────────────"""
    srv = FakeKsServer(10); srv.start()
    p, log, d = ks_launch_and_open()
    R.check('ksirtet：多人游戏对话框出现', d is not None, '' if d is not None else '没有等到对话框')
    if d:
        cur = ks_dialog(3) or d
        B.mv(cur[1] + 85, cur[2] + 105, 0.15); B.click(t=0.8)            # 客户端模式
        ks_type_field(d, 170, 50, '测试者')                                # 玩家名字
        B.key('Tab', 0.2); ks_type_field(d, 220, 70, '127.0.0.1')          # 服务器地址
        B.key('Tab', 0.2); ks_type_field(d, 140, 100, str(srv.port))       # 端口
        cur = ks_dialog(3) or d
        B.mv(cur[1] + 250, cur[2] + 138, 0.15); B.click(t=0.5)             # 连接
        srv.done.wait(60)
        ok, rc = alive_after(p, 1)
        R.check('ksirtet 客户端：对局期间进程健在', ok, f'退出码 {rc}' if not ok else '')
        R.check('假服务器全程没有出错', srv.error is None, srv.error or '')
        R.check('假服务器收到的玩家名字是完整的「测试者」', srv.name_got == '测试者'.encode('utf-8'), repr(srv.name_got))
        R.check('假服务器收到了 ready', srv.ready, '')
        R.check('假服务器做完了 10 轮、每轮都收到完整的 12 字节状态帧',
                len(srv.got) == 10 and all(g[2] == 0 for g in srv.got), f'{len(srv.got)} 轮：{srv.got[:3]}')
        R.check('客户端每帧报的已消行数都是 0（开局第一帧不再带未初始化的值）',
                bool(srv.got) and all(g[1] == 0 for g in srv.got), str(srv.got[:3]))
    stop(p, log)

def t_ksirtet_net_server(R):
    """ksirtet 联机（服务器一侧）：名字、ready 分段到达也要读全，广播的对手名字正确。
    ┌─ What : 两个假客户端把名字各拆成两段（隔 0.7 秒）、ready 拆成两段（隔 0.5 秒）发来，每轮的状态帧也拆两段；
    │        ksirtet 服务器要收全名字、开局成功、每轮给两家各广播一帧：甲收到（上一家 = 服务器，下一家 = 乙），
    │        乙收到（上一家 = 甲，下一家 = 服务器）
    │  Why  : 原实现服务器收名字只 read 一次——前一半被当成整个名字，后一半当成下一条消息；ready 只读到前三个
    │        字节就报「未知消息」
    │  Who  : kdegames/ksirtet/net.cpp（ServerNetObject 的 fillMessage 调用处）
    │  When : 回归电池；需要沙箱会话
    │  Where: 虚拟屏 :95 + 127.0.0.1 上的一个临时端口
    │  How  : 伪代码：取一个空闲端口 → ksirtet → 文件 → 多人游戏 → 服务器模式 → 填名字 / 端口 → 连接（开始监听）→
    │        起两个假客户端 → 等它们连上 → 点「开始！」→ 等两家各做完 8 轮 → 核对名字与轮数 → 收掉"""
    port = free_port()
    p, log, d = ks_launch_and_open()
    R.check('ksirtet：多人游戏对话框出现', d is not None, '' if d is not None else '没有等到对话框')
    a = FakeKsClient(port, '玩家一', 8)
    b = FakeKsClient(port, '玩家二', 8)
    if d:
        cur = ks_dialog(3) or d
        B.mv(cur[1] + 85, cur[2] + 65, 0.15); B.click(t=0.8)              # 服务器模式
        ks_type_field(d, 170, 50, '服务器')                                # 玩家名字
        B.key('Tab', 0.2); B.key('Tab', 0.2); ks_type_field(d, 140, 100, str(port))
        cur = ks_dialog(3) or d
        B.mv(cur[1] + 250, cur[2] + 138, 0.15); B.click(t=0.5)             # 连接 = 绑定端口并监听
        time.sleep(1.0)
        a.start()
        R.check('假客户端甲连上了 ksirtet 的监听端口', a.connected.wait(25), a.error or '')
        time.sleep(1.2)
        b.start()
        R.check('假客户端乙连上了 ksirtet 的监听端口', b.connected.wait(25), b.error or '')
        time.sleep(2.5)                                                    # 服务器 500 毫秒一拍：等它把两家的名字各收全、「开始！」按钮出来
        cur = ks_dialog(3) or d
        B.mv(cur[1] + 250, cur[2] + 138, 0.15); B.click(t=0.5)             # 开始！
        a.done.wait(70); b.done.wait(70)
        ok, rc = alive_after(p, 1)
        R.check('ksirtet 服务器：对局期间进程健在', ok, f'退出码 {rc}' if not ok else '')
        for tag, cli in (('甲', a), ('乙', b)):
            R.check(f'假客户端{tag}全程没有出错', cli.error is None, cli.error or '')
            head = [g for g in cli.got if g[0] == 'play']
            R.check(f'服务器给{tag}发来了开局消息（play + 两个名字）', len(head) == 1 and head[0][1] == b'play', str(cli.got[:1]))
            rounds = [g for g in cli.got if g[0] == 'round']
            R.check(f'服务器给{tag}做完了 8 轮广播', len(rounds) == 8, f'{len(rounds)} 轮')
        ra = [g for g in a.got if g[0] == 'round']
        rb = [g for g in b.got if g[0] == 'round']
        if ra and rb:
            dec = lambda raw: raw.decode('utf-8', 'replace')
            names_a = (dec(ra[-1][4]), dec(ra[-1][5]))
            names_b = (dec(rb[-1][4]), dec(rb[-1][5]))
            R.check('甲看到的对手：上一家是「服务器」、下一家是「玩家二」（乙的名字是分段发来的）',
                    names_a == ('服务器', '玩家二'), str(names_a))
            R.check('乙看到的对手：上一家是「玩家一」（甲的名字是分段发来的）、下一家是「服务器」',
                    names_b == ('玩家一', '服务器'), str(names_b))
            nm = lambda raw: raw.split(b'\0')[0].decode('utf-8', 'replace')
            R.check('开局消息里的两个名字也与上面一致',
                    (nm(a.got[0][2]), nm(a.got[0][3])) == ('服务器', '玩家二')
                    and (nm(b.got[0][2]), nm(b.got[0][3])) == ('玩家一', '服务器'),
                    f'{a.got[0][2:]} {b.got[0][2:]}')
    stop(p, log)

def knote_windows():
    """KNotes 的可见窗口：[(窗口号, x, y, 宽, 高, 标题)]，坐标是客户区的绝对左上角"""
    out = []
    for v in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'knotes1').stdout.split():
        info = B.sh('xwininfo', '-id', v).stdout
        m = re.search(r'Absolute upper-left X:\s+(-?\d+)\s+Absolute upper-left Y:\s+(-?\d+)'
                      r'.*?Width:\s+(\d+).*?Height:\s+(\d+)', info, re.S)
        if m:
            name = B.sh('xdotool', 'getwindowname', v).stdout.strip()
            out.append((v,) + tuple(int(x) for x in m.groups()) + (name,))
    return out

def t_knotes_mail(R):
    """KNotes 发送便签：命令模板与填进去的值分开交给 shell，值里的引号、分号、$(…) 都只是数据。
    ┌─ What : 把邮件命令配置成一个记录参数与标准输入的桩（模板「桩 -s"%s" %s」），在便签正文区右键 →
    │        操作 → 发送便签，收件人填 a&b;$(touch 标记文件)"x y"@example.com、主题填含引号与 $(…) 的中文 →
    │        桩收到的参数是 [-s<主题>, 按空格拆开的收件人…]、标准输入是便签正文的 UTF-8、标记文件没有被创建
    │  Why  : 原实现把主题和收件人 sprintf 进命令串再 popen()：收件人里的 $(…)、分号、反引号会被 shell 执行，
    │        引号会截断参数。顺带守住两件事：正文区右键弹的是便签自己的菜单（TQt3 编辑框自带的右键菜单
    │        曾把它顶掉）；命令失败（桩不存在、非 0 退出）要出声
    │  Who  : kdeutils/knotes/knotes.cpp（KPostit::mail、runNoteCommand、eventFilter）
    │  When : 回归电池；需要沙箱会话
    │  Where: 沙箱 HOME 的 .kde/share/config/knotesrc（[Commands] mailCmd），桩脚本与记录文件在 $ROOT/kvtreg 下
    │  How  : 伪代码：收掉在跑的 knotes → 改 mailCmd（写进 [Commands] 段）→ 沙箱里的便签换成用例自己写的
    │        一张（正文四行：含中文、含 $(echo pwned)）→ 启动 knotes → 找便签窗口 → 正文区右键 → Down×3、Right、
    │        Down×6、Return（操作 → 发送便签）→ 等 330×160 的对话框 → 输入收件人、Tab、清掉主题再输入 →
    │        点「发送」 → 等记录文件 → 逐项断言 → 收掉 → 把 mailCmd 改回缺省 """
    home = os.environ.get('K1T_HOME') or os.path.join(ROOT, 'home')
    rc = os.path.join(home, '.kde', 'share', 'config', 'knotesrc')
    work = os.path.join(ROOT, 'kvtreg'); os.makedirs(work, exist_ok=True)
    stub = os.path.join(work, 'k1mailstub.sh')
    args_f = os.path.join(work, 'k1mail.args')
    body_f = os.path.join(work, 'k1mail.body')
    marker = os.path.join(work, 'k1mail.pwned')
    for f in (args_f, body_f, marker):
        if os.path.exists(f):
            os.unlink(f)
    # 桩脚本：把每个参数（后跟 NUL）记进参数文件，把标准输入记进正文文件
    open(stub, 'w').write('#!/bin/bash\nprintf \'%s\\0\' "$@" > "' + args_f + '"\ncat > "' + body_f + '"\n')
    os.chmod(stub, 0o755)

    for pid in procs('knotes1'):
        try: os.kill(pid, signal.SIGTERM)
        except OSError: pass
    time.sleep(1)
    default_cmd = 'mailCmd=mail -s"%s" %s'
    backup = rc + '.k1reg.bak'
    had = os.path.exists(rc)
    if had:
        shutil.copy2(rc, backup)
        text = open(rc, encoding='utf-8', errors='surrogateescape').read()
    else:
        os.makedirs(os.path.dirname(rc), exist_ok=True)
        text = '[Commands]\n'
    # [KDE1 Revival 2026-12] mailCmd 必须落在 [Commands] 段里。原来直接追加在文件末尾：真机的 knotesrc 是个空文件，
    # 追加出来的键没有分组、knotes 读不到，用的是缺省的 mail 命令（桩一次也没被调用，stderr 报 mail: not found）
    cmd_line = 'mailCmd=%s -s"%%s" %%s' % stub
    out, in_cmds, inserted = [], False, False
    for l in text.split('\n'):
        if l.startswith('['):
            if in_cmds and not inserted:
                out.append(cmd_line); inserted = True
            in_cmds = (l.strip() == '[Commands]')
        if in_cmds and l.startswith('mailCmd='):
            if not inserted:
                out.append(cmd_line); inserted = True
            continue
        out.append(l)
    if in_cmds and not inserted:
        out.append(cmd_line); inserted = True
    if not inserted:                      # 没有 [Commands] 段：补一段
        if out and out[-1].strip() != '':
            out.append('')
        out += ['[Commands]', cmd_line]
    open(rc, 'w', encoding='utf-8', errors='surrogateescape').write('\n'.join(out) + '\n')

    # [KDE1 Revival 2026-12] 便签的正文由用例自己放进去：直接写一张便签文件（格式见 KPostit::savenotes——
    # 名字、窗口属性串、背景与前景色各三行、字体四行、立体边框 / 自动缩进 / 隐藏三个开关，之后是正文），
    # 沙箱里原有的便签先挪开、用完挪回。原来靠沙箱那张便签碰巧的内容，又用键盘往里补字——
    # 便签里有什么取决于真机（沙箱 HOME 是它的副本），Ctrl+A 在这个编辑框里也选不全
    notes_dir = os.path.join(home, '.kde', 'share', 'apps', 'knotes', 'notes')
    notes_bak = notes_dir + '.k1reg.bak'
    if os.path.isdir(notes_bak):
        shutil.rmtree(notes_bak)
    had_notes = os.path.isdir(notes_dir)
    if had_notes:
        os.replace(notes_dir, notes_bak)
    os.makedirs(notes_dir)
    geom = '1+320+288+230+195+320+288+230+195+0+0+0+0'
    if had_notes:
        for fn in sorted(os.listdir(notes_bak)):
            head = open(os.path.join(notes_bak, fn), encoding='utf-8', errors='replace').read().split('\n')
            if len(head) > 1 and '+' in head[1]:
                geom = head[1]
                break
    open(os.path.join(notes_dir, 'knote 1'), 'w', encoding='utf-8').write(
        'knote 1\n' + geom + '\n255\n255\n0\n0\n0\n0\nhelvetica\n12\n50\n0\n0\n0\n0\n'
        + '中文便签测试\n第二行 line\n$(echo pwned)\n第四行\n')

    p, log = launch(os.path.join(PREFIX, 'bin', 'knotes1'), logname='reg_knotes_mail.log')
    try:
        note = None
        t0 = time.time()
        while time.time() - t0 < 12 and note is None:
            for w in knote_windows():
                if w[3] > 100 and w[4] > 100 and re.search(r'knote|便签', w[5] or ''):
                    note = w
            if note is None:
                time.sleep(0.3)
        R.check('knotes 启动后建出便签窗口', note is not None, '' if note is not None else '没有等到便签窗口')
        dialog = None
        if note:
            _w, x, y, ww, hh, _name = note
            B.mv(x + ww // 2, y + hh // 2, 0.15); B.click(t=0.4)            # 正文区左键：把输入焦点放进去
            B.mv(x + ww // 2, y + hh // 2, 0.15); B.click(b=3, t=0.8)       # 正文区右键：便签自己的菜单
            for k in ('Down', 'Down', 'Down', 'Right'):
                B.key(k, 0.25)
            for k in ('Down',) * 6:
                B.key(k, 0.15)
            B.key('Return', 1.2)                                             # 操作 → 发送便签
            t0 = time.time()
            while time.time() - t0 < 8 and dialog is None:
                ds = [w for w in knote_windows() if (w[3], w[4]) == (330, 160)]
                dialog = ds[0] if ds else None
                if dialog is None:
                    time.sleep(0.2)
            R.check('正文区右键 → 操作 → 发送便签：邮件对话框出现', dialog is not None,
                    '' if dialog is not None else '没有等到对话框（正文区右键弹出的可能不是便签菜单）')
        if dialog:
            _w, x, y, ww, hh, _name = dialog
            B.mv(x + 150, y + 50, 0.15); B.click(t=0.3)                     # 收件人
            recipient = 'a&b;$(touch %s)"x y"@example.com' % marker
            B.sh('xdotool', 'type', '--delay', '25', recipient); time.sleep(0.3)
            B.key('Tab', 0.3)                                                # 主题（预填便签名）：清掉再输
            B.key('Home', 0.1); B.key('shift+End', 0.1); B.key('BackSpace', 0.2)
            subject = '主题 "q" $(echo hi)'
            B.sh('xdotool', 'type', '--delay', '25', subject); time.sleep(0.3)
            B.mv(x + 175, y + 142, 0.15); B.click(t=0.5)                     # 发送
            t0 = time.time()
            while time.time() - t0 < 10 and not os.path.exists(body_f):
                time.sleep(0.2)
            time.sleep(0.5)
            R.check('邮件命令桩被调用了（记下了参数与标准输入）', os.path.exists(args_f) and os.path.exists(body_f),
                    read(os.path.join(LOG, 'reg_knotes_mail.log'))[-150:])
            if os.path.exists(args_f):
                args = open(args_f, 'rb').read().split(b'\0')[:-1]
                want = [('-s' + subject).encode('utf-8')] + [w.encode('utf-8') for w in recipient.split(' ')]
                R.check('参数：主题整体是一个参数（引号与 $(…) 原样是数据），收件人按空格拆开', args == want, repr(args))
                body = open(body_f, 'rb').read()
                R.check('标准输入是便签正文的 UTF-8（含中文、含正文里的 $(echo pwned) 原样）',
                        body.count(b'\n') >= 3 and b'$(echo pwned)' in body and re.search('[㐀-鿿]', body.decode('utf-8', 'replace')) is not None,
                        repr(body[:120]))
            R.check('收件人里的 $(touch 标记文件) 没有被执行', not os.path.exists(marker), '标记文件被创建了：命令注入')
            ok, _rc = alive_after(p, 1)
            R.check('发送之后 knotes 仍然健在', ok, '')
    finally:
        stop(p, log); time.sleep(0.3)
        shutil.rmtree(notes_dir, ignore_errors=True)
        if had_notes:
            os.replace(notes_bak, notes_dir)
        if had:
            os.replace(backup, rc)
        elif os.path.exists(rc):
            os.unlink(rc)

def t_tqt_catalog(R):
    """TQt 库自带界面文字的译文：中文会话里查得到、英文会话里原样返回。
    ┌─ What : 现场编译探针 tqtcatprobe（构造 KApplication 后逐条调用 TQApplication::translate），
    │        中文会话跑一遍、KDE_LANG=en 再跑一遍，核对输出
    │  Why  : 这条通道是三段接起来的——构建期 tqlrelease 把 tqt3_zh_CN.ts 编成 qt.qm、装进语言目录，
    │        KApplication 构造时装上 TQTranslator。断在任何一段，打印对话框、输入框右键菜单都悄悄退回英文，
    │        而各程序的翻译覆盖率门禁管不到它们。另外守住两条校订：饱和度不再是「星期六」、
    │        不存在的条目原样返回（不会被别的条目顶替）
    │  Who  : t_tqt_catalog；被测对象 kdelibs/kdecore/kapp.cpp、kdelibs/po/zh_CN.UTF-8/tqt3_zh_CN.ts
    │  When : 回归电池；需要构建树与沙箱会话
    │  Where: tests/gui/tqtcatprobe.cpp
    │  How  : 伪代码：compile_probe 编译 → 运行 → 每行「[上下文|原文] -> [译文]」→
    │        前面各条译文含汉字且不等于原文 → 再以 KDE_LANG=en 运行 → 每条都等于原文 """
    exe = compile_probe('tqtcatprobe')
    R.check('现场编译 TQt 译文探针（需要构建树与 kspectacle）', exe is not None, '编译失败或没有构建树')
    if exe is None:
        return

    def run(env_extra=None, logname='reg_tqtcatprobe.log'):
        """在沙箱里跑一次探针：env_extra 是追加的环境变量。返回 (退出码, {上下文|原文: 译文})"""
        cmd = [exe]
        if env_extra:
            cmd = ['/usr/bin/env'] + [k + '=' + v for k, v in env_extra.items()] + [exe]
        p, log = launch(*cmd, logname=logname)
        ok, rc = alive_after(p, 15); rc = p.poll() if ok else rc
        log.flush()
        stop(p, log)
        out = read(os.path.join(LOG, logname))
        pairs = dict(re.findall(r'^\[(.*)\] -> \[(.*)\]$', out, re.M))
        return rc, pairs

    rc, zh = run()
    R.check('探针（中文会话）正常退出', rc == 0, f'退出码 {rc}')
    R.check('探针（中文会话）有输出', bool(zh), '')
    for key, note in (('TQLineEdit|&Undo', '输入框右键菜单：撤销'), ('TQLineEdit|&Redo', '重做'), ('TQLineEdit|Cu&t', '剪切'),
                      ('TQLineEdit|&Copy', '复制'), ('TQLineEdit|&Paste', '粘贴'), ('TQLineEdit|Select All', '全选'),
                      ('TQLineEdit|Clear', '清除'),
                      ('TQMessageBox|OK', '消息框：确定'), ('TQMessageBox|Cancel', '取消'), ('TQMessageBox|&Yes', '是'), ('TQMessageBox|&No', '否'),
                      ('TQTabDialog|Apply', '选项卡对话框：应用'), ('TQTabDialog|Defaults', '默认值'),
                      ('TQPrintDialog|Print destination', '打印对话框：打印目标'), ('TQPrintDialog|Print to printer:', '打印到打印机'),
                      ('TQPrintDialog|Print in grayscale', '灰度打印'), ('TQPrintDialog|Printer settings', '打印机设置'),
                      ('TQColorDialog|&Sat:', '颜色对话框：饱和度'), ('TQColorDialog|&Val:', '亮度'),
                      ('TQColorDialog|&Basic colors', '基本颜色'), ('TQColorDialog|Select color', '选择颜色')):
        got = zh.get(key, '')
        R.check(f'TQt 自带文字（中文会话）：{note}',
                key in zh and got != key.split('|')[1] and re.search(r'[㐀-鿿]', got) is not None,
                f'得到 "{got}"')
    sat = zh.get('TQColorDialog|&Sat:', '')
    R.check('饱和度不再被译成「星期六」', '星期六' not in sat, sat)
    R.check('译文里不存在的条目原样返回', zh.get('NoSuchContext|No such source', '') == 'No such source',
            zh.get('NoSuchContext|No such source', '没有这一项'))

    rc, en = run({'KDE_LANG': 'en'}, logname='reg_tqtcatprobe_en.log')
    R.check('探针（英文会话）正常退出', rc == 0, f'退出码 {rc}')
    same = [k for k in zh if k in en and en[k] == k.split('|')[1]]
    R.check('英文会话里每条都原样返回（没有装上中文译文）', bool(en) and len(same) == len(en) == len(zh),
            f'{len(same)}/{len(en)} 条原样，中文会话 {len(zh)} 条')

def t_font_max_width(R):
    """字体的最大字符宽度（fontMetrics().maxWidth()）等于「最宽的拉丁字符」与「一个汉字」中较大的那个。
    ┌─ What : 现场编译探针 fontmetprobe，在沙箱会话里跑一遍，再以英文环境（LANG=C）跑一遍，逐行核对输出
    │  Why  : TQt3 的 Xft 引擎原来直接返回字体文件里最宽那个字形的步进——Noto Sans CJK 里有个 3 em 的字形，
    │        16 像素的字体量出 48 像素。1999 年的 KDE1 代码按「一个字符多宽」排版的地方全靠它：KNotes 设置
    │        闹钟对话框的数字框宽到互相压住、扫雷自定义局对话框被撑开、kdehelp 的 man 页表格宽出数倍。
    │        补丁 013 把它改成实测。英文环境那一遍量的是主字体为拉丁字体、汉字靠回退字体的情形
    │        （中文环境里 KApplication 把字体请求替换成带汉字的字体，量不到这条路）
    │  Who  : t_font_max_width；被测对象 tqt3-patches/013-xft-max-char-width.patch
    │  When : 回归电池；需要构建树与沙箱会话
    │  Where: tests/gui/fontmetprobe.cpp
    │  How  : 伪代码：编译探针 → 中文环境运行 → 每一行都是 PASS 或 SKIP（点名的字体族没装）→
    │        英文环境再运行 → 同样每行通过，且点名的拉丁字体族里至少有一族真量到了（两族都没装时不查） """
    exe = compile_probe('fontmetprobe')
    R.check('现场编译字体度量探针（需要构建树与 kspectacle）', exe is not None, '编译失败或没有构建树')
    if exe is None:
        return

    line = re.compile(r'^\[(\w+)\] -> \[(PASS|FAIL: [^\]]*|SKIP: [^\]]*)\]', re.M)

    def audit(tag, env_extra, logname, need_latin):
        """在沙箱里跑一次探针并逐行核对。env_extra 是追加的环境变量"""
        cmd = [exe]
        if env_extra:
            cmd = ['/usr/bin/env'] + [k + '=' + v for k, v in env_extra.items()] + [exe]
        p, log = launch(*cmd, logname=logname)
        ok, rc = alive_after(p, 20); rc = p.poll() if ok else rc
        log.flush(); stop(p, log)
        text = read(os.path.join(LOG, logname))
        rows = {m.group(1): m.group(2) for m in line.finditer(text)}
        bad = {k: v for k, v in rows.items() if not (v == 'PASS' or v.startswith('SKIP: '))}
        R.check(f'探针正常退出（{tag}）', rc == 0, f'退出码 {rc}')
        R.check(f'maxWidth（{tag}）：每一项都通过', bool(rows) and not bad,
                f'{len(rows)} 行，未通过：{bad}' if rows else text[-200:])
        if need_latin:
            latin = {k: v for k, v in rows.items() if k.startswith('latin_')}
            got = [k for k, v in latin.items() if v == 'PASS']
            missing = [k for k, v in latin.items() if v.startswith('SKIP: ')]
            # 点名的拉丁字体族一台都没装时，这一项无从量起
            if len(missing) < len(latin):
                R.check(f'主字体是拉丁字体时 maxWidth 也放得下一个汉字（{tag}）', len(got) == len(latin) - len(missing) and bool(got),
                        f'量到 {got}，没装 {missing}，未通过 {[k for k in latin if k in bad]}')

    audit('中文会话', None, 'reg_fontmetprobe.log', False)
    audit('英文会话', {'LANG': 'C', 'LC_ALL': 'C', 'KDE_LANG': 'en'}, 'reg_fontmetprobe_en.log', True)

def t_data_files(R):
    """数据文件齐全：被测安装树里，上游 Makefile.am 声明要装的数据文件（图标、位图、音效、kdelnk……）都在。
    ┌─ What : 运行 tests/static/data_files.py，对被测安装树（PREFIX）逐个核对上游安装清单里的文件
    │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏装数据文件不会有任何编译期或运行期报错——
    │        图标编辑器的工具栏按钮是一片黑、kbiff 的信箱状态图不出现、各程序的小图标缺失、黑盒子的
    │        棋盘位图加载不到。2026-12 上机巡检各程序的启动画面时才发现漏了三百多个。门禁按上游清单
    │        核对；暂存区与正式安装树各查一次（verify_installed.sh 不设 K1T_PREFIX，查的就是 /usr/kde1）
    │  Who  : t_data_files；被测对象是安装树本身
    │  When : 回归电池（每次构建安装之后）
    │  Where: tests/static/data_files.py
    │  How  : 伪代码：核对脚本以 PREFIX 为安装前缀运行 → 退出码 0（缺 0 个）→ 汇总行里「另有 0 条」须人工看的命令 """
    exe = os.path.join(REPO, 'tests', 'static', 'data_files.py')
    r = subprocess.run([sys.executable, exe, PREFIX], capture_output=True, text=True)
    lines = (r.stdout + r.stderr).strip().splitlines()
    head = lines[0] if lines else ''
    R.check('对照上游 Makefile.am 的安装清单核对数据文件', r.returncode == 0, head or '没有输出')
    R.check('上游的安装声明都认得（没有须人工看的自定义命令）', '另有 0 条' in head, head)

def t_startup_view(R):
    """启动画面巡检：各程序的视图在该在的地方、自己的图标加载得到、stderr 里没有上机巡检抓到的那些告警。
    ┌─ What : 逐个启动一批程序 3 秒 → ① stderr 里没有「找不到位图」「工具栏按钮像素图为空」「超出允许的最大尺寸」
    │        「Row out of range」；② kpaint1 打开 PNG 后主窗口里有画布视图（占主窗口四成以上面积的子窗口）；
    │        ③ karchie 的视图嵌在主窗口里（启动后只有一个窗口）；④ ksirc 的欢迎窗口上划过鼠标，文字不被整页选中
    │  Why  : 这些缺陷崩溃类与功能类用例都抓不到，是 2026-12 逐个程序截图巡检启动画面时才发现的：
    │        画图程序的视图从 QDialog 派生，在 TQt3 下成了没显示的顶层窗口，画布从来不出现；karchie 的视图
    │        另开一窗；kblackbox 等程序没给 KApplication 传应用名，自己的位图一张也找不到；CMake 漏装了三百多个
    │        图标（图标编辑器、kdvi 的工具栏是黑块）；迁移时把尺寸上限写成 0x7fffffff，每次调用都报超限；
    │        ksirc 列表框的选区标志没有初值，鼠标一划过就整页反白
    │  Who  : kdegraphics / kdenetwork / kdeutils / kdegames 里巡检过的程序；图标搜索路径 kdelibs/kdecore/kiconloader.cpp
    │  When : 每次回归
    │  Where: tests/gui/regression.py；虚拟屏 :95
    │  How  : 伪代码：对每个程序：启动（kpaint1 带 PNG）→ 存活 3 秒 → 读 stderr 日志核对告警 →
    │          kpaint1：主窗口的子窗口里有一个面积占四成以上 → karchie：本进程的可见窗口数 == 1 →
    │          ksirc：在欢迎窗口的文字区上划过鼠标 → 截图里深色像素不到 15%（被选中时整行是黑底）→ 收掉 """
    BAD = re.compile(r'Cannot find pixmap|像素图为空|超出允许的最大尺寸|largest allowed size|Row out of range')
    d = os.path.join(ROOT, 'kvtreg', 'startup'); os.makedirs(d, exist_ok=True)
    png = os.path.join(d, '样本.png'); Image.new('RGB', (96, 64), (40, 120, 200)).save(png)
    names = ['kpaint1', 'karchie', 'ksirc', 'kblackbox1', 'kiconedit1', 'kdvi1', 'kbiff', 'knu', 'kpm', 'ktop', 'kshisen1']
    for name in names:
        args = [png] if name == 'kpaint1' else []
        p, log = launch(os.path.join(PREFIX, 'bin', name), *args, logname=f'reg_start_{name}.log')
        ok, rc = alive_after(p, 3.0)
        w = proc_win(p.pid, name, timeout=1)
        R.check(f'{name} 启动后存活 3 秒并建出窗口', ok and w is not None,
                f'退出码 {rc}' if not ok else ('' if w else '没有窗口'))
        log.flush()
        hits = sorted({m.group(0) for m in BAD.finditer(read(os.path.join(LOG, f'reg_start_{name}.log')))})
        R.check(f'{name} 的 stderr 里没有缺图、超限、越界一类的告警', not hits, '；'.join(hits))
        if w:
            win, x, y, ww, hh = w
            if name == 'kpaint1':
                tree = B.sh('xwininfo', '-tree', '-id', win).stdout.split('\n', 1)[1]
                areas = [int(a) * int(b) for a, b in re.findall(r'(\d+)x(\d+)\+[+-]?\d+\+[+-]?\d+', tree)]
                R.check('kpaint1 打开图片后画布视图在主窗口里（有占四成以上面积的子窗口）',
                        any(a >= 0.4 * ww * hh for a in areas), f'主窗口 {ww}x{hh}，最大的子窗口面积 {sorted(areas)[-3:]}')
            elif name == 'karchie':
                wins = [v for v in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'karchie').stdout.split()
                        if re.search(r'= %d\s' % p.pid, B.sh('xprop', '-id', v, '_NET_WM_PID').stdout + ' ')]
                R.check('karchie 的视图嵌在主窗口里（启动后只有一个窗口）', len(wins) == 1, f'{len(wins)} 个窗口')
            elif name == 'ksirc':
                for dx, dy in ((30, 80), (120, 120), (250, 170), (330, 230)):
                    B.mv(x + dx, y + dy, 0.15)
                B.shot('reg_ksirc_hover')
                im = Image.open(f'{B.S}/reg_ksirc_hover.png').convert('L').crop((x + 6, y + 60, x + 380, y + 240))
                dark = sum(im.histogram()[:48]) / (im.width * im.height)
                R.check(f'ksirc 欢迎窗口上划过鼠标，文字没有被整页选中（深色像素占 {dark:.0%}）', dark < 0.15,
                        f'深色像素占 {dark:.0%}，被选中的行是黑底')
        stop(p, log); time.sleep(0.3)


def t_kcheckpass_pam(R):
    """kcheckpass1 的 PAM 服务：服务名 kde1、随包交付 /etc/pam.d/kde1、错误的密码被拒绝。
    ┌─ What : ① kcheckpass1 里内嵌的服务名是 kde1（不是 1999 年写死的 system-auth）；② 安装树对应的位置上有
    │        /etc/pam.d/kde1，内容包含 Debian 的四个标准认证栈；③ 用 strace 跟踪一次错误密码的校验：
    │        它找的是 /etc/pam.d/kde1，并且以失败退出
    │  Why  : system-auth 是 Red Hat 系发行版的服务文件，Debian 12 没有——libpam 退回 /etc/pam.d/other，
    │        屏幕保护程序解不解得开全看管理员怎么配 other。正确密码的正向验证需要真实口令，留给人工验收
    │  Who  : kdebase/kcheckpass（屏幕保护程序解锁时调用）
    │  When : 回归电池（对暂存区）与安装树终验
    │  Where: <前缀>/bin/kcheckpass1；PAM 配置在 <前缀> 上跳两级再进 etc/pam.d/（暂存区的 DESTDIR 根，
    │        装到系统上就是 /etc/pam.d/）
    │  How  : 伪代码：读二进制找 "\\0kde1\\0"、不应出现 system-auth → 核对配置文件四行 include →
    │        strace -e trace=openat kcheckpass1，标准输入喂一个错误的密码 → 退出码非 0、trace 里有 /etc/pam.d/kde1 """
    exe = os.path.join(PREFIX, 'bin', 'kcheckpass1')
    R.check('安装树里有 kcheckpass1', os.path.exists(exe), exe)
    if not os.path.exists(exe):
        return
    blob = open(exe, 'rb').read()
    R.check('kcheckpass1 内嵌的 PAM 服务名是 kde1', b'\0kde1\0' in blob and b'system-auth' not in blob,
            'system-auth' if b'system-auth' in blob else '二进制里找不到 kde1')
    pam = os.path.normpath(os.path.join(os.path.dirname(PREFIX), '..', 'etc', 'pam.d', 'kde1'))
    text = open(pam, encoding='utf-8').read() if os.path.exists(pam) else ''
    R.check('随包交付的 PAM 服务配置 /etc/pam.d/kde1（四个标准认证栈都包含进来）',
            all(re.search(r'^%s\s+include\s+common-%s\s*$' % (k, k), text, re.M)
                for k in ('auth', 'account', 'password', 'session')), pam if not text else '内容不对')
    strace = shutil.which('strace')
    R.check('strace 可用（用来跟踪它找的是哪个服务文件）', bool(strace), '请安装 strace')
    if not (strace and text):
        return
    work = os.path.join(ROOT, 'kvtreg'); os.makedirs(work, exist_ok=True)
    trace = os.path.join(work, 'k1checkpass.strace')
    if os.path.exists(trace):
        os.unlink(trace)
    try:
        r = subprocess.run([strace, '-f', '-e', 'trace=openat', '-o', trace, exe],
                           input='k1-definitely-wrong-password\n', capture_output=True, text=True, timeout=40)
        rc = r.returncode
    except subprocess.TimeoutExpired:
        rc = -999
    R.check('错误的密码被拒绝（kcheckpass1 以失败退出）', rc not in (0, -999), f'退出码 {rc}')
    opened = read(trace) if os.path.exists(trace) else ''
    R.check('认证时找的是 /etc/pam.d/kde1', '"/etc/pam.d/kde1"' in opened, opened[-160:])

def root_size():
    """虚拟屏当前的尺寸（像素）"""
    m = re.search(r'Width:\s+(\d+).*?Height:\s+(\d+)', B.sh('xwininfo', '-root').stdout, re.S)
    return (int(m.group(1)), int(m.group(2))) if m else None

def wait_root_size(size, timeout=6):
    t0 = time.time()
    while time.time() - t0 < timeout:
        if root_size() == size:
            return True
        time.sleep(0.2)
    return root_size() == size

def panel_geometry(timeout=8):
    """等面板窗口的几何稳定下来：返回 (x, y, 宽, 高) 或 None"""
    t0 = time.time(); last = None
    while time.time() - t0 < timeout:
        cur = None
        for w in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kpanel').stdout.split():
            m = re.search(r'Absolute upper-left X:\s+(-?\d+)\s+Absolute upper-left Y:\s+(-?\d+)'
                          r'.*?Width:\s+(\d+).*?Height:\s+(\d+)', B.sh('xwininfo', '-id', w).stdout, re.S)
            if m and int(m.group(3)) > 200:          # 面板本体（不是托盘弹出的小窗）
                cur = tuple(int(v) for v in m.groups())
        if cur is not None and cur == last:
            return cur
        last = cur
        time.sleep(0.3)
    return last

def work_area():
    """kpanel 申报的工作区域（KWM_WINDOW_REGION_1 根窗口属性）：(宽, 高) 或 None"""
    m = re.search(r'= 0x0, 0x0, 0x([0-9a-f]+), 0x([0-9a-f]+)', B.sh('xprop', '-root', 'KWM_WINDOW_REGION_1').stdout)
    return (int(m.group(1), 16), int(m.group(2), 16)) if m else None

def t_screen_resize(R):
    """屏幕分辨率变了，桌面当场跟着变：面板贴回底边、工作区域更新，会话各进程都还在。
    ┌─ What : 用 xrandr 把虚拟屏从当前尺寸缩到 1280x720，再恢复：两次都要在几秒内看到面板窗口的宽度等于
    │        新屏幕宽度、下沿不出屏，kpanel 申报的工作区域等于新屏幕尺寸；kwm / kpanel / kfm / kcompmgr 全程健在
    │  Why  : 虚拟机窗口一拉、笔记本一接坞，分辨率就在会话中途变了。TQt3 底座原来以 -no-xrandr 构建，
    │        QApplication::desktop() 的尺寸自登录起永不过期；现在底座启用 XRandr，面板也接上了 resized() 信号，
    │        这一条守着整条链路（TQt 收到事件 → kpanel/kwm/kbgndwm/kfm 各自跟随）
    │  Who  : 会话三件套 + 会话合成器；TQt3 的 XRandr 支持（build.sh 的 configure 选项）
    │  When : 回归电池；要求虚拟屏服务器支持改屏幕尺寸（Xvfb 支持；不支持时跳过并说明，不算失败）
    │  Where: 虚拟屏 :95
    │  How  : 伪代码：记下当前屏幕尺寸、面板几何、工作区域 → xrandr --fb 1280x720 → 等根窗尺寸变了 →
    │        核对面板与工作区域 → 四个进程都健在 → xrandr --fb 原尺寸（finally 里一定做）→ 等恢复 → 再核对面板 """
    orig = root_size()
    small = (1280, 720)
    pids0 = {n: set(procs(n)) for n in ('kwm', 'kpanel', 'kfm', 'kcompmgr')}
    R.check('前置：会话进程都在', all(pids0[n] for n in ('kwm', 'kpanel', 'kfm')), str({n: len(v) for n, v in pids0.items()}))
    g0 = panel_geometry()
    R.check('前置：屏幕尺寸与面板几何读得到', orig is not None and g0 is not None and orig[0] >= 1280 and orig[1] >= 720,
            f'屏幕 {orig} 面板 {g0}')
    if not (orig and g0 and orig[0] >= 1280 and orig[1] >= 720):
        return
    B.sh('xrandr', '--fb', '%dx%d' % small, timeout=20)       # Xvfb 会报一句「not large enough」但照改不误：以根窗实际尺寸为准
    if not wait_root_size(small, 4):
        R.check('虚拟屏服务器支持改屏幕尺寸（xrandr --fb）', False,
                f'改完之后根窗还是 {root_size()}：这台服务器不支持，分辨率变化的用例无法在这里验证')
        return
    try:
        g1 = panel_geometry()
        a1 = work_area()
        R.check(f'缩到 {small[0]}x{small[1]} 后：面板宽度等于屏幕宽度、下沿贴着屏幕底边',
                g1 is not None and g1[2] == small[0] and g1[1] + g1[3] == small[1] and g1[0] == 0, f'面板 {g1}')
        R.check('缩屏后：kpanel 申报的工作区域等于新屏幕尺寸（去掉面板占的一条）',
                a1 is not None and a1[0] == small[0] and 0 < a1[1] <= small[1], f'工作区域 {a1}')
        alive = {n: bool(set(procs(n))) for n in ('kwm', 'kpanel', 'kfm', 'kcompmgr')}
        R.check('缩屏后：kwm / kpanel / kfm / kcompmgr 都还在', all(alive.values()), str(alive))
        shot = os.path.join(ROOT, 'kvtreg', 'k1_screen_1280x720.png')
        os.makedirs(os.path.dirname(shot), exist_ok=True)
        B.sh('import', '-window', 'root', shot, timeout=20)
    finally:
        B.sh('xrandr', '--fb', '%dx%d' % orig, timeout=20)
    R.check('屏幕恢复到原来的尺寸', wait_root_size(orig, 6), f'现在 {root_size()}')
    g2 = panel_geometry()
    a2 = work_area()
    R.check('恢复后：面板回到原来的位置与宽度', g2 is not None and g2[2] == orig[0] and g2[1] + g2[3] == orig[1], f'面板 {g2}（原来 {g0}）')
    R.check('恢复后：工作区域跟着恢复', a2 is not None and a2[0] == orig[0] and 0 < a2[1] <= orig[1], f'工作区域 {a2}')

def t_knotes_alarm(R):
    """KNotes 的闹钟：对话框预填的「现在」设得上，到点就提醒，响铃不阻塞事件循环，提醒框与便签都还活着。
    ┌─ What : 等到一分钟刚开始的时候再打开便签菜单的「设置闹钟」，记下打开菜单前的窗口清单 → 等新出现的窗口
    │        （对话框）→ Shift+Tab、Shift+Tab 把焦点绕到「设置」、回车 → 之后的 4 秒里每 100 毫秒读一次 knotes
    │        主线程睡在哪个内核函数里（/proc/<pid>/wchan）→ 提醒框出现、进程健在 → 关掉提醒框
    │  Why  : ① 原实现闹钟到点后 QApplication::beep(); sleep(1) 连做三次——sleep 期间整个 knotes 进程
    │        （所有便签都在同一个进程里）不重画、不响应输入，连提醒框都晚两秒才出来。现在第一声立即响、
    │        另两声由定时器补响。判定就看主线程有没有睡进 nanosleep；
    │        ② 对话框只填得到时与分，缺省值是打开那一刻的时:分:00，原实现拿它同带秒的当前时刻比，
    │        什么都不改直接点「设置」必被「已经错过了约定的时间」拒绝——缺省值永远设不上。现在按分钟比；
    │        ③ 对话框的尺寸由布局定（原来写死 330×160），所以按「新出现的窗口」找它，不按尺寸
    │  Who  : kdeutils/knotes/timer.cpp（MyTimer::ring、timerEvent、stop）、alarm.cpp（AlarmDlg 的布局与「已错过」判定）
    │  When : 回归电池；需要沙箱会话
    │  Where: 虚拟屏 :95
    │  How  : 伪代码：当前秒数已过 35 就等到下一分钟（对话框打开到点「设置」之间分钟翻过去的话，
    │        预填的时间就成了上一分钟，会被判为已错过）→ 收掉在跑的 knotes → 启动 → 找便签窗口 →
    │        正文区右键 → Down×3、Right、Down×4、Return（操作 → 设置闹钟）→ 等新窗口 →
    │        Shift+Tab 两次（焦点从第一个数字框的小箭头绕到末尾的「取消」、再回到「设置」）→ 回车 →
    │        立刻开始采样 wchan（每 100 毫秒，共 4 秒），同时等标题为「闹钟」的提醒框 →
    │        断言：采样里没有出现 nanosleep、提醒框出现、进程健在 → 关掉提醒框 """
    for pid in procs('knotes1'):
        try: os.kill(pid, signal.SIGTERM)
        except OSError: pass
    time.sleep(1)
    # 避开分钟交界：对话框预填的是打开那一刻的时与分
    sec = int(time.strftime('%S'))
    if sec >= 35:
        time.sleep(61 - sec)
    p, log = launch(os.path.join(PREFIX, 'bin', 'knotes1'), logname='reg_knotes_alarm.log')
    box = None; samples = []
    try:
        note = None
        t0 = time.time()
        while time.time() - t0 < 12 and note is None:
            for w in knote_windows():
                if w[3] > 100 and w[4] > 100 and re.search(r'knote|便签', w[5] or ''):
                    note = w
            if note is None:
                time.sleep(0.3)
        R.check('knotes 启动后建出便签窗口', note is not None, '' if note is not None else '没有等到便签窗口')
        dialog = None
        if note:
            _w, x, y, ww, hh, _name = note
            B.mv(x + ww // 2, y + hh // 2, 0.15); B.click(t=0.4)
            B.mv(x + ww // 2, y + hh // 2, 0.15); B.click(b=3, t=0.8)       # 正文区右键：便签自己的菜单
            before = {w[0] for w in knote_windows()}
            for k in ('Down', 'Down', 'Down', 'Right'):
                B.key(k, 0.25)
            for k in ('Down',) * 4:
                B.key(k, 0.15)
            B.key('Return', 1.2)                                             # 操作 → 设置闹钟
            t0 = time.time()
            while time.time() - t0 < 8 and dialog is None:
                fresh = [w for w in knote_windows() if w[0] not in before]
                dialog = fresh[0] if fresh else None
                if dialog is None:
                    time.sleep(0.2)
            R.check('设置闹钟的对话框出现', dialog is not None,
                    '' if dialog is not None else f'没有等到新窗口；现有窗口 {sorted({str(w[5]) for w in knote_windows()})}')
        if dialog:
            B.key('shift+Tab', 0.25); B.key('shift+Tab', 0.25)               # 焦点绕到「设置」
            # 从按下回车那一刻开始采样主线程睡在哪里：老的写法会在这里连睡两次 1 秒
            t_end = time.time() + 4.0
            B.key('Return', 0.0)
            while time.time() < t_end:
                try:
                    samples.append(open('/proc/%d/wchan' % p.pid).read().strip())
                except OSError:
                    samples.append('<读不到>')
                if box is None:
                    bs = [w for w in knote_windows() if re.match(r'^(Alarm|闹钟)$', w[5] or '')]
                    if bs:
                        box = bs[0]
                time.sleep(0.1)
            slept = [x for x in samples if 'nanosleep' in x]
            R.check(f'响铃期间主线程没有睡进 nanosleep（采样 {len(samples)} 次）', bool(samples) and not slept,
                    f'出现 {len(slept)} 次：{sorted(set(samples))}')
            names = sorted({str(w[5]) for w in knote_windows()})
            R.check('预填的「现在」设得上，闹钟到点后提醒框出现', box is not None,
                    f'现有窗口：{names}' + ('（出现了「抱歉」框：预填的时间被判成已错过）' if any('抱歉' in n or 'Sorry' in n for n in names) else ''))
            ok, rc = alive_after(p, 1)
            R.check('闹钟之后 knotes 仍然健在', ok, f'退出码 {rc}' if not ok else '')
            if box:
                _w, x, y, ww, hh, _name = box
                B.mv(x + ww // 2, y + hh - 20, 0.1); B.click(t=0.5)          # 提醒框的「确定」
                time.sleep(0.5)
                R.check('提醒框关掉了', not [w for w in knote_windows() if w[0] == box[0]], '')
    finally:
        stop(p, log)

def t_kwrite_replace_utf8(R):
    """kwrite 的中文：查找替换按 UTF-8 字节进行，复制 / 粘贴原样。
    ┌─ What : 打开两行「甲乙丙丁」的文件，用「替换」把 甲乙 换成 XY → 全选复制出来是「XY丙丁」两行（匹配串
    │        两侧的汉字完好）；再粘贴一段中文（光标在文末）→ 全选复制出来是原内容原样接上这段中文
    │  Why  : ① TQt3 的 TQString::length() 是 UTF-16 码元数，而文档按 UTF-8 字节存、查找按字节比较——原实现
    │          把码元数当字节长度用：匹配只落到半个汉字上，替换时按 2 字节删、按 2 字节写，正文被改坏；
    │        ② 取选区文本时逐字节往 TQString 里写，每个 UTF-8 字节成一个 Latin-1 字符——复制出去的中文是乱码
    │  Who  : kwrite（KWrite::doSearch / doReplaceAction、KWriteDoc::markedText / copy）
    │  When : 用户查找或替换含中文的串、复制、粘贴
    │  Where: kdeutils/kwrite/kwview.cpp、kwdoc.cpp
    │  How  : 伪代码：写文件 → kwrite1 打开 → Ctrl+R → 对话框里输入查找串、Tab 到替换串输入 XY、
    │        Alt+P 关掉「替换前询问」→ 回车确定 → 关掉随后的提示框（至多 4 个）→ 点进正文、
    │        菜单「编辑 → 全选」（Alt+E、S——「全选」没有快捷键，Ctrl+A 在 kwrite 里是到行首）、Ctrl+C →
    │        剪贴板里的正文 == 期望 → 往剪贴板放一段中文、Ctrl+V → 再全选复制 == 放进去的那段 → 收掉
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    f = os.path.join(d, 'kwrite_utf8.txt')
    want = 'XY丙丁\nXY丙丁\n'
    pasted = '粘贴进来的中文'
    open(f, 'w').write('甲乙丙丁\n甲乙丙丁\n')
    p, log = launch(os.path.join(PREFIX, 'bin', 'kwrite1'), f, logname='reg_kwrite_replace.log')
    w = proc_win(p.pid, 'kwrite1')
    R.check('kwrite 打开测试文件后建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
    got = got2 = ''
    if w:
        win, x, y, ww, hh = w
        def dialogs():
            return [v for v in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kwrite1').stdout.split() if v != win]
        def focus(v):
            B.sh('xdotool', 'windowfocus', '--sync', v); time.sleep(0.2)
        def select_all_copy():
            """点进正文 → 菜单「编辑 → 全选」→ 复制 → 读剪贴板"""
            focus(win)
            B.mv(x + 120, y + hh // 2, 0.15); B.click(); time.sleep(0.2)   # 点进正文
            B.sh('xdotool', 'key', 'alt+e'); time.sleep(0.5)              # 编辑菜单 → 全选(S)
            B.sh('xdotool', 'key', 's'); time.sleep(0.3)
            B.sh('xdotool', 'key', 'ctrl+c'); time.sleep(0.5)
            return clipboard_text()
        focus(win)
        B.sh('xdotool', 'key', 'ctrl+r'); time.sleep(1.2)
        dl = dialogs()
        if dl:
            focus(dl[0])
            B.sh('xdotool', 'type', '--delay', '60', '甲乙')      # 查找串（输入框已有焦点、原内容已全选）
            B.sh('xdotool', 'key', 'Tab'); time.sleep(0.2)
            B.sh('xdotool', 'type', '--delay', '60', 'XY')        # 替换串
            B.sh('xdotool', 'key', 'alt+p'); time.sleep(0.2)      # 不逐处询问
            B.sh('xdotool', 'key', 'Return'); time.sleep(1.2)
            for i in range(4):                                    # 「N 处替换已完成」之类的提示框
                dl = dialogs()
                if not dl: break
                focus(dl[0]); B.sh('xdotool', 'key', 'Return'); time.sleep(0.7)
        got = select_all_copy()
        # 往返：复制之后全选已取消、光标在文末，粘贴的中文接在正文后面，再全选复制出来应当原样
        set_clipboard(pasted); time.sleep(0.4)
        focus(win)
        B.sh('xdotool', 'key', 'ctrl+v'); time.sleep(0.6)
        got2 = select_all_copy()
    R.check('kwrite 把 甲乙 全部替换成 XY：正文是「XY丙丁」两行（匹配串两侧的汉字完好）', got == want, repr(got))
    R.check('kwrite 粘贴一段中文再全选复制出来是原样', got2 == want + pasted, repr(got2))
    R.check('替换与粘贴之后 kwrite 仍存活', alive_after(p, 0.5)[0])
    stop(p, log); time.sleep(0.4)

def t_klipper_history(R):
    """klipper 剪贴板历史：弹出历史菜单后选一条，剪贴板内容变成那一条。
    ┌─ What : 依次往剪贴板放两条中文内容 → Ctrl+Alt+V 弹出历史菜单 → 下移一格回车选最早那条 → 剪贴板即它；
    │        再弹一次下移两格回车选更早那条 → 剪贴板即它（历史菜单最新的在最上面）；klipper 全程存活
    │  Why  : 历史条目用 insertItem(text, -2, -1) 插入，TQt3 生成的是负标识；存字典时按 abs(id)、点选时
    │        activated(int) 传回负数 → find(负数) 永远为空——弹出历史后选任何一条都不生效
    │  Who  : klipper（TopLevel::newClipData 与菜单的 activated 槽）
    │  When : 用户按全局快捷键弹出剪贴板历史
    │  Where: kdeutils/klipper/toplevel.cpp
    │  How  : 伪代码：启动 klipper1 → 放两条内容（各换一次属主，klipper 才会记进历史）→ 把鼠标移到屏幕
    │          下方的桌面空白处 → Ctrl+Alt+V → Down × n、Return → 读剪贴板 → n = 1、2 各做一遍 → 收掉
    └────────────────────────────────────────────────────────────────"""
    p, log = launch(os.path.join(PREFIX, 'bin', 'klipper1'), logname='reg_klipper.log')
    ok0 = alive_after(p, 2.5)[0]
    first, second = '历史第一条 剪贴', '历史第二条 便签'
    got1 = got2 = ''
    if ok0:
        set_clipboard(first); time.sleep(0.9)
        set_clipboard(second); time.sleep(0.9)
        def pick(times_down):
            B.mv(B.W // 2, B.H - 120, 0.15)       # 桌面空白处（菜单若跟随鼠标也落在这里）
            B.sh('xdotool', 'key', 'ctrl+alt+v'); time.sleep(1.0)
            B.sh('xdotool', 'key', *(['Down'] * times_down)); time.sleep(0.2)
            B.sh('xdotool', 'key', 'Return'); time.sleep(0.8)
            return clipboard_text()
        got1 = pick(1)
        got2 = pick(2)
    R.check('klipper 启动后存活', ok0, f'退出码 {p.poll()}' if not ok0 else '')
    R.check('klipper 历史菜单：选第一项（最近放进去的那条）→ 剪贴板变成那条内容', got1 == second, repr(got1))
    R.check('klipper 历史菜单：选第二项（更早的那条）→ 剪贴板变成那条内容', got2 == first, repr(got2))
    R.check('两次选取之后 klipper 仍存活', alive_after(p, 0.5)[0])
    stop(p, log); time.sleep(0.4)

def t_apps_open_file(R):
    """带文件启动：编辑器与查看器打开一个含中文内容的文件后必须存活并建出窗口。
    ┌─ What : kedit / kwrite1 打开中文文本，khexdit 打开二进制文件，kghostview1 打开 PostScript，
    │        kview1 / kpaint1 打开 PNG——各启动后存活 3 秒且窗口在
    │  Why  : 冒烟巡检是不带参数启动的，抓不到「一打开文件就崩」——kedit 的载入函数里裸写 close(fdesc)
    │        解析到了 TQWidget::close（关窗并删除自己），打开任何文件必段错误，而巡检里它一直「存活」
    │  Who  : kdeutils / kdegraphics 里接受文件参数的程序
    │  When : 每次回归
    │  Where: tests/gui/regression.py；样本文件由本用例生成在沙箱草稿目录
    │  How  : 伪代码：生成文本 / 二进制 / PS / PNG 样本 → 逐个「程序 + 文件」启动 → 按进程号等窗口 →
    │        存活 3 秒且窗口在 → 收掉
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg', 'openfile'); os.makedirs(d, exist_ok=True)
    txt = os.path.join(d, '中文文本.txt'); open(txt, 'w').write('你好，世界\n第二行 second line\n')
    binf = os.path.join(d, '样本.bin'); open(binf, 'wb').write(bytes(range(256)) * 4)
    ps = os.path.join(d, '样本.ps')
    open(ps, 'w').write('%!PS-Adobe-3.0\n%%Pages: 1\n%%Page: 1 1\n/Helvetica findfont 24 scalefont\n'
                        '100 700 moveto setfont (Hello) show showpage\n%%EOF\n')
    png = os.path.join(d, '样本.png')
    Image.new('RGB', (96, 64), (40, 120, 200)).save(png)
    for name, f in (('kedit', txt), ('kwrite1', txt), ('khexdit', binf), ('kghostview1', ps),
                    ('kview1', png), ('kpaint1', png)):
        p, log = launch(os.path.join(PREFIX, 'bin', name), f, logname=f'reg_open_{name}.log')
        ok, rc = alive_after(p, 3.0)
        w = proc_win(p.pid, name, timeout=1)
        R.check(f'{name} 带文件启动后存活 3 秒并建出窗口', ok and w is not None,
                f'退出码 {rc}' if not ok else ('' if w else '没有窗口'))
        stop(p, log); time.sleep(0.4)

def t_kedit_goto_print(R):
    """kedit 的「跳至行数」与打印：跳转落到输入的那一行；带空格和中文的文件名能完整打印出来。
    ┌─ What : 打开六行的中文文件 → 编辑菜单最后一项「跳至行数」→ 输入 4 → 光标在第四行；
    │        文件菜单「打印」→ 确定 → 沙箱 lpr 桩收到的作业与文件内容逐字节相同
    │  Why  : 「跳至行数」原先是 show() 之后立刻读结果，TQt3 的 show() 不阻塞，定位分支从不执行；
    │        打印原先把文件名 sprintf 进 system("… '%s' &")，并从可预测的临时文件名中转
    │  Who  : kedit（KEdit::doGotoLine、TopLevel::print）
    │  When : 用户选菜单「跳至行数…」或「打印」
    │  Where: kdeutils/kedit/keditcl1.cpp、kedit.cpp；沙箱打印桩 tests/gui/sim.sh 的 print_stubs
    │  How  : 伪代码：写六行文件 → kedit 打开 → 点编辑菜单、Up（绕到最后一项）、回车 → 输入 4、回车 →
    │        焦点回主窗口（不点正文：点击会把光标挪走）→ 行首选到行尾、复制 → 是第四行 →
    │        点文件菜单、按 P（打印）→ 回车确定 → jobs.log 多一条、最新作业的字节 == 文件字节
    └────────────────────────────────────────────────────────────────"""
    d = os.path.join(ROOT, 'kvtreg'); os.makedirs(d, exist_ok=True)
    f = os.path.join(d, 'kedit 中文 文件.txt')
    data = ''.join('第%s行 line%d\n' % (n, i) for i, n in enumerate(('一', '二', '三', '四', '五', '六'), 1))
    open(f, 'w').write(data)
    jobs = os.path.join(ROOT, 'print', 'jobs.log')
    before = open(jobs).read() if os.path.exists(jobs) else ''
    p, log = launch(os.path.join(PREFIX, 'bin', 'kedit'), f, logname='reg_kedit_goto_print.log')
    w = proc_win(p.pid, 'kedit')
    R.check('kedit 打开带空格和中文的文件后建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
    got = ''; printed = False
    if w:
        win, x, y, ww, hh = w
        def others():
            return [v for v in B.sh('xdotool', 'search', '--onlyvisible', '--classname', 'kedit').stdout.split() if v != win]
        B.mv(x + 200, y + 200, 0.15); B.click(); time.sleep(0.2)      # 点进正文
        B.mv(x + 100, y + 14, 0.1); B.click(); time.sleep(0.7)       # 编辑菜单
        B.sh('xdotool', 'key', 'Up', 'Return'); time.sleep(1.2)      # 最后一项：跳至行数
        dl = others()
        if dl:
            B.sh('xdotool', 'windowfocus', '--sync', dl[0]); time.sleep(0.3)
            B.sh('xdotool', 'type', '--delay', '80', '4'); time.sleep(0.2)
            B.sh('xdotool', 'key', 'Return'); time.sleep(1.0)
        B.sh('xdotool', 'windowfocus', '--sync', win); time.sleep(0.3)
        set_clipboard('哨兵'); time.sleep(0.3)
        B.sh('xdotool', 'key', 'Home', 'shift+End'); time.sleep(0.2)
        B.sh('xdotool', 'key', 'ctrl+c'); time.sleep(0.5)
        got = clipboard_text()
        B.mv(x + 60, y + 14, 0.1); B.click(); time.sleep(0.7)        # 文件菜单
        B.sh('xdotool', 'key', 'p'); time.sleep(1.5)                 # 打印(P)
        dl = others()
        if dl:
            B.sh('xdotool', 'windowfocus', '--sync', dl[0]); time.sleep(0.3)
            B.sh('xdotool', 'key', 'Return'); time.sleep(3)
        prn = sorted(glob.glob(os.path.join(ROOT, 'print', '*.prn')), key=os.path.getmtime)
        printed = bool(prn) and open(prn[-1], 'rb').read() == data.encode('utf-8')
    R.check('kedit「跳至行数」输入 4：光标落在第四行', got == '第四行 line4', repr(got))
    R.check('kedit 打印带空格和中文的文件名：lpr 收到的作业与文件内容逐字节相同', printed)
    R.check('打印之后 kedit 仍存活', alive_after(p, 0.5)[0])
    stop(p, log); time.sleep(0.4)

def t_games_quit(R):
    """游戏与玩具的退出：窗口管理器关窗、Ctrl+Q 两条路径都正常结束（不崩、不挂住），退出码为 0。
    ┌─ What : kdegames 的 14 个游戏与 kodo、kworldwatch 各启动一次 → 点一下窗口取得焦点、Alt+F4（kwm 发
    │        关闭请求，等同点关闭按钮）→ 至多 6 秒内退出且退出码为 0；再启动一次发 Ctrl+Q，绑了快捷键的
    │        同样必须正常退出
    │  Why  : 1999 年的写法多在槽里 `delete this`——窗口管理器关窗那条路径不析构、消息返回后还在用已释放的窗口；
    │        本批把这些改成事件循环返回后统一释放，退出路径是最容易崩在最后一步的地方
    │  Who  : kdegames、kdetoys 各程序的主窗口
    │  When : 每次回归
    │  Where: tests/gui/regression.py
    │  How  : 伪代码：对每个程序——启动 → 按进程号等窗口（至多 8 秒）→ 点窗口中央取焦点、Alt+F4 → 等退出 →
    │          记退出码（窗口还在展开、头一次点击没落到窗口上的话按当前几何重取焦点再试一次）→ 再启动 →
    │          发 Ctrl+Q → 2 秒内退出才算「绑了这条路径」→ 记退出码；没退则收掉 → 逐项断言。
    │          不能用 xdotool windowclose：那是直接销毁窗口，不是窗口管理器的关闭请求
    └────────────────────────────────────────────────────────────────"""
    def exit_code_after(p, action, timeout):
        """执行 action 后等进程退出；返回 (是否已退出, 退出码)。被信号杀死的退出码记成 128+信号号"""
        action()
        try:
            p.wait(timeout=timeout)
        except Exception:
            return False, None
        rc = p.returncode
        return True, (rc if rc >= 0 else 128 - rc)
    for name in ('kabalone', 'kasteroids', 'kblackbox1', 'kmahjongg1', 'kmines1', 'konquest1', 'kpat1', 'kpoker',
                 'kreversi1', 'ksame', 'kshisen1', 'ksirtet', 'ksnake', 'ksokoban', 'kodo', 'kworldwatch'):
        for note in ('关窗', 'Ctrl+Q'):
            p, log = launch(os.path.join(PREFIX, 'bin', name), logname=f'reg_quit_{name}.log')
            w = proc_win(p.pid, name, timeout=8)
            if not w:
                stop(p, log); time.sleep(0.3)
                R.check(f'{name}（{note}）：启动后建出窗口', False, f'退出码 {p.poll()}' if p.poll() is not None else '没有窗口')
                continue
            if note == '关窗':
                # 有的程序启动后窗口还会展开（kpat 先是 510×180 再长成整盘）：每试一次都按当前几何重新取焦点，
                # 第一次没关掉（点击落在了旧位置）再试一次；真关不掉的两次都不退
                ended, rc = False, None
                for attempt in range(2):
                    cur = proc_win(p.pid, name, timeout=0)
                    if not cur or p.poll() is not None: break
                    _, x, y, ww, hh = cur
                    B.mv(x + ww // 2, y + hh // 2, 0.1); B.click()      # kwm 只认点击带来的激活
                    ended, rc = exit_code_after(p, lambda: B.sh('xdotool', 'key', 'alt+F4'), 4)
                    if ended: break
                R.check(f'{name} 窗口管理器关窗后正常退出（退出码 0）', ended and rc == 0, f'退出码 {rc}' if ended else '6 秒内没有退出')
            else:
                B.sh('xdotool', 'windowfocus', '--sync', w[0])
                ended, rc = exit_code_after(p, lambda: B.sh('xdotool', 'key', 'ctrl+q'), 2.0)
                if ended:
                    R.check(f'{name} Ctrl+Q 后正常退出（退出码 0）', rc == 0, f'退出码 {rc}')
            if p.poll() is None:
                stop(p, log)
            log.close(); time.sleep(0.3)

def t_help_zh(R):
    """帮助正文按语言打开：中文会话里按 F1 与直接启动帮助浏览器，打开的都是 zh_CN.UTF-8 下的中文页；英文环境照旧。
    ┌─ What : ① kedit 里按 F1 → kdehelp 打开 HTML/zh_CN.UTF-8/kedit/index.html，窗口标题是译过的文档标题；
    │        ② 直接启动 kdehelp → 打开 zh_CN.UTF-8/kdehelp/main.html，标题不是英文的 “Welcome to KDE”；
    │        ③ 英文环境（KDE_LANG=en）下 kedit 按 F1 → 打开 HTML/en/ 下的英文页
    │  Why  : 帮助目录按语言分（HTML/en、HTML/zh_CN.UTF-8…），由 KApplication::invokeHTMLHelp 与帮助浏览器选目录。
    │        帮助浏览器自己的起始页原来写死 default——中文环境里一点帮助先出来的是英文首页；译文页缺失、
    │        语言目录名对不上，也只有在界面上真按一次才发现
    │  Who  : kedit 的「帮助」菜单 / F1、kdehelp 的起始页
    │  When : 中文与英文两种会话语言
    │  Where: kdebase/kdehelp/langpath.h、kdelibs/kdecore/kapp.cpp（invokeHTMLHelp）、kdebase/doc/zh_CN.UTF-8/
    │  How  : 伪代码：记下已有的 kdehelp 进程 → kedit → 取得焦点 → F1 → 等新的 kdehelp 进程 →
    │        它的命令行参数落在 HTML/zh_CN.UTF-8/ 下、窗口标题含汉字且不是英文标题 → 收掉 →
    │        直接启动 kdehelp → 标题不是 “Welcome to KDE” 且含汉字 → 收掉 → KDE_LANG=en 下重做第一步，
    │        命令行参数落在 HTML/en/ 下
    └────────────────────────────────────────────────────────────────"""
    def cmdline(pid):
        try:
            return open('/proc/%d/cmdline' % pid, 'rb').read().replace(b'\0', b' ').decode('utf-8', 'replace')
        except OSError:
            return ''
    def new_kdehelp(before, timeout=10):
        """等 F1 拉起的那个 kdehelp：返回 (pid 或 None, 命令行)"""
        t0 = time.time()
        while time.time() - t0 < timeout:
            for pid in set(procs('kdehelp')) - before:
                c = cmdline(pid)
                if 'HTML' in c:
                    return pid, c
            time.sleep(0.2)
        return None, ''
    def title_of(pid):
        t0 = time.time()
        while time.time() - t0 < 6:
            w = proc_win(pid, 'kdehelp', timeout=0)
            if w:
                time.sleep(0.8)          # 文档读入后窗口标题换成文档标题
                return B.sh('xdotool', 'getwindowname', w[0]).stdout.strip()
            time.sleep(0.2)
        return ''
    def close(pids):
        for pid in pids:
            try: os.kill(pid, signal.SIGTERM)
            except OSError: pass
    kedit = os.path.join(PREFIX, 'bin', 'kedit')

    # ① 中文会话：kedit 的 F1
    before = set(procs('kdehelp'))
    p, log = launch(kedit, logname='reg_help_zh.log')
    w = proc_win(p.pid, 'kedit')
    R.check('前置：kedit 启动并建出窗口', w is not None)
    pid, cmd, title = None, '', ''
    if w:
        win, x, y, ww, hh = w
        B.mv(x + 200, y + 200, 0.15); B.click(); time.sleep(0.2)
        B.sh('xdotool', 'key', 'F1')
        pid, cmd = new_kdehelp(before)
        if pid:
            title = title_of(pid)
    R.check('kedit 按 F1：kdehelp 打开的是 HTML/zh_CN.UTF-8/kedit/index.html', 'HTML/zh_CN.UTF-8/kedit/index.html' in cmd, cmd[-120:])
    R.check('kedit 按 F1：帮助窗口的标题是译过的文档标题（不是 “The KEdit Handbook”）',
            bool(title) and 'The KEdit Handbook' not in title and re.search(r'[㐀-鿿]', title) is not None, title)
    stop(p, log); close([pid] if pid else []); time.sleep(0.5)

    # ② 直接启动 kdehelp：起始页按语言选
    p, log = launch(os.path.join(PREFIX, 'bin', 'kdehelp'), logname='reg_help_zh_main.log')
    alive = alive_after(p, 2.5)[0]
    title = title_of(p.pid) if alive else ''
    R.check('直接启动 kdehelp：起始页是中文页（标题不是 “Welcome to KDE” 且含汉字）',
            alive and 'Welcome to KDE' not in title and re.search(r'[㐀-鿿]', title) is not None, title)
    stop(p, log); time.sleep(0.5)

    # ③ 英文环境：同一个 F1 打开英文页
    before = set(procs('kdehelp'))
    p, log = launch('/usr/bin/env', 'KDE_LANG=en', kedit, logname='reg_help_en.log')
    w = proc_win(p.pid, 'kedit')
    pid, cmd = None, ''
    if w:
        win, x, y, ww, hh = w
        B.mv(x + 200, y + 200, 0.15); B.click(); time.sleep(0.2)
        B.sh('xdotool', 'key', 'F1')
        pid, cmd = new_kdehelp(before)
    R.check('英文环境（KDE_LANG=en）kedit 按 F1：kdehelp 打开的是 HTML/en/ 下的英文页',
            re.search(r'HTML/(en|default)/kedit/index\.html', cmd) is not None, cmd[-120:])
    stop(p, log); close([pid] if pid else []); time.sleep(0.3)

# ─────────────── 第三十二批：对局场景实测（对局中途的操作） ───────────────

class XInput:
    """经 XTEST 直接注入输入事件（仅 :95）。
    ┌─ What : 移动 / 按下 / 松开 / 按键，若干事件攒成一批后一次 flush() 送出；也能按住一个键不放
    │ Why  : 对局里的「落子与下一次按键几乎同时到达」「按住射击键连发子弹的同时转向」这类时序，
    │        xdotool 做不到——它每条命令是一次进程启动（十几毫秒），拖动又被 B.drag 固定的停顿拉开；
    │        快捷键经 XIM（fcitx）转发，比指针事件晚到几百微秒，也只有在这里才能控制到
    │ Who  : 本批的对局场景用例（kabalone / kasteroids）
    │ When : 需要「一批事件原子送达」或「按住不放」时；普通的点击、拖动仍用 B.click / B.drag
    │ Where: 虚拟屏 :95
    │ How  : 伪代码——XOpenDisplay(':95') → XTestFakeMotionEvent / ButtonEvent / KeyEvent 攒批 → XFlush
    │        一次送达；键名 'ctrl+z' 展开成 Control_L 与 z，单字符按 Latin-1 取键符"""
    def __init__(self, display=None):
        import ctypes, ctypes.util
        self.X11 = ctypes.CDLL(ctypes.util.find_library('X11'))
        self.Xtst = ctypes.CDLL(ctypes.util.find_library('Xtst'))
        X11, Xtst = self.X11, self.Xtst
        X11.XOpenDisplay.restype = ctypes.c_void_p
        X11.XOpenDisplay.argtypes = [ctypes.c_char_p]
        X11.XKeysymToKeycode.restype = ctypes.c_ubyte
        X11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        X11.XFlush.argtypes = [ctypes.c_void_p]
        X11.XCloseDisplay.argtypes = [ctypes.c_void_p]
        Xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        Xtst.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        Xtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_ulong]
        self.dpy = X11.XOpenDisplay((display or B.D).encode())
        if not self.dpy:
            raise RuntimeError('XInput: 连不上虚拟屏 %s' % (display or B.D))
        self.sym = dict(space=0x20, Left=0xff51, Up=0xff52, Right=0xff53, Down=0xff54, Return=0xff0d,
                        Escape=0xff1b, F2=0xffbf, Control_L=0xffe3, Shift_L=0xffe1, Alt_L=0xffe9)
        self.mod = dict(ctrl='Control_L', shift='Shift_L', alt='Alt_L')
    def _kc(self, name):
        sym = ord(name.lower()) if len(name) == 1 else self.sym[name]
        return self.X11.XKeysymToKeycode(self.dpy, sym)
    def mv(self, x, y, flush=False):
        self.Xtst.XTestFakeMotionEvent(self.dpy, -1, int(x), int(y), 0)
        if flush: self.flush()
    def down(self, b=1, flush=True):
        self.Xtst.XTestFakeButtonEvent(self.dpy, b, 1, 0)
        if flush: self.flush()
    def up(self, b=1, flush=True):
        self.Xtst.XTestFakeButtonEvent(self.dpy, b, 0, 0)
        if flush: self.flush()
    def kdown(self, spec, flush=True):
        for n in self._names(spec):
            self.Xtst.XTestFakeKeyEvent(self.dpy, self._kc(n), 1, 0)
        if flush: self.flush()
    def kup(self, spec, flush=True):
        for n in reversed(self._names(spec)):
            self.Xtst.XTestFakeKeyEvent(self.dpy, self._kc(n), 0, 0)
        if flush: self.flush()
    def _names(self, spec):
        out = []
        for n in spec.split('+'):
            if n:
                out.append(self.mod.get(n.lower(), n))
        return out
    def key(self, *specs, hold=0.0):
        """按下并松开（可多个组合键，如 key('ctrl+z')、key('F2')）。按下后立即送出，不等松开：
        松开事件晚十几毫秒到达没关系，按下事件却是调用方按毫秒掐着时刻要送到的"""
        for s in specs:
            self.kdown(s)
            time.sleep(max(hold, 0.012))
            self.kup(s)
    def drag(self, x0, y0, x1, y1, flush=True):
        """一步拖动：按下、移到目标、松开（同一批送达，中间不停顿）"""
        self.mv(x0, y0); self.down(flush=False); self.mv(x1, y1); self.up(flush=False)
        if flush: self.flush()
    def flush(self):
        self.X11.XFlush(self.dpy)

def win_geom(win):
    """窗口客户区的绝对几何 (x, y, w, h)——xwininfo 的 Absolute 上角（对话框等不属于主窗口的窗口也用它）"""
    out = B.sh('xwininfo', '-id', str(win)).stdout
    m = re.search(r'Absolute upper-left X:\s+(-?\d+)\s+Absolute upper-left Y:\s+(-?\d+)'
                  r'.*?Width:\s+(\d+).*?Height:\s+(\d+)', out, re.S)
    return tuple(int(v) for v in m.groups()) if m else None

def crop_bytes(tag, x, y, w, h):
    """只截屏幕上的一小块（比整屏截图快十倍），返回它的 RGB 字节；tag 同名文件留在截图目录"""
    path = f'{B.S}/{tag}.png'
    B.sh('import', '-window', 'root', '-crop', f'{w}x{h}+{x}+{y}', '+repage', path)
    return Image.open(path).convert('RGB').tobytes()

def px_diff(a, b, threshold=40):
    """两块同样大小截图里相差超过阈值的像素数"""
    if len(a) != len(b) or len(a) % 3:
        return -1
    n = 0
    for i in range(0, len(a), 3):
        if abs(a[i] - b[i]) + abs(a[i + 1] - b[i + 1]) + abs(a[i + 2] - b[i + 2]) > threshold * 3:
            n += 1
    return n

def colored_px(raw, n=0):
    """一块截图里「有彩色」（三通道极差 > 60）的像素数：灰度的禁用图标为 0，彩色图标 > 0"""
    c = 0
    for i in range(0, len(raw), 3):
        r, g, b = raw[i], raw[i + 1], raw[i + 2]
        if max(r, g, b) - min(r, g, b) > 60:
            c += 1
            if n and c >= n:
                break
    return c

def dark_px(raw):
    """一块截图里接近黑色的像素数（文字为黑色；禁用的菜单项 / 按钮画成灰色，不计入）"""
    return sum(1 for i in range(0, len(raw), 3) if max(raw[i], raw[i + 1], raw[i + 2]) < 70)

def same_raw(a, b, tol=0):
    """两块截图是否相同（允许 tol 个像素相差）"""
    return px_diff(a, b) <= tol

def text_same(a, b, limit=6, thr=120):
    """两块同样大小的截图是不是同一幅画：重画两次，文字抗锯齿边缘的灰度会有出入（提示文字实测最大 64，
    星球名字 96），所以只数相差很大的像素（任一通道相差 > thr），不超过 limit 个就算相同；
    换了字（哪怕只差一个数字「1」→「2」）、边框换了颜色，相差的像素都有十几个以上"""
    n = 0
    for i in range(0, len(a), 3):
        if max(abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]), abs(a[i + 2] - b[i + 2])) > thr:
            n += 1
    return n <= limit

def find_dialog(inst, main_win, timeout=6.0):
    """等 inst 名下除主窗口之外再出现一个可见窗口（消息框 / 对话框），返回它的窗口号"""
    def look():
        for v in B.sh('xdotool', 'search', '--onlyvisible', '--classname', inst).stdout.split():
            if v != main_win:
                return v
        return None
    return B.wait_until(look, timeout=timeout, step=0.1)

def key_now(*keys, t=0.3):
    """焦点已在本用例窗口上时发一组键"""
    B.sh('xdotool', 'key', *keys); time.sleep(t)

def ka_frames():
    """飞船的 32 帧精灵图（ppm 图 + pbm 掩码）的模板点 [(相对热点的 dx, dy, r, g, b)]；各帧的尺寸与热点不同，见下"""
    d = os.path.join(PREFIX, 'share', 'apps', 'kasteroids', 'sprites', 'ship')
    out = []
    for k in range(32):
        im = Image.open(os.path.join(d, f'ship{k}.ppm')).convert('RGB')
        mk = Image.open(os.path.join(d, f'ship{k}.pbm')).convert('L')
        ip, mp = im.load(), mk.load()
        w, h = im.size
        # 每一帧的尺寸与热点（ppm 头里的 # HOTSPOT x y）都不一样：按各自的 hotspot 把像素换算到热点坐标系
        head = open(os.path.join(d, f'ship{k}.ppm'), 'rb').read(40)
        hx, hy = int(head.split(b'HOTSPOT ')[1].split()[0]), int(head.split(b'HOTSPOT ')[1].split()[1])
        pts = [(x - hx, y - hy) + ip[x, y] for y in range(h) for x in range(w) if mp[x, y] > 128]
        out.append(pts)
    return out

def ka_ship(shot, hx, hy, frames):
    """视图里热点 (hx, hy) 处画的是哪一帧飞船：32 帧逐个比对，返回 (最佳帧, 最佳误差, 次佳误差)"""
    px = Image.open(shot).convert('RGB').load()
    errs = []
    for k, pts in enumerate(frames):
        e = 0; n = 0
        for dx, dy, r, g, b in pts[::2]:
            q = px[hx + dx, hy + dy]
            e += abs(q[0] - r) + abs(q[1] - g) + abs(q[2] - b); n += 1
        errs.append((e / float(n), k))
    errs.sort()
    return errs[0][1], errs[0][0], errs[1][0]

def ka_missiles(shot):
    """视图里子弹颜色的像素数（子弹精灵 3×3，亮黄 (248,252,0) 与提示文字的纯黄不同）"""
    im = Image.open(shot).convert('RGB')
    r, g, b = im.split()
    from PIL import ImageChops
    m = ImageChops.multiply(ImageChops.multiply(r.point(lambda v: 255 if v == 248 else 0),
                                                 g.point(lambda v: 255 if v == 252 else 0)),
                            b.point(lambda v: 255 if v == 0 else 0))
    return m.histogram()[255]

def ka_blue(shot):
    """视图里飞船的蓝色像素数（飞船是场上唯一的蓝色物体；石头、碎片、子弹都是灰 / 黄）"""
    im = Image.open(shot).convert('RGB')
    r, g, b = im.split()
    from PIL import ImageChops
    m = ImageChops.multiply(r.point(lambda v: 255 if v < 40 else 0),
                            b.point(lambda v: 255 if v > 90 else 0))
    return m.histogram()[255]

def t_games_scenario_kasteroids(R):
    """kasteroids：按住射击键连发子弹的同时按转向键掉头，随后边推进边连发。
    ┌─ What : 新开局 → 回车放出飞船 → 按住空格（连发）三次抽样都看得到子弹 → 仍按着空格时按住左转向键，
    │        （先按 0.4 秒量出时钟周期，再分几次补足到 16 帧左右）→ 松开空格 → 再按住推进与空格 1.5 秒 →
    │        全程不崩、不挂；结束后飞船仍在、石头仍在动、程序仍响应
    │ Why  : 第三十一批修过「幽灵子弹」（被另一发子弹打中的子弹留在弹链表里，继续参与碰撞查询，
    │        并在空块上触发排序的段错误）、「簇满员时的堆越界」与 -O2 下空链表排序的段错误——
    │        这些路径只在连发、掉头、推进同时发生、场上精灵最多的时候走到；当时只做了编译与冒烟巡检。
    │        掉头的判定不看时序：飞船朝向由 32 帧精灵图模板匹配读出来，按住转向键直到读数到位才松开
    │ Who  : kasteroids（KAsteroidsView::processMissiles / processShip，QwSpriteField 的碰撞查询）
    │ When : 回归电池；需要沙箱会话
    │ Where: 虚拟屏 :95；视图在窗口客户区 (0, 70) 起的 640×480（zh_CN、默认字体下实测）
    │ How  : 伪代码：启动 → 取得焦点 → Ctrl+N → 回车 → 读朝向 f0 → 按住空格抽三次子弹像素
    │        → 按住左键 0.4 秒读朝向（量周期）→ 分几次少按一点补足，转过 14 帧以上才停 → 断言 14..19 帧、匹配误差足够小、仍有子弹
    │        → 松开空格 → 按住上 + 空格 1.5 秒 → 松开 → 存活、蓝色像素仍在、两帧画面不同 → 收掉
    └────────────────────────────────────────────────────────────────"""
    try:
        p, log = launch(os.path.join(PREFIX, 'bin', 'kasteroids'), logname='reg_sc_kasteroids.log')
        w = proc_win(p.pid, 'kasteroids')
        R.check('kasteroids 启动并建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
        if not w:
            stop(p, log); return
        win, x, y, ww, hh = w
        vx, vy = x, y + 70                       # 视图左上（菜单栏 + HUD 行共 70 像素）
        frames = ka_frames()
        X = XInput()
        X.mv(vx + 320, vy + 300); X.down(); X.up()          # 点进视图取得键盘焦点
        time.sleep(0.3)
        X.key('ctrl+n'); time.sleep(0.6)                      # 文件 → 新开局
        crop_bytes('sc_ka', vx, vy, 640, 480)
        im = Image.open(f'{B.S}/sc_ka.png').convert('RGB')
        yellow = sum(n for n, c in im.getcolors(1 << 20) if c == (255, 255, 0))
        R.check('Ctrl+N 新开局：视图里出现「按回车放出飞船」的提示文字', yellow > 50, f'纯黄像素 {yellow}')
        X.key('Return'); time.sleep(0.5)                      # 放出飞船
        crop_bytes('sc_ka', vx, vy, 640, 480)
        f0, e0, e0b = ka_ship(f'{B.S}/sc_ka.png', 320, 240, frames)
        R.check('回车后飞船出现在场地中央、朝向为第 0 帧', e0 < 20 and e0 < e0b - 2 and f0 == 0, f'帧 {f0} 误差 {e0:.1f}/{e0b:.1f}')
        # ① 按住空格连发
        X.kdown('space')
        seen = []
        for i in range(3):
            time.sleep(0.18)
            crop_bytes('sc_ka', vx, vy, 640, 480)
            seen.append(ka_missiles(f'{B.S}/sc_ka.png'))
        R.check('按住射击键期间连发子弹（三次抽样都有子弹在飞）', all(n >= 5 for n in seen), str(seen))
        # ② 仍按着空格时按住左转向键掉头：转向是每个时钟周期 1 帧（逆时针，帧号递减）。先按 0.4 秒量出时钟周期，
        #    再按算出来的时长补足到 16 帧；读朝向只在松开转向键、飞船静止时做（连拍三张取误差最小的一张）
        def read_frame():
            best = None
            for i in range(3):
                crop_bytes('sc_ka', vx + 290, vy + 210, 60, 60)
                fr, e1, e2 = ka_ship(f'{B.S}/sc_ka.png', 30, 30, frames)
                if best is None or e1 < best[1]:
                    best = (fr, e1, e2)
                if e1 < 16:               # 上下相邻两帧的飞船图只差 11°，次佳误差贴得很近，只看最佳误差
                    break
            return best
        X.kdown('Left'); time.sleep(0.4); X.kup('Left'); time.sleep(0.12)
        f1, e_1, _ = read_frame()
        d1 = (f0 - f1) % 32
        period = 0.4 / d1 if 5 <= d1 <= 12 else None
        R.check('按住转向键 0.4 秒飞船转过 5..12 帧（量出时钟周期）', period is not None, f'帧 {f0}→{f1}（{d1} 帧）')
        if period:
            # 分几次补足：每次都少按一点，读到转过 14 帧以上才停（时钟周期有抖动，一步到位容易过头）
            turned = d1; f, e1, e2 = f1, e_1, e_1 + 9
            for attempt in range(4):
                if turned >= 14:
                    break
                need = 16 - turned
                X.kdown('Left'); time.sleep(max(need - (2 if need > 4 else 1), 0.5) * period); X.kup('Left'); time.sleep(0.1)
                f, e1, e2 = read_frame()
                turned = (f0 - f) % 32
            R.check('按住射击的同时按住转向键：飞船掉头（转过 14..19 帧，约 180°）',
                    e1 < 16 and 14 <= turned <= 19, f'帧 {f0}→{f}（转过 {turned}）误差 {e1:.1f}/{e2:.1f}')
            crop_bytes('sc_ka', vx, vy, 640, 480)
            R.check('掉头过程中子弹仍在连发', ka_missiles(f'{B.S}/sc_ka.png') >= 5)
        X.kup('space'); time.sleep(0.3)
        ok, rc = alive_after(p, 1.0)
        R.check('连发 + 掉头之后 kasteroids 仍存活', ok, f'退出码 {rc}' if not ok else '')
        # ③ 边推进边连发（同向连发的前后两发会重叠——「幽灵子弹」那条路径）
        X.kdown('Up'); X.kdown('space'); time.sleep(1.5)
        crop_bytes('sc_ka', vx, vy, 640, 480)
        m3 = ka_missiles(f'{B.S}/sc_ka.png')
        X.kup('Up'); X.kup('space')
        time.sleep(0.3)
        crop_bytes('sc_ka2', vx, vy, 640, 480)
        ok, rc = alive_after(p, 1.0)
        R.check('推进连发 1.5 秒期间有子弹在飞', m3 >= 5, str(m3))
        R.check('推进连发之后 kasteroids 仍存活', ok, f'退出码 {rc}' if not ok else '')
        R.check('推进连发之后飞船仍在场上（蓝色像素）', ka_blue(f'{B.S}/sc_ka2.png') >= 100)
        time.sleep(0.4)
        a = crop_bytes('sc_ka3', vx, vy, 640, 480)
        R.check('对局仍在进行（相隔 0.4 秒的两帧画面不同）', px_diff(a, crop_bytes('sc_ka4', vx, vy, 640, 480)) > 50)
        txt = read(os.path.join(LOG, 'reg_sc_kasteroids.log'))
        R.check('kasteroids 的 stderr 里没有崩溃或断言信息', not re.search(r'Segmentation|Aborted|Assertion|assert', txt), txt[-150:])
    finally:
        stop(p, log); time.sleep(0.3)

# ──────────────────────────── kabalone ────────────────────────────

def ab_blobs(path, kind):
    """kabalone 棋盘截图（恰好是棋盘区域）里某一色棋子的像素质心 [(x, y, 大小)]，坐标相对截图左上；
    纯 PIL、不依赖 numpy。黄子取球面亮部 (r>170, g>150, b<110)，红子取球面 (r>150, g<90, b<90)
    （高亮用的橙、绿两色都不落在里面）；隔行隔列采样后按连通性聚块"""
    im = Image.open(path).convert('RGB')
    px = im.load(); w, h = im.size
    pts = set()
    for yy in range(0, h, 2):
        for xx in range(0, w, 2):
            r, g, b = px[xx, yy]
            if (kind == 'Y' and r > 170 and g > 150 and b < 110) or (kind == 'R' and r > 150 and g < 90 and b < 90):
                pts.add((xx // 2, yy // 2))
    out = []
    while pts:
        q = pts.pop(); stack = [q]; comp = [q]
        while stack:
            cx, cy = stack.pop()
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (cx + dx, cy + dy)
                    if n in pts:
                        pts.remove(n); stack.append(n); comp.append(n)
        if len(comp) > 25:
            out.append((sum(c[0] for c in comp) * 2 / len(comp), sum(c[1] for c in comp) * 2 / len(comp), len(comp)))
    return out

def ab_calib(path):
    """用开局时黄方 14 个棋子的已知阵型拟合棋盘坐标：X = cx + k·(2i−j)，Y = cy + m·j；
    返回 P(i, j) → 相对截图左上的像素（取整）；黄子不是 14 个或残差过大时返回 None。
    阵型（i 为列、j 为行）：j=2 行 i=0..2，j=3 行 i=−1..4，j=4 行 i=0..4；电脑执红先走，黄方阵型在用户走子前不变"""
    Y = sorted(ab_blobs(path, 'Y'), key=lambda t: t[1])
    if len(Y) != 14:
        return None
    rows = []
    for t in Y:
        if rows and abs(t[1] - rows[-1][0][1]) < 14: rows[-1].append(t)
        else: rows.append([t])
    if [len(r) for r in rows] != [3, 6, 5]:
        return None
    def fit(ts, vs):
        n = len(ts); st = sum(ts); stt = sum(t * t for t in ts); sy = sum(vs); sty = sum(t * v for t, v in zip(ts, vs))
        d = n * stt - st * st
        b = (n * sty - st * sy) / d
        return (sy - b * st) / n, b
    tx, ty, vx, vy = [], [], [], []
    for r in rows:
        j = {3: 2, 6: 3, 5: 4}[len(r)]
        i0 = {3: 0, 6: -1, 5: 0}[len(r)]
        r.sort(key=lambda t: t[0])
        for i, t in zip(range(i0, i0 + len(r)), r):
            tx.append(2 * i - j); vx.append(t[0]); ty.append(j); vy.append(t[1])
    cx, k = fit(tx, vx); cy, m = fit(ty, vy)
    if max(abs(cx + k * a - v) + abs(cy + m * c - w) for a, v, c, w in zip(tx, vx, ty, vy)) > 3:
        return None
    return lambda i, j: (round(cx + k * (2 * i - j)), round(cy + m * j))

def ab_setup(p):
    """启动后的公共准备：窗口放大到 420×600、取得焦点、切到「挑战赛」等级；
    返回 (窗口客户区 x, y, 棋盘截图原点 ox, oy, XInput)"""
    win, x, y, ww, hh = proc_win(p.pid, 'kabalone', timeout=0)
    B.sh('xdotool', 'windowsize', win, '420', '600'); time.sleep(0.6)
    _, x, y, ww, hh = proc_win(p.pid, 'kabalone', timeout=0)
    B.sh('xdotool', 'windowfocus', '--sync', win)
    # 选项 → 等级 → 挑战赛：搜索让出事件循环的层更多（「简单」等级的搜索全程不让出）。
    # 菜单项坐标是客户区左上角起的偏移（zh_CN、默认字体下实测）
    B.mv(x + 93, y + 20, 0.1); B.click(t=0.5)
    B.mv(x + 115, y + 50, 0.9); B.mv(x + 216, y + 151, 0.2); B.click(t=0.5)
    return x, y, x, y + 60, XInput()

def ab_yellows(path):
    return sorted((round(a), round(b)) for a, b, s in ab_blobs(path, 'Y'))

def ab_reds(path):
    return sorted((round(a), round(b)) for a, b, s in ab_blobs(path, 'R'))

def ab_status(x, y, tag):
    return crop_bytes(tag, x, y + 576, 420, 24)

def t_games_scenario_kabalone(R):
    """kabalone：电脑思考（取着）期间点「悔棋」。
    ┌─ What : 用户走完第二步、松开鼠标后约 1 毫秒按下 Ctrl+Z（这时电脑刚开始为它的第三手取着：搜索会让出事件循环）→
    │        悔棋被登记、搜索立即收束 → 悔回一个回合（撤掉电脑的上一手与用户的第二步）→ 电脑重新走一手 →
    │        轮到用户：状态栏回到「移动 2 · 黄色 - 轮到你了！」，红黄仍各 14 子，用户的第一步还在、第二步已撤回；
    │        用户接着再走一步照常被接受、电脑照常应着
    │ Why  : 原实现把悔棋推迟到搜索返回之后执行，却不看悔回之后轮到谁，一律进入「等用户走棋」——着法表是
    │        电脑一方的：状态栏写着「我正在思考…」，实际停下来等用户替电脑走子，用户拖自己的棋子没有反应。
    │        电脑取着只有几毫秒，人手点不进这个时间窗，只能靠机器注入；按下的时刻用「命中 / 没命中」的
    │        可观察结果来判定，没命中就换个间隔重来，不赌固定时序
    │ Who  : kabalone（AbTop::playGame 电脑取着分支、AbTop::takeBack、Board::bestMove 的让出点）
    │ When : 回归电池；需要沙箱会话
    │ Where: 虚拟屏 :95；窗口放大到 420×600，棋盘坐标由开局阵型标定（见 ab_calib）
    │ How  : 伪代码：对间隔 1.0 / 1.5 / 0.7 / 2.0 毫秒各试一次——F2 → 等电脑第一手走完 → 标定 →
    │        用户第一步 → 等电脑第二手 → 记下状态栏与黄子位置 → 用户第二步，松开后隔指定间隔发 Ctrl+Z →
    │        等 3 秒 → 状态栏与黄子位置都回到记下的样子即命中 → 命中后断言子数、状态、局面，再走一步验证对局继续
    └────────────────────────────────────────────────────────────────"""
    p, log = launch(os.path.join(PREFIX, 'bin', 'kabalone'), logname='reg_sc_kabalone.log')
    try:
        w = proc_win(p.pid, 'kabalone')
        R.check('kabalone 启动并建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
        if not w:
            return
        x, y, ox, oy, X = ab_setup(p)
        crop = (ox, oy, 420, 514)
        hit = False
        notes = []
        for gap in (0.001, 0.0015, 0.0007, 0.002):
            X.key('F2'); time.sleep(2.8)
            crop_bytes('sc_ab', *crop)
            P0 = ab_calib(f'{B.S}/sc_ab.png')
            if not P0:
                notes.append('标定失败'); continue
            P = lambda i, j, P0 = P0: (P0(i, j)[0] + ox, P0(i, j)[1] + oy)
            X.drag(*P(2, 2), *P(3, 2)); time.sleep(2.8)             # 用户第一步
            crop_bytes('sc_ab', *crop)
            ref2 = ab_status(x, y, 'sc_ab_st')
            y0 = ab_yellows(f'{B.S}/sc_ab.png')
            X.drag(*P(1, 2), *P(2, 2))                              # 用户第二步
            time.sleep(gap)
            X.key('ctrl+z')                                        # 电脑刚开始取着时按悔棋
            time.sleep(3.2)
            s = ab_status(x, y, 'sc_ab_st2')
            crop_bytes('sc_ab', *crop)
            y1 = ab_yellows(f'{B.S}/sc_ab.png')
            if text_same(s, ref2) and y1 == y0:
                hit = True; break
            notes.append(f'间隔 {gap * 1000:.1f} 毫秒未命中')
        R.check('电脑取着期间按下悔棋（四种间隔里至少一次落进取着的时间窗）', hit, '；'.join(notes))
        ok, rc = alive_after(p, 0.5)
        R.check('电脑取着期间悔棋之后 kabalone 仍存活', ok, f'退出码 {rc}' if not ok else '')
        if hit:
            nR = len(ab_blobs(f'{B.S}/sc_ab.png', 'R'))
            R.check('悔棋之后局面一致：红黄各 14 子', (len(y1), nR) == (14, 14), f'黄 {len(y1)} 红 {nR}')
            R.check('状态栏回到「移动 2 · 黄色 - 轮到你了！」（电脑重新走了一手，轮到用户）', text_same(s, ref2))
            R.check('用户的第二步被撤回、第一步还在（黄子位置与走第二步之前相同）', y1 == y0)
            X.drag(*P(1, 2), *P(2, 2))
            B.wait_until(lambda: not text_same(ab_status(x, y, 'sc_ab_st3'), ref2) or p.poll() is not None, timeout=6)
            time.sleep(2.5)
            s2 = ab_status(x, y, 'sc_ab_st4')
            crop_bytes('sc_ab', *crop)
            y2 = ab_yellows(f'{B.S}/sc_ab.png')
            nR2 = len(ab_blobs(f'{B.S}/sc_ab.png', 'R'))
            R.check('之后用户照常能走子：电脑应着后状态栏前进、黄子走到了新格、子数不变',
                    p.poll() is None and not text_same(s2, ref2) and y2 != y0 and (len(y2), nR2) == (14, 14),
                    f'黄 {len(y2)} 红 {nR2}')
        txt = read(os.path.join(LOG, 'reg_sc_kabalone.log'))
        R.check('kabalone 的 stderr 里没有崩溃或断言信息', not re.search(r'Segmentation|Aborted|Assertion|assert', txt), txt[-150:])
    finally:
        stop(p, log); time.sleep(0.3)

def t_games_scenario_kabalone_drag(R):
    """kabalone：按住棋子拖到一半时按 Ctrl+Z（悔棋落在手里还没放下的拖动上）。
    ┌─ What : 用户走完第一步、电脑应着之后（此时「悔棋」可用），按住刚走过的那枚黄子、拖到目标格再拖回原位
    │        （棋盘上留着拖动高亮）不松手 → Ctrl+Z 悔回一个回合 → 把鼠标移到目标格松开 → 这一下松开不得产生
    │        任何着法；黄子回到开局阵型、红黄各 14 子、状态栏回到「移动 2 · 黄色 - 轮到你了！」；
    │        随后用户重新走子照常被接受、电脑照常应着
    │ Why  : 悔回是对「棋盘处于正常状态」做的，拖动高亮改过棋盘数组：不先还原，等用户松开鼠标时
    │        showStart / showMove 按当前的行棋方把格子写回去——原位与目标格各留一枚棋子（子数凭空多一枚），
    │        或者被拖的黄子被写成红子。退出取着模式时先还原高亮（BoardWidget::choseMove(0)）即可避免
    │ Who  : kabalone（AbTop::takeBack、BoardWidget::choseMove / mouseReleaseEvent）
    │ When : 回归电池；需要沙箱会话
    │ Where: 虚拟屏 :95；窗口放大到 420×600，棋盘坐标由开局阵型标定（见 ab_calib）
    │ How  : 伪代码：F2 → 等电脑第一手 → 标定 → 用户走第一步 (2,2)→(3,2)，等电脑应着（此时存有两手棋，
    │        「悔棋」才可用）→ 记下状态栏与黄子阵型 → 按住 (3,2) 拖到 (4,2) 再拖回 → Ctrl+Z → 移到 (4,2) 松开 →
    │        断言子数、状态栏（「移动 2」）、黄子阵型（第一步已撤回）→ 再走第一步 → 电脑应着（红子换了位置）
    └────────────────────────────────────────────────────────────────"""
    p, log = launch(os.path.join(PREFIX, 'bin', 'kabalone'), logname='reg_sc_kabalone_drag.log')
    try:
        w = proc_win(p.pid, 'kabalone')
        R.check('kabalone 启动并建出窗口（拖动中悔棋）', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
        if not w:
            return
        x, y, ox, oy, X = ab_setup(p)
        crop = (ox, oy, 420, 514)
        def after_first_move():
            """F2 → 等电脑第一手 → 标定 → 用户第一步 (2,2)→(3,2) → 等电脑应着；返回换算到屏幕坐标的 P"""
            X.key('F2'); time.sleep(2.8)
            crop_bytes('sc_abd', *crop)
            P0 = ab_calib(f'{B.S}/sc_abd.png')
            if not P0:
                return None
            P = lambda i, j, P0 = P0: (P0(i, j)[0] + ox, P0(i, j)[1] + oy)
            X.drag(*P(2, 2), *P(3, 2)); time.sleep(2.8)
            return P
        P = after_first_move()
        y_start = None
        if P:
            X.key('F2')                                              # 上面只为标定走了一遍；正式流程从这里重新开局
            time.sleep(2.8)
            crop_bytes('sc_abd', *crop)
            y_start = ab_yellows(f'{B.S}/sc_abd.png')               # 开局黄子阵型（用户还没走）
            X.drag(*P(2, 2), *P(3, 2)); time.sleep(2.8)
        R.check('开局阵型标定成功（黄方 14 子）', P is not None)
        if P:
            crop_bytes('sc_abd', *crop)
            y_init = ab_yellows(f'{B.S}/sc_abd.png')                # 第一步已走：(3,2) 有子、(2,2) 空
            ref2 = ab_status(x, y, 'sc_abd_st')                     # 「移动 2 · 黄色 - 轮到你了！」
            X.mv(*P(3, 2)); X.down(flush=False); X.mv(*P(4, 2)); X.mv(*P(3, 2)); X.flush()   # 按住 (3,2) 拖出去再拖回
            time.sleep(0.3)
            key_now('ctrl+z', t=0.6)                                                          # 手里还按着棋子
            X.mv(*P(4, 2)); X.up(); time.sleep(2.2)                                           # 在目标格松开，等电脑重新应着的动画走完
            s = ab_status(x, y, 'sc_abd_st2')
            crop_bytes('sc_abd', *crop)
            y1 = ab_yellows(f'{B.S}/sc_abd.png')
            r1 = ab_reds(f'{B.S}/sc_abd.png')
            nR = len(r1)
            ok, rc = alive_after(p, 0.5)
            R.check('按住棋子时悔棋、之后松开：kabalone 仍存活', ok, f'退出码 {rc}' if not ok else '')
            R.check('手里的拖动作废后松开不产生着法：红黄各 14 子', (len(y1), nR) == (14, 14), f'黄 {len(y1)} 红 {nR}')
            R.check('悔回的是用户的第一步与电脑的上一手：黄子回到开局阵型、状态栏仍是「移动 2 · 黄色 - 轮到你了！」',
                    y1 == y_start and text_same(s, ref2))
            # 用户重新走第一步：被接受，电脑应着（这时它的第二手仍是随机走子，状态栏文字不变，看红子的位置变没变）
            X.drag(*P(2, 2), *P(3, 2))
            time.sleep(3.0)
            s2 = ab_status(x, y, 'sc_abd_st3')
            crop_bytes('sc_abd', *crop)
            y2 = ab_yellows(f'{B.S}/sc_abd.png')
            r2 = ab_reds(f'{B.S}/sc_abd.png')
            R.check('之后用户重新走第一步照常被接受、电脑应着（黄子走到 (3,2)、红子换了位置、子数不变）',
                    p.poll() is None and text_same(s2, ref2) and y2 == y_init and r2 != r1 and (len(y2), len(r2)) == (14, 14),
                    f'黄 {len(y2)} 红 {len(r2)}')
        txt = read(os.path.join(LOG, 'reg_sc_kabalone_drag.log'))
        R.check('kabalone 的 stderr 里没有崩溃或断言信息', not re.search(r'Segmentation|Aborted|Assertion|assert', txt), txt[-150:])
    finally:
        stop(p, log); time.sleep(0.3)

# ──────────────────────────── kreversi ────────────────────────────

def rev_grid(path):
    """kreversi 棋盘截图（322×322，棋盘部件左上起）读成 8×8：'B' 用户（蓝）、'R' 电脑（红）、None 空。
    红子 (r>120, g<70, b<70)、蓝子 (b>120, r<70, g<70)，每格取中间 24×24 采样"""
    im = Image.open(path).convert('RGB'); px = im.load()
    g = [[None] * 8 for _ in range(8)]
    for r in range(8):
        for c in range(8):
            red = blue = 0
            for yy in range(2 + r * 40 + 8, 2 + r * 40 + 32, 3):
                for xx in range(2 + c * 40 + 8, 2 + c * 40 + 32, 3):
                    p = px[xx, yy]
                    if p[0] > 120 and p[1] < 70 and p[2] < 70: red += 1
                    elif p[2] > 120 and p[0] < 70 and p[1] < 70: blue += 1
            if red > 4: g[r][c] = 'R'
            elif blue > 4: g[r][c] = 'B'
    return g

def rev_legal(g, who):
    """黑白棋规则：who 在 g 上的合法着法 [(行, 列)]——沿八个方向夹住对方棋子"""
    opp = 'R' if who == 'B' else 'B'
    out = []
    for r in range(8):
        for c in range(8):
            if g[r][c]:
                continue
            ok = False
            for dr in (-1, 0, 1):
                for dc in (-1, 0, 1):
                    if dr == dc == 0:
                        continue
                    rr, cc, n = r + dr, c + dc, 0
                    while 0 <= rr < 8 and 0 <= cc < 8 and g[rr][cc] == opp:
                        rr += dr; cc += dc; n += 1
                    if n and 0 <= rr < 8 and 0 <= cc < 8 and g[rr][cc] == who:
                        ok = True
            if ok:
                out.append((r, c))
    return out

def rev_chips(g):
    return sum(1 for row in g for c in row if c)

def rev_replay(moves):
    """按存档里的着法（(x, y, 颜色)，1 起的坐标；2 = 用户 / 蓝，1 = 电脑 / 红）从头摆出局面，格式同 rev_grid"""
    g = [[None] * 8 for _ in range(8)]
    g[3][3] = g[4][4] = 'R'; g[3][4] = g[4][3] = 'B'
    for (x, y, pl) in moves:
        who = 'B' if pl == 2 else 'R'
        opp = 'R' if who == 'B' else 'B'
        r, c = y - 1, x - 1
        for dr in (-1, 0, 1):
            for dc in (-1, 0, 1):
                if dr == dc == 0:
                    continue
                rr, cc, line = r + dr, c + dc, []
                while 0 <= rr < 8 and 0 <= cc < 8 and g[rr][cc] == opp:
                    line.append((rr, cc)); rr += dr; cc += dc
                if line and 0 <= rr < 8 and 0 <= cc < 8 and g[rr][cc] == who:
                    for (qr, qc) in line:
                        g[qr][qc] = who
        g[r][c] = who
    return g

def t_games_scenario_kreversi(R):
    """kreversi：电脑思考期间的存档、读档、停止思考与退出。
    ┌─ What : ① 用户落子后紧接着按 Ctrl+S（按键排在自己翻子动画后面，等电脑开始思考、搜索让出事件循环时才被处理）：
    │        「游戏已保存」对话框弹出时「停止思考」按钮是可用的（电脑确实在思考）；关掉框后电脑重新搜索并应着；
    │        退出后配置文件里这次存档记下的状态是「思考中」
    │        ② 再落一子后紧接着 Ctrl+L：stderr 多一行「思考期间局面被替换」；随后逐帧读棋盘，其中有一帧正好是
    │        存档里那几步走出来的局面（刚走的这一步被撤掉）；电脑接着在这上面应着，之后轮到用户
    │        ③ 再落一子后紧接着 Esc（停止思考）：搜索作废、电脑没走子、状态栏是「红方的回合」；游戏菜单里「继续」可用，
    │        点它电脑接着走子
    │        ④ 再落一子后紧接着 Ctrl+Q：正常退出、退出码 0
    │ Why  : 第三十一批修过读档不校验致越界、思考中存读档（搜索还压在调用栈上时局面被整个换掉）、「停止思考」之后
    │        「继续」再也点不亮、退出时删掉正在搜索的窗口；这些路径只在电脑思考期间操作才走到，当时只做了编译与冒烟巡检。
    │        搜索历时只有几十毫秒，靠人手点不进这个时间窗；把按键排在翻子动画（至少 260 毫秒）后面是确定性的
    │ Who  : kreversi（App::processEvent 的 ID_FSAVE / ID_FLOAD / ID_GSTOP / ID_GCONTINUE / ID_FQUIT，Board 的搜索返回处）
    │ When : 回归电池；需要沙箱会话
    │ Where: 虚拟屏 :95；配置是沙箱 HOME 的 .kde/share/config/kreversirc（用例前清掉、结束后恢复原样）
    │ How  : 伪代码：启动 → 七级 → 落第一子、等电脑应着 → 落第二子 + Ctrl+S → 等对话框、查停止按钮 → 回车关框 →
    │        等电脑应着 → 落第三子 + Ctrl+L，逐帧记棋盘 → 等电脑应着 → 落子 + Esc → 查棋子数与状态栏 → 菜单「继续」→
    │        等电脑应着 → 落子 + Ctrl+Q → 等退出 → 读配置：State=2；按存档里的着法重摆局面，逐帧记录里有一帧与它相同
    └────────────────────────────────────────────────────────────────"""
    home = os.environ.get('K1T_HOME') or os.path.join(ROOT, 'home')
    rc_path = os.path.join(home, '.kde', 'share', 'config', 'kreversirc')
    bak = rc_path + '.k1reg.bak'
    had = os.path.exists(rc_path)
    if had:
        shutil.copy2(rc_path, bak); os.unlink(rc_path)
    logname = 'reg_sc_kreversi.log'
    frames = []                                      # 读档之后逐帧读到的棋盘
    exited = False
    p, log = launch(os.path.join(PREFIX, 'bin', 'kreversi1'), logname=logname)
    try:
        w = proc_win(p.pid, 'kreversi')
        R.check('kreversi 启动并建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
        if not w:
            return
        win, x, y, ww, hh = w
        bx, by = x, y + 58                               # 棋盘部件左上（菜单栏 + 工具栏共 58 像素）
        cell = lambda c, r: (bx + 22 + 40 * c, by + 22 + 40 * r)
        B.sh('xdotool', 'windowfocus', '--sync', win)
        key_now('ctrl+7', t=0.4)                         # 七级（内部强度 8）：搜索最长
        grid = lambda tag='sc_rev': rev_grid(f'{B.S}/{tag}.png') if crop_bytes(tag, bx, by, 322, 322) else None
        stop_on = lambda: colored_px(crop_bytes('sc_rev_stop', x + 16, y + 34, 30, 26)) >= 20
        turn = lambda tag: crop_bytes(tag, x + 2, y + 384, 120, 20)
        deferred = lambda: read(os.path.join(LOG, logname)).count('局面在电脑思考期间被替换')
        settled = lambda n: B.wait_until(lambda: rev_chips(grid('sc_rev_g')) >= n and not stop_on(), timeout=15)
        R.check('开局：四子居中、「停止思考」按钮不可用', rev_chips(grid()) == 4 and not stop_on())
        # 第一手：正常等电脑应着
        B.mv(*cell(2, 3), 0.1); B.click()
        settled(6)
        ref_turn = turn('sc_rev_turn')
        R.check('第一手之后电脑应着（场上 6 子）、状态栏「蓝方的回合」', rev_chips(grid()) == 6 and not stop_on() and rev_legal(grid(), 'B'))
        # ① 第二手 + Ctrl+S：存档发生在电脑思考期间
        mv = rev_legal(grid(), 'B')
        B.mv(*cell(mv[0][1], mv[0][0]), 0.1); B.click(t=0.05)
        key_now('ctrl+s', t=0.3)
        dlg = find_dialog('kreversi', win, timeout=6)
        R.check('落子后紧接着 Ctrl+S：「游戏已保存」对话框出现', dlg is not None, '')
        if dlg:
            R.check('对话框出现时「停止思考」按钮可用——存档确实发生在电脑思考期间', stop_on())
            B.sh('xdotool', 'windowfocus', '--sync', dlg); key_now('Return', t=0.4)
            R.check('回车关掉对话框', B.wait_until(lambda: find_dialog('kreversi', win, timeout=0) is None, timeout=4))
        B.sh('xdotool', 'windowfocus', '--sync', win)
        settled(8)
        n1 = deferred()
        R.check('存档打断的搜索重新来过：电脑应着后场上 8 子', rev_chips(grid()) == 8 and rev_legal(grid(), 'B'))
        R.check('stderr 里有「局面在电脑思考期间被替换」的诊断（存档一次）', n1 == 1, f'{n1} 行')
        # ② 第三手 + Ctrl+L：读档发生在电脑思考期间，局面先回到存档时的样子，电脑再在这上面重新应着
        mv = rev_legal(grid(), 'B')
        B.mv(*cell(mv[0][1], mv[0][0]), 0.1); B.click(t=0.05)
        key_now('ctrl+l', t=0.05)
        t0 = time.time()
        while time.time() - t0 < 2.5:
            frames.append(grid('sc_rev_g'))            # 每帧约 45 毫秒
            time.sleep(0.03)
        settled(8)
        n2 = deferred()
        R.check('落子后紧接着 Ctrl+L：stderr 的诊断多了一行（读档发生在电脑思考期间）', n2 == n1 + 1, f'{n2} 行')
        R.check('读档并重新应着之后：场上 8 子、状态栏「蓝方的回合」、停止按钮不可用',
                rev_chips(grid()) == 8 and text_same(turn('sc_rev_turn2'), ref_turn) and not stop_on())
        # ③ 第四手 + Esc：停止思考 → 菜单「继续」
        mv = rev_legal(grid(), 'B')
        B.mv(*cell(mv[0][1], mv[0][0]), 0.1); B.click(t=0.05)
        key_now('Escape', t=0.3)
        time.sleep(1.5)
        g3 = grid()
        R.check('落子后紧接着 Esc（停止思考）：搜索作废，场上只有用户刚走的这一步（9 子）、停止按钮不可用',
                rev_chips(g3) == 9 and not stop_on(), f'{rev_chips(g3)} 子')
        R.check('状态栏变成「红方的回合」（轮到电脑、它在等「继续」）', not text_same(turn('sc_rev_turn3'), ref_turn))
        B.mv(x + 101, y + 20, 0.1); B.click(t=0.7)                       # 游戏(G)
        cont = crop_bytes('sc_rev_cont', x + 76, y + 104, 120, 28)
        R.check('游戏菜单里「继续」可用（文字是黑色，禁用时是灰色）', dark_px(cont) >= 20, f'深色像素 {dark_px(cont)}')
        B.mv(x + 120, y + 116, 0.2); B.click(t=0.5)                       # 继续
        settled(10)
        R.check('点「继续」后电脑接着走子（场上 10 子以上）', rev_chips(grid()) >= 10 and not stop_on())
        ok, rc = alive_after(p, 0.5)
        R.check('存读档、停止与继续之后 kreversi 仍存活', ok, f'退出码 {rc}' if not ok else '')
        # ④ 落子 + Ctrl+Q：思考中退出
        mv = rev_legal(grid(), 'B')
        B.mv(*cell(mv[0][1], mv[0][0]), 0.1); B.click(t=0.05)
        key_now('ctrl+q', t=0.2)
        try:
            p.wait(timeout=10); qrc = p.returncode if p.returncode >= 0 else 128 - p.returncode
        except Exception:
            qrc = None
        exited = qrc is not None
        R.check('落子后紧接着 Ctrl+Q（电脑思考中退出）：正常退出、退出码 0', qrc == 0, f'退出码 {qrc}')
        log.flush()
        txt = read(os.path.join(LOG, logname))
        R.check('kreversi 的 stderr 里没有崩溃或断言信息', not re.search(r'Segmentation|Aborted|Assertion|assert', txt), txt[-150:])
    finally:
        stop(p, log); time.sleep(0.5)
        cfg = read(rc_path)
        grp = re.search(r'\[Savegame\](.*?)(?:\n\[|\Z)', cfg, re.S)
        body = grp.group(1) if grp else ''
        state = re.search(r'^State=(-?\d+)', body, re.M)
        moves = re.findall(r'^Move_(\d+)=(-?\d+) (-?\d+) (-?\d+)', body, re.M)
        nmoves = re.search(r'^NumberOfMoves=(\d+)', body, re.M)
        R.check('配置里的存档：State=2（思考中存下的）、三步着法（用户两手、电脑一手）',
                exited and state is not None and state.group(1) == '2' and nmoves is not None and nmoves.group(1) == '3'
                and sorted(int(m[0]) for m in moves) == [1, 2, 3], cfg[-200:].replace('\n', ' | '))
        if len(moves) == 3:
            want = rev_replay([(int(m[1]), int(m[2]), int(m[3])) for m in sorted(moves, key=lambda m: int(m[0]))])
            seen = any(fr == want for fr in frames if fr is not None)
            R.check('读档之后有一帧棋盘正好是存档里那三步走出来的局面（刚走的第三步被撤掉了）', seen,
                    f'记录了 {len(frames)} 帧')
        if had:
            shutil.move(bak, rc_path)
        elif os.path.exists(rc_path):
            os.unlink(rc_path)

# ──────────────────────────── kpoker ────────────────────────────

def kp_faceup(path):
    """kpoker 的五张牌各是否牌面朝上：牌面有大片纯白 (255,255,255)，牌背（风景图）没有。
    path 是 (视图左上) 起的 420×220 截图；第 w 张牌的图在 (12 + 82w, 19) 起的 70×94 里"""
    im = Image.open(path).convert('RGB')
    out = []
    for w in range(5):
        box = im.crop((12 + 82 * w, 22, 80 + 82 * w, 108))
        out.append(sum(n for n, c in box.getcolors(1 << 16) if c == (255, 255, 255)) > 300)
    return out

def t_games_scenario_kpoker(R):
    """kpoker：发牌动画还没结束时按 F2（新开一局）。
    ┌─ What : ① 点「开牌」0.75 秒后（发到第 2、3 张）按 F2 → 牌全部回到背面、现金回到 $100、「上一手」回到「无」、
    │        开牌按钮恢复可用，再等 1.5 秒也没有牌被继续发出来（挂着的发牌定时器真的停了）；
    │        ② 接着重新开牌：整手发完、出现「在牌上单击以保留它」；按住一张牌再开牌：流牌发完、这一局结算
    │           （「上一手」仍是「无」时现金是 $95，成了牌型时「上一手」与现金都变），程序存活；
    │        ③ 第二轮流牌进行到一半再按 F2：同样回到开局的样子，按住的标记消失；再开牌照常发完
    │ Why  : F2「新开局」可以在发牌动画进行中触发：原实现只重置牌面与状态位、不停定时器，挂着的发牌事件接着把
    │        清空后的空牌一张张「发」完、把状态置成「点击按牌」，新的一局停在没有牌的半路上，再按「开牌」不扣钱
    │        就白得一手牌的评判；赢了之后的闪烁与波浪动画同理空转。第三十一批修过，当时只做了编译与冒烟巡检
    │ Who  : kpoker（kpok::initPoker / drawClick / drawCardsEvent）
    │ When : 回归电池；需要沙箱会话
    │ Where: 虚拟屏 :95；视图在窗口客户区 (0, 32) 起的 420×220（zh_CN、默认字体下实测）
    │ How  : 伪代码：启动 → 开牌 → 0.75 秒后读牌面（1..3 张朝上、按钮禁用）→ F2 → 读牌面、现金、「上一手」、按钮 →
    │        等 1.5 秒再读牌面 → 开牌等五张朝上 → 按住第 0 张 → 开牌等结算 → 按住第 0 张、开牌 0.45 秒后 F2 →
    │        读牌面与「保留」标记 → 开牌等五张
    └────────────────────────────────────────────────────────────────"""
    p, log = launch(os.path.join(PREFIX, 'bin', 'kpoker'), logname='reg_sc_kpoker.log')
    try:
        w = proc_win(p.pid, 'kpoker')
        R.check('kpoker 启动并建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
        if not w:
            return
        win, x, y, ww, hh = w
        vx, vy = x, y + 32
        B.sh('xdotool', 'windowfocus', '--sync', win)
        draw = (vx + 210, vy + 196)                       # 「开牌！」按钮
        card = lambda i: (vx + 10 + 82 * i + 37, vy + 15 + 49)
        view = lambda tag='sc_kp': crop_bytes(tag, vx, vy, 420, 220)
        faceup = lambda: sum(kp_faceup(f'{B.S}/sc_kp.png'))
        cash = lambda tag='sc_kp_cash': crop_bytes(tag, vx + 8, vy + 184, 146, 24)
        hand = lambda tag='sc_kp_hand': crop_bytes(tag, vx + 264, vy + 184, 144, 24)
        btn = lambda tag='sc_kp_btn': dark_px(crop_bytes(tag, vx + 176, vy + 184, 68, 26))
        hold = lambda tag='sc_kp_hold': dark_px(crop_bytes(tag, vx + 14, vy + 2, 62, 16))
        cth = lambda tag='sc_kp_cth': dark_px(crop_bytes(tag, vx + 100, vy + 118, 240, 26))
        view(); ref100 = cash(); ref_none = hand()
        R.check('开局：五张牌背面、开牌按钮可用（按钮上的字是黑色）', faceup() == 0 and btn() >= 100, f'按钮深色像素 {btn()}')
        # ① 发牌动画中途按 F2
        B.mv(*draw, 0.1); B.click(t=0.75)
        view(); n_mid = faceup(); btn_mid = btn()
        R.check('点「开牌」0.75 秒后：发牌进行中（1..3 张朝上）、开牌按钮禁用（字变成灰色）', 1 <= n_mid <= 3 and btn_mid < 40,
                f'{n_mid} 张朝上，按钮深色像素 {btn_mid}')
        key_now('F2', t=0.4)
        view(); s_cash = cash('sc_kp_cash2'); s_hand = hand('sc_kp_hand2'); s_btn = btn()
        R.check('发牌中按 F2：牌全部回到背面、现金回到 $100、「上一手」回到「无」、开牌按钮可用',
                faceup() == 0 and text_same(s_cash, ref100) and text_same(s_hand, ref_none) and s_btn >= 100,
                f'{faceup()} 张朝上，现金相差 {px_diff(s_cash, ref100)} 像素，按钮深色像素 {s_btn}')
        time.sleep(1.5)
        view()
        R.check('再等 1.5 秒也没有牌被继续发出来（挂着的发牌定时器已停）', faceup() == 0)
        ok, rc = alive_after(p, 0.5)
        R.check('发牌中按 F2 之后 kpoker 仍存活', ok, f'退出码 {rc}' if not ok else '')
        # ② 重新开牌：整手发完 → 按住一张 → 再开牌 → 结算
        B.mv(*draw, 0.1); B.click(t=0.2)
        ref95 = cash('sc_kp_cash95')                       # 开局先扣这一局的 $5
        dealt = B.wait_until(lambda: faceup() == 5 if view() else False, timeout=5)
        R.check('重新开牌：五张牌都发了出来，提示「在牌上单击以保留它」', dealt and cth() >= 20, f'提示深色像素 {cth()}')
        B.mv(*card(0), 0.1); B.click(t=0.3)
        R.check('点第一张牌：出现「保留」标记', hold() >= 10, f'深色像素 {hold()}')
        B.mv(*draw, 0.1); B.click(t=0.2)
        # 开牌按钮只在最后一张牌发出来、这一局评判完之后才恢复可用；成了牌型的那些牌之后会闪烁，所以等到五张都朝上的那一拍
        done = B.wait_until(lambda: (faceup() == 5 and btn() >= 100) if view() else False, timeout=6)
        time.sleep(0.5)
        s_hand = hand('sc_kp_hand3'); s_cash = cash('sc_kp_cash3')
        ok, rc = alive_after(p, 0.3)
        R.check('再开牌：流牌发完、这一局结算、开牌按钮恢复可用', done and ok, f'退出码 {rc}' if not ok else '')
        lost = text_same(s_hand, ref_none)
        R.check('结算的结果自洽：什么都没成 → 「上一手」是「无」、现金是 $95；成了牌型 → 「上一手」换成牌型、现金变了',
                (lost and text_same(s_cash, ref95)) or (not lost and not text_same(s_cash, ref95)), '')
        # ③ 第二轮流牌进行到一半再按 F2
        if hold() < 10:
            B.mv(*card(0), 0.1); B.click(t=0.3)
        B.mv(*draw, 0.1); B.click(t=0.45)
        view(); n_mid2 = faceup()
        key_now('F2', t=0.4)
        view(); s_cash = cash('sc_kp_cash4'); s_hand = hand('sc_kp_hand4')
        R.check('第二轮流牌中途按 F2（按之前 %d 张朝上）：回到开局的样子，「保留」标记消失' % n_mid2,
                faceup() == 0 and text_same(s_cash, ref100) and text_same(s_hand, ref_none) and hold() < 10 and btn() >= 100,
                f'{faceup()} 张朝上，「保留」深色像素 {hold()}，按钮深色像素 {btn()}')
        time.sleep(1.2)
        view()
        B.mv(*draw, 0.1); B.click(t=0.2)
        dealt2 = B.wait_until(lambda: faceup() == 5 if view() else False, timeout=5)
        ok, rc = alive_after(p, 0.5)
        R.check('之后再开牌照常发完五张、kpoker 仍存活', dealt2 and ok, f'退出码 {rc}' if not ok else '')
        txt = read(os.path.join(LOG, 'reg_sc_kpoker.log'))
        R.check('kpoker 的 stderr 里没有崩溃或断言信息', not re.search(r'Segmentation|Aborted|Assertion|assert', txt), txt[-150:])
    finally:
        stop(p, log); time.sleep(0.3)

# ──────────────────────────── konquest ────────────────────────────

def kq_planets(x, y):
    """konquest 棋盘上有星球的格子 {(列, 行)}：格子内部有亮色像素（星球图标与名字是亮的，空格只有黑底和深绿网格线）。
    棋盘截图是客户区 (31, 71) 起的 448×448"""
    raw = crop_bytes('sc_kq_board', x + 31, y + 71, 448, 448)
    im = Image.open(f'{B.S}/sc_kq_board.png').convert('RGB'); px = im.load()
    out = set()
    for r in range(16):
        for c in range(16):
            n = 0
            for yy in range(r * 28 + 4, r * 28 + 24, 2):
                for xx in range(c * 28 + 4, c * 28 + 24, 2):
                    if max(px[xx, yy]) > 120:
                        n += 1
            if n >= 6:
                out.add((c, r))
    return out

def kq_dark_at(x, y, wx, wy, size=8):
    """屏幕上一小块是不是深色（棋盘格子内部是黑的；对话框盖着时是浅灰）"""
    raw = crop_bytes('sc_kq_probe', wx - size // 2, wy - size // 2, size, size)
    return max(raw) < 110

def t_games_scenario_konquest(R):
    """konquest：把舰队从棋盘拖出去、拖到棋盘外再松手。
    ┌─ What : 开一局两名玩家 → 用键盘选出出发星球（它开始闪烁）→ 悬停它记下「飞船」行 → A、B、5、回车派出舰队，
    │        再悬停时「飞船」行的数字变了 → 分别从出发星球、从空格按下鼠标，拖到右侧信息面板、桌面、标题栏、
    │        棋盘左上角之外、窗口下方再松开，左键 / 中键 / 右键各试 → 每次之后程序存活、按 Esc 取消选择后棋盘画面
    │        与拖动之前逐像素相同（没有残留高亮）→ 之后照常再派一支舰队、结束回合、再结束回合进入下一回合
    │ Why  : 按住鼠标拖出棋盘时，处于抓取中的棋盘部件照样收到视野外乃至负坐标的移动事件；原代码拿 findRow / findCol
    │        返回的 −1 直接去查扇区（grid[-1][col]），把对象头的字节当成行星传给行星信息面板一解引用就崩。
    │        第三十一批修过，当时只做了编译与冒烟巡检
    │ Who  : konquest（ConquestMap::mousePressEvent / mouseMoveEvent、GameBoard 的状态机、PlanetInfo::showPlanet）
    │ When : 回归电池；需要沙箱会话
    │ Where: 虚拟屏 :95；格子中心 = 客户区 (45 + 28c, 85 + 28r)（zh_CN、默认字体下实测）
    │ How  : 伪代码：工具栏「新游戏」→ 对话框里键入两个玩家名（回车加入）→「开始游戏」→ 等棋盘真的画出来 →
    │        按 A（出发星球闪烁，连拍里成片地变的那一格就是它）→ 悬停它记下「飞船」行 → A、B、5、回车 →
    │        再悬停，「飞船」行变了 → 各种拖出棋盘的拖动 → 每次之后 Esc、等棋盘画面与拖动前相同 → 再派一支、
    │        结束回合两次 → 收掉。合成器是异步重画的：对话框关掉之后要等画面真的变了再往下走
    └────────────────────────────────────────────────────────────────"""
    p, log = launch(os.path.join(PREFIX, 'bin', 'konquest1'), logname='reg_sc_konquest.log')
    try:
        w = proc_win(p.pid, 'konquest1')
        R.check('konquest 启动并建出窗口', w is not None, f'退出码 {p.poll()}' if p.poll() is not None else '')
        if not w:
            return
        win, x, y, ww, hh = w
        B.sh('xdotool', 'windowfocus', '--sync', win)
        cell = lambda c, r: (x + 45 + 28 * c, y + 85 + 28 * r)               # 格子中心
        board = lambda tag='sc_kq_b': crop_bytes(tag, x + 31, y + 71, 448, 448)  # 棋盘网格正好 448×448
        msg = lambda tag='sc_kq_m': crop_bytes(tag, x + 8, y + 38, 370, 26)
        ships = lambda tag='sc_kq_s': crop_bytes(tag, x + 484, y + 84, 110, 20)
        tcount = lambda tag='sc_kq_t': crop_bytes(tag, x + 440, y + 244, 150, 22)
        board_same = lambda ref: B.wait_until(lambda: text_same(board('sc_kq_b'), ref, limit=12), timeout=4)
        msg_is = lambda ref: B.wait_until(lambda: text_same(msg('sc_kq_m'), ref), timeout=4)
        msg_not = lambda ref: B.wait_until(lambda: not text_same(msg('sc_kq_m'), ref), timeout=4)
        X = XInput()
        B.mv(x + 16, y + 59, 0.1); B.click(t=1.0)                         # 工具栏「新游戏」
        dlg = find_dialog('konquest1', win)
        R.check('点工具栏「新游戏」：新局对话框出现', dlg is not None)
        if not dlg:
            return
        B.sh('xdotool', 'windowfocus', '--sync', dlg)                     # 玩家名字输入框一开始就有焦点
        B.sh('xdotool', 'type', '--delay', '30', 'Player1'); key_now('Return', t=0.4)
        B.sh('xdotool', 'type', '--delay', '30', 'Player2'); key_now('Return', t=0.6)
        dx, dy, dw, dh = win_geom(dlg)
        B.mv(dx + 48, dy + 378, 0.1); B.click(t=0.5)                      # 「开始游戏」
        gone = B.wait_until(lambda: find_dialog('konquest1', win, timeout=0) is None, timeout=4)
        drawn = B.wait_until(lambda: kq_dark_at(x, y, *cell(1, 1)), timeout=6)
        B.sh('xdotool', 'windowfocus', '--sync', win)
        B.mv(x + 250, y + 48, 0.5)
        planets = kq_planets(x, y)
        R.check('两名玩家开局：对话框关闭、棋盘画了出来、上面有星球', gone and drawn and len(planets) >= 2, f'{len(planets)} 颗')
        m0 = msg()
        # 按 A 选出发星球：星球名固定按 A、B、C… 分配，玩家 1 的母星是 A、玩家 2 的母星是 B；选中的星球边框闪烁
        key_now('a', t=0.3)
        R.check('按 A 选中玩家 1 的母星：提示变成「请选择目标星球」', msg_not(m0))
        m1 = msg('sc_kq_m1')
        # 闪烁每 500 毫秒换一种边框；每 300 毫秒连拍 6 张，相邻两张总有一对处在不同的闪烁相位上
        for i in range(6):
            board(f'sc_kq_b{i}'); time.sleep(0.3)
        px = [Image.open(f'{B.S}/sc_kq_b{i}.png').load() for i in range(6)]
        best = None
        for (c, r) in planets:
            n = max(sum(1 for yy in range(r * 28, r * 28 + 28) for xx in range(c * 28, c * 28 + 28)
                        if px[i][xx, yy] != px[i + 1][xx, yy]) for i in range(5))
            if best is None or n > best[0]:
                best = (n, c, r)
        R.check('被选中的那颗星球边框在闪烁（连拍的棋盘截图里只有它的格子成片地变）', best is not None and best[0] >= 20,
                f'变了 {best[0] if best else 0} 个像素')
        A = cell(best[1], best[2]) if best else cell(8, 8)
        key_now('Escape', t=0.3)                                          # 回到「请选择出发星球」
        B.mv(x + 250, y + 48, 0.3)
        R.check('按 Esc 取消选择后回到第一步的提示', msg_is(m0))
        # 悬停出发星球：记下「飞船」行；派出 5 艘之后再悬回它，这一行要变
        B.mv(*A, 0.3); time.sleep(0.5); s0 = ships('sc_kq_s0')
        B.mv(x + 250, y + 48, 0.2)                   # 先移开：面板只在鼠标移到星球上时刷新，原地点一下不算
        key_now('a', t=0.3); key_now('b', t=0.3)
        R.check('按 B 选目的星球：提示变成「派遣多少艘飞船」', msg_not(m0) and msg_not(m1))
        B.sh('xdotool', 'type', '--delay', '40', '5'); key_now('Return', t=0.5)
        R.check('输入飞船数回车：舰队派出，提示回到「请选择出发星球」', msg_is(m0))
        B.mv(*A, 0.3)
        changed = B.wait_until(lambda: not text_same(ships('sc_kq_s1'), s0), timeout=3)
        R.check('派出舰队后再看出发星球：「飞船」行的数字变了（显示的是当前数目，不是回合开始时的缓存）', changed)
        B.mv(x + 250, y + 48, 0.3)
        # 各种拖出棋盘的拖动（按下时鼠标在出发星球上 → 它被选为出发星球；拖到棋盘之外松开）。
        # 参考画面用同一种方式取得：鼠标按下选中出发星球 → Esc 取消 → 鼠标移开（棋子名字的抗锯齿
        # 在「键盘选中」与「鼠标选中」两条重画路径下有几十级灰度的出入，逐像素比会误判）
        X.mv(*A); X.down(); X.up(); time.sleep(0.3)
        key_now('Escape', t=0.3); B.mv(x + 250, y + 48, 0.5)
        ref_board = board('sc_kq_ref')
        empty = next(((c, r) for r in range(16) for c in range(16) if (c, r) not in planets), (0, 15))
        E = cell(*empty)
        far = [('拖到右侧信息面板', (x + 540, y + 140)), ('拖到桌面上（窗口外）', (x + 760, y + 700)),
               ('拖到标题栏上（窗口上方）', (x + 220, y - 8)), ('拖到棋盘左上角之外', (x - 60, y + 40)),
               ('拖到窗口下方之外', (x + 250, y + 640))]
        for name, dest in far:
            X.drag(A[0], A[1], dest[0], dest[1]); time.sleep(0.3)
            alive = alive_after(p, 0.4)[0]
            key_now('Escape', t=0.3); B.mv(x + 250, y + 48, 0.2)
            R.check(f'从出发星球{name}再松手：程序存活、取消选择后棋盘画面与之前相同', alive and board_same(ref_board))
            if not alive:
                break
        X.mv(*E); X.down(1); X.mv(x + 700, y + 720); X.up(1); time.sleep(0.4)      # 空格 → 桌面
        X.mv(*A); X.down(2); X.mv(x - 80, y + 500); X.up(2); time.sleep(0.4)        # 中键 → 窗口左侧之外
        X.mv(*A); X.down(3); X.mv(x + 300, y - 12); X.up(3); time.sleep(0.4)        # 右键 → 标题栏
        key_now('Escape', t=0.3); B.mv(x + 250, y + 48, 0.2)
        ok, rc = alive_after(p, 0.5)
        R.check('从空格拖到桌面、中键与右键从出发星球拖出窗口：程序存活、棋盘画面与之前相同',
                ok and board_same(ref_board), f'退出码 {rc}' if not ok else '')
        R.check('提示仍是「请选择出发星球」', msg_is(m0))
        # 之后照常再派一支舰队，结束回合两次进入下一回合（途中的消息框回车关掉）
        key_now('a', t=0.3); key_now('b', t=0.3)
        B.sh('xdotool', 'type', '--delay', '40', '3'); key_now('Return', t=0.5)
        R.check('拖动之后照常能派出一支舰队（三步提示走完）', msg_is(m0))
        t0 = tcount('sc_kq_t0')
        B.mv(x + 437, y + 48, 0.1); B.click(t=0.5)                         # 结束回合 → 轮到玩家 2
        R.check('结束回合后提示换成玩家 2 的「请选择出发星球」', msg_not(m0))
        B.mv(x + 437, y + 48, 0.1); B.click(t=1.0)                         # 再结束回合 → 下一回合（舰队到达会弹消息框）
        for i in range(4):
            d = find_dialog('konquest1', win, timeout=1.5)
            if not d:
                break
            B.sh('xdotool', 'windowfocus', '--sync', d); key_now('Return', t=0.8)
        B.sh('xdotool', 'windowfocus', '--sync', win)
        ok, rc = alive_after(p, 0.5)
        R.check('进入下一回合：回合数变了、程序存活', ok and not text_same(tcount('sc_kq_t1'), t0), f'退出码 {rc}' if not ok else '')
        R.check('下一回合又是玩家 1 的「请选择出发星球」', msg_is(m0))
        txt = read(os.path.join(LOG, 'reg_sc_konquest.log'))
        R.check('konquest 的 stderr 里没有崩溃或断言信息', not re.search(r'Segmentation|Aborted|Assertion|assert', txt), txt[-150:])
    finally:
        stop(p, log); time.sleep(0.3)

# ─────────────── 第三十二批用例结束 ───────────────


















def ensure_xwithdraw():
    """现场编译 ICCCM 合成撤回探针（源码 tests/gui/xwithdraw.c）到 $ROOT/tools/xwithdraw；已编译且不旧于源码则直接用"""
    src = os.path.join(HERE, 'xwithdraw.c')
    exe = os.path.join(ROOT, 'tools', 'xwithdraw')
    if os.path.exists(exe) and os.path.getmtime(exe) >= os.path.getmtime(src):
        return exe
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    r = subprocess.run(['gcc', '-O2', '-Wall', '-o', exe, src, '-lX11'], capture_output=True, text=True)
    return exe if r.returncode == 0 else None


def t_kwm_withdraw_synthetic(R):
    """kwm 接纳 ICCCM §4.1.4 发往根窗的合成 UnmapNotify：刚映射即撤回、最小化态撤回与正常撤回均能撤出框架。
    ┌─ What : 现场编译 tests/gui/xwithdraw.c，在沙箱上依次运行 early / iconic / late 三种模式：
    │        每种模式撤回 500ms 后窗口须为 IsUnmapped、父窗退回根窗（不再留在 kwm 框架内），
    │        且根窗对应坐标不再残留窗口洋红色（0xFF00FF）
    │  Why  : kwm 原 Manager::unmapNotify 只放行 c->winId() == e->event，丢弃了 XWithdrawWindow
    │        发往根窗的合成 UnmapNotify（e->send_event && e->event == root），导致 early 竞态下
    │        已撤回窗口反被映射留在屏幕上、iconic 态撤回永远退不出框架
    │  Who  : kdebase/kwm/manager.C Manager::unmapNotify
    │  When : 每次回归
    │  Where: tests/gui/regression.py；配套探针 tests/gui/xwithdraw.c
    │  How  : 伪代码：编译 xwithdraw → 依次以 early / iconic / late 经 run.sh 运行 →
    │        核对退出码为 0 且输出行含 mapped=0 parent_root=1 residue=0
    └────────────────────────────────────────────────────────────────"""
    exe = ensure_xwithdraw()
    R.check('现场编译 ICCCM 撤回探针（需要 gcc 与 libx11-dev）', exe is not None)
    if not exe:
        return
    for mode, label in (('early', '刚映射即撤回（early）'),
                        ('iconic', '最小化态撤回（iconic）'),
                        ('late', '正常映射后撤回（late）')):
        r = B.sh(os.path.join(HERE, 'run.sh'), exe, mode)
        out = (r.stdout + r.stderr).strip()
        ok = (r.returncode == 0 and 'mapped=0' in out and 'parent_root=1' in out and 'residue=0' in out)
        R.check(f'kwm {label}：窗口未映射、退回根窗且屏幕无残留', ok, out[-120:])


def t_all(R, names):
    tests = [t_login, t_residue, t_kfm_heal, t_kcm_survive, t_apps_survive,
             t_kvt_settings, t_minicli, t_compositor, t_no_zombie_after_launch, t_desktop_switch,
             t_desktop_buttons,
             t_i18n_multibyte, t_language, t_kcmlocale,
             t_kspectacle_cli, t_kspectacle_gui, t_kspectacle_dbus, t_kspectacle_print,
             t_kvt_parser, t_kvt_keys, t_kvt_color, t_kvt_paste, t_kvt_mouse, t_kvt_cells,
             t_sandbox_isolation, t_session_restore, t_sni_tray, t_panel_tasks,
             # 第二十九批：崩溃级 / 高影响修复的永久回归
             t_kvt_paste_empty, t_kvt_paste_flood, t_kvt_slack_band, t_kvt_parser_noblock, t_kvt_astral,
             t_kvt_linux_bold, t_kfm_exec_blank, t_kfm_exec_placeholders, t_kfm_ipc_header,
             t_kwm_alttab_destroy, t_kwm_grab_retry, t_kspectacle_idle, t_kdehelp_cgi, t_kdehelp_man,
             t_kioslave_ro_dir, t_kfm_webengine, t_kvt_grid_render,
             # 第三十批：图形与工具模块的崩溃防护
             t_app_crash_guards, t_kdvi_missing_font, t_ark_extract,
             # 第三十一批：kwrite 的中文替换、klipper 的历史菜单
             t_kwrite_replace_utf8, t_klipper_history, t_apps_open_file, t_kedit_goto_print,
             t_games_quit,
             # 第三十二批：帮助正文中文化、安全保存、ksirtet 联机协议
             t_help_zh, t_ksavefile, t_ksirtet_net_client, t_ksirtet_net_server, t_knotes_mail, t_tqt_catalog, t_font_max_width, t_kcheckpass_pam, t_screen_resize, t_knotes_alarm, t_data_files, t_startup_view, t_kwm_withdraw_synthetic,
             # 第三十二批：对局场景实测
             t_games_scenario_kasteroids, t_games_scenario_kabalone, t_games_scenario_kabalone_drag, t_games_scenario_kreversi, t_games_scenario_kpoker, t_games_scenario_konquest]
    for t in tests:
        if names and not any(n in t.__name__ for n in names): continue
        print(f'-- {t.__name__}', flush=True)
        try:
            t(R)
        except Exception as e:
            R.check(f'{t.__name__} 执行异常', False, repr(e))

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--only', default='')
    a = ap.parse_args()
    names = [s for s in a.only.split(',') if s]
    R = B.Report('KDE1 回归电池')
    t_all(R, names)
    return R.done()

if __name__ == '__main__':
    sys.exit(main())
