/*
 * locale.cpp
 *
 * Copyright (c) 1998 Matthias Hoelzer (hoelzer@physik.uni-wuerzburg.de)
 *
 * Requires the Qt widget libraries, available at no cost at
 * http://www.troll.no/
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-28] 语言选择重做（界面语言成为一种可独立安装、事后可选的资源）：
//   原实现是「第一/第二/第三选择」三个下拉框，条目照抄 kcmlocale.kdelnk 里写死的
//   35 种语言——而真正装了多少种语言取决于装了哪些语言包，选一种没装的等于没选；
//   且「默认语言」写出的值是 C，只要应用过一次就把登录语言永久盖掉。
//   现改为单一语言下拉框：只列出确实装了译文的语言；「默认语言」= 跟随登录时
//   选的语言（写 default）；英文是源语言，显式可选（写 en）。

#include <qdir.h>
#include <qfile.h>
#include <kapp.h>
#include <klocale.h>
#include <qlabel.h>
#include <kconfig.h>
#include <ksimpleconfig.h>

#include "klocaleconfig.h" // TQt3 迁移：locale.h 劫持系统头名，改名
#include "klocaleconfig.moc"  /* TQt3 迁移：随头改名 */
#include <qlayout.h>
#include <kmsgbox.h>

/* ┌─ What : 各语言的自称（母语写法）。下拉框用它显示语言名。
// │  Why  : 1999 年的 kcmlocale.kdelnk 里虽有各语言的 Name[xx]，但它们按各语言
// │        自己的传统编码存放（EUC-JP、KOI8-R……），在 UTF-8 下读出来是乱码；
// │        而gettext 目录里没有这些语言名的译文。自称是语言无关的静态数据，
// │        对操该语言的人永远可读，也是登录管理器、浏览器语言列表的通行做法。
// │  Who  : installedLanguages()；表里没有的语言标签原样显示。
// └─ 表的键是「语言_地区」（地区可省），与 KLocale::splitLocale 的拆法一致 */
struct KSpecLanguageName { const char *tag; const char *native; };
static const KSpecLanguageName kspec_language_names[] = {
    { "br", "Brezhoneg" },        { "ca", "Catal\303\240" },          { "cs", "\304\214e\305\241tina" },
    { "da", "Dansk" },            { "de", "Deutsch" },               { "el", "\316\225\316\273\316\273\316\267\316\275\316\271\316\272\316\254" },
    { "en", "English" },          { "en_GB", "English (UK)" },       { "eo", "Esperanto" },
    { "es", "Espa\303\261ol" },   { "et", "Eesti" },                 { "fi", "Suomi" },
    { "fr", "Fran\303\247ais" },  { "he", "\327\242\327\221\327\250\327\231\327\252" }, { "hr", "Hrvatski" },
    { "hs", "Srpskohrvatski" },   { "hu", "Magyar" },                { "is", "\303\215slenska" },
    { "it", "Italiano" },         { "ja", "\346\227\245\346\234\254\350\252\236" },
    { "ja_JP", "\346\227\245\346\234\254\350\252\236" }, { "ko", "\355\225\234\352\265\255\354\226\264" },
    { "mk", "\320\234\320\260\320\272\320\265\320\264\320\276\320\275\321\201\320\272\320\270" },
    { "nl", "Nederlands" },       { "no", "Norsk" },                 { "pl", "Polski" },
    { "pt", "Portugu\303\252s" }, { "pt_BR", "Portugu\303\252s (Brasil)" }, { "ro", "Rom\303\242n\304\203" },
    { "ru", "\320\240\321\203\321\201\321\201\320\272\320\270\320\271" }, { "sk", "Sloven\304\215ina" },
    { "sl", "Sloven\305\241\304\215ina" }, { "sv", "Svenska" },  { "th", "\340\271\204\340\270\227\340\270\242" },
    { "tr", "T\303\274rk\303\247e" }, { "zh_CN", "\347\256\200\344\275\223\344\270\255\346\226\207" },
    { "zh_TW", "\347\271\201\351\253\224\344\270\255\346\226\207" },
    { 0, 0 }
};

