#!/bin/sh
# ─────────────────────────────────────────────────────────────────────────────
# sandbox.sh — KDE1 后台测试沙箱（Xvfb + fcitx5 + x11vnc）
#
# Written with GLM-5.3 (Z.ai) for the KDE1 Revival Project
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
#
# ┌─ What : 在虚拟显示 :99 上后台拉起一套完整 KDE1 桌面（kwm/kpanel/kfm/krootwm
# │        + fcitx5 输入法 + padsp 音效转发），并经 x11vnc 暴露为本机 VNC 服务，
# │        供开发者在 XFCE 等宿主会话里用 Remmina 随时进入体验，不必注销切换。
# │  Why  : 正式体验须从 lightdm 注销换会话，打断工作流；沙箱让"边开发边试"
# │        随时可做，且完全不触碰 lightdm 与宿主桌面。
# │  Who  : 开发者手工运行；依赖 staging/ 构建产物、Xvfb、x11vnc（apt 安装）、
# │        fcitx5（+ chinese-addons 拼音）、padsp；缺组件会在输出里明确提示。
# │  When : `start` 手动拉起，常驻后台直至 `stop` 或关机；`status` 查看状态；
# │        `stop` 整组清理，不留游离进程。
# │  Where: 显示 :99 / VNC 127.0.0.1:5901（仅本机可连）；日志与 PID 文件在
# │        <XDG 运行目录>/kde1-sandbox/（无 XDG 运行目录时 /tmp/kde1-sandbox-<uid>，
# │        见下方 RUN 处说明）；二进制一律取自本仓库 staging 树（开发版），
# │        与 deb 安装版 /usr/kde1 互不影响。
# │  How  : 伪代码——
# │        start:
# │          1. 健康检查：staging 产物、外部工具齐备；:99 未被占用（锁文件
# │             存在且属主进程存活则拒绝重复启动）
# │          2. 起 Xvfb :99（1280x960x24，xdpyinfo 轮询至就绪）→ 为 fcitx5 自起一条
# │             私有会话 DBus（与宿主总线隔离，避免 org.fcitx.Fcitx5 总线名冲突）→
# │             起 fcitx5（为 :99 提供 XIM 服务，KDE1/TQt3 经 XMODIFIERS 接入）
# │             → 以 setsid 拉起 startkde（kwm 经 exec 链成为进程组锚点）；
# │             会话环境与 deb 安装版包装模板 staging-integration/startkde-kde1.in
# │             完全一致：KDEDIR/TQTDIR/PATH + LD_LIBRARY_PATH（含 tqt3/lib）；
# │             音效只导出 KDE1_PULSEDSP=<libpulsedsp.so 路径>，由 startkde 拉起
# │             kaudioserver 时做进程级 LD_PRELOAD——把 /dev/dsp 的 OSS 调用转发到
# │             PipeWire/PulseAudio（不调用 padsp 命令——其自带的预载路径模板在
# │             Debian 12 上损坏，且 LD_PRELOAD 必须写库文件路径；不做全会话预载——
# │             模板与 startkde 均注明其破坏拖放事件链）→
# │             起 x11vnc（仅监听 127.0.0.1，免密码，-forever 支持断开重连）
# │          3. 各组件 PID 落盘；就绪探测：等待 startkde 的 exec 链走完、
# │             锚点进程变为 kwm 即视为会话可用
# │        stop: 逆序定点清理——x11vnc → startkde 整个进程组（kill 负 PID，
# │              覆盖 kpanel/kfm/krootwm/kwmsound/kbgndwm 等全部子进程）→
# │              kaudioserver（daemon() 自守护会脱离进程组，故单独记 PID）→
# │              fcitx5 → 私有 DBus → Xvfb；最后清 PID 文件与 X 锁文件。
# │              全程只按记录的 PID 精确清理，严禁按名字全局 pkill——
# │              宿主会话里可能存在同名进程（如用户自己的 fcitx5）。
# ─────────────────────────────────────────────────────────────────────────────

