/* xgrab.c — 持有键盘抓取 N 秒的辅助客户（回归电池 kwm「对话框抓取重试」测试的配套工具，仅 :95 沙箱）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : xgrab <秒数>  —— 连上显示后对根窗 XGrabKeyboard，持有指定秒数后释放并退出；
 *          抓取成功时立刻在 stderr 打一行「xgrab: XGrabKeyboard -> 0」（GrabSuccess），调用方等到它再继续。
 * │ Why  : 回归电池要验证「别的客户抢到键盘期间 kwm 弹迷你命令行不会自旋」——kwm 的对话框要先抓到键盘才显示，
 * │        抓不到时原实现是无休眠的 while 重试（CPU 100%），修法是最多 50 次 × 10ms 后放弃抓取继续显示。
 * │        xdotool 没有「抓键盘」的命令，用一个几十行的 Xlib 小程序模拟抢先抓取的客户最直接。
 * │ Who  : regression.py 的 t_kwm_grab_retry（现场编译到 $K1T_ROOT/tools/xgrab，与 latency.py 编 xprobe 同法）。
 * │ When : 测试需要「键盘被别人抓着」的那几秒。
 * │ Where: 虚拟屏 :95（DISPLAY 由调用方经 run.sh 给出，本程序只连环境里的显示，不碰别的）。
 * │ How  : 伪代码：解析秒数 → XOpenDisplay → XGrabKeyboard(root, owner_events=True, Async, Async) →
 * │        打印结果并 XSync → 失败则退出码 2 → sleep(秒数) → XUngrabKeyboard → XSync → 关显示退出 0
 * └──────────────────────────────────────────────────────────────────────────── */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int secs = argc > 1 ? atoi(argv[1]) : 3;
    Display *d;
    Window root;
    int rc;

    d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "xgrab: 无法打开显示（DISPLAY=%s）\n", getenv("DISPLAY") ? getenv("DISPLAY") : "(未设)");
        return 1;
    }
    root = DefaultRootWindow(d);
    rc = XGrabKeyboard(d, root, True, GrabModeAsync, GrabModeAsync, CurrentTime);
    fprintf(stderr, "xgrab: XGrabKeyboard -> %d\n", rc);
    XSync(d, False);
    if (rc != GrabSuccess) {
        XCloseDisplay(d);
        return 2;
    }
    sleep(secs);
    XUngrabKeyboard(d, CurrentTime);
    XSync(d, False);
    XCloseDisplay(d);
    return 0;
}
