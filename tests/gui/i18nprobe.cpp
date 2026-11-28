// tests/gui/i18nprobe.cpp — KDE1 界面语言选择的译文查找探针（回归电池用，仅 :95 沙箱）
// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// ┌─ What : 在 kspectacle 的翻译域里查几条固定 msgid，把「原文 -> 译文」逐行打印到标准输出。
// │ Why  : 两类缺陷只能用固定 msgid 直接探查找结果来发现：
// │          ① 2026-11 查出 KDE1 自带 libintl 的哈希函数把 char 当有符号数用，msgid 含任何
// │             非 ASCII 字节（如省略号 "…"）就落到错误的哈希槽、永远查不到译文——在界面上
// │             只表现为零星几个英文，冒烟巡检看不出来；
// │          ② 界面语言是可选项（跟随登录语言 / 控制中心里选），必须能证明「选哪种语言就出
// │             哪种译文」——同一探针在 LANG、KDE_LANG、~/.kderc 的不同取值下输出应随之变化。
// │ Who  : regression.py 的 t_i18n_multibyte / t_language 用与 kspectacle 相同的编译参数现场
// │        编译并运行。
// │ When : 回归电池执行时。
// │ Where: 虚拟屏 :95（KApplication 需要一个显示）；由 tests/gui/run.sh 提供沙箱环境。
// │ How  : 伪代码：建 KApplication（翻译域指定为 kspectacle）→ 对每条 msgid 打印
// │        "[原文] -> [i18n 结果]"；测试侧断言：中文环境下译文不等于原文（含多字节字符的与
// │        纯 ASCII 的各取几条），英文环境下译文等于原文。
// └────────────────────────────────────────────────────────────────────────────
#include <qapplication.h>
#include <kapp.h>
#include <klocale.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    KApplication app(argc, argv, "kspectacle");
    static const char *tests[] = {
        "Edit…", "Save As…", "About Spectacle…",        // msgid 含多字节字符（省略号）
        "Copy Location", "New Screenshot",               // 纯 ASCII，对照组
        0
    };
    for (int i = 0; tests[i]; i++)
        printf("[%s] -> [%s]\n", tests[i], i18n(tests[i]));
    return 0;
}
