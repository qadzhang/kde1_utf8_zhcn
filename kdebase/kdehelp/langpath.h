// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// langpath.h — 帮助浏览器自己的文档在帮助目录下走哪个语言子目录
//
// ┌─ What : 给出 "<帮助目录>/<语言>/"：当前界面语言有帮助浏览器的首页就用它的，否则用 default（指向 en）
// │  Why  : 帮助目录按语言分子目录（HTML/en、HTML/zh_CN.UTF-8……），KApplication::invokeHTMLHelp 打开各程序
// │         的帮助时已经按语言找；帮助浏览器自己的起始页（主窗口、「使用帮助」、目录页）却写死了
// │         "/default/kdehelp/"——中文环境里一点帮助，先出来的是英文首页
// │  Who  : KHelpWindow、KHelpMain 的构造与各起始页入口
// │  When : 每次要用到帮助浏览器自身文档的路径时（取的是调用那一刻的语言，控制中心改了语言后新开的窗口即生效）
// │  Where: kdebase/kdehelp；帮助目录 = KApplication::kde_htmldir()，语言 = KLocale::language()
// │  How  : 伪代码：
//            语言非空 且 <帮助目录>/<语言>/kdehelp/index.html 存在 → 返回 <帮助目录>/<语言>/
//            否则                                                  → 返回 <帮助目录>/default/
#ifndef KDEHELP_LANGPATH_H
#define KDEHELP_LANGPATH_H

#include <qfile.h>
#include <kapp.h>
#include <klocale.h>

static inline QString kdehelpLangDir()
{
	QString base = kapp->kde_htmldir();
	QString lang = klocale->language();
	if ( !lang.isEmpty() && QFile::exists( base + "/" + lang + "/kdehelp/index.html" ) )
		return base + "/" + lang + "/";
	return base + "/default/";
}

#endif
