#!/bin/bash
# tests/gui/sim.sh — KDE1 虚拟屏测试会话（仅虚拟屏 :95，绝不触碰真机 :0）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 在 Xvfb 虚拟屏 :95 上拉起一套完整 KDE1 会话（kwm/kpanel/kfm/kcompmgr…），
# │        供冒烟巡检、回归电池、延迟基准使用；另提供停止、状态、截图。
# │ Why  : 真机 :0 上是用户正在使用的桌面——测试绝不能在上面运行；且真机的配置、
# │        dbus、选择权都要与会话隔离。虚拟屏还必须可重复：每次从同一份配置快照
# │        出发，测试结果才可比较（回归/差分测试的前提）。
# │ Who  : tests/gui 下的其余脚本都经本脚本启动的会话工作。
# │ When : `start` 一次，随后跑各测试；`stop` 收场。
# │ Where: 运行期状态在 $K1T_ROOT（默认 /tmp/k1sim：home=真机配置快照副本，
# │        log=会话日志，shots=截图）；脚本本体在仓库里，重启不丢。
# │ How  : 伪代码——
# │         1. 清理 :95 上的残留进程（只杀 /proc/PID/environ 里 DISPLAY=:95 的）
# │         2. 起 Xvfb :95 WxHx24 +bs -dpi 96
# │         3. 灌入与真机等价的 X 资源
# │         4. 快照真机 ~/.kde ~/.qt ~/桌面 到 $K1T_ROOT/home（之后随便改，不回写真机）；
# │            并抹掉副本里指向真机路径的入口（书签、帮助历史、「最近文档」）；
# │            会话任务清单固定成一条 kvt 恢复任务（会话恢复测试的确定性前提，见 seed_session_tasks）
# │         5. 与真机其它资源的隔离：打印命令换成只落盘的桩（$K1T_ROOT/bin/lpr、lp…）；
# │            在用户的音频服务器上挂一个空输出设备并把会话的音频流引过去（提示音不出音箱）
# │         6. 全新环境 + 私有 dbus + im-launch startkde
# │            （K1T_PREFIX=<前缀> 时用该前缀树的 startkde，例如仓库 staging）
# │         stop 时卸载空音频设备（打印桩只是目录里的脚本，随 K1T_ROOT 存放）
# └────────────────────────────────────────────────────────────────────────────
# 用法：sim.sh start [WxH] [xfce|fresh] | stop | status | shot NAME
#   K1T_PREFIX   指定被测安装树（如 <仓库>/staging/usr/kde1）；缺省测系统已安装的 /usr/kde1
#   K1T_REAL_PRINT=1  不换打印桩（验收「打印接入 CUPS」时用：打印任务真的进系统队列）
#   K1T_AUDIO=1       不静音（人工听提示音时用）
#   K1T_GEOM     分辨率（默认 1920x1080；对齐用户真机用 1920x992）
#   K1T_COMPOSITOR=0  关闭会话合成器（差分测试用）
#   K1T_STATS=<秒>    合成器运行统计的输出间隔（缺省 600 秒；回归测试用短间隔）
#   K1T_TRACE=1       合成器逐事件追踪写进会话日志（排查漏画；量很大，只在定位时开）
set -u
DISP=:95
ROOT=${K1T_ROOT:-/tmp/k1sim}
H=$ROOT/home
# 真机主目录：snapshot() 只读地从这里复制 .kde/.qt/XDG 目录布局到沙箱 HOME。取调用方自己的主目录
# （环境没给时查 passwd），不写死某台机器的用户名——换用户、换机器，沙箱照样沿用那台机器真机的配置
REAL=${HOME:-$(getent passwd "$(id -un)" | cut -d: -f6)}
GEOM=${K1T_GEOM:-${GEOM:-1920x1080}}
MODE=${K1T_MODE:-xfce}

