/* This file is part of the KDE libraries
    Copyright (C) 1997 Stephan Kulow (coolo@kde.org)

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/

#ifdef HAVE_CONFIG_H

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] translate() 查找前把非 UTF-8 的 msgid 转 UTF-8；语言值归一（C:C:C → default）；KDE_LANG 空串视同未设

#include <config.h>
#endif

// Overloading of all standard locale functions makes no sense
// Let application use them
#ifdef HAVE_LOCALE_H 
#include <locale.h>
#include <string.h> /* [KDE1 Revival 2026] strncpy——改名二进制翻译目录回退用 */
#endif

#include <stdlib.h>

#include <qdir.h>
/**
  * Stephan: I don't want to put this in an extra header file, since
  * this would let people think, they can use it within C files, but
  * this is not the case.
  **/

/* Look up MSGID in the DOMAINNAME message catalog for the current CATEGORY
   locale.  */
char *k_dcgettext (const char *__domainname, const char *__msgid,
		   const char *_language);

/* Set the current default message catalog to DOMAINNAME.
   If DOMAINNAME is null, return the current default.
   If DOMAINNAME is "", reset to the default of "messages".  */
char *k_textdomain (const char *__domainname);

/* Specify that the DOMAINNAME message catalog will be found
   in DIRNAME rather than in the system locale data base.  */
char *k_bindtextdomain (const char *__domainname,
			const char *__dirname);  


#include "klocale.h"
#include "kapp.h"
#include "kconfig.h"
#include "kcharsets.h"

#if !HAVE_LC_MESSAGES
/* This value determines the behaviour of the gettext() and dgettext()
   function.  But some system does not have this defined.  Define it
   to a default value.  */
# define LC_MESSAGES (-1)
#endif
 
#define SYSTEM_MESSAGES "kde"

static char *_categories[]={"LC_MESSAGES","LC_CTYPE","LC_COLLATE",
                            "LC_TIME","LC_NUMERIC","LC_MONETARY",0};

const QString KLocale::mergeLocale(const QString& lang,const QString& country,
				   const QString &charset)
{
    if (lang.isEmpty()) 
	return "C";
    QString ret = lang;
    if (!country.isEmpty()) 
	ret += "_" + country;
    if (!charset.isEmpty()) 
	ret+= "." +charset;
    return ret;
}

void KLocale::splitLocale(const QString& aStr,
			  QString& lang,
			  QString& country,
			  QString &chset){
   
    QString str = aStr.copy();

    // just in case, there is another language appended
    int f = str.find(':');
    if (f >= 0) {
	str = str.left(f);
    }

    country="";
    chset="";
    lang="";
    
    f = str.find('.');
    if (f >= 0) {
	chset = str.right(str.length() - f - 1);
	str = str.left(f);
    }
    
    f = str.find('_');
    if (f >= 0) { 
	country = str.right(str.length() - f - 1);
	str = str.left(f);
    }
    
    lang = str;
    
    if (chset.isEmpty() && kapp != 0){
	QString directory = KApplication::kde_localedir();
	QString dir=directory+"/"+lang+"_"+country;
	QDir d(dir);
	if (!d.exists("charset")){
	    dir=directory+"/"+lang;
	    d=QDir(dir);
	}  
	if (d.exists("charset")){
	    QFile f(dir+"/charset");   
	    if (f.exists() && f.open(IO_ReadOnly)){
		char *buf=new char[256];
		int l=f.readLine(buf,256);
		if (l>0){
		    if (buf[l-1]=='\n') buf[l-1]=0;
		    if (KCharset(buf).ok()) chset=buf;
		}
		delete [] buf;
		f.close();
	    }
	}    
    }  
}

// [KDE1 Revival 2026] 改名二进制的 mo 存在性检查：kdvi1 之类打包改名后，
// 翻译目录仍按上游原名（kdvi.mo）安装——语言目录扫描（KLocale 构造内）
// 必须同时接受两种目录名，否则改名应用的语言解析整体落空（菜单全英文）。
// 与构造函数后段的 insertCatalogue(base) 回退配套（那是 translate 期的
// 目录清单扩充；本函数是 init 期的命中判定）。
static bool klocale_mo_exists( QDir &d, const char *catalogue )
{
    if ( d.exists( QString( catalogue ) + ".mo" ) )
        return true;
    int clen = 0;
    while ( catalogue[clen] != '\0' ) clen++;
    if ( clen > 1 && catalogue[clen-1] == '1' ) {
        QString base = QString::fromUtf8( catalogue, clen - 1 );
        if ( d.exists( base + ".mo" ) )
            return true;
    }
    return false;
}

