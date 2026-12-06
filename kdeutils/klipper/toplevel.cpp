/* -------------------------------------------------------------

   toplevel.cpp (part of Klipper - Cut & paste history for KDE)

   (C)  by

   Generated with the KDE Application Generator

 ------------------------------------------------------------- */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "toplevel.h"
#include "mykapp.h"
#include <kwm.h>
#include <cstdlib>
#include <qcursor.h>
#include <qintdict.h>
#include <qpainter.h>
#include "qmessagebox.h"
#include <qmenudata.h>
#include "kiconloader.h"
#include <kkeydialog.h>
#include <kconfig.h>

#define QUIT_ITEM   50
#define CONFIG_ITEM 60
#define POPUP_ITEM  70

/* XPM */
static const char*mouse[]={
"20 20 8 1",
"d c #ffa858",
"e c #c05800",
"# c #000000",
"c c #ff8000",
". c None",
"b c #a0a0a4",
"a c #dcdcdc",
"f c #ffffff",
".....###########....",
"..####aaaaaaab####..",
".#cccc#a....b#cccc#.",
".#cd####abbb####de#.",
".#cd#fff####ff.#de#.",
".#cd#fffffffff.#de#.",
".#cd#f.######f.#de#.",
".#cd#fffffffff.#de#.",
".#cd#f.#####ff.#de#.",
".#cd#fffffffff.#de#.",
".#cd#ff#ff#fff.#de#.",
".#cd#ff#f#ffff.#de#.",
".#cd#ff##fffff.#de#.",
".#cd#ff#f#ffff.#de#.",
".#cd#ff#ff#fff.#de#.",
".#cd#fffffffff.#de#.",
".#cd#..........#de#.",
".#cd############de#.",
".#ccccccccccccccde#.",
"..################.."};

TopLevel::TopLevel() /*FOLD00*/
  : KTMainWindow()
{
    KConfig *kc = kapp->getConfig();
    kc->setGroup("General");
    bPopupAtMouse = kc->readBoolEntry("PopupAtMousePosition", false);
  
    QSlast = "";
    pQPMmenu = new QPopupMenu(0x0, "main_menu");
    connect(pQPMmenu, SIGNAL(activated(int)),
            this, SLOT(clickedMenu(int)));

    pQPMsubMenu = new QPopupMenu(0x0, "sub_menu");
    connect(pQPMsubMenu, SIGNAL(activated(int)),
	    this, SLOT(clickedSubMenu(int)));
    pQPMsubMenu->setCheckable(true);
    pQPMsubMenu->insertItem(i18n("Shortcut..."), CONFIG_ITEM);
    pQPMsubMenu->insertItem(i18n("Popup at mouse position"), POPUP_ITEM);
    pQPMsubMenu->setItemChecked(POPUP_ITEM, bPopupAtMouse);
    pQPMsubMenu->insertSeparator();
    pQPMsubMenu->insertItem(i18n("Quit"), QUIT_ITEM);
    
    pQPMmenu->insertItem(i18n("Clipboard History"), pQPMsubMenu);
    pQPMmenu->insertSeparator();
    pQIDclipData = new QIntDict<QString>();
    pQIDclipData->setAutoDelete(TRUE);
    QSempty = i18n("<empty clipboard>");
    bClipEmpty = ((QString)kapp->clipboard()->text()).simplifyWhiteSpace().isEmpty();
    if(bClipEmpty)
        kapp->clipboard()->setText(QSempty);
    newClipData();
    pQTcheck = new QTimer(this, "timer");
    pQTcheck->start(1000, FALSE);
    connect(pQTcheck, SIGNAL(timeout()),
            this, SLOT(newClipData()));
    pQPpic = new QPixmap(mouse);

    globalKeys = new KGlobalAccel();
    globalKeys->insertItem(i18n("Select clipboard contents"),
				"select-clipboard", "CTRL+ALT+V");
    globalKeys->connectItem("select-clipboard", this, SLOT(showPopupMenu()));
    globalKeys->readSettings();
}

TopLevel::~TopLevel()
{
    delete pQTcheck;
    delete pQPMsubMenu;
    delete pQPMmenu;
    delete pQIDclipData;
    delete pQPpic;
    delete globalKeys;
}

void TopLevel::mousePressEvent(QMouseEvent *) /*FOLD00*/
{
  pQPMmenu->move(-1000,-1000);
  pQPMmenu->show();
  pQPMmenu->hide();
  QRect g = KWM::geometry( this->winId() );
  if ( g.x() > QApplication::desktop()->width()/2 &&
       g.y()+pQPMmenu->height() > QApplication::desktop()->height() )
      pQPMmenu->popup(QPoint( g.x(), g.y() - pQPMmenu->height()));
  else
      pQPMmenu->popup(QPoint( g.x() + g.width(), g.y() + g.height()));
}

