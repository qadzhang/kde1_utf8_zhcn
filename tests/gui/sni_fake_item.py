#!/usr/bin/env python3
# tests/gui/sni_fake_item.py — 仿 ZCode 形态的假 StatusNotifierItem（只在沙箱的私有会话总线上跑）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 一个用 PyGObject（Gio.DBus）写的 StatusNotifierItem：注册形态与宿主上 ZCode / WorkBuddy
# │        （Electron）实测一致——总线名 org.freedesktop.StatusNotifierItem-<pid>-<id>、对象
# │        /StatusNotifierItem、接口 org.kde.StatusNotifierItem；IconName /
# │        IconThemePath / AttentionIconThemePath 读取报错；IconPixmap 只有一张 1024x1024 的 ARGB32
# │        （中央一块不透明纯色、四周透明）；Title 为空串；带 ToolTip；Menu 指向实现
# │        com.canonical.dbusmenu GetLayout 的对象 /com/canonical/dbusmenu。另给一个控制接口
# │        org.kde1.FakeItem，供回归电池换色、切状态、读交互日志、poke 菜单更新。
# │ Why  : kpanel 的托盘 host 必须对这种真实形态正常显示与交互；真机上的 Electron 应用不能在
# │        测试里随意启停，需要一个形态相同、行为可控的替身。
# │        注：Gio 会自动应答 Introspect（无法关闭）；ZCode 不提供 Introspect 数据，而 host 侧从不
# │        Introspect（只按规范接口名调用），此项差异对被测行为无影响。
# │        用 Gio 而不用 dbus-python：本机 dbus-python 1.3.2 把「容器数组作为变体」编组时会报
# │        "TypeError: 'dbus.Int32' object is not iterable"（a(ii)/a(iiay)/aay 皆然，只有基本类型
# │        数组和空数组能过），IconPixmap 这种 a(iiay) 变体根本发不出来；GLib.Variant 任意嵌套都可靠。
# │ Who  : tests/gui/regression.py 的 t_sni_tray（经 run.sh 在沙箱环境里启动）。
# │ When : 作为独立进程运行，直到 Quit() 或被杀。
# │ Where: 沙箱私有会话总线（DBUS_SESSION_BUS_ADDRESS 来自 run.sh）。
# │ How  : 伪代码——
# │         1. Gio.bus_own_name(org.freedesktop.StatusNotifierItem-<pid>-<id>)
# │         2. register_object('/StatusNotifierItem')：方法 / 属性回调里分派 org.kde.StatusNotifierItem
# │            的交互方法与信号、org.freedesktop.DBus.Properties 的 Get/GetAll（--zcode 时 IconName 等
# │            报错；默认 GetAll 也报错、--getall 时可用）
# │         3. register_object('/com/canonical/dbusmenu')：GetLayout/AboutToShow/Event（惰性子菜单
# │            id=4：GetLayout(4,…) 才给出子项 5）；menu_delay > 0 时 AboutToShow/GetLayout 的成功应答
# │            推迟到 GLib 定时器里再发（inv 留到那时调 return_value），仿「慢指示器」
# │         4. 向 watcher RegisterStatusNotifierItem(总线名)，进入 GLib 主循环
# │         5. --extra 路径:颜色 可多次：同一进程（同一总线名）再导出 SNI 对象到给定路径（菜单对象在
# │            <路径>/dbusmenu），各自一份状态与交互日志、各自带控制接口，以「总线名/路径」形式登记——
# │            仿现代程序一个进程导出多个指示器的形态，验证 host 按（发送者, 对象路径）路由信号
# └────────────────────────────────────────────────────────────────────────────
# 用法：sni_fake_item.py --id N [--color RRGGBB] [--zcode] [--getall] [--extra 路径:颜色 ...]
#                           [--watcher org.kde.StatusNotifierWatcher]
#   控制接口 org.kde1.FakeItem（每个指示器对象路径上各有一份，作用于该对象）：
#     SetColor(s RRGGBB)  换像素图颜色并广播 NewIcon      SetStatus(s)  广播 NewStatus
#     SetLabel(s)         设 XAyatanaLabel 并广播 PropertiesChanged（图标右侧画出文字）
#     GetLog() → as      交互日志（"Activate:x:y" / "SecondaryActivate:x:y" / "ContextMenu:x:y" /
#                         "Scroll:delta:orient" / "Event:id:eventId" / "AboutToShow:id" / "GetLayout:parent:depth"）
#     PokeMenu()          广播 LayoutUpdated 与 ItemsPropertiesUpdated（菜单打开期间不得崩溃）
#     SetMenuDelay(i ms)  AboutToShow/GetLayout 的应答各延迟这么多毫秒（0 = 立即；缺省 0）——让 host 的
#                         菜单会话在应答到达前被销毁（连点右键），验证旧会话的应答不会被错路由进新会话；
#                         日志仍在收到请求时立即记
#     Quit()
import argparse
import os
import sys

