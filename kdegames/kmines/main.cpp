//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "main.h"
#include "defines.h"
#include "version.h"
#include "status.h"
#include "dialogs.h"

#include "main.moc"


KMines::KMines(QWidget *parent, const char *name)
: QWidget( parent, name )
{
   	setCaption(kapp->getCaption());
	installEventFilter(this);
	
	status = new KStatus(this);
	status->installEventFilter(this);
	
	kacc = new KAccel( this );
	/* Kaccel initialization */
	kacc->insertStdItem(KAccel::Quit );
	kacc->insertItem(i18n("New game"), "New", "F2");
	kacc->insertItem(i18n("Pause game"), "Pause", "P");
	kacc->insertItem(i18n("High scores"), "HighScores", "H");
	kacc->insertStdItem(KAccel::Print);

	/* connections for kmines */
	kacc->connectItem(KAccel::Quit, this, SLOT(quit()));
	kacc->connectItem("New", status, SLOT(restartGame()));
	kacc->connectItem("Pause", status, SLOT(pauseGame()));
	kacc->connectItem("HighScores", status, SLOT(showHighScores()));
	kacc->connectItem(KAccel::Print, status, SLOT(print()));
	
	kacc->readSettings();
	
	connect( this, SIGNAL(restartGame()), status, SLOT(restartGame()) );
	connect( this, SIGNAL(newGame(uint, uint, uint)),
			 status, SLOT(newGame(uint, uint, uint)) );
	connect( this, SIGNAL(getNumbers(uint *, uint *, uint *)),
			 status, SLOT(getNumbers(uint *, uint *, uint *)) );
	connect( status, SIGNAL(quit()), this, SLOT(quit()) );

	/* menu */
	popup = new QPopupMenu;
	tog_id = popup->insertItem(i18n("Hide menu bar"),
							   this, SLOT(toggleMenu()) );
	popup->insertSeparator();
	int id = popup->insertItem(i18n("&New game"), status, SLOT(restartGame()) );
	kacc->changeMenuAccel(popup, id, "New");
	
	id = popup->insertItem(i18n("&Pause game"), status, SLOT(pauseGame()) );
	kacc->changeMenuAccel(popup, id, "Pause");
	popup->insertSeparator();
	id = popup->insertItem(i18n("&High scores"), status, SLOT(showHighScores()) );
	kacc->changeMenuAccel(popup, id, "HighScores");
	id = popup->insertItem(i18n("&Print"), status, SLOT(print()));
	kacc->changeMenuAccel(popup, id, KAccel::Print);
	popup->insertSeparator();
	id = popup->insertItem(i18n("&Quit"), this, SLOT(quit()) );
	kacc->changeMenuAccel(popup, id, KAccel::Quit);

	options = new QPopupMenu;
	options->setCheckable(TRUE);
	um_id = options->insertItem(i18n("? mark"), this, SLOT(toggleUMark()) );
	options->insertItem(i18n("Keys"), this, SLOT(configKeys()) );
	
	QPopupMenu *level = new QPopupMenu;
	level->insertItem(i18n("Easy"));
	level->insertItem(i18n("Normal"));
	level->insertItem(i18n("Expert"));
	level->insertSeparator();
	level->insertItem(i18n("Custom"));
	connect(level, SIGNAL(activated(int)), SLOT(change_level(int)));

	QPopupMenu *help = kapp->getHelpMenu(true, QString(KMINES_NAME)
                                         + " " + KMINES_VERSION
										 + " (" + KMINES_DATE + ")\n\n"
										 + i18n("by") + " " + KMINES_AUTHOR);

	menu = new QMenuBar(this);
	menu->insertItem(i18n("&File"), popup );
	menu->insertItem(i18n("&Options"), options );
	menu->insertItem(i18n("&Level"), level );
	menu->insertSeparator();
	menu->insertItem(i18n("&Help"), help );

	/* read the menu visible/invisible config */
	kconf = kapp->getConfig();
	kconf->setGroup("");
	if ( !kconf->hasKey(OP_MENUBAR_VIS) )
		kconf->writeEntry(OP_MENUBAR_VIS, 1);
	if ( kconf->readNumEntry(OP_MENUBAR_VIS)!=1 ) menu->show();
	else menu->hide();

	/* read uncertain mark option */
	kconf->setGroup(OP_GRP);
	if ( !kconf->hasKey(OP_UMARK_KEY) )
		kconf->writeEntry(OP_UMARK_KEY, TRUE);
	bool um = kconf->readBoolEntry(OP_UMARK_KEY);
	options->setItemChecked(um_id, um);
	emit UMarkChanged(um);
	
	/* begin easy game */
	change_level(0);

	toggleMenu();
}