/* 写进配置文件的特殊标签（见文件头说明） */
#define KSPEC_LANG_DEFAULT "default"   /* 跟随登录语言 */
#define KSPEC_LANG_ENGLISH "en"        /* 源语言：英文 */

KLocaleConfig::KLocaleConfig(QWidget *parent, const char *name)
  : KConfigWidget (parent, name)
{
  QVBoxLayout *tl = new QVBoxLayout(this, 10, 10);
  gbox = new QGroupBox(klocale->translate("Language"), this);
  tl->addWidget(gbox);
  tl->addStretch(1);

  changedFlag = FALSE;

  QVBoxLayout *vl = new QVBoxLayout(gbox, 10, 6);
  /* 分组框的标题画在上边距里：再补一行字高的空隙，内容才不会压到「语言」两个字上 */
  vl->addSpacing(QFontMetrics(gbox->font()).height() + 2);
  QHBoxLayout *hl = new QHBoxLayout;
  vl->addLayout(hl);
  QLabel *label = new QLabel(klocale->translate("Interface &language:"), gbox);
  label->setMinimumSize(label->sizeHint());
  combo = new KLanguageCombo(gbox);
  combo->setMinimumWidth(combo->sizeHint().width() + 40);
  label->setBuddy(combo);
  connect(combo, SIGNAL(highlighted(int)), this, SLOT(changed(int)));
  hl->addWidget(label);
  hl->addWidget(combo);
  hl->addStretch(1);

  /* 说明文字：让用户知道「默认语言」是什么意思、为什么列表只有这么几种 */
  QLabel *note = new QLabel(gbox);
  note->setText(klocale->translate("Default follows the language chosen at login.\n"
                                   "Only languages with installed translations are listed."));
  note->setAlignment(AlignLeft | AlignTop | WordBreak);
  vl->addWidget(note);

  tl->activate();

  loadSettings();
}


KLocaleConfig::~KLocaleConfig ()
{
}


/* ┌─ What : 取目录名的「语言_地区」部分（去掉 .UTF-8 之类的字符集后缀）
// │  How  : 伪代码：取 '.' 之前的部分 → 即 zh_CN.UTF-8 → zh_CN、ja_JP.EUCJP → ja_JP、de → de */
static QString kspec_base_tag(const QString &dir)
{
  int dot = dir.find('.');
  return dot < 0 ? dir : dir.left(dot);
}

/* ┌─ What : 一个语言在下拉框里的代表标签：优先 .UTF-8 变体，其次无字符集后缀的，再次任意
// │  Why  : 同一语言可能装了几个目录（ja、ja_JP.EUCJP、ja_JP.UTF-8 是同一批译文的三种
// │        编码名），下拉框只列一条；写进配置的标签要能被 KLocale 的目录查找命中，
// │        UTF-8 变体最贴合本项目路线乙的编码语义 */
static QString kspec_representative(const QStringList &variants)
{
  for (QStringList::ConstIterator it = variants.begin(); it != variants.end(); ++it)
    if ((*it).right(6) == ".UTF-8")
      return *it;
  for (QStringList::ConstIterator it = variants.begin(); it != variants.end(); ++it)
    if ((*it).find('.') < 0)
      return *it;
  return variants.first();
}