set -u

REPO=$(cd "$(dirname "$0")" && pwd)
BIN="$REPO/staging/usr/kde1/bin"
# 运行目录（What/Why/How）：
#   What: 存放各组件 PID 文件与日志；status / stop 也从这里取 PID
#   Why : 旧值 /tmp/kde1-sandbox 固定且位于全局可写的 /tmp——多用户机器上他人可抢先创建该目录
#         （或做成符号链接），本用户就把 PID/日志写进对方可控的位置；do_stop 按 pid 文件 kill，
#         PID 被篡改可诱导当前用户杀掉自己的任意进程
#   How : 伪代码：基目录 = XDG_RUNTIME_DIR（已设且存在）→ 否则 /run/user/<uid>（存在则用；
#         二者均仅属主可访问，重启即清空，不留陈旧 PID）→ 否则退回 /tmp/kde1-sandbox-<uid>
#         （按 uid 命名，避开他人的目录）；do_start 里 mkdir -p 后校验属主 = 当前用户，不是则拒绝启动。
#         可用 KDE1_SANDBOX_RUN 显式指定（start 与 stop/status 须在同一环境下执行）
if [ -n "${KDE1_SANDBOX_RUN:-}" ]; then
    RUN="$KDE1_SANDBOX_RUN"
elif [ -n "${XDG_RUNTIME_DIR:-}" ] && [ -d "$XDG_RUNTIME_DIR" ]; then
    RUN="$XDG_RUNTIME_DIR/kde1-sandbox"
elif [ -d "/run/user/$(id -u)" ]; then
    RUN="/run/user/$(id -u)/kde1-sandbox"
else
    RUN="/tmp/kde1-sandbox-$(id -u)"
fi
DISP=:99
VNCPORT=5901

# is_alive PID文件: 文件存在且其中记录的进程仍存活则为真
is_alive() { [ -f "$1" ] && kill -0 "$(cat "$1" 2>/dev/null)" 2>/dev/null; }