KMines::~KMines ()
{
  delete kacc;
  delete status;
}

void KMines::change_level(int lev)
{
	bool go;
	
	if (lev==4) {
		emit getNumbers(&nb_w, &nb_h, &nb_m);
		
		Custom cu(&nb_w, &nb_h, &nb_m, this);
		go = cu.exec();
	} else {
		nb_w = MODES[lev][0];
		nb_h = MODES[lev][1];
		nb_m = MODES[lev][2];
		go = TRUE;
	}

	if ( go ) {
		changedSize();
		newGame(nb_w, nb_h, nb_m);
	}
}

bool KMines::eventFilter(QObject *, QEvent *e)
{
	if ( e->type()!=Event_MouseButtonPress ) return FALSE;
	
	QMouseEvent *em = (QMouseEvent*) e;
	if ( em->button()!=RightButton ) return FALSE;
	
	popup->popup(QCursor::pos());
	return TRUE;
}

void KMines::quit()
{
	kconf->setGroup("");
	kconf->writeEntry(OP_MENUBAR_VIS, !menu->isHidden());
	kconf->setGroup(OP_GRP);
	kconf->writeEntry(OP_UMARK_KEY, options->isItemChecked(um_id));
	kapp->quit();
}

void KMines::toggleMenu()
{
	/* [KDE1 Revival 2026-12] 菜单栏「开没开」用 !isHidden() 判断，三处（切换、算窗口高度、存配置）一致。
	   Qt1 的 isVisible() 是「没有被藏起来」，窗口还没显示时照样成立；TQt3 的 isVisible() 要等窗口真正映射
	   之后才成立——构造期里刚 show() 过的菜单栏仍然报 FALSE，changedSize() 就按「没有菜单栏」把窗口定死，
	   菜单栏压在状态区顶上，剩余雷数与计时器的数码管只剩半截（沙箱截图实测）。isHidden() 只反映本部件
	   有没有被显式 hide()，与祖先窗口显没显示无关 */
	if ( !menu->isHidden() ) {
		popup->changeItem(i18n("Show menu bar"), tog_id);
		menu->hide();
	} else {
		popup->changeItem(i18n("Hide menu bar"), tog_id);
		menu->show();
	}
	
	changedSize();
}

void KMines::toggleUMark()
{
	bool um = !options->isItemChecked(um_id);
	options->setItemChecked(um_id, um);
	emit UMarkChanged(um);
}

void KMines::changedSize()
{
	int aff_w, aff_h;
	
	/* if under the minimum size for application */
	aff_h = nb_h;
	if (nb_w < MIN_W) {
		aff_w = MIN_W;
		aff_h = nb_h + (MIN_W - nb_w);
	} else
		aff_w = nb_w;
	
	int mh = 0;
    if ( !menu->isHidden() ) mh += menu->height();
	
	setFixedSize( aff_w*CASE_W + 2*FRAME_W,
		      mh + STAT_H + LABEL_H + aff_h*CASE_W + 2*FRAME_W);
    status->setGeometry( 0, mh, aff_w*CASE_W + 2*FRAME_W,
			 STAT_H + LABEL_H + aff_h*CASE_W + 2*FRAME_W );
}


/* MAIN */
int main( int argc, char ** argv )
{
    KApplication a(argc, argv, KMINES_NAME);
    KMines km;

    a.setMainWidget(&km);
    km.show();
	
    return a.exec();
}
