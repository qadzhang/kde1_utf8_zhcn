// tests/gui/launchprobe.cpp —— 「启动外部程序后不留僵尸子进程」探针（回归电池用，仅 :95 沙箱）
// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// ┌─ What : 用 kpanel 启动菜单项时的同一段代码（KShellProcess + DontCare，见 kdebase/kpanel/tools.C
// │        的 execute()）连续启动若干个立刻退出的短命令，然后：
// │          打印本进程的 SIGCHLD 处理是否已安装（/proc/self/status 的 SigCgt 第 17 位）；
// │          打印本进程当前处于僵尸状态的子进程数。
// │ Why  : 真机会话里曾在 kpanel 名下观察到僵尸子进程。KProcess 的回收依赖 SIGCHLD 处理函数
// │        （KProcessController 构造时安装，首次创建 KProcess 时才创建）——任何绕开 KProcess
// │        的 fork、或处理函数被覆盖，都会让退出的子进程永远收不回来。本探针把这条路径
// │        单独拧出来验证：机制本身必须零僵尸。
// │ Who  : regression.py 的 t_no_zombie_after_launch。
// │ When : 回归电池执行时（由 run.sh 提供沙箱环境，需要显示）。
// │ Where: 虚拟屏 :95。
// │ How  : 伪代码：建 KApplication → 循环 N 次 { 栈上 KShellProcess，<< 短命令，start(DontCare) }
// │        → 等全部子进程退出并被回收（轮询，至多 10 秒；探测用 waitid(WNOWAIT) 只看不收，
// │          不替被测机制回收僵尸）→ 读 /proc/self/status → 扫 /proc 数本进程名下的僵尸 → 打印
// └────────────────────────────────────────────────────────────────────────────

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qapplication.h>
#include <kapp.h>
#include <kprocess.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <dirent.h>

int main(int argc, char **argv)
{
    KApplication app(argc, argv, "launchprobe");
    const int N = 30;
    for (int i = 0; i < N; i++) {
        KShellProcess proc;               // 与 kpanel 的 execute() 完全相同的写法
        proc << "true";
        proc.start(KShellProcess::DontCare);
        usleep(5000);
    }
    /* 等子进程全部退出并（由 SIGCHLD 处理函数）回收：以「本进程已无任何子进程」为准（ECHILD），至多等 10 秒。
     * [KDE1 Revival 2026-11] 探测手段从 waitpid(-1, WNOHANG) 换成 waitid(P_ALL, WNOWAIT)——
     * What : 只「看」不「收」：WNOWAIT 保证查询不改变子进程状态，回收仍只能由被测的 SIGCHLD 处理完成。
     * Why  : 旧写法 waitpid(-1, 0, WNOHANG) 自身就会把已退出的子进程回收掉——回收机制一旦失效，
     *        僵尸先被探针自己收走（返回 pid>0 → 继续循环），随后 ECHILD 退出循环，再扫 /proc 时僵尸数
     *        已是 0：回归电池的「启动外部程序后没有僵尸子进程」断言因此恒真（变异实测：把 SIGCHLD
     *        处理函数覆盖成 SIG_DFL，旧探针照样打印 zombies=0 并退出 0）。探针不得扰动被测机制。
     * How  : 伪代码：循环至多 500 次（每次 20 毫秒）{
     *          processEvents() 让 QSocketNotifier 有机会触发 KProcessController 的回收槽
     *          waitid(P_ALL, WEXITED|WNOWAIT|WNOHANG)：
     *            返回 0 且 si_pid > 0 → 有子进程已退出但仍是僵尸（尚未被处理函数回收）→ 继续等
     *            返回 0 且 si_pid == 0 → 还有子进程在运行、尚未退出 → 继续等
     *            返回 -1 且 errno == ECHILD → 一个子进程都没有了（全部退出且已回收）→ 结束
     *            其它错误 → 结束（交给下面的 /proc 扫描裁决）
     *        } */
    int live = 1;
    for (int i = 0; i < 500 && live; i++) {
        app.processEvents();
        siginfo_t si;
        memset(&si, 0, sizeof si);
        if (waitid(P_ALL, 0, &si, WEXITED | WNOWAIT | WNOHANG) == -1)
            live = (errno != ECHILD);
        else
            live = 1;
        usleep(20000);
    }
    int sigchld = 0, zombies = 0;
    char line[256];
    FILE *f = fopen("/proc/self/status", "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            unsigned long v;
            if (sscanf(line, "SigCgt: %lx", &v) == 1)
                sigchld = (v >> (17 - 1)) & 1;          // SIGCHLD = 17，位序从 1 起
        }
        fclose(f);
    }
    /* 直接数 /proc 里父进程是本进程且状态为僵尸的子进程（只遍历 /proc 现有的进程项） */
    {
        DIR *d = opendir("/proc");
        struct dirent *e;
        while (d && (e = readdir(d)) != 0) {
            char p[64], st[32];
            FILE *g;
            int pid, ppid = 0;
            if (sscanf(e->d_name, "%d", &pid) != 1)
                continue;
            snprintf(p, sizeof p, "/proc/%d/stat", pid);
            g = fopen(p, "r");
            if (!g) continue;
            if (fscanf(g, "%*d %*s %31s %d", st, &ppid) == 2 && ppid == getpid() && st[0] == 'Z')
                zombies++;
            fclose(g);
        }
        if (d) closedir(d);
    }
    printf("sigchld=%d zombies=%d\n", sigchld, zombies);
    return zombies == 0 ? 0 : 1;
}