do_start() {
    # 运行目录：建不出来或属主不是当前用户（被人抢占）都拒绝启动——PID 文件写进他人可控目录，
    # stop 时按里面的 PID kill 就是在替别人杀进程
    mkdir -p "$RUN" || { echo "错误: 无法创建运行目录 $RUN" >&2; exit 1; }
    if [ "$(stat -c %u "$RUN" 2>/dev/null)" != "$(id -u)" ]; then
        echo "错误: 运行目录 $RUN 不属于当前用户，拒绝使用（被他人抢占？可设 KDE1_SANDBOX_RUN 另指目录）" >&2
        exit 1
    fi

    # 健康检查①：staging 产物与外部工具
    if [ ! -x "$BIN/startkde" ]; then
        echo "错误: staging 未构建（缺 $BIN/startkde），请先运行 ./build.sh" >&2
        exit 1
    fi
    for tool in Xvfb x11vnc fcitx5; do
        command -v "$tool" >/dev/null 2>&1 || {
            echo "错误: 缺少 $tool，请先安装（x11vnc 为 apt 包；fcitx5 见 README 依赖清单）" >&2
            exit 1
        }
    done

    # 健康检查②：:99 占用情况——X 锁文件存在且其记录的 PID 存活，说明已有 X server
    if [ -e /tmp/.X99-lock ] && kill -0 "$(cat /tmp/.X99-lock 2>/dev/null)" 2>/dev/null; then
        echo "错误: 显示 :99 已被占用，沙箱可能已在运行（./sandbox.sh status 查看）" >&2
        exit 1
    fi
    rm -f /tmp/.X99-lock /tmp/.X99-unix/X99 2>/dev/null

    # ① Xvfb：沙箱的"屏幕"。-nolisten tcp 只留本机 unix 套接字，不对外网开放
    #    [KDE1 Revival 2026] 几何可用 KDE1_SANDBOX_GEOM 覆盖（如 1920x976，
    #    用于验证用户 VirtualBox 大屏场景：面板满宽、壁纸铺满、字体清单）
    XVFB_GEOM="${KDE1_SANDBOX_GEOM:-1280x960}"
    Xvfb $DISP -screen 0 ${XVFB_GEOM}x24 -dpi 96 -nolisten tcp >"$RUN/xvfb.log" 2>&1 &
    echo $! > "$RUN/xvfb.pid"
    # 就绪探测（What/Why/How）：此前固定 sleep 1——慢机器上 Xvfb 未就绪时 startkde 的 kcontrol -init
    #   打不开显示而失败，会话残缺。有 xdpyinfo（x11-utils）则轮询至多 5 秒（同 tests/gui/sim.sh），
    #   没有则退回 sleep 1
    if command -v xdpyinfo >/dev/null 2>&1; then
        i=0
        while [ "$i" -lt 50 ]; do
            DISPLAY=$DISP xdpyinfo >/dev/null 2>&1 && break
            sleep 0.1
            i=$((i + 1))
        done
    else
        sleep 1
    fi
    if ! is_alive "$RUN/xvfb.pid"; then
        echo "错误: Xvfb 启动失败，详见 $RUN/xvfb.log" >&2
        exit 1
    fi

    # ② fcitx5 专属私有会话 DBus：若复用宿主总线，与宿主 fcitx5 抢
    #    org.fcitx.Fcitx5 总线名会互踢；私有总线彻底隔离。停机时按记录 PID 回收。
    #    注意必须先清掉继承来的总线地址——dbus-launch 一旦检测到
    #    DBUS_SESSION_BUS_ADDRESS 已设置就会直接复用既有总线而不新建。
    unset DBUS_SESSION_BUS_ADDRESS DBUS_SESSION_BUS_PID 2>/dev/null
    if command -v dbus-launch >/dev/null 2>&1; then
        eval "$(dbus-launch --sh-syntax 2>/dev/null)"
        [ -n "${DBUS_SESSION_BUS_PID:-}" ] && echo "$DBUS_SESSION_BUS_PID" > "$RUN/dbus.pid"
        echo "${DBUS_SESSION_BUS_ADDRESS:-}" > "$RUN/dbus.addr"
    fi

    # ③ fcitx5：为 :99 注册 XIM 服务器（前台运行 + setsid，$! 即其真实 PID）。
    #    DISPLAY 必须显式指向 :99——否则继承外层 shell 的 :0 会去宿主显示器
    #    注册 XIM，与宿主输入法冲突而永远 "Failed to open xim"。
    #    中文切换默认快捷键 Ctrl+Space；拼音来自 fcitx5-chinese-addons。
    # [KDE1 Revival 2026] 立即启动 + 替换陈旧实例（与模板 startkde-kde1.in 2026-09-02 的决定一致）：
    #    不再 sleep 4——下方会话环境先导出 XMODIFIERS=@im=fcitx，输入法却要 4 秒后才存在，这个窗口期里
    #    真机会话实测登录进程在 libX11 段错误（模板注记）。托盘停靠无需等待：fcitx5 的 SNI 客户端
    #    经 DBus NameOwnerChanged 监听 watcher 上线，kpanel 就绪后自动挂载。-r 为 fcitx5 官方的
    #    replace 机制，替换上一轮沙箱可能残留的 :99 实例。
    DISPLAY=$DISP XMODIFIERS=@im=fcitx setsid fcitx5 -r >"$RUN/fcitx.log" 2>&1 &
    echo $! > "$RUN/fcitx.pid"

# [KDE1 Revival 2026] libpulsedsp 连 PulseAudio/PipeWire 走 XDG runtime 目录
# （systemd 会话通常已设；干净环境缺失时 padsp 静默丢流，实测补齐后有流）
if [ -z "${XDG_RUNTIME_DIR:-}" ] && [ -d "/run/user/$(id -u)" ]; then
    export XDG_RUNTIME_DIR="/run/user/$(id -u)"
fi

    # 音效兼容：libpulsedsp 把 OSS /dev/dsp 调用转发到 PulseAudio/PipeWire。
    # [KDE1 Revival 2026-11] 只导出路径变量 KDE1_PULSEDSP、由 startkde 拉起 kaudioserver 时做
    #   进程级 LD_PRELOAD 注入——与模板 startkde-kde1.in（2026-09-07）及 kdebase/kfm/startkde 一致。
    #   此前这里对整个会话 LD_PRELOAD：kwm/kfm/kpanel 等全部进程被注入 libpulsedsp 的 open/select
    #   钩子，拖放事件链失效（模板与 startkde 注记：真机与复刻环境均实测图标拖动全废），在沙箱里
    #   验证拖放相关修改会得到与真机会话相反的结论。探测顺序与模板相同；未找到则留空（无音效不影响画面）
    PULSEDSP=""
    for _pd in /usr/lib/x86_64-linux-gnu/pulseaudio/libpulsedsp.so \
               /usr/lib/pulseaudio/libpulsedsp.so; do
        [ -f "$_pd" ] && PULSEDSP="$_pd" && break
    done

    # ④ KDE1 会话本体。setsid 使其自成进程组（PGID = 该 PID），stop 时
    #    kill 负 PID 一组全收。环境变量与 deb 安装版包装模板
    #    staging-integration/startkde-kde1.in 保持一致（staging 前缀替换）：
    #    TQt3 运行库在 tqt3/lib 下，LD_LIBRARY_PATH 少了它必然报
    #    "libtqt-mt.so.3: cannot open"——这是本脚本第一版踩过的坑。
    KDEDIR="$REPO/staging/usr/kde1"
    setsid env KDEDIR="$KDEDIR" TQTDIR="$KDEDIR/tqt3" \
        PATH="$KDEDIR/bin:$PATH" \
        LD_LIBRARY_PATH="$KDEDIR/lib:$KDEDIR/tqt3/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
        LANG=zh_CN.UTF-8 DISPLAY=$DISP XMODIFIERS=@im=fcitx \
        KDE1_PULSEDSP="$PULSEDSP" \
        "$BIN/startkde" >"$RUN/session.log" 2>&1 &
    echo $! > "$RUN/session.pid"

    # ⑤ x11vnc：把 :99 映射为本机 VNC。-forever 保证 Remmina 断开后服务不退。
    #    不用 -bg（自守护后拿不到 PID）——直接前台进程丢后台跑，$! 即真实 PID。
    x11vnc -display $DISP -rfbport $VNCPORT -localhost -shared -forever -nopw \
        -quiet -o "$RUN/vnc.log" &
    echo $! > "$RUN/vnc.pid"
    sleep 1
    if ! is_alive "$RUN/vnc.pid"; then
        echo "错误: x11vnc 启动失败，详见 $RUN/vnc.log" >&2
        do_stop
        exit 1
    fi

    # ⑥ kaudioserver 用 daemon() 自守护、脱离了会话进程组，需单独记 PID。
    #    只认本次沙箱（DISPLAY=:99）的实例：按 /proc/<pid>/environ 过滤，而不是全局 pgrep -n 取"最新"——
    #    同机可能同时跑着 tests/gui/sim.sh 的 :95 会话或用户真机 KDE1 会话，取错 PID 会在 stop 时
    #    误杀别人的 kaudioserver（environ 只对本用户进程可读，他人的 pid 自然被跳过）。
    #    最多等 10 秒：startkde 先 kcontrol -init、再 sleep 1 才拉起 kaudioserver，慢机器上固定 3 秒不够；
    #    超时则不记 PID（与此前一致，stop 时仅靠进程组与 Xvfb 退出收场）
    k1_audio_pid=""
    i=0
    while [ "$i" -lt 10 ]; do
        for pid in $(pgrep -x kaudioserver 2>/dev/null); do
            if tr '\0' '\n' < "/proc/$pid/environ" 2>/dev/null | grep -qx "DISPLAY=$DISP"; then
                k1_audio_pid="$pid"
            fi
        done
        [ -n "$k1_audio_pid" ] && break
        sleep 1
        i=$((i + 1))
    done
    [ -n "$k1_audio_pid" ] && echo "$k1_audio_pid" > "$RUN/kaudioserver.pid"

    # 就绪探测：startkde 内部有约 9 秒分级 sleep，末尾 exec kwm；锚点进程
    # 变为 kwm 即会话成型（最多等 30 秒，超时仅提示不失败——可能仍在启动中）
    i=0
    while [ "$i" -lt 30 ]; do
        if [ "$(ps -o comm= -p "$(cat "$RUN/session.pid" 2>/dev/null)" 2>/dev/null)" = "kwm" ]; then
            break
        fi
        sleep 1
        i=$((i + 1))
    done

    echo "── KDE1 沙箱已启动 ──────────────────────────────────"
    echo "  进入方式 : Remmina → 协议 VNC → 地址 127.0.0.1:$VNCPORT （免密码）"
    echo "  中文输入 : 窗口内 Ctrl+Space 切换 fcitx5 拼音"
    echo "  会话状态 : $(do_status | tr '\n' ' ')"
    echo "  日志目录 : $RUN/"
    echo "  停止沙箱 : ./sandbox.sh stop"
    echo "──────────────────────────────────────────────────────"
}