from gi.repository import Gio, GLib

SNI_IFACE = 'org.kde.StatusNotifierItem'
PROPS_IFACE = 'org.freedesktop.DBus.Properties'
MENU_IFACE = 'com.canonical.dbusmenu'
CTRL_IFACE = 'org.kde1.FakeItem'


def argb_image(w, h, rgb):
    """1024x1024 ARGB32 大端字节流：中央半宽半高的方块不透明纯色，其余全透明（纯字节拼接，毫秒级）"""
    r, g, b = rgb
    clear = bytes((0, 0, 0, 0))
    opaque = bytes((255, r, g, b))
    cx, cy = w // 2, h // 2
    half = w // 4
    row = clear * (cx - half) + opaque * (2 * half) + clear * (w - cx - half)
    clear_row = clear * w
    rows = [row if abs(y - cy) < h // 4 else clear_row for y in range(h)]
    return b''.join(rows)


def SV(sig, val):
    return GLib.Variant(sig, val)


def menu_node(nid, props, children=()):
    """(ia{sv}av)：id、属性字典、子项（每个子项是 v 包着 (ia{sv}av)）。
    必须用 VariantBuilder 逐字段拼：GLib.Variant('(ia{sv}av)', (…, 已建好的 av 变体)) 会把
    子变体迭代解包成元组再当 'v' 的值，PyGObject 直接报错"""
    b = GLib.VariantBuilder.new(GLib.VariantType.new('(ia{sv}av)'))
    b.add_value(GLib.Variant('i', nid))
    b.add_value(GLib.Variant('a{sv}', props))
    # 'av' 的元素类型是 v：PyGObject 会自动把每个子项包成变体，不可再手动 GLib.Variant('v', c)
    # （否则变成 v(v(…)) 双层变体，与规范的 av 不符）
    b.add_value(GLib.Variant('av', list(children)))
    return b.end()


# 菜单：1 普通项、2 禁用项、3 分隔线、4 惰性子菜单（GetLayout(4) 才给子项 5）、6 勾选项、7 带 icon-name
def menu_static():
    return [
        menu_node(1, {'label': SV('s', 'First item'), 'enabled': SV('b', True)}),
        menu_node(2, {'label': SV('s', 'Disabled item'), 'enabled': SV('b', False)}),
        menu_node(3, {'type': SV('s', 'separator')}),
        menu_node(4, {'label': SV('s', 'Lazy submenu'), 'children-display': SV('s', 'submenu')}),
        menu_node(6, {'label': SV('s', 'Checked item'), 'toggle-type': SV('s', 'checkmark'),
                      'toggle-state': SV('i', 1)}),
        menu_node(7, {'label': SV('s', 'Icon item'), 'icon-name': SV('s', 'edit-copy')}),
    ]


def menu_lazy_child():
    return [menu_node(5, {'label': SV('s', 'Lazy child'), 'enabled': SV('b', True)})]


ITEM_XML = '''<node>
 <interface name="%s">
  <method name="Activate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
  <method name="SecondaryActivate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
  <method name="ContextMenu"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
  <method name="Scroll"><arg type="i" direction="in"/><arg type="s" direction="in"/></method>
  <signal name="NewIcon"/><signal name="NewAttentionIcon"/><signal name="NewOverlayIcon"/>
  <signal name="NewToolTip"/><signal name="NewTitle"/>
  <signal name="NewStatus"><arg type="s"/></signal>
 </interface>
 <interface name="org.freedesktop.DBus.Properties">
  <method name="Get"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="out"/></method>
  <method name="GetAll"><arg type="s" direction="in"/><arg type="a{sv}" direction="out"/></method>
 </interface>
 <interface name="%s">
  <method name="SetColor"><arg type="s" direction="in"/></method>
  <method name="SetStatus"><arg type="s" direction="in"/></method>
  <method name="SetLabel"><arg type="s" direction="in"/></method>
  <method name="GetLog"><arg type="as" direction="out"/></method>
  <method name="GetName"><arg type="s" direction="out"/></method>
  <method name="PokeMenu"/>
  <method name="SetMenuDelay"><arg type="i" direction="in"/></method>
  <method name="Quit"/>
 </interface>
</node>''' % (SNI_IFACE, CTRL_IFACE)

MENU_XML = '''<node>
 <interface name="%s">
  <method name="AboutToShow"><arg type="i" direction="in"/><arg type="b" direction="out"/></method>
  <method name="GetLayout"><arg type="i" direction="in"/><arg type="i" direction="in"/>
   <arg type="as" direction="in"/><arg type="u" direction="out"/><arg type="(ia{sv}av)" direction="out"/></method>
  <method name="Event"><arg type="i" direction="in"/><arg type="s" direction="in"/>
   <arg type="v" direction="in"/><arg type="u" direction="in"/></method>
  <method name="GetGroupProperties"><arg type="ai" direction="in"/><arg type="as" direction="in"/>
   <arg type="a(ia{sv})" direction="out"/></method>
  <method name="GetProperty"><arg type="i" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="out"/></method>
  <signal name="LayoutUpdated"><arg type="u"/><arg type="i"/></signal>
  <signal name="ItemsPropertiesUpdated"><arg type="a(ia{sv})"/><arg type="a(ia{sv})"/></signal>
  <signal name="ItemActivationRequested"><arg type="i"/><arg type="u"/></signal>
 </interface>
</node>''' % MENU_IFACE


class ObjState:
    """一个指示器对象的状态：颜色、状态、标签、交互日志各一份——同一进程的多个对象互不共享，
    host 若把 B 的信号记到 A 头上，A 的状态会被改、B 纹丝不动，回归电池据此断定路由错误"""
    def __init__(self, path, menu_path, rgb, tag):
        self.path = path
        self.menu_path = menu_path
        self.rgb = rgb
        self.tag = tag            # Id / ToolTip 里的区分后缀
        self.status = 'Active'
        self.log = []
        self.label = ''           # XAyatanaLabel（Ayatana 扩展：图标右侧的文字）
        self.menu_delay = 0       # AboutToShow/GetLayout 成功应答的延迟毫秒数（SetMenuDelay 设；0 = 立即）

    # ───────── 属性表（ZCode 形态） ─────────
    def pixmap_variant(self):
        """IconPixmap 的 a(iiay) 变体值。'ay' 必须经 GLib.Variant.new_from_bytes 构造：直接
        GLib.Variant('ay', 4MB 字节) 会逐字节转换、耗时约 6 秒，host 早就超时了；按颜色缓存"""
        key = tuple(self.rgb)
        if getattr(self, '_pv_key', None) != key:
            data = argb_image(1024, 1024, self.rgb)
            ay = GLib.Variant.new_from_bytes(GLib.VariantType.new('ay'), GLib.Bytes.new(data), False)
            st = GLib.Variant.new_tuple(GLib.Variant('i', 1024), GLib.Variant('i', 1024), ay)
            self._pv = GLib.Variant.new_array(GLib.VariantType.new('(iiay)'), [st])
            self._pv_key = key
        return self._pv

    def props(self):
        return {
            'Category': SV('s', 'ApplicationStatus'),
            'Id': SV('s', 'fake%s' % self.tag),
            'Title': SV('s', ''),
            'Status': SV('s', self.status),
            'WindowId': SV('i', 0),
            'ItemIsMenu': SV('b', False),
            'Menu': SV('o', self.menu_path),
            'IconPixmap': self.pixmap_variant(),
            'AttentionIconName': SV('s', ''),
            'AttentionIconPixmap': SV('a(iiay)', []),
            'OverlayIconName': SV('s', ''),
            'OverlayIconPixmap': SV('a(iiay)', []),
            'ToolTip': SV('(sa(iiay)ss)', ('', [], 'Fake %s' % self.tag, '假指示器 %s 的说明' % self.tag)),
            'XAyatanaLabel': SV('s', self.label),
        }


class FakeItem:
    def __init__(self, bus, fid, rgb, zcode, getall, extras):
        self.bus = bus
        self.fid = fid
        self.zcode = zcode
        self.getall = getall
        self.loop = None      # main() 里挂上 GLib.MainLoop，供 Quit() 退出
        self.name = 'org.freedesktop.StatusNotifierItem-%d-%d' % (os.getpid(), fid)
        # 对象表：路径 → 状态。主对象沿用 ZCode 实测形态（/StatusNotifierItem + /com/canonical/dbusmenu）；
        # --extra 的对象各在自己的路径上，菜单对象在 <路径>/dbusmenu（同一进程多个指示器的通行布局）
        self.objs = {'/StatusNotifierItem': ObjState('/StatusNotifierItem', '/com/canonical/dbusmenu', rgb, str(fid))}
        for ep in extras:
            self.objs[ep] = ObjState(ep, ep + '/dbusmenu', extras[ep], '%d%s' % (fid, ep.rsplit('/', 1)[-1]))
        self.by_menu = {o.menu_path: o for o in self.objs.values()}
        # register_object 一次只收一个接口：同一路径上的多个接口逐个登记，回调按 path + iface 名分派
        self.reg = []
        item_ifaces = Gio.DBusNodeInfo.new_for_xml(ITEM_XML).interfaces
        menu_ifaces = Gio.DBusNodeInfo.new_for_xml(MENU_XML).interfaces
        for o in self.objs.values():
            for iinfo in item_ifaces:
                self.reg.append(bus.register_object(o.path, iinfo, self._method, self._get_prop, None))
            for iinfo in menu_ifaces:
                self.reg.append(bus.register_object(o.menu_path, iinfo, self._menu_method, None, None))

    def _get_prop(self, conn, sender, path, iface, prop):
        if self.zcode and prop in ('IconName', 'IconThemePath', 'AttentionIconThemePath'):
            raise Exception('org.freedesktop.DBus.Error.Failed: property not available')
        p = self.objs[path].props()
        if prop in p:
            return p[prop]
        raise Exception('org.freedesktop.DBus.Error.UnknownProperty: ' + prop)

    def _emit(self, path, iface, member, params=None):
        self.bus.emit_signal(None, path, iface, member, params)

    def _method(self, conn, sender, path, iface, method, args, inv):
        a = args.unpack()
        o = self.objs.get(path)
        if o is None:
            inv.return_dbus_error('org.freedesktop.DBus.Error.UnknownObject', path)
            return
        if iface == SNI_IFACE:
            if method == 'Activate':
                o.log.append('Activate:%d:%d' % a)
            elif method == 'SecondaryActivate':
                o.log.append('SecondaryActivate:%d:%d' % a)
            elif method == 'ContextMenu':
                o.log.append('ContextMenu:%d:%d' % a)
            elif method == 'Scroll':
                o.log.append('Scroll:%d:%s' % a)
            inv.return_value(None)
        elif iface == PROPS_IFACE:
            if method == 'Get':
                name = a[1]
                try:
                    v = self._get_prop(conn, sender, path, a[0], name)
                except Exception as e:
                    err, _, text = e.args[0].partition(': ')
                    inv.return_dbus_error(err, text)
                    return
                inv.return_value(GLib.Variant('(v)', (v,)))
            else:  # GetAll
                if not self.getall:
                    inv.return_dbus_error('org.freedesktop.DBus.Error.Failed', 'GetAll not supported')
                    return
                p = o.props()
                if self.zcode:
                    for k in ('IconName', 'IconThemePath', 'AttentionIconThemePath'):
                        p.pop(k, None)
                inv.return_value(GLib.Variant('(a{sv})', (p,)))
        elif iface == CTRL_IFACE:
            if method == 'SetColor':
                # 信号从本对象的路径发出：host 须按（发送者, 对象路径）把它记到本对象头上
                o.rgb = tuple(int(a[0][i:i + 2], 16) for i in (0, 2, 4))
                self._emit(path, SNI_IFACE, 'NewIcon')
                inv.return_value(None)
            elif method == 'SetStatus':
                o.status = a[0]
                self._emit(path, SNI_IFACE, 'NewStatus', GLib.Variant('(s)', (a[0],)))
                inv.return_value(None)
            elif method == 'SetLabel':
                # XAyatanaLabel 经 org.freedesktop.DBus.Properties.PropertiesChanged 通知 host
                o.label = a[0]
                self._emit(path, PROPS_IFACE, 'PropertiesChanged',
                           GLib.Variant('(sa{sv}as)', (SNI_IFACE, {'XAyatanaLabel': SV('s', o.label)}, [])))
                inv.return_value(None)
            elif method == 'GetLog':
                inv.return_value(GLib.Variant('(as)', (list(o.log),)))
            elif method == 'GetName':
                inv.return_value(GLib.Variant('(s)', (self.name,)))
            elif method == 'PokeMenu':
                # 菜单打开期间收到布局/属性更新：host 至少不能崩溃（信号从本对象的菜单对象发出）
                self._emit(o.menu_path, MENU_IFACE, 'LayoutUpdated', GLib.Variant('(ui)', (2, 0)))
                upd = [SV('(ia{sv})', (6, {'toggle-state': SV('i', 0), 'label': SV('s', 'Checked item (updated)')}))]
                self._emit(o.menu_path, MENU_IFACE, 'ItemsPropertiesUpdated',
                           GLib.Variant('(a(ia{sv})a(ia{sv}))', (upd, [])))
                inv.return_value(None)
            elif method == 'SetMenuDelay':
                o.menu_delay = max(0, int(a[0]))
                inv.return_value(None)
            elif method == 'Quit':
                inv.return_value(None)
                # 退出主循环要在本次应答发出之后：推到下一轮 idle
                GLib.idle_add(lambda: self.loop.quit() if self.loop else None)
            else:
                inv.return_dbus_error('org.freedesktop.DBus.Error.UnknownMethod', method)
        else:
            inv.return_dbus_error('org.freedesktop.DBus.Error.UnknownInterface', iface)

    @staticmethod
    def _menu_done(inv, value):
        """定时器回调：真正发出推迟的应答。返回 False 让 GLib 不再重复触发"""
        inv.return_value(value)
        return False

    def _reply_menu(self, inv, o, value):
        """菜单调用的成功应答：o.menu_delay > 0 时推迟到 GLib 定时器里再发。
        ┌─ What : 把 Gio.DBusMethodInvocation 留到定时器回调里再调 return_value
        │  Why  : 回归电池要复现「host 的菜单会话在应答到达前被销毁」——AboutToShow/GetLayout 各慢 600ms，
        │        期间连点右键，旧会话的应答才会落到新会话头上；应答内容在收到请求时就定下（与立即应答一致）
        │  When : AboutToShow / GetLayout 成功路径；错误应答仍立即返回
        │  How  : 伪代码：delay ≤ 0 → 立即答；否则 GLib.timeout_add(delay, _menu_done, inv, value)"""
        if o.menu_delay <= 0:
            self._menu_done(inv, value)
            return
        GLib.timeout_add(o.menu_delay, self._menu_done, inv, value)

    def _menu_method(self, conn, sender, path, iface, method, args, inv):
        a = args.unpack()
        o = self.by_menu.get(path)
        if o is None:
            inv.return_dbus_error('org.freedesktop.DBus.Error.UnknownObject', path)
            return
        if method == 'AboutToShow':
            # 日志在收到请求时立即记：host 一发请求假指示器就看得见，不管应答迟早
            o.log.append('AboutToShow:%d' % a[0])
            self._reply_menu(inv, o, GLib.Variant('(b)', (False,)))
        elif method == 'GetLayout':
            parent, depth = a[0], a[1]
            o.log.append('GetLayout:%d:%d' % (parent, depth))
            if parent == 4:
                node = menu_node(4, {'label': SV('s', 'Lazy submenu'), 'children-display': SV('s', 'submenu')},
                                 menu_lazy_child() if depth != 0 else [])
            elif parent == 0:
                node = menu_node(0, {'children-display': SV('s', 'submenu')}, menu_static() if depth != 0 else [])
            else:
                inv.return_dbus_error('org.freedesktop.DBus.Error.InvalidArgs', 'no such item')
                return
            rb = GLib.VariantBuilder.new(GLib.VariantType.new('(u(ia{sv}av))'))
            rb.add_value(GLib.Variant('u', 1))
            rb.add_value(node)
            self._reply_menu(inv, o, rb.end())
        elif method == 'Event':
            o.log.append('Event:%d:%s' % (a[0], a[1]))
            inv.return_value(None)
        elif method == 'GetGroupProperties':
            inv.return_value(GLib.Variant('(a(ia{sv}))', ([],)))
        elif method == 'GetProperty':
            inv.return_dbus_error('org.freedesktop.DBus.Error.InvalidArgs', 'no such property')
        else:
            inv.return_dbus_error('org.freedesktop.DBus.Error.UnknownMethod', method)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--id', type=int, default=1)
    ap.add_argument('--color', default='FF00FF')      # 品红：面板灰底上极易辨认
    ap.add_argument('--zcode', action='store_true', help='IconName/IconThemePath 读取报错（ZCode 形态）')
    ap.add_argument('--getall', action='store_true', help='GetAll 可用（否则报错，逼 host 逐项 Get）')
    ap.add_argument('--extra', action='append', default=[], metavar='路径:颜色',
                    help='同一进程再导出一个 SNI 对象到该路径（可多次），菜单对象在 <路径>/dbusmenu')
    ap.add_argument('--watcher', default='org.kde.StatusNotifierWatcher')
    a = ap.parse_args()
    loop = GLib.MainLoop()
    bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    rgb = tuple(int(a.color[i:i + 2], 16) for i in (0, 2, 4))
    extras = {}
    for e in a.extra:
        p, _, c = e.partition(':')
        if not p.startswith('/') or len(c) != 6:
            print('bad --extra %r (want /path:RRGGBB)' % e, file=sys.stderr, flush=True)
            return 2
        extras[p] = tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))
    item = FakeItem(bus, a.id, rgb, a.zcode, a.getall, extras)
    item.loop = loop
    Gio.bus_own_name(Gio.BusType.SESSION, item.name, Gio.BusNameOwnerFlags.NONE, None, None, None)
    watcher = Gio.DBusProxy.new_for_bus_sync(Gio.BusType.SESSION, Gio.DBusProxyFlags.DO_NOT_AUTO_START, None,
                                              a.watcher, '/StatusNotifierWatcher', a.watcher, None)
    # 主对象按 ZCode 形态只传总线名（路径缺省 /StatusNotifierItem）；其余对象传「总线名/路径」——
    # 规范里同一服务导出多个指示器时的登记写法
    watcher.call_sync('RegisterStatusNotifierItem', GLib.Variant('(s)', (item.name,)),
                      Gio.DBusCallFlags.NONE, 3000, None)
    print('fake item %s registered via %s' % (item.name, a.watcher), flush=True)
    for p in extras:
        watcher.call_sync('RegisterStatusNotifierItem', GLib.Variant('(s)', (item.name + p,)),
                          Gio.DBusCallFlags.NONE, 3000, None)
        print('fake item %s extra object %s registered' % (item.name, p), flush=True)
    try:
        loop.run()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == '__main__':
    sys.exit(main())