#ifdef ENABLE_NLS

/* 判断配置里的语言值是否是「只由 C 和空项组成」（旧版「默认语言」的写法），见构造函数 */
static bool klocale_is_legacy_default(const QString &value)
{
    QString rest = value;
    if (rest.isEmpty() || rest == "default")
        return true;
    while (true) {
        QString item;
        int f = rest.find(':');
        if (f >= 0) { item = rest.left(f); rest = rest.mid(f + 1); }
        else        { item = rest; rest = ""; }
        if (!item.isEmpty() && item != "C")
            return false;
        if (rest.isEmpty())
            break;
    }
    return true;
}

KLocale::KLocale( const char *catalogue )
{
#ifdef HAVE_SETLOCALE
    /* Set locale via LC_ALL according to environment variables  */
    setlocale (LC_ALL, "");
#endif
    chset="us-ascii";
    if ( ! catalogue )
	catalogue = kapp->appName().data();
    
    catalogues = new QStrList(true);
    catalogues->append(catalogue);
    
    QString languages;
    const char *g_lang = getenv("KDE_LANG");
    /* [KDE1 Revival 2026] KDE_LANG 设成空串等同没设：否则会跳过配置里选定的语言，
     * 又给不出任何语言，界面直接回落到登录语言——与控制中心里选的相悖 */
    if (g_lang && g_lang[0] == '\0')
        g_lang = 0;
    languages = g_lang;
    
    bool set_locale_vars=false;

    if (kapp) {
	QString setting;
	KConfig* config = kapp->getConfig();
	config->setGroup("Locale");
	if (!g_lang) {
	    languages = config->readEntry("Language", "default");
	    /* [KDE1 Revival 2026] 旧版控制中心把「默认语言」一项写成 C（或 C:C:C），本意就是
	     * 「跟随登录语言」。若照字面当成英文，用户只要应用过一次语言设置，登录时选的
	     * 语言就永远被盖掉。这里把「只由 C 和空项组成」的旧值归一为 default。
	     * 要显式选英文，新版控制中心写的是 en。 */
	    if (klocale_is_legacy_default(languages))
		languages = "default";
	}
#ifdef HAVE_SETLOCALE
	setting = config->readEntry("Collate", "default");
	if (setting!="default") 
	    setlocale (LC_COLLATE, setting);
	setting = config->readEntry("Time", "default");
	if (setting!="default") 
	    setlocale (LC_TIME, setting);
	setting = config->readEntry("Monetary", "default");
	if (setting!="default") 
	    setlocale (LC_MONETARY, setting);
	setting = config->readEntry("CType", "default");
	if (setting!="default") 
	    setlocale (LC_CTYPE, setting);
	setting = config->readEntry("Numeric", "default");
	if (setting!="default") 
	    setlocale (LC_NUMERIC, setting);
#endif
	set_locale_vars  = config->readBoolEntry("SetLocaleVariables"
						 , false);
    }
    else 
	if (!g_lang) languages = "default";
    
#ifdef HAVE_SETLOCALE
    // setlocale reads variables LC_* and LANG, and it may use aliases,
    // so we don't have to do it
    g_lang = setlocale(LC_MESSAGES,0);
#else   
    g_lang = getenv("LANG");
#endif
    
    if (languages.isEmpty() || (languages == "default")) {
	if (g_lang && g_lang[0]!=0) // LANG value is set and is not ""
	    languages = g_lang;
	else
	    languages = "C";
    } else
	languages = languages + ":C";

    /* [KDE1 Revival 2026] BUG7：语言列表规范化——把 "C" 与空项沉到末尾。
     * Why  : kcmlocale 写出的列表形如 "C:C:zh_CN.GB2312"（三个下拉框若用户
     *        只改了后面一个，前面都是 C），而下方循环遇到第一个 "C" 即终止，
     *        用户所选语言永远轮不到——界面翻译整体丢失。
     * How  : 稳定拆分列表，非 C 非空项按原顺序在前，C/空项收拢到末尾，
     *        再拼回。空列表保持 "C" 不变。 */
    {
	QString items[16];
	int n = 0, total = 0;
	QString rest = languages;
	while (!rest.isEmpty() && total < 16) {
	    int f = rest.find(':');
	    if (f > 0) {
		items[total++] = rest.left(f);
		rest = rest.right(rest.length() - f - 1);
	    } else {
		items[total++] = rest;
		rest = "";
	    }
	}
	QString real, tail;
	for (int i = 0; i < total; i++) {
	    if (items[i].isEmpty() || items[i] == "C")
		tail += (tail.isEmpty() ? "" : ":") + items[i];
	    else
		real += (real.isEmpty() ? "" : ":") + items[i];
	}
	if (!real.isEmpty())
	    languages = real + (tail.isEmpty() ? "" : ":" + tail);
    }

    QString directory = KApplication::kde_localedir();
    // [KDE1 Revival 2026] BUG7 回退命中标志与命中目录的实际 charset
    bool fallbackHit = false;
    QString fallbackCharset;
    QString ln,ct,chrset;
   
    // save languages list requested by user
    langs=languages;    
    while (1) {
      int f = languages.find(':');
	if (f > 0) {
	    lang = languages.left(f);
	    languages = languages.right(languages.length() - 
					lang.length() - 1);
	} else {
	    lang = languages;
	    languages = "";
	}
	
	if (lang.isEmpty() || lang == "C")
	    break;

        splitLocale(lang,ln,ct,chrset);	

	QString lng[3];
	lng[0]=ln+"_"+ct+"."+chrset;
	lng[1]=ln+"_"+ct;
	lng[2]=ln;
	int i;
	for(i=0; i<3; i++) {
	  QDir d(directory + "/" + lng[i] + "/LC_MESSAGES");
	  if (klocale_mo_exists(d, catalogue) &&      /* [2026-08-31] 改名回退感知 */
	      d.exists(QString(SYSTEM_MESSAGES) + ".mo"))
	      {
		  lang = lng[i];
		  break;
	      }
        }

	/* [KDE1 Revival 2026] BUG7：charset 无关的最终回退。
	 * Why  : kcmlocale 的语言表历史值为 zh_CN.GB2312/zh_TW.Big5（1999 年
	 *        编码标签），而本项目 mo 只安装在 zh_CN.UTF-8/zh_TW.UTF-8——
	 *        上述 3 级精确回退全部落空，用户在控制中心选择"简体中文"后
	 *        翻译整体丢失。语言+国家一致仅 charset 不同（GB2312/Big5 在
	 *        本项目全部以 UTF-8 交付）时应当命中。
	 * How  : 枚举 locale 根目录下以 ln+"_"+ct 为前缀的子目录（如
	 *        zh_CN.UTF-8），其 LC_MESSAGES 同时含 catalogue.mo 与
	 *        SYSTEM_MESSAGES.mo 即命中；命中的实际 charset 记入
	 *        fallbackCharset（见循环后 chset 收敛——避免用户旧配置的
	 *        GB2312 把 charset 拉回旧编码）。
	 */
	if (i == 3) {
	  QDir localeRoot(directory);
	  QString want = ln + "_" + ct;
	  QStringList subdirs = localeRoot.entryList(QDir::Dirs);
	  for (QStringList::Iterator it = subdirs.begin();
	       it != subdirs.end(); ++it) {
	    if (!(*it).startsWith(want) || (*it).find('.') < 0)
	      continue;
	    QDir d(directory + "/" + (*it) + "/LC_MESSAGES");
	    if (klocale_mo_exists(d, catalogue) &&      /* [2026-08-31] 改名回退感知 */
		d.exists(QString(SYSTEM_MESSAGES) + ".mo"))
	      {
		  lang = (*it);
		  int dot = lang.find('.');
		  if (dot >= 0)
		    fallbackCharset = lang.mid(dot + 1);
		  fallbackHit = true;
		  break;
	      }
	  }
	}

	if (i != 3 || fallbackHit)
	    break;
    }

    chset = fallbackCharset.isEmpty() ? chrset : fallbackCharset;
#ifdef HAVE_SETLOCALE
    lc_numeric=setlocale(LC_NUMERIC,0);
    setlocale(LC_NUMERIC,"C");          // by default disable LC_NUMERIC
    setlocale(LC_MESSAGES,lang);       
    if (set_locale_vars){
        // set environment variables for all categories
	// maybe we should treat LC_NUMERIC differently (netscape problem)
	// [2026-08-31] glibc putenv 不拷贝缓冲：原写法 stmp 每轮重赋值/析构后
	// environ 条目全部悬挂（读环境变量的子进程拿到野指针）。改为 strdup
	// 常驻后 putenv——每语言类别一次小额常驻泄漏，正确性优先
        for(int i=0;_categories[i]!=0;i++) {
	  QString stmp = QString(_categories[i])+ "=" + getLocale(_categories[i]);
 	  putenv( strdup( stmp.data() ) );
	}
    }
    // we should use LC_CTYPE, not LC_MESSAGES for charset
    // however in most cases it should be the same for messages
    // to be readable (there is no i18n messages charset conversion yet)
    // So when LC_CTYPE is not set (is set to "C") better stay
    // with LC_MESSAGES
    QString lc_ctype=getLocale("LC_CTYPE");
    if ( !lc_ctype.isEmpty() && lc_ctype!="C"){
      splitLocale(getLocale("LC_CTYPE"),ln,ct,chrset);
      if (!chrset.isEmpty()) chset=chrset;
    }  
#else
    lc_numeric="C";
#endif
    numeric_enabled=false;

    insertCatalogue( catalogue );
    /* ┌─ [KDE1 Revival 2026] 改名二进制的翻译目录回退
    * │  What : appName 以 "1" 结尾（本复活版打包改名 kdvi→kdvi1 等 28 个
    * │         应用，避免与现代 KDE 冲突）时，追加无后缀原名作为回退目录
    * │  Why  : catalog 名派生自 argv[0]，改名后 gettext 找 kdvi1.mo 而
    * │         翻译文件随上游目录名安装为 kdvi.mo——不回退则全部英文
    * │  Who  : 一切改名应用的 KApplication 启动路径（KLocale 构造）
    * │  When : KLocale 构造（每个应用进程一次），在 append(catalogue) 之后
    * │  Where: kdelibs/kdecore/klocale.cpp
    * │  How  : 伪代码——
    * │          1. catalog 名长度 > 1 且末字符为 '1' → 取去尾子串 base
    * │          2. base 非空且尚未在目录清单中 → insertCatalogue(base)
    * │             （经同一函数保证 bindtextdomain 生效）
    * └────── */
    {
        int clen = 0;
        while (catalogue[clen] != '\0') clen++;
        if (clen > 1 && catalogue[clen-1] == '1') {
            char *base = new char[clen];
            strncpy(base, catalogue, clen - 1);
            base[clen - 1] = '\0';
            if (catalogues->find(base) == -1)
                insertCatalogue(base);
            delete[] base;
        }
    }
    insertCatalogue( SYSTEM_MESSAGES );
    if (chset.isEmpty() || !KCharset(chset).ok()) chset="us-ascii";
}

