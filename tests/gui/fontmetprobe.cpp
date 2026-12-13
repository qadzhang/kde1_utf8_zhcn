// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// fontmetprobe.cpp — 字体度量的探针：最大字符宽度（maxWidth）
//
// ┌─ What : 构造一个 KApplication（界面字体、字体替换规则与各程序一致），对几种字体逐个量
// │         fontMetrics().maxWidth()，与「最宽的拉丁字母」「一个汉字」的宽度比，每个实验输出一行
// │         「[名称] -> [PASS]」或「[名称] -> [FAIL: 说明]」，由 tests/gui/regression.py 的
// │         t_font_max_width 逐行核对
// │  Why  : TQt3 的 Xft 引擎原来直接返回字体文件里最宽那个字形的步进——Noto Sans CJK 里有个 3 em 的字形，
// │         16 像素的字体量出 48 像素。1999 年的 KDE1 代码按「一个字符多宽」排版的地方全靠它：
// │         KNotes 闹钟对话框的数字框宽到互相压住、扫雷自定义局对话框被撑开、kdehelp 的 man 页表格
// │         宽出数倍。补丁 tqt3-patches/013 把它改成按拉丁区与全角字符实测；底座一旦更换或重打补丁，
// │         这个度量是最容易悄悄退回去、又没有任何测试会红的地方
// │  Who  : t_font_max_width（回归电池）；被测对象 tqt3-patches/013-xft-max-char-width.patch
// │  When : 回归电池运行时现场编译；在沙箱会话里运行（KApplication 要连显示）
// │  Where: tests/gui/fontmetprobe.cpp
// │  How  : 伪代码：对每种字体（应用字体、粗体、等宽、12 点位、11 点位的拉丁字体、6 像素小字）：
// │            量 maxWidth、拉丁区里最宽的字符、汉字「一」→ 通过条件：maxWidth == 两者中较大的那个
// │            （走的是同一条取步进的路径，结果应当逐像素相等；原来的 48 会被汉字那一侧拦下，
// │            主字体不含汉字时漏算回退字体的宽度会被拉丁字体那几项拦下）→ 输出一行；
// │          点名的字体族没装时输出 SKIP；再查输入框的最小宽度与连查 2000 次的耗时
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#include <kapp.h>
#include <qfont.h>
#include <qfontinfo.h>
#include <qfontmetrics.h>
#include <qlined.h>

struct Case {
    const char *name;
    const char *family;   // 0 表示用应用字体
    int pointSize;
    bool bold;
    bool mustMatch;       // 点名的字体族必须真的装了，否则跳过（fontconfig 会另找一族，量到的不是想量的字体）
};

static void check(const Case &c)
{
    QFont f = c.family ? QFont(c.family, c.pointSize) : qApp->font();
    if (c.bold)
        f.setBold(TRUE);
    QFontInfo info(f);
    /* fontconfig 报回来的族名可能带样式后缀（"DejaVu Sans [PfEd]"），按前缀比 */
    if (c.mustMatch && info.family().left((int)strlen(c.family)) != c.family) {
        printf("[%s] -> [SKIP: 本机没装 %s，实际解析到 %s]\n", c.name, c.family, (const char *)info.family().utf8());
        return;
    }
    QFontMetrics fm(f);
    int mw = fm.maxWidth();
    int latin = 0;
    for (ushort ch = 0x20; ch < 0x100; ch++) {   // 拉丁区里最宽的可打印字符
        int w = fm.width(QChar(ch));
        if (w > latin)
            latin = w;
    }
    int cjk = fm.width(TQString::fromUtf8("一"));
    int want = latin > cjk ? latin : cjk;
    printf("[%s] -> [%s%s%s] (族 %s 像素 %d：maxWidth %d，拉丁最宽 %d，汉字 %d)\n", c.name,
           mw == want ? "PASS" : "FAIL: ", mw == want ? "" : "maxWidth 应等于拉丁最宽与汉字宽度中较大的那个",
           mw == want ? "" : "", (const char *)info.family().utf8(), info.pixelSize(), mw, latin, cjk);
}

int main(int argc, char **argv)
{
    /* 应用名借用一个有自己的翻译目录的程序（knotes）：KLocale 只在「这种语言下有本程序的 .mo」时才认这门语言 */
    KApplication app(argc, argv, "knotes");

    static const Case cases[] = {
        {"app_font", 0, 0, FALSE, FALSE},
        {"app_font_bold", 0, 0, TRUE, FALSE},
        {"monospace_12", "monospace", 12, FALSE, FALSE},
        {"helvetica_12", "helvetica", 12, FALSE, FALSE},
        {"latin_11_dejavu", "DejaVu Sans", 11, FALSE, TRUE},
        {"latin_11_liberation", "Liberation Sans", 11, FALSE, TRUE},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
        check(cases[i]);

    // 小字号：6 像素
    {
        QFont f = qApp->font();
        f.setPixelSize(6);
        QFontInfo info(f);
        QFontMetrics fm(f);
        int mw = fm.maxWidth(), cjk = fm.width(TQString::fromUtf8("一"));
        printf("[pixel_6] -> [%s%s%s] (像素 %d：maxWidth %d，汉字 %d)\n", mw == cjk ? "PASS" : "FAIL: ",
               mw == cjk ? "" : "6 像素的字体 maxWidth 应等于汉字宽度，得到 ", mw == cjk ? "" : "", info.pixelSize(), mw, cjk);
    }

    // 输入框的最小宽度：放得下一个字符加边框即可，不该是三个字符宽
    {
        QLineEdit le(0);
        int mw = le.fontMetrics().maxWidth();
        int w = le.minimumSizeHint().width();
        bool ok = w <= mw + le.frameWidth() * 2;
        printf("[lineedit_minimum] -> [%s%s%s] (最小宽度 %d，maxWidth %d)\n", ok ? "PASS" : "FAIL: ",
               ok ? "" : "输入框最小宽度比一个字符加边框还宽：", ok ? "" : "", w, mw);
    }

    // 代价：连查 2000 次，应当只是查表的代价
    {
        QFontMetrics fm(qApp->font());
        struct timeval a, b;
        int acc = 0;
        gettimeofday(&a, 0);
        for (int i = 0; i < 2000; i++)
            acc += fm.maxWidth();
        gettimeofday(&b, 0);
        int ms = (int)((b.tv_sec - a.tv_sec) * 1000L + (b.tv_usec - a.tv_usec) / 1000L);
        bool ok = ms < 200 && acc > 0;
        printf("[cost] -> [%s%s%s] (2000 次 %d 毫秒)\n", ok ? "PASS" : "FAIL: ", ok ? "" : "maxWidth 查询太慢：", ok ? "" : "", ms);
    }
    return 0;
}
