/* xprobe.c — 交互延迟测量用的像素探针（延迟门禁 latency.py 的配套工具，仅 :95 沙箱）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : 三种用法：
 * │          xprobe pixel <x> <y>                打印屏幕上该点的像素（RRGGBB）
 * │          xprobe wait   <x> <y> <timeout_ms>  连上显示、读到起始像素后先打印一行「ready <t0>」
 * │                                               （握手：调用方读到它才发出输入），然后轮询该点直到
 * │                                               像素改变，打印「从 t0 到改变的毫秒数」（CLOCK_MONOTONIC
 * │                                               毫秒；超时只打印 timeout）
 * │          xprobe trace  <x> <y> <duration_ms> 在给定时长内跟踪该点像素，每次变化打印一行
 * │                                               「从启动起的毫秒数 RRGGBB」（排查测量干扰时用）
 * │        调用方（latency.py）用同一时钟记下点击时刻，两者相减即「点击 → 画面出现」的延迟。
 * │        [KDE1 Revival 2026-11] 握手行的来由：以前调用方起探针后只睡固定的 60 毫秒就点击——机器繁忙时
 * │        探针可能在点击之后才读到起始像素：菜单已画出则「没有变化」→ 超时 → 整项误报；恰在画到一半
 * │        时启动则测得偏小。现在调用方等到 ready 才发输入，并以 t0 校验探针确实先于点击就位
 * │  Why  : 延迟门禁要量「输入之后画面上什么时候真的出现了」。最初用 ImageMagick 的 import 取像素，
 * │        但 import 截屏时会 XGrabServer（实测：轮询期间其它客户端的往返从 20 毫秒涨到 170 毫秒），
 * │        把被测程序的绘制请求饿住——量出来的「菜单映射后几百毫秒才上屏」全是观测者效应。
 * │        XGetImage 取根窗 1×1 像素不抓服务器、单次不到 1 毫秒，对被测系统没有干扰。
 * │  Who  : latency.py（现场编译到 $K1T_ROOT/tools/xprobe）。
 * │  When : 延迟门禁执行时。
 * │  Where: 任何 X 显示（测试侧强制 :95）；只处理真彩色视觉（Xvfb 缺省 24 位）。
 * │  How  : 伪代码：
 * │          连接显示 → 取根窗 → 读起始像素
 * │          wait ：输出并刷出「ready t0」（stdout 接的是管道、全缓冲，必须显式 fflush）
 * │                 循环 { 读像素；与起始不同 → 输出「从 t0 起的毫秒数」；休眠 1 毫秒 } 直到超时 → 输出 timeout
 * │          trace：循环 { 读像素；与上次不同 → 输出；休眠 1 毫秒 } 直到时长用尽
// └──────────────────────────────────────────────────────────────────────────── */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

/* 读根窗 (x,y) 一点；按 24/32 位像素格式拼成 RRGGBB；失败返回 -1 */
static long peek(Display *dpy, int x, int y)
{
    XImage *im = XGetImage(dpy, DefaultRootWindow(dpy), x, y, 1, 1, AllPlanes, ZPixmap);
    if (!im)
        return -1;
    unsigned long p = XGetPixel(im, 0, 0);
    XDestroyImage(im);
    Visual *v = DefaultVisual(dpy, DefaultScreen(dpy));
    /* 只处理真彩色（Xvfb 默认 24 位）；其它视觉返回 -1 */
    if (v->class != TrueColor)
        return -1;
    return ((p & v->red_mask) * 255 / v->red_mask) * 65536L
         + ((p & v->green_mask) * 255 / v->green_mask) * 256L
         + ((p & v->blue_mask) * 255 / v->blue_mask);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "用法: xprobe pixel <x> <y> | xprobe wait <x> <y> <timeout_ms>\n");
        return 2;
    }
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        fprintf(stderr, "xprobe: 无法连接显示\n");
        return 2;
    }
    int x = atoi(argv[2]), y = atoi(argv[3]);
    long t0 = now_ms();
    long c0 = peek(dpy, x, y);
    if (c0 < 0) {
        fprintf(stderr, "xprobe: 读像素失败\n");
        return 2;
    }
    if (strcmp(argv[1], "pixel") == 0) {
        printf("%06lX\n", c0);
        return 0;
    }
    if (strcmp(argv[1], "wait") == 0 && argc >= 5) {
        long limit = atol(argv[4]);
        /* 握手：起始像素已到手，先把启动时刻报给调用方（它读到才发输入） */
        printf("ready %ld\n", t0);
        fflush(stdout);
        for (;;) {
            long c = peek(dpy, x, y);
            long t = now_ms() - t0;
            if (c != c0) {
                printf("%ld\n", t);
                return 0;
            }
            if (t >= limit) {
                printf("timeout\n");
                return 1;
            }
            usleep(1000);
        }
    }
    if (strcmp(argv[1], "trace") == 0 && argc >= 5) {
        long limit = atol(argv[4]);
        long last = c0;
        printf("0 %06lX\n", last);
        for (;;) {
            long c = peek(dpy, x, y);
            long t = now_ms() - t0;
            if (c != last) {
                printf("%ld %06lX\n", t, c);
                last = c;
            }
            if (t >= limit)
                return 0;
            usleep(1000);
        }
    }
    fprintf(stderr, "xprobe: 未知用法\n");
    return 2;
}