/* ┌─ What : 列出确实装了译文的语言
// │  Why  : 没装译文的语言选了没有效果——列出来只会误导。判断标准是目录下
// │        LC_MESSAGES 里有编译好的 .mo 文件，而不是依赖任何写死的清单。
// │  Who  : 构造函数（填下拉框）与 loadSettings()（把配置里的标签对回条目）。
// │  When : 每次打开本模块时扫描一次（几十个目录，毫秒级）。
// │  Where: 译文目录 = KApplication::kde_localedir()，各语言一个子目录。
// │  How  : 伪代码：
// │          对译文根目录下的每个子目录：
// │            子目录/LC_MESSAGES 里有 .mo → 按「语言」归组（zh 例外：按语言_地区，
// │              简体/繁体是两种不同的译文）
// │          无地区的组（如 ja）与同语言唯一的国家变体组（ja_JP）合并
// │          每组算出代表标签与显示名（自称表 → 没有则用标签本身） */
void KLocaleConfig::installedLanguages()
{
  langTags.clear();
  langNames.clear();
  langVariants.clear();

  QString locdir = KApplication::kde_localedir();
  QDir root(locdir);
  if (!root.exists())
    return;

  /* 第一遍：有 .mo 的目录按「语言_地区」归组（键 = 去掉字符集后缀的目录名）。
   * 按下标遍历（QStrList::at）：QStrList 只有一个游标，first()/next() 嵌套着用会互相打断 */
  QDict<QStringList> groups;        /* 组键 → 该组的全部目录名 */
  QStrList keys;                    /* 组键的首次出现顺序 */
  QStringList dirs = root.entryList(QDir::Dirs);
  for (QStringList::Iterator it = dirs.begin(); it != dirs.end(); ++it) {
    QString dir = *it;
    if (dir == "." || dir == "..")
      continue;
    /* 英文是源语言，下方固定列出；en_UK 之类只是拼写变体，不单列 */
    if (kspec_base_tag(dir) == "en" || kspec_base_tag(dir).left(3) == "en_")
      continue;
    QDir messages(locdir + "/" + dir + "/LC_MESSAGES");
    if (messages.entryList("*.mo", QDir::Files).isEmpty())
      continue;

    QString key = kspec_base_tag(dir);
    QStringList *g = groups.find(key);
    if (!g) {
      g = new QStringList;
      groups.insert(key, g);
      keys.append(key);
    }
    g->append(dir);
  }

  /* 第二遍：无地区的组（如 ja）并入同语言唯一的国家变体组（如 ja_JP）——它们是同一批译文；
   * 同语言有多个国家变体（pt 与 pt_BR 并存时）则各自保留，用户才能选到「巴西葡萄牙语」 */
  QStrList dropped;
  for (unsigned ki = 0; ki < keys.count(); ki++) {
    QString key = keys.at(ki);
    if (key.find('_') >= 0)
      continue;
    QString mergeTo;
    bool ambiguous = false;
    for (unsigned kj = 0; kj < keys.count(); kj++) {
      QString k2s = keys.at(kj);
      if (k2s.left(key.length() + 1) == key + "_") {
        if (mergeTo.isEmpty())
          mergeTo = k2s;
        else
          ambiguous = true;
      }
    }
    if (mergeTo.isEmpty() || ambiguous)
      continue;
    QStringList *from = groups.find(key);
    QStringList *to = groups.find(mergeTo);
    for (QStringList::Iterator v = from->begin(); v != from->end(); ++v)
      to->append(*v);
    delete from;
    groups.remove(key);
    dropped.append(key);
  }

  for (const char *k = keys.first(); k; k = keys.next()) {
    if (dropped.find(k) >= 0)
      continue;
    QStringList *g = groups.find(k);
    if (!g || g->isEmpty())
      continue;
    QString rep = kspec_representative(*g);
    QString base = kspec_base_tag(rep);
    QString native = base;
    for (const KSpecLanguageName *n = kspec_language_names; n->tag; n++)
      if (base == n->tag) { native = QString::fromUtf8(n->native); break; }
    langVariants.append(*g);
    langTags.append(rep);
    langNames.append(native);
  }
  groups.setAutoDelete(true);
}