void KLocale::insertCatalogue( const char *catalogue )
{
    k_bindtextdomain ( catalogue , KApplication::kde_localedir() );
    catalogues->append(catalogue);
}

KLocale::~KLocale()
{
    delete catalogues;
}

/* ┌─ What : 判断 C 字符串是不是合法 UTF-8
// │  Why  : translate() 要据此决定 1999 年源码里的字面量要不要先按 Latin-1 转码
// │  How  : 伪代码：逐字节扫描——ASCII 直接过；多字节序列按前导字节取长度、续字节须为
// │        10xxxxxx；拒绝过长编码、代理区、超出 U+10FFFF 的码点 */
static bool klocale_is_utf8(const char *s)
{
    const unsigned char *p = (const unsigned char *) s;
    while (*p) {
        if (*p < 0x80) { p++; continue; }
        int n;
        unsigned int c = *p;
        if ((c & 0xE0) == 0xC0)      { n = 1; c &= 0x1F; }
        else if ((c & 0xF0) == 0xE0) { n = 2; c &= 0x0F; }
        else if ((c & 0xF8) == 0xF0) { n = 3; c &= 0x07; }
        else return false;
        for (int i = 0; i < n; i++) {
            p++;
            if ((*p & 0xC0) != 0x80)
                return false;
            c = (c << 6) | (*p & 0x3F);
        }
        p++;
        if (n == 1 && c < 0x80) return false;
        if (n == 2 && (c < 0x800 || (c >= 0xD800 && c <= 0xDFFF))) return false;
        if (n == 3 && (c < 0x10000 || c > 0x10FFFF)) return false;
    }
    return true;
}