killdisp() {
  local pid
  # 只认「环境里写着 DISPLAY=:95」的进程——真机会话的同名进程环境是 :0，绝不会被误杀
  for pid in $(pgrep -u "$(id -un)" -x kfm; pgrep -u "$(id -un)" -x kpanel; pgrep -u "$(id -un)" -x krootwm; \
               pgrep -u "$(id -un)" -x kbgndwm; pgrep -u "$(id -un)" -x kwm; pgrep -u "$(id -un)" -x kaudioserver; \
               pgrep -u "$(id -un)" -x kwmsound; pgrep -u "$(id -un)" -x fcitx5; pgrep -u "$(id -un)" -x kcompmgr; \
               pgrep -u "$(id -un)" -x kfmwatcher; pgrep -u "$(id -un)" -x kreadconf; pgrep -u "$(id -un)" -x kcminit; \
               pgrep -u "$(id -un)" -x kcmdisplay; pgrep -u "$(id -un)" -x kcontrol; pgrep -u "$(id -un)" -x kvt; \
               pgrep -u "$(id -un)" -x kedit; pgrep -u "$(id -un)" -x kdehelp; pgrep -u "$(id -un)" -x maudio; \
               pgrep -u "$(id -un)" -x dbus-launch; pgrep -u "$(id -un)" -f startkde-kde1; pgrep -u "$(id -un)" -f 'bin/startkde$'; \
               pgrep -u "$(id -un)" -f "$ROOT/bin/kcompmgr"); do
    [ -d /proc/$pid ] || continue
    if tr '\0' '\n' < /proc/$pid/environ 2>/dev/null | grep -q "^DISPLAY=$DISP\$"; then
      kill -9 $pid 2>/dev/null
    fi
  done
  # 兜底：一切环境为 :95 的用户进程（冒烟巡检启动的任意程序）
  for pid in $(pgrep -u "$(id -un)"); do
    [ -r /proc/$pid/environ ] || continue
    [ "$pid" = "$$" ] && continue
    if tr '\0' '\n' < /proc/$pid/environ 2>/dev/null | grep -q "^DISPLAY=$DISP\$"; then
      kill -9 $pid 2>/dev/null
    fi
  done
  # Xvfb：按命令行里的显示号匹配
  for pid in $(pgrep -u "$(id -un)" -x Xvfb); do
    tr '\0' ' ' < /proc/$pid/cmdline 2>/dev/null | grep -q " :95 " && kill -9 $pid
  done
  sleep 1
}

# 会话恢复的确定性前提。
# ┌─ What : 把副本 kwmrc 的 [Session] tasks= 固定成一条 kvt 恢复任务，并删掉它对应的会话配置 kvtrc.<号>
# │ Why  : 回归电池 t_session_restore 断言「kwm 按清单拉起的 kvt 有合理的窗口尺寸」。这份清单以前
# │        直接照搬真机——真机上注销一次没开终端的会话，清单里就没有 kvt 了，测试随即失败
# │        （2026-11-29 实测）。沙箱的基线必须与真机当时碰巧的状态无关。
# │  Who  : snapshot() 调用；读到这份清单的是 kwm 的 restoreSession() 与回归电池的 t_session_restore
# │  When : 每次沙箱启动、rsync 完真机 .kde 之后（先照搬再改写，所以每次启动的结果一致）
# │  Where: 只改沙箱 HOME 副本（$K1T_ROOT/home）里的 kwmrc；真机的 kwmrc 只读不动
# │  How  : 伪代码：kwmrc 里有 [Session] 段 → 原位替换段内的 tasks= 行；没有该段 → 文件末尾追加一段；
# │          文件不存在 → 新建一份只含该段的。最后删 kvtrc.<数字>（清单在、会话配置不在，
# │          正是该测试要覆盖的「用户没走正常注销」情形）
# └────────────────────────────────────────────────────────────────────────────
seed_session_tasks() {
  local rc="$H/.kde/share/config/kwmrc" task='tasks=kvt -restore kvtrc.1,'
  mkdir -p "$H/.kde/share/config"
  if [ ! -f "$rc" ]; then
    printf '[Session]\n%s\n' "$task" > "$rc"
  elif grep -q '^\[Session\]' "$rc"; then
    awk -v t="$task" 'BEGIN{s=0} /^\[/{s=($0=="[Session]")} { if (s && $0 ~ /^tasks=/) print t; else print }' \
      "$rc" > "$rc.k1sim" && mv -f "$rc.k1sim" "$rc"
  else
    printf '\n[Session]\n%s\n' "$task" >> "$rc"
  fi
  rm -f "$H/.kde/share/config/kvtrc."[0-9]*
}