do_stop() {
    # 逆序定点清理；kill 负 PID = 回收整个进程组（kwm 及其兄弟子进程）
    if is_alive "$RUN/vnc.pid"; then kill "$(cat "$RUN/vnc.pid")" 2>/dev/null; fi
    if [ -f "$RUN/session.pid" ]; then
        kill -- -"$(cat "$RUN/session.pid")" 2>/dev/null
    fi
    if is_alive "$RUN/kaudioserver.pid"; then kill "$(cat "$RUN/kaudioserver.pid")" 2>/dev/null; fi
    if is_alive "$RUN/fcitx.pid"; then kill "$(cat "$RUN/fcitx.pid")" 2>/dev/null; fi
    if is_alive "$RUN/dbus.pid"; then kill "$(cat "$RUN/dbus.pid")" 2>/dev/null; fi
    if is_alive "$RUN/xvfb.pid"; then kill "$(cat "$RUN/xvfb.pid")" 2>/dev/null; fi
    rm -f "$RUN"/vnc.pid "$RUN"/session.pid "$RUN"/kaudioserver.pid \
          "$RUN"/fcitx.pid "$RUN"/dbus.pid "$RUN"/dbus.addr "$RUN"/xvfb.pid
    rm -f /tmp/.X99-lock /tmp/.X99-unix/X99 2>/dev/null
    echo "沙箱已停止（日志保留于 $RUN/）"
}

do_status() {
    for name in session fcitx xvfb vnc kaudioserver dbus; do
        pidfile="$RUN/$name.pid"
        if [ ! -f "$pidfile" ]; then
            echo "$name=未启动"
        elif is_alive "$pidfile"; then
            comm=$(ps -o comm= -p "$(cat "$pidfile")" 2>/dev/null)
            echo "$name=运行中($comm)"
        else
            echo "$name=已退出"
        fi
    done
}

case "${1:-}" in
    start)  do_start ;;
    stop)   do_stop ;;
    status) do_status ;;
    *)
        echo "用法: $0 {start|stop|status}" >&2
        echo "  start  在 :99 后台拉起 KDE1 沙箱，VNC 端口 127.0.0.1:$VNCPORT" >&2
        echo "  stop   定点清理沙箱全部进程" >&2
        echo "  status 查看各组件状态" >&2
        exit 1
        ;;
esac
