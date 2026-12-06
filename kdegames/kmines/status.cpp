//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-28] inherits/isA/queryList/child 所用的类名字符串补上 TQ 前缀：TQt3 的元对象
//   类名已全部改为 TQ 前缀，不带前缀的 "Q…" 永远匹配不上——这段按类名找对象/判类型的
//   代码自迁移以来一直静默失效（实测 TQt3 的 inherits("QLineEdit") 返回 0）
#include "status.h"
#include "defines.h"
#include "field.h"
#include "dialogs.h"

#include <qpainter.h>
#include <qpixmap.h>
#include <qprinter.h>
#include <qobjectlist.h>

#include <kconfig.h>

#include "status.moc"


KStatus::KStatus(QWidget *parent, const char *name)
: QWidget(parent, name)
{
	frame = new QFrame(this);
	frame->setFrameStyle( QFrame::Box | QFrame::Raised );
	frame->setLineWidth(2);
	frame->setMidLineWidth(2);
	
	field = new Field(this);
  
	connect( field, SIGNAL(changeCase(uint,uint)),
			 SLOT(changeCase(uint,uint)) );
	connect( field, SIGNAL(updateStatus(bool)), SLOT(update(bool)) );
	connect( field, SIGNAL(endGame(int)), SLOT(endGame(int)) );
	connect( parent, SIGNAL(UMarkChanged(bool)),
			 field, SLOT(changeUMark(bool)) );
  
	smiley = new QPushButton(this);
	connect( smiley, SIGNAL(clicked()), SLOT(restartGame()) );
	smiley->installEventFilter(parent);
  
	QPainter pt;
	
	s_ok = new QPixmap(25,25);
	createSmileyPixmap(s_ok,&pt);
	pt.drawPoint(8,14); pt.drawPoint(16,14);
	pt.drawLine(9,15,15,15);
	pt.end();
	s_stress = new QPixmap(25,25);
	createSmileyPixmap(s_stress,&pt);
	pt.drawPoint(12,13);
	pt.drawLine(11,14,11,15); pt.drawLine(13,14,13,15);
	pt.drawPoint(12,16);
	pt.end();
	s_happy = new QPixmap(25,25);
	createSmileyPixmap(s_happy,&pt);
	pt.drawPoint(7,14); pt.drawPoint(17,14);
	pt.drawPoint(8,15); pt.drawPoint(16,15);
	pt.drawPoint(9,16); pt.drawPoint(15,16);
	pt.drawLine(10,17,14,17);
	pt.end();
	s_ohno = new QPixmap(25,25);
	createSmileyPixmap(s_ohno,&pt);  pt.drawPoint(12,11);
	pt.drawLine(10,13,14,13);
	pt.drawLine(9,14,9,17); pt.drawLine(15,14,15,17);
	pt.drawLine(10,18,14,18);
	pt.end();
  
	dg = new DigitalClock(this);
	dg->installEventFilter(parent);
	
	left = new QLCDNumber(this);
	left->setFrameStyle(  QFrame::Panel | QFrame::Sunken );
	left->installEventFilter(parent);
	
	setFont( QFont("", 14, QFont::Bold) ); /* [2026-08-31] 默认族：原硬编码西文字族无 CJK 字形，中文渲染 tofu */
	
	mesg = new QLabel(this);
	mesg->setAlignment( AlignCenter );
	mesg->setFrameStyle(  QFrame::Panel | QFrame::Sunken );
	mesg->installEventFilter(parent);
	
	connect( this, SIGNAL(exleft(const char *)),
			 this, SLOT(showMinesLeft(const char *)) );
	connect( this, SIGNAL(freezeTimer()), dg, SLOT(freeze()) );
	connect( this, SIGNAL(getTime(int *, int *)),
		 	 dg,   SLOT(getTime(int *, int *)) );
	
	connect( field, SIGNAL(startTimer()), dg, SLOT(start()) );
	connect( field, SIGNAL(freezeTimer()), dg, SLOT(freeze()) );
	connect( this,  SIGNAL(zeroTimer()), dg, SLOT(zero()) );
	connect( this,  SIGNAL(startTimer()), dg, SLOT(start()) );
	connect( field, SIGNAL(updateSmiley(int)), this, SLOT(updateSmiley(int)) );
	
	/* configuration & highscore initialisation */
	KConfig *kconf = kapp->getConfig();
	
	/* if the entries do not exist : create them */
	kconf->setGroup(OP_GRP);
	for (int i=0; i<3; i++) {
		kconf->setGroup(HS_GRP[i]);
		if ( !kconf->hasKey(HS_NAME_KEY) )
			kconf->writeEntry(HS_NAME_KEY, i18n("Anonymous"));
		if ( !kconf->hasKey(HS_MIN_KEY) )
			kconf->writeEntry(HS_MIN_KEY, 59);
		if ( !kconf->hasKey(HS_SEC_KEY) )
			kconf->writeEntry(HS_SEC_KEY, 59);    
	}
}

