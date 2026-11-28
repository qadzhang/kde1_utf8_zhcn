#!/usr/bin/env python3
# tests/gui/battery.py — KDE1 虚拟屏测试库（仅 :95）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 虚拟屏 GUI 测试的基础动作与断言：移动/点击/按键/拖动/截图、列受管窗口、
# │        残影比对（与参考图逐像素比较）。
# │ Why  : ① 安全闸——开发 shell 的 DISPLAY 是真机 :0，子进程一旦继承就会把合成点击
# │          发到用户桌面；本模块导入即把 DISPLAY 硬锁为 :95，所有子进程都经 sh() 启动。
# │        ② 残影是「状态恢复」类不变量：操作结束后画面应与操作前一致——不依赖任何
# │          期望输出（绕开 oracle 问题），只比较同一场景的前后两帧。
# │ Who  : regression.py / smoke.py / differential.py 共用。
# │ When : 测试脚本 import 即生效。
# │ Where: 截图与运行状态在 $K1T_ROOT/shots（默认 /tmp/k1sim/shots）。
# │ How  : cmp(name, ref) —— 把 name 与 ref 做「差异 > 阈值」的二值化，屏蔽时钟区、
# │        面板隐藏手柄悬停区、当前打开的窗口（含装饰外扩 8px）后统计残留像素数；
# │        非零即残影/画面未恢复，并保存差异图供目视。
# └────────────────────────────────────────────────────────────────────────────
import subprocess, sys, time, os
D = ':95'
os.environ['K1T_ROOT'] = os.environ.get('K1T_ROOT', '/tmp/k1sim')
S = os.path.join(os.environ['K1T_ROOT'], 'shots')
# 安全闸：本模块的一切子进程（xdotool/import/xprop）强制作用于 :95——绝不继承调用方
# 环境里的 DISPLAY（开发 shell 的 DISPLAY 是真机 :0，继承即把合成点击发到真机桌面）
os.environ['DISPLAY'] = D
os.makedirs(S, exist_ok=True)

W, H = 1920, 1080   # 由 sync_screen() 按虚拟屏实际分辨率刷新

def sh(*a, **k):
    """跑一个外部工具并收齐输出。缺省 30 秒超时（可用 timeout= 覆盖）：截图/点击工具一旦卡住，
    测试应当当场报错，而不是整条流水线无声地挂死"""
    k.setdefault('timeout', 30)
    return subprocess.run(a, capture_output=True, text=True, **k)

def sync_screen():
    """读取虚拟屏实际分辨率（1920x992 / 1920x1080 等几何由 sim.sh 的启动参数决定）"""
    global W, H
    out = sh('xdpyinfo', '-display', D).stdout
    for l in out.splitlines():
        if 'dimensions:' in l:
            p = l.split()[1].split('x'); W, H = int(p[0]), int(p[1])
    return W, H

def mv(x, y, t=0.25):
    sh('xdotool', 'mousemove', str(x), str(y)); time.sleep(t)

def click(b=1, t=0.6):
    sh('xdotool', 'click', str(b)); time.sleep(t)

def key(k, t=0.6):
    sh('xdotool', 'key', k); time.sleep(t)

def drag(x0, y0, x1, y1, steps=25, dt=0.06, b=1):
    """按下—分段拖动—松开（按下后停 0.3s，给 kwm 处理按下事件的时间）"""
    mv(x0, y0, 0.3); sh('xdotool', 'mousedown', str(b)); time.sleep(0.3)
    for i in range(1, steps + 1):
        x = x0 + (x1 - x0) * i // steps; y = y0 + (y1 - y0) * i // steps
        sh('xdotool', 'mousemove', str(x), str(y)); time.sleep(dt)
    sh('xdotool', 'mouseup', str(b)); time.sleep(0.8)

def shot(name):
    sh('import', '-display', D, '-window', 'root', f'{S}/{name}.png'); return f'{S}/{name}.png'