void TopLevel::paintEvent(QPaintEvent *pe) /*FOLD00*/
{
  QPainter p(this);
  int x = 1 + (12 - pQPpic->width()/2);
  int y = 1 + (12 - pQPpic->height()/2);
  p.drawPixmap(x , y, *pQPpic);
  p.end();
}

/* ┌─ [KDE1 Revival 2026-12] 历史条目在字典里的键：菜单项标识的绝对值
// │  What : 把 insertItem(..., -2, ...) 生成的标识换成 pQIDclipData 存条目时用的键
// │  Why  : 历史条目用 -2（自动唯一标识）插入，TQt3 生成的是 -2、-3、-4… 的负数；
// │        存条目时按 abs(id) 入字典（负键在 QIntDict 里越界），但点菜单时 activated(int)
// │        传回的仍是原负数——原实现拿负数去 find()，永远查不到（实测 find(-5) 返回
// │        NULL）：弹出历史列表后选任何一条都不生效，只留一行「Unable to find item」；
// │        淘汰旧条目时同样用负数 remove()，字典项从未删除，每淘汰一条就漏一份剪贴内容
// │  Who  : newClipData（插入/淘汰）、clickedMenu（点选）
// │  When : 每次剪贴板变化、每次点选历史条目
// │  How  : 伪代码：id < 0 → -id；否则 → id。存与取走同一函数，口径必然一致 */
static long klipperDictKey( int id )
{
    return id < 0 ? -(long)id : (long)id;
}

void TopLevel::newClipData()
{
    QString clipData = kapp->clipboard()->text();
    if(clipData != QSlast){
        QSlast = clipData;
        if(clipData.isEmpty() || clipData.stripWhiteSpace().isEmpty()){ // If the string is null bug out
            return;
        }
        QString *data = new QString(clipData);
	if (bClipEmpty) { // remove <clipboard empty> from popupmenu
	    if (*data != QSempty) {
	        bClipEmpty = false;
		/* [KDE1 Revival 2026-12] 占位条目「<empty clipboard>」的字典项一并清掉
                   （原来只摘菜单项，那份 TQString 从此无人回收） */
		pQIDclipData->remove(klipperDictKey(pQPMmenu->idAt(2)));
		pQPMmenu->removeItemAt(2);
	    }
	}
        while(pQPMmenu->count() > 12){
            /* [KDE1 Revival 2026-12] 淘汰最旧一条：键取绝对值才对得上（见 klipperDictKey） */
            pQIDclipData->remove(klipperDictKey(pQPMmenu->idAt(2)));
            pQPMmenu->removeItemAt(2);

        }
        if(clipData.length() > 50){
            clipData.truncate(47);
            clipData.append("...");
        }
        long int id = pQPMmenu->insertItem(clipData.simplifyWhiteSpace(), -2, -1); // -2 means unique id, -1 means at end
        // QIntDict/QGDict doesn't understand negative IDs, it tries to access
        // memory below what it has allocated.
        // And insertItem() will always return a negative number (as far down
        // as int goes), so abs() will be unique.
        id = std::abs(id);

        pQIDclipData->insert(id, data);
    }
}

void TopLevel::clickedMenu(int id)
{
    pQTcheck->stop();
    /* [KDE1 Revival 2026-12] 菜单传回的是负标识，条目存在 abs(id) 下（见 klipperDictKey） */
    QString *data = pQIDclipData->find(klipperDictKey(id));
    if(data != 0x0 && *data != QSempty){
        kapp->clipboard()->setText(data->data());
	QSlast = data->copy();
    }

    else
        tqWarning("剪贴板历史：菜单项 %d 没有对应的数据条目", id);
    pQTcheck->start(1000);
}

void TopLevel::clickedSubMenu(int id)
{
    if(id == QUIT_ITEM) {
        kapp->quit();
    }
    else if (id == CONFIG_ITEM) {
        KKeyDialog::configureKeys(globalKeys);
    }
    else if (id == POPUP_ITEM) {
        bool isChecked = pQPMsubMenu->isItemChecked(POPUP_ITEM);
	pQPMsubMenu->setItemChecked(POPUP_ITEM, !isChecked);
	bPopupAtMouse = !isChecked;

	KConfig *kc = kapp->getConfig();
	kc->setGroup("General");
	kc->writeEntry("PopupAtMousePosition", bPopupAtMouse);
	kc->sync();
    }
}

void TopLevel::showPopupMenu()
{
  if (!bPopupAtMouse) {
      mousePressEvent(0L);
  }
  else {
    pQPMmenu->move(-1000,-1000);
    pQPMmenu->show();
    pQPMmenu->hide();
    QPoint g = QCursor::pos();
    if ( pQPMmenu->height() < g.y() )
      pQPMmenu->popup(QPoint( g.x(), g.y() - pQPMmenu->height()));
    else
      pQPMmenu->popup(QPoint(g.x(), g.y()));
  }
}
#include "toplevel.moc"