void KStatus::createSmileyPixmap(QPixmap *pm, QPainter *pt)
{
	pm->fill(yellow);
	pt->begin(pm);
	pt->setPen(black);
	pt->drawLine(9,3,15,3);
	pt->drawLine(7,4,8,4); pt->drawLine(16,4,17,4);
	pt->drawPoint(6,5); pt->drawPoint(18,5);
	pt->drawPoint(5,6); pt->drawPoint(19,6);
	pt->drawLine(4,7,4,8); pt->drawLine(20,7,20,8);
	pt->drawLine(8,7,9,7); pt->drawLine(15,7,16,7);
	pt->drawLine(3,9,3,14); pt->drawLine(21,9,21,14);
	pt->drawPoint(12,10);
	pt->drawLine(4,15,4,17); pt->drawLine(20,15,20,17);
	pt->drawPoint(5,18); pt->drawPoint(19,18);
	pt->drawLine(6,19,7,19); pt->drawLine(17,19,18,19);
	pt->drawLine(8,20,9,20); pt->drawLine(15,20,16,20);
	pt->drawLine(10,21,14,21);
}

void KStatus::adjustSize()
{ 
	int dec_w  = (width() - 2*LCD_W - SMILEY_W)/4;
	int dec_h  = (STAT_H - LCD_H)/2;
	int dec_hs = (STAT_H - SMILEY_H)/2;
	
	left->setGeometry( dec_w, dec_h, LCD_W, LCD_H );
	smiley->setGeometry( 2*dec_w + LCD_W, dec_hs, SMILEY_W, SMILEY_H );
	dg->setGeometry( 3*dec_w + LCD_W + SMILEY_W, dec_h, LCD_W, LCD_H );

	
	dec_w = (width() - 2*FRAME_W - nb_width*CASE_W)/2;
	dec_h = (height() - STAT_H - LABEL_H - 2*FRAME_W - nb_height*CASE_W)/2;
	
	frame->setGeometry( dec_w, STAT_H + dec_h + LABEL_H,
					    nb_width*CASE_W + 2*FRAME_W,
					    nb_height*CASE_W + 2*FRAME_W );
	field->setGeometry( FRAME_W + dec_w, STAT_H + FRAME_W + dec_h + LABEL_H,
					    nb_width*CASE_W, nb_height*CASE_W );
}

void KStatus::restartGame()
{
	uncovered = 0; uncertain = 0; marked = 0;
	
	/* hide the message label */
	mesg->hide();
	
	update(FALSE);
	updateSmiley(OK);
	
	emit zeroTimer();
	emit newField( nb_width, nb_height, nb_mines);
}

void KStatus::newGame(uint nb_w, uint nb_h, uint nb_m)
{
	nb_width  = nb_w;
	nb_height = nb_h;
	nb_mines  = nb_m;
	
	adjustSize();
	restartGame();
}

void KStatus::changeCase(uint case_mode, uint inc)
{
	switch(case_mode) {
	 case UNCOVERED : uncovered += inc; break;
	 case UNCERTAIN : uncertain += inc; break;
	 case MARKED    : marked    += inc; break;
	}
}

void KStatus::showMinesLeft(const char *s)
{
	/* [KDE1 Revival 2026] exleft(const char*) 发来的是十进制数字串（见 update()）。
	   原来直接接到 TQLCDNumber 的 display(const char*) 槽——TQt3 的 TQLCDNumber 只有
	   display(int)/display(double)/display(const TQString&)，该连接静默失效，
	   「剩余雷数」显示永远不更新。这里转成 TQString 交给 display（数字串原样显示，
	   保留 "012" 这类前导零）。 */
	left->display( QString( s ) );
}