def wins():
    """可见受管客户窗：(x,y,w,h,cls,name)，排除桌面图标与面板"""
    out = sh(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'clients.sh')).stdout
    r = []
    for l in out.splitlines():
        p = l.split()
        if len(p) < 8 or 'dec=0x500' in l or 'class=kpanel' in l: continue
        x, y = p[1].split('+'); w, h = p[2].split('x')
        r.append((int(x), int(y), int(w), int(h), p[6].split('=')[1], ' '.join(p[7:])))
    return r

def find_win(substr):
    """按类名或标题子串找窗口：返回 (x,y,w,h,cls,name) 或 None"""
    for w in wins():
        if substr in w[4] or substr in w[5]: return w
    return None

def wait_until(pred, timeout=5.0, step=0.2):
    """反复求 pred() 直到它为真或超时；返回 pred() 的最后一次取值（超时时即假值）。
    ┌─ What : 给「判定画面内容」的断言用的同步原语：等到要断言的性质成立，而不是赌一段固定 sleep。
    │  Why  : 「窗口已映射」不等于「内容已画完」——find_win 一返回就截图，抓到的可能是还没画上内容的空白窗；
    │         全量电池里机器负载一变，这种断言就会偶发失败（实测 kspectacle 主窗口偶尔抽样只有 1 种颜色）。
    │  When : 任何「窗口出现后还要看里面画了什么」的断言之前。
    │  How  : 伪代码——
    │         1. 记起点；循环：取 pred() → 为真即返回 → 超过 timeout 即返回假值 → 否则 sleep(step) 再试
    └─────────────────────────────────────────────────────────────────"""
    t0 = time.time(); v = pred()
    while not v and time.time() - t0 < timeout:
        time.sleep(step); v = pred()
    return v

def cmp(name, ref=None, extra_mask=()):
    """残影断言：name 相对 ref 的残留像素数（已屏蔽时钟、手柄悬停区与当前窗口）。
    extra_mask: 额外屏蔽的矩形 (x0,y0,x1,y1) 列表。返回残留像素数；非零即失败。"""
    from PIL import Image, ImageChops, ImageDraw
    ref = ref or f'{S}/ref.png'
    a = Image.open(ref).convert('RGB'); b = Image.open(f'{S}/{name}.png').convert('RGB')
    d = ImageChops.difference(a, b).convert('L').point(lambda v: 255 if v > 40 else 0)
    dr = ImageDraw.Draw(d)
    dr.rectangle((W - 140, H - 45, W - 1, H - 1), fill=0)   # 时钟/托盘
    dr.rectangle((W - 90, 34, W - 1, H - 45), fill=0)        # 右侧隐藏手柄悬停区
    dr.rectangle((0, 34, 16, H - 45), fill=0)                # 左侧隐藏手柄悬停区
    ws = wins()
    if ws: dr.rectangle((0, 0, W - 1, 33), fill=0)           # 有窗口时任务栏按钮区
    for (x, y, w, h, c, n) in ws:                            # 窗口含装饰外扩 8px
        dr.rectangle((max(0, x - 8), max(0, y - 28), min(W - 1, x + w + 8), min(H - 1, y + h + 8)), fill=0)
    for m in extra_mask: dr.rectangle(m, fill=0)
    bb = d.getbbox(); n = sum(1 for v in d.getdata() if v)
    print(f'  [{name}] residue={n} bbox={bb}', flush=True)
    if n: d.save(f'{S}/{name}_diff.png')
    return n

class Report:
    """断言收集器：check(名称, 条件, 说明) → 逐条打印 ✓/✗，结束时汇总并以非零退出表示失败"""
    def __init__(self, title):
        self.title = title; self.rows = []
    def check(self, name, ok, note=''):
        self.rows.append((name, bool(ok), note))
        print(f"  {'PASS' if ok else 'FAIL'}  {name}{('  — ' + note) if note else ''}", flush=True)
        return bool(ok)
    def done(self):
        bad = [r for r in self.rows if not r[1]]
        print(f"== {self.title}: {len(self.rows) - len(bad)}/{len(self.rows)} 通过" + (f"，失败 {len(bad)} 项" if bad else ''), flush=True)
        for n, _, note in bad: print(f"   FAIL {n} {note}")
        return 1 if bad else 0