snapshot() {
  mkdir -p "$H"
  rsync -a --delete "$REAL/.kde/" "$H/.kde/"
  rsync -a --delete "$REAL/.qt/"  "$H/.qt/"
  seed_session_tasks
  mkdir -p "$H/.config"
  cp -f "$REAL/.config/user-dirs.dirs" "$H/.config/" 2>/dev/null
  cp -f "$REAL/.config/user-dirs.locale" "$H/.config/" 2>/dev/null
  rsync -a --delete "$REAL/桌面/" "$H/桌面/"
  for d in 下载 模板 公共 文档 音乐 图片 视频; do
    if [ -d "$REAL/$d" ]; then
      mkdir -p "$H/$d"
      if [ "$d" = "模板" ]; then rsync -a --delete "$REAL/模板/" "$H/模板/"; fi
    fi
  done
  [ -d "$REAL/.fonts" ] && rsync -a --delete "$REAL/.fonts/" "$H/.fonts/"
  # 回收站目录要存在（kfm 启动会往里放 .directory）
  mkdir -p "$H/.local/share/Trash/files"
  # 副本里不该留指向真机路径的入口：kfm 书签、帮助历史、「最近文档」里的条目都记着真机上的
  # 绝对路径，冒烟巡检的随机点击一旦点开，改动的就是真机文件
  rm -rf "$H/.kde/share/apps/kfm/bookmarks" "$H/.kde/share/apps/kdehelp/history"
  find "$H" -maxdepth 4 -type d -name Recent -prune -exec rm -rf {} + 2>/dev/null
  return 0
}

# 打印桩：与真机 CUPS 隔离。QPrinter（TQt3）与 kedit/klpq 都是按 PATH 调 lpr / lp，
# 把同名脚本放在会话 PATH 的最前面即可截住：作业内容原样落进 $ROOT/print/，
# jobs.log 记下每次调用（带参数），程序一侧看到的是「打印成功」。
print_stubs() {
  local d="$ROOT/bin" stub
  mkdir -p "$d"
  for stub in lpr lp; do
    cat > "$d/$stub" <<STUB
#!/bin/sh
# 沙箱打印桩（由 tests/gui/sim.sh 生成，仅 :95 沙箱会话的 PATH 里可见）：不送系统 CUPS，作业落盘。
# 参数解析：带单独参数的选项（lpr 的 -P 队列 / -J 标题…，lp 的 -d 目标 / -n 份数…）连参数一起跳过，
# 其余非选项参数都当文件；没有文件就读标准输入。
ROOT=\${K1T_ROOT:-/tmp/k1sim}
mkdir -p "\$ROOT/print"
f="\$ROOT/print/\$(date +%Y%m%d-%H%M%S)-\$\$.prn"
files=""
skip=""
for a in "\$@"; do
  if [ -n "\$skip" ]; then skip=""; continue; fi
  case "\$a" in
    -P|-J|-T|-C|-U|-i|-o|-\#|-d|-n|-t|-q) skip=1 ;;
    -*) ;;
    *) files="\$files \$a" ;;
  esac
done
if [ -n "\$files" ]; then cat \$files > "\$f" 2>/dev/null; else cat > "\$f"; fi
echo "\$(date '+%F %T') $stub \$* -> \$f (\$(wc -c < "\$f") bytes)" >> "\$ROOT/print/jobs.log"
exit 0
STUB
    chmod +x "$d/$stub"
  done
  # 队列查询一律「空」：界面里列不出真机打印机，也就不会往真机队列提交
  for stub in lpq lpstat lprm; do
    printf '#!/bin/sh\n# 沙箱打印桩（由 tests/gui/sim.sh 生成）：队列查询恒为空\nexit 1\n' > "$d/$stub"
    chmod +x "$d/$stub"
  done
}