void KStatus::update(bool mine)
{
	// ┌─ What : 把「剩余雷数 = 雷数 - 已插旗数」格式化成十进制串，交给数码管
	// │  Why  : 两个无符号数相减再按 %d 输出，旗插得比雷多时是负数（游戏允许，原意如此）。
	// │         自定义棋盘最大 50×50，负数最多到四位数，"-2500" 连结尾符 6 字节；原来的
	// │         perc[5] 差 1 字节即溢出到相邻静态存储
	// │  Who  : Field::changeCaseState → 信号 updateStatus → 本槽；restartGame 也直接调
	// │  When : 每次翻格/插旗/拔旗之后
	// │  Where: kmines/status.cpp；串经信号 exleft 传给 showMinesLeft（同步转成 TQString）
	// │  How  : 伪代码——按 int 的最大位数（11 字符）留缓冲 → sprintf → 发出
	// └─ [KDE1 Revival 2026]
	static char perc[16];
	sprintf(perc,"%d", nb_mines - marked);
	emit exleft(perc);
	
	if ( uncovered==(nb_width*nb_height - nb_mines) ) endGame(!mine);
}

void KStatus::updateSmiley(int mood)
{
	switch (mood) {
	 case OK      : smiley->setPixmap(*s_ok); break;
	 case STRESS  : smiley->setPixmap(*s_stress); break;
	 case HAPPY   : smiley->setPixmap(*s_happy); break;
	 case UNHAPPY : smiley->setPixmap(*s_ohno); break;
	}
}

void KStatus::endGame(int win)
{
	int t_sec, t_min, res = 0;
	
	emit stopField();
	emit freezeTimer();
	
	if (win) {
		emit updateSmiley(HAPPY);
		emit getTime(&t_sec, &t_min);
		
		if (nb_width==MODES[0][0] && nb_height==MODES[0][1] && nb_mines==MODES[0][2])
			res = setHighScore(t_sec, t_min, EASY);
		else if (nb_width==MODES[1][0] && nb_height==MODES[1][1] && nb_mines==MODES[1][2])
			res = setHighScore(t_sec, t_min, NORMAL);
		else if (nb_width==MODES[2][0] && nb_height==MODES[2][1] && nb_mines==MODES[2][2])
			res = setHighScore(t_sec, t_min, EXPERT);
		
		if ( res!=0 ) exmesg(i18n("You did it ... but not in time."));
		else exmesg(i18n("Yeeessss !"));
	} else {
		emit updateSmiley(UNHAPPY);
		exmesg(i18n("Bad luck !"));
	}
}

void KStatus::getNumbers(uint *nb_w, uint *nb_h, uint *nb_m)
{
	*nb_w = nb_width; *nb_h = nb_height; *nb_m = nb_mines;
}

void KStatus::exmesg(const char *str)
{ 
	QFontMetrics fm1( font() );
	int w = fm1.width(str)+10;
	mesg->setGeometry((width()-w)/2, STAT_H, w, fm1.height()+5);
	mesg->show();
	mesg->setText(str);
}

void KStatus::showHighScores()
{
	int dummy;
	WHighScores whs(TRUE, 0, 0, 0, dummy, this);
}

int KStatus::setHighScore(int sec, int min, int mode)
{
	int res = 0;
	WHighScores whs(FALSE, sec, min, mode, res, this);
	return res;
} 

void KStatus::print()
{
	QPrinter prt;
	if ( prt.setup() ) {
		QPainter p(&prt);
		QPixmap pi(width(), height());
		bitBlt(&pi, 0, 0, this, 0, 0, width(), height(), CopyROP);
		QObjectList *ol = queryList("TQWidget");  /* TQt3 迁移：按类名查找对象/判断类型的字符串必须带 TQ 前缀，见文件头 */
		QObjectListIt it(*ol);
		QObject *obj;
		QWidget *w;
		while ( (obj=it.current()) != 0 ) { // for each found object...
			++it;
			w = (QWidget *)obj;
			if ( !w->isVisible() ) continue;
			bitBlt(&pi, w->x(), w->y(),
				  w, 0, 0, w->width(), w->height(), CopyROP);
		}
		delete ol;    
		p.drawPixmap(0, 0, pi);
	}
}