void KLocaleConfig::loadSettings()
{
  /* 1. 填下拉框：默认语言 → 英文 → 各已安装语言（按自称排序，便于查找） */
  installedLanguages();
  combo->clear();
  comboTags.clear();
  comboTags.append(KSPEC_LANG_DEFAULT);
  combo->insertLanguage(QString(KSPEC_LANG_DEFAULT) + ";" +
                        klocale->translate("Default language"));
  comboTags.append(KSPEC_LANG_ENGLISH);
  combo->insertLanguage(QString(KSPEC_LANG_ENGLISH) + ";English");

  /* 已安装语言按自称排序后插入（tags/names/variants 三表同步换位） */
  {
    int n = langTags.count();
    for (int i = 1; i < n; i++) {
      QString t = langTags[i], m = langNames[i];
      QStringList v = langVariants[i];
      int j = i - 1;
      while (j >= 0 && QString::compare(langNames[j], m) > 0) {
        langTags[j + 1] = langTags[j]; langNames[j + 1] = langNames[j];
        langVariants[j + 1] = langVariants[j];
        j--;
      }
      langTags[j + 1] = t; langNames[j + 1] = m; langVariants[j + 1] = v;
    }
  }
  for (unsigned i = 0; i < langTags.count(); i++) {
    comboTags.append(langTags[i]);
    combo->insertLanguage(langTags[i] + ";" + langNames[i]);
  }
  combo->setMinimumWidth(combo->sizeHint().width() + 40);

  /* 2. 把配置里记的语言对回下拉框条目
   *    default / 空 / 全是 C → 「默认语言」；其余取第一个有效语言，按语言+地区匹配
   *    已安装的组（字符集后缀不同也算同一语言，与 KLocale 的最终回退一致） */
  int select = 0;
  KSimpleConfig config(QDir::homeDirPath()+"/.kderc");
  config.setGroup("Locale");
  QString languages = config.readEntry("Language");
  QString want;
  QString rest = languages;
  while (!rest.isEmpty()) {
    QString item;
    int f = rest.find(':');
    if (f >= 0) { item = rest.left(f); rest = rest.mid(f + 1); }
    else        { item = rest; rest = ""; }
    if (!item.isEmpty() && item != "C" && item != KSPEC_LANG_DEFAULT) {
      want = item;
      break;
    }
  }
  if (want == KSPEC_LANG_ENGLISH) {
    select = 1;                              // 配置里就是「英文」：回显 English 条目，别让它被改写成默认
  } else if (!want.isEmpty()) {
    /* 拆出配置里语言的「语言 / 地区」 */
    QString wbase = kspec_base_tag(want);
    int us = wbase.find('_');
    QString wln = us < 0 ? wbase : wbase.left(us);
    QString wct = us < 0 ? QString("") : wbase.mid(us + 1);
    /* 先找语言+地区完全一致的组，再找只对上语言的组（zh 与 zh_CN 这种简/繁分支
     * 以完全一致为准；pt 与 pt_BR 并存时写哪个就选哪个） */
    for (int pass = 0; pass < 2 && select == 0; pass++) {
      for (unsigned i = 0; i < langTags.count(); i++) {
        QString base = kspec_base_tag(langTags[i]);
        int u2 = base.find('_');
        QString ln = u2 < 0 ? base : base.left(u2);
        QString ct = u2 < 0 ? QString("") : base.mid(u2 + 1);
        if (ln != wln)
          continue;
        bool exact = (ct == wct);
        bool loose = (ct.isEmpty() || wct.isEmpty());
        if ((pass == 0 && exact) || (pass == 1 && loose)) { select = i + 2; break; }
      }
    }
  }
  combo->setCurrentItem(select);
}


void KLocaleConfig::applySettings()
{
  KSimpleConfig config(QDir::homeDirPath()+"/.kderc");
  int cur = combo->currentItem();
  const char *sel = (cur >= 0 && (unsigned) cur < comboTags.count()) ? comboTags.at(cur) : KSPEC_LANG_DEFAULT;

  /* [KDE1 Revival 2026] 写值约定：默认 → "default"（跟随登录语言）；其余 → "<标签>:C"
   * Why  : KLocale 把 "default" 当作「没有用户设置」去读登录语言；C 放在末尾表示
   *        「该语言缺的条目回落到英文」。原实现把「默认语言」写成 C，等于强制英文。 */
  QString value = (strcmp(sel, KSPEC_LANG_DEFAULT) == 0)
                  ? QString(KSPEC_LANG_DEFAULT)
                  : QString(sel) + ":C";

  config.setGroup("Locale");
  config.writeEntry("Language", value);
  config.sync();

  if (changedFlag)
    KMsgBox::message(this,klocale->translate("Applying language settings"),
      klocale->translate("Changed language settings apply only to newly started "
                         "applications.\nTo change the language of all "
                         "programs, you will have to logout first."));

  changedFlag = FALSE;
}


void KLocaleConfig::defaultSettings()
{
  combo->setCurrentItem(0);               /* 第一项固定是「默认语言」 */
}


void KLocaleConfig::changed(int)
{
  changedFlag = TRUE;
}
