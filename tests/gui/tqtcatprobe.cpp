// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// tqtcatprobe.cpp — TQt 库自带界面文字译文的探针
//
// ┌─ What : 构造一个 KApplication（它会按界面语言装上 <翻译目录>/<语言>/LC_MESSAGES/qt.qm），然后对一组
// │         「上下文 + 原文」逐条调用 TQApplication::translate()，每条输出一行「[上下文|原文] -> [译文]」，
// │         由 tests/gui/regression.py 的 t_tqt_catalog 逐行核对
// │  Why  : 各程序的界面文字走 gettext，TQt 库内部的文字（输入框右键菜单、打印与颜色对话框……）走 TQt 自己的
// │         翻译器——这条通道是单独接出来的（构建期 tqlrelease 编 qt.qm，KApplication 装载），任何一环断了，
// │         中文会话里这些地方就悄悄退回英文。只有在真的 KApplication 里查一遍才算数：译文文件的落点、
// │         语言目录名的拼法、上下文名带不带 TQ 前缀，错一处就查不到
// │  Who  : t_tqt_catalog（回归电池）；被测对象 kdelibs/kdecore/kapp.cpp 的翻译器装载与
// │         kdelibs/po/zh_CN.UTF-8/tqt3_zh_CN.ts
// │  When : 回归电池运行时现场编译；在沙箱会话里各跑一遍中文与英文两种语言
// │  Where: tests/gui/tqtcatprobe.cpp；需要图形环境（KApplication 要连显示）
// │  How  : 伪代码：KApplication → 对探针清单里的每一项：translate(上下文, 原文) → 输出一行 → 退出码 0
#include <stdio.h>

#include <kapp.h>
#include <qtranslator.h> // TQt3 迁移：TQTranslator

static const struct {
    const char *ctx;
    const char *src;
} probes[] = {
    {"TQLineEdit", "&Undo"},
    {"TQLineEdit", "&Redo"},
    {"TQLineEdit", "Cu&t"},
    {"TQLineEdit", "&Copy"},
    {"TQLineEdit", "&Paste"},
    {"TQLineEdit", "Clear"},
    {"TQLineEdit", "Select All"},
    {"TQMessageBox", "OK"},
    {"TQMessageBox", "Cancel"},
    {"TQMessageBox", "&Yes"},
    {"TQMessageBox", "&No"},
    {"TQTabDialog", "Apply"},
    {"TQTabDialog", "Defaults"},
    {"TQPrintDialog", "Print destination"},
    {"TQPrintDialog", "Print to printer:"},
    {"TQPrintDialog", "Print in grayscale"},
    {"TQPrintDialog", "Printer settings"},
    {"TQColorDialog", "&Sat:"},
    {"TQColorDialog", "&Val:"},
    {"TQColorDialog", "&Basic colors"},
    {"TQColorDialog", "Select color"},
    {"NoSuchContext", "No such source"},
};

int main(int argc, char **argv)
{
    /* 应用名借用一个有自己的翻译目录的程序（knotes）。KLocale 只在「这种语言下有本程序的 .mo」时才认这门语言
       （kdelibs/kdecore/klocale.cpp 构造函数里的查找循环），探针自己的名字没有 .mo，语言会落成空，
       装译文时拼出来的目录是 <翻译目录>///LC_MESSAGES/qt.qm——那样测出来的「查不到」是探针的毛病，不是被测对象的 */
    KApplication app(argc, argv, "knotes");
    // 诊断两行：界面语言与译文文件路径（排障用：语言目录名拼错、文件不在，查不到译文时就看这两行）
    printf("<lang> %s\n", (const char *)klocale->language().utf8());
    printf("<qm> %s\n", (const char *)(klocale->directory() + "/LC_MESSAGES/qt.qm").utf8());
    for (unsigned i = 0; i < sizeof(probes) / sizeof(probes[0]); i++)
        printf("[%s|%s] -> [%s]\n", probes[i].ctx, probes[i].src,
               (const char *)tqApp->translate(probes[i].ctx, probes[i].src, "").utf8());
    return 0;
}