const char *KLocale::translate(const char *msgid)
{
    if (!msgid)
        return 0;                     /* [KDE1 Revival 2026] 保留 Qt1 语义：空指针原样返回，不解引用 */
    const char *text = msgid;
    /* [KDE1 Revival 2026] 源码字面量不是合法 UTF-8 时，先按 Latin-1 转成 UTF-8 再查找。
     * Why  : 1999 年的源文件是 Latin-1 编码，带重音字母的字面量（如关于框里的作者名
     *        "Jörg"、字体示例里的 "£"）把单个高位字节原样编进了程序；而译文目录是
     *        UTF-8 的——不转码，这些条目永远查不到译文（字符集无关的哈希修复后剩下
     *        的最后一类查不到）。章程规定历史文件不得转码重存，故在查找入口转。
     * How  : 合法 UTF-8 → 原样查；否则转成 UTF-8 放在本函数的局部变量里（QCString
     *        自带缓冲，查找期间有效），用它查；「找到了」的判定改为与查找键比较。
     *        没找到时仍返回原指针，显示效果与修改前一致。 */
    QCString normalized;
    const char *key = msgid;
    if (!klocale_is_utf8(msgid)) {
        normalized = QString::fromLatin1(msgid).utf8();
        if (normalized.data())
            key = normalized.data();
    }
    for (const char *catalogue = catalogues->first(); catalogue; 
	 catalogue = catalogues->next()) 
    {
	text = k_dcgettext( catalogue, key, lang);
	if ( text != key) // we found it
	    break;
    }

    return text == key ? msgid : text;
}