# 静音：在用户的音频服务器上挂一个空输出设备 k1sim_null，会话的音频流（padsp → PulseAudio 协议）
# 都进它——测试触发的提示音不会从用户音箱里放出来，而音频代码路径照常走通。
# 模块只在沙箱存续期间存在，stop 时卸载；模块号记在 $ROOT/pulse_null_module。
audio_mute() {
  local m
  rm -f "$ROOT/pulse_null_module" "$ROOT/pulse_sink"
  # 上次没经 stop 收场（沙箱被直接重启）时，先卸掉遗留的同名设备，否则 load-module 会因重名失败
  for m in $(pactl list short modules 2>/dev/null | awk '/k1sim_null/{print $1}'); do
    pactl unload-module "$m" 2>/dev/null
  done
  if [ -n "${K1T_AUDIO:-}" ]; then return 0; fi
  m=$(pactl load-module module-null-sink sink_name=k1sim_null 2>/dev/null) || m=""
  if [ -n "$m" ]; then
    echo "$m" > "$ROOT/pulse_null_module"
    echo k1sim_null > "$ROOT/pulse_sink"
  else
    echo "提示：无法在音频服务器上挂空输出设备（pactl 不可用或服务器不支持），沙箱里的提示音会从本机音箱放出" >&2
  fi
}

audio_unmute() {
  local m
  if [ -f "$ROOT/pulse_null_module" ]; then
    m=$(cat "$ROOT/pulse_null_module")
    pactl unload-module "$m" 2>/dev/null
  fi
  rm -f "$ROOT/pulse_null_module" "$ROOT/pulse_sink"
}

case "${1:-}" in
start)
  GEOM=${2:-$GEOM}; MODE=${3:-$MODE}
  killdisp
  W=${GEOM%x*}; HH=${GEOM#*x}
  snapshot
  mkdir -p "$ROOT/log" "$ROOT/shots"
  audio_mute
  [ -n "${K1T_REAL_PRINT:-}" ] || print_stubs
  : > $ROOT/log/session.log
  Xvfb $DISP -screen 0 ${W}x${HH}x24 +bs -dpi 96 -nolisten tcp -noreset \
        >$ROOT/log/xvfb.log 2>&1 &
  for i in $(seq 1 50); do xdpyinfo -display $DISP >/dev/null 2>&1 && break; sleep 0.1; done
  for f in $(run-parts --list /etc/X11/Xresources 2>/dev/null); do
    xrdb -display $DISP -merge "$f"
  done
  if [ "$MODE" = "xfce" ]; then
    # 真机 :0 实测留下的资源（xfsettingsd 写入、登录 KDE1 时仍在同一 X 服务器上）
    xrdb -display $DISP -merge <<'RES'
Xcursor.size:	0
Xcursor.theme:
Xcursor.theme_core:	1
Xft.hintstyle:	hintnone
Xft.rgba:	none
RES
  fi
  (
    # 全新环境：不继承调用方任何会话变量（DISPLAY/DBUS/KDEDIR 一律在此重设）
    export HOME=$H USER=$(id -un) LOGNAME=$(id -un) SHELL=/bin/bash
    export PATH=/usr/local/bin:/usr/bin:/bin:/usr/local/games:/usr/games
    # 打印桩排在 PATH 最前（见 print_stubs）
    if [ -z "${K1T_REAL_PRINT:-}" ] && [ -d "$ROOT/bin" ]; then export PATH="$ROOT/bin:$PATH"; fi
    # 静音：会话的音频流进空输出设备（见 audio_mute）
    [ -f "$ROOT/pulse_sink" ] && export PULSE_SINK=$(cat "$ROOT/pulse_sink")
    # 会话语言可由 K1T_LANG 指定（缺省简体中文）：用于验证「语言是可选项——跟随登录语言」
    export LANG="${K1T_LANG:-zh_CN.UTF-8}"
    export LANGUAGE="$(echo "${LANG%%.*}" | tr '_' ':')"
    export DISPLAY=$DISP XDG_SESSION_TYPE=x11 XDG_SESSION_CLASS=user
    export XDG_RUNTIME_DIR=/run/user/$(id -u)
    export XDG_CURRENT_DESKTOP=KDE1 XDG_SESSION_DESKTOP=KDE1 DESKTOP_SESSION=kde1
    unset DBUS_SESSION_BUS_ADDRESS DBUS_SESSION_BUS_PID DBUS_SESSION_BUS_WINDOWID KDE1_COMPOSITOR
    [ "${K1T_COMPOSITOR:-1}" = "0" ] && export KDE1_COMPOSITOR=0
    # 合成器统计间隔（秒）：回归测试用短间隔以便在一次会话内取到统计行
    [ -n "${K1T_STATS:-}" ] && export KDE1_COMPOSITOR_STATS="$K1T_STATS"
    # 合成器事件追踪（排查「窗口已映射却没画出来」这类间歇问题；延迟门禁定位用）
    [ -n "${K1T_TRACE:-}" ] && export KDE1_COMPOSITOR_TRACE=1
    eval "$(dbus-launch --sh-syntax --exit-with-session)"
    export DBUS_SESSION_BUS_ADDRESS DBUS_SESSION_BUS_PID
    cd "$H"
    if [ -n "${K1T_PREFIX:-}" ]; then
      export KDEDIR="$K1T_PREFIX" TQTDIR="$K1T_PREFIX/tqt3"
      export PATH="$K1T_PREFIX/bin:$PATH"
      export LD_LIBRARY_PATH="$K1T_PREFIX/lib:$K1T_PREFIX/tqt3/lib"
      exec /usr/bin/im-launch "$K1T_PREFIX/bin/startkde"
    fi
    exec /usr/bin/im-launch /usr/bin/startkde-kde1
  ) >> $ROOT/log/session.log 2>&1 &
  # 等到 kpanel、kfm、kwm 都起来（至多 40 秒）
  for i in $(seq 1 200); do
    n=$(for p in $(pgrep -u "$(id -un)" -x 'kwm|kpanel|kfm' 2>/dev/null); do
         tr '\0' '\n' < /proc/$p/environ 2>/dev/null | grep -q "^DISPLAY=$DISP\$" && echo x; done | wc -l)
    [ "$n" -ge 3 ] && break; sleep 0.2
  done
  # 再等到画面静止：三个进程在，不等于壁纸、桌面图标、面板时钟都已经画完。紧接着跑的回归电池
  # 拿这一刻的画面当参考帧，晚画上来的内容会被当成「残影」（连续两张相隔 1 秒的全屏截图相同
  # 才算静止；至多再等 25 秒。面板时钟跨分钟时会多等一轮，无妨）
  (
    import -display $DISP -window root "$ROOT/shots/_settle0.png" 2>/dev/null
    same=0
    for i in $(seq 1 25); do
      sleep 1
      import -display $DISP -window root "$ROOT/shots/_settle1.png" 2>/dev/null
      d=$(compare -metric AE "$ROOT/shots/_settle0.png" "$ROOT/shots/_settle1.png" null: 2>&1)
      if [ "$d" = "0" ]; then same=$((same+1)); else same=0; fi
      mv -f "$ROOT/shots/_settle1.png" "$ROOT/shots/_settle0.png"
      [ "$same" -ge 2 ] && break
    done
    rm -f "$ROOT/shots/_settle0.png"
  )
  echo "started: display=$DISP geom=$GEOM mode=$MODE home=$H prefix=${K1T_PREFIX:-/usr/kde1}"
  ;;
stop)
  killdisp
  audio_unmute
  echo "stopped"
  ;;
status)
  echo "--- :95 processes ---"
  for pid in $(pgrep -u "$(id -un)" -x 'kfm|kpanel|krootwm|kbgndwm|kwm|kcompmgr|kvt|fcitx5' 2>/dev/null; \
              pgrep -u "$(id -un)" -f 'bin/startkde$'); do
    d=$(tr '\0' '\n' < /proc/$pid/environ 2>/dev/null | grep "^DISPLAY=" )
    echo "$pid $(cat /proc/$pid/comm 2>/dev/null) $d"
  done | grep ":95" || true
  ;;
shot)
  NAME=${2:-shot}
  mkdir -p "$ROOT/shots"
  import -display $DISP -window root "$ROOT/shots/$NAME.png" && echo "$ROOT/shots/$NAME.png"
  ;;
*)
  echo "用法: sim.sh start [WxH] [xfce|fresh] | stop | status | shot NAME" >&2; exit 1
  ;;
esac