QString KLocale::directory() 
{
    return KApplication::kde_localedir() +  "/" + lang;
}

void KLocale::aliasLocale( const char* text, long int index)
{
    aliases.insert(index, translate(text));
}

// Using strings seems to be more portable (for systems without locale.h
const char *KLocale::getLocale(QString cat){

    cat.upper();
    if (cat=="LC_NUMERIC") return lc_numeric;
#ifdef HAVE_SETLOCALE        
    else if (cat=="LC_MESSAGES") return setlocale(LC_MESSAGES,0);
    else if (cat=="LC_COLLATE") return setlocale(LC_COLLATE,0);
    else if (cat=="LC_TIME") return setlocale(LC_TIME,0);
    else if (cat=="LC_CTYPE") return setlocale(LC_CTYPE,0);
    else if (cat=="LC_MONETARY") return setlocale(LC_MONETARY,0);
#endif	
    else return "C";
}

void KLocale::enableNumericLocale(bool on){
#ifdef HAVE_SETLOCALE
    if (on) 
	setlocale(LC_NUMERIC,lc_numeric);
    else 
	setlocale(LC_NUMERIC,"C");  
    numeric_enabled=on;
#else  
    numeric_enabled=false;
#endif
}

bool KLocale::numericLocaleEnabled()const{
    return numeric_enabled;
}
 
QStrList KLocale::languageList()const{

// a list to be returned
    QStrList list;
// temporary copy of language list
    QString str=langs;
    while(!str.isEmpty()){
      int f = str.find(':');
      if (f >= 0) {
  	list.append(str.left(f));
        str=str.right(str.length()-f-1);
      }
      else{
        list.append(str);
        str="";
      }
    }   
    return list;
}

#else /* ENABLE_NLS */

KLocale::KLocale( const char *) 
{
}

KLocale::~KLocale() 
{
}

const char *KLocale::translate(const char *msgid)
{
    return msgid;
}

QString KLocale::directory() 
{
    return KApplication::kde_localedir();
}

void KLocale::aliasLocale(const char* text, long int index)
{
    aliases.insert(index, text);
}

const char *KLocale::getLocale(QString ){
    return "C";
}

void  KLocale::enableNumericLocale(bool){
}

bool  KLocale::numericLocaleEnabled()const{
    return false;
}
 
QStrList KLocale::languageList()const{
    return QStrList();
}
#endif /* ENABLE_NLS */


const char *KLocale::getAlias(long key) const
{
    return aliases[key];
}


