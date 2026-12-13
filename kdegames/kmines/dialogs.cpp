//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "dialogs.h"
#include "defines.h"
#include "version.h"

#include <qpainter.h>
#include <qpixmap.h>
#include <qpushbt.h>
#include <qfont.h>

#include "dialogs.moc"


#define BORDER   10
#define TBORDER  5
#define PS_INC    4

/* useful function */
void pSetCaption(const char *text, QWidget *w)
{
	
	    QString tmp = KMINES_NAME;
	    tmp += " : ";
	    tmp += text;
	    w->setCaption(tmp);
}

/** Digital Clock ************************************************************/
DigitalClock::DigitalClock(QWidget *parent)
: QLCDNumber(parent, 0)
{
	setFrameStyle( QFrame::Panel | QFrame::Sunken );
}

void DigitalClock::timerEvent( QTimerEvent *)
{
	if (!stop) {
		/* [KDE1 Revival 2026-12] 显示只有两位分针：走到 99:59 就停住，不再往上数
		   （原来满一小时把分针钉在 60、秒接着转，一直是 60:xx；满 100 分钟更糟：
		   十位上加 10，"0" 变成 ":"，数码管错乱。计时上限不影响成绩——排行榜只收更快的成绩） */
		if ( time_min==99 && time_sec==59 )
			return;
		time_sec++;
		if (time_sec==60) {
			time_min++; time_sec = 0;
		}
		showTime();
	}
}

void DigitalClock::showTime()
{
	static char s[6];
	
	s[0] = '0'; s[1] = '0'; s[2] = ':'; s[3] = '0'; s[4] = '0'; s[5] = 0;
	if (time_min>=10) 
	    s[0] += time_min / 10;
	s[1] += time_min % 10;
	if (time_sec>=10) 
	    s[3] += time_sec / 10;
	s[4] += time_sec % 10;
	
	display( s );
}

void DigitalClock::zero()
{
	killTimers();
	
	stop = TRUE;
	time_sec = 0; time_min = 0;
	startTimer(1000);
  
	showTime();
}

void DigitalClock::start()
{
	stop = FALSE;
}

void DigitalClock::freeze()
{
	stop = TRUE;
}

void DigitalClock::getTime(int  *t_sec, int *t_min)
{
	*t_sec = time_sec;
	*t_min = time_min;
}

/** Customize dialog *********************************************************/
Custom::Custom(uint *nbWidth, uint *nbHeight, uint *nbMines,
			   QWidget *parent)
: QDialog(parent, 0, TRUE), nbW(nbWidth), nbH(nbHeight), nbM(nbMines)
{
	QString tmp = i18n("Customize Game");
	pSetCaption(tmp, this);

/* top layout */
	QVBoxLayout *top = new QVBoxLayout(this, BORDER);
	
/* title */
	QLabel *title = new QLabel(tmp, this);
	QFont f( title->font() );
	QFontInfo fi(f);
	f.setPointSize(fi.pointSize()+PS_INC);
	f.setBold(TRUE);
	title->setFont(f);
	title->setAlignment(AlignCenter);
	title->setFrameStyle(QFrame::Panel | QFrame::Sunken);
	title->setFixedSize( title->sizeHint()+QSize(2*TBORDER, TBORDER) );
	title->setBackgroundMode( QWidget::PaletteMidlight );
	top->addWidget(title);
	top->addSpacing(2*BORDER); // some additional space
	top->addStretch(1);

	QHBoxLayout *hbl;
	QLabel *lab;

/* Width */
	/* labels */
	hbl = new QHBoxLayout(BORDER);
	top->addLayout(hbl);
	
	lab = new QLabel(i18n("Width"), this);
	lab->setFixedSize( lab->sizeHint() );
	hbl->addWidget(lab);
	hbl->addStretch(1);
	
	lw = new QLabel(this);
	lw->setNum((int)*nbW);
	lw->setAlignment( AlignRight );
	lw->setFixedSize( lw->fontMetrics().maxWidth()*2, lw->sizeHint().height());
	hbl->addWidget(lw);

	/* scrollbar */
	sw = new QScrollBar(8, 50, 1, 5, *nbW,QScrollBar::Horizontal, this);
	sw->setMinimumWidth( sw->sizeHint().width() );
	sw->setFixedHeight( sw->sizeHint().height() );
	connect(sw, SIGNAL(valueChanged(int)), SLOT(widthChanged(int)));
	top->addWidget(sw);
	top->addSpacing(2*BORDER);
	top->addStretch(1);
	
/* Height */
	/* labels */
	hbl = new QHBoxLayout(BORDER);
	top->addLayout(hbl);
	
	lab = new QLabel(i18n("Height"), this);
	lab->setFixedSize( lab->sizeHint() );
	hbl->addWidget(lab);
	hbl->addStretch(1);
	
	lh = new QLabel(this);
	lh->setNum((int)*nbH);
	lh->setAlignment( AlignRight );
	lh->setFixedSize( lh->fontMetrics().maxWidth()*2, lh->sizeHint().height());
	hbl->addWidget(lh);

	/* scrollbar */
	sh = new QScrollBar(8, 50, 1, 5, *nbH ,QScrollBar::Horizontal, this);
	sh->setMinimumWidth( sh->sizeHint().width() );
	sh->setFixedHeight( sh->sizeHint().height() );
	connect(sh, SIGNAL(valueChanged(int)), SLOT(heightChanged(int)));
    top->addWidget(sh);
	top->addSpacing(2*BORDER);
	top->addStretch(1);

/* Mines */
	/* labels */
	hbl = new QHBoxLayout(BORDER);
	top->addLayout(hbl);
	
	lab = new QLabel(i18n("Mines"), this);
	lab->setFixedSize( lab->sizeHint() );
	hbl->addWidget(lab);
	hbl->addStretch(1);
	
	lm = new QLabel(" ", this);
	lm->setAlignment( AlignRight );
	lm->setFixedSize(lm->fontMetrics().maxWidth()*11, lm->sizeHint().height());
	hbl->addWidget(lm);

	/* scrollbar */
	sm = new QScrollBar(1, (*nbW)*(*nbH), 1, 5, *nbM,
						QScrollBar::Horizontal, this);
	sm->setMinimumWidth( sm->sizeHint().width() );
	sm->setFixedHeight( sm->sizeHint().height() );
	connect(sm, SIGNAL(valueChanged(int)), SLOT(nbMinesChanged(int)));
	top->addWidget(sm);
	top->addSpacing(2*BORDER);
	top->addStretch(1);

	nbMinesChanged((int)*nbM);
	
/* buttons */
	hbl = new QHBoxLayout(BORDER);
	top->addLayout(hbl);
	
	QPushButton *pok = new QPushButton(i18n("OK"), this);
	connect(pok, SIGNAL(clicked()), SLOT(accept()));
	QPushButton *pcancel = new QPushButton(i18n("Cancel"), this);
	connect(pcancel, SIGNAL(clicked()), SLOT(reject()));
	int minW = QMAX(pok->sizeHint().width(), pcancel->sizeHint().width());
	int minH = pok->sizeHint().height();
	pok->setFixedSize(minW, minH);
	pcancel->setFixedSize(minW, minH);
	hbl->addStretch(1);
	hbl->addWidget(pok, 0, AlignBottom);
	hbl->addSpacing(BORDER);
	hbl->addWidget(pcancel, 0, AlignBottom);
	hbl->addStretch(1);
	
	top->activate();
	resize(0, 0); // get the minimum size
}

void Custom::widthChanged(int newWidth)
{
	*nbW = (uint)newWidth;
	lw->setNum(newWidth);
	nbMinesChanged(*nbM);
}
  
void Custom::heightChanged(int newHeight)
{
	*nbH = (uint)newHeight;
	lh->setNum(newHeight);
	nbMinesChanged(*nbM);
}
  
void Custom::nbMinesChanged(int newNbMines)
{
	char str[30];

	// ┌─ What : 以雷数滚动条夹取后的值更新 *nbM 与「雷数 (百分比)」标签
	// │  Why  : 原先先写 *nbM 再 setRange(1, 宽×高-2)：调小宽/高时 setRange 会把滚动条的值
	// │         夹进新范围并回调本槽（内层已把 *nbM 改成夹取值），外层返回后却仍拿旧值写
	// │         标签——标签显示的雷数与实际采用的不一致（如显示 99、实取 62）。先设范围、
	// │         再取 sm->value() 则两者恒一致，也保证 *nbM ≤ 宽×高-2：首次点击布雷时必须
	// │         留出至少两个空格，否则 Field::mouseReleaseEvent 的随机布雷循环找不到空格
	// │         而死循环
	// │  Who  : Custom 对话框的雷数滚动条、宽/高变化（widthChanged / heightChanged）、构造函数
	// │  When : 雷数、宽、高任一变化时；内层回调因范围未再改变而不再递归
	// │  Where: kmines/dialogs.cpp；*nbM 指向 KMines::nb_m，确定后作为新一局的雷数
	// │  How  : 伪代码——范围设为 [1, 宽×高-2] → 取夹取后的滚动条值 → 写回 *nbM 与标签
	// └─ [KDE1 Revival 2026]
	sm->setRange(1, (*nbW)*(*nbH)-2);
	newNbMines = sm->value();
	*nbM = (uint)newNbMines;
	sprintf(str, "%d (%d%%)", newNbMines, 100*newNbMines/((*nbW)*(*nbH)));
	lm->setText(str);
}

/** HighScore dialog *********************************************************/
WHighScores::WHighScores(bool show, int newSec, int newMin, uint Mode,
						 int &res, QWidget *parent)
: QDialog(parent, 0, TRUE), mode(Mode), recMin(0), recSec(0)
{
	kconf = kapp->getConfig();

	/* set highscore ? */
	if ( !show ) {
		kconf->setGroup(HS_GRP[mode]);
		/* a better time ? */
		int res = kconf->readNumEntry(HS_SEC_KEY)
			      + 60*kconf->readNumEntry(HS_MIN_KEY);
		if ( (newSec + newMin*60) >= res ) return;
	}

	QString tmp = i18n("Hall of Fame");
	pSetCaption(tmp, this);

/* top layout */
	top = new QVBoxLayout(this, BORDER);
	
/* title */
	QLabel *title = new QLabel(tmp, this);
	QFont f( title->font() );
	QFontInfo fi(f);
	f.setPointSize(fi.pointSize()+PS_INC);
	f.setBold(TRUE);
	title->setFont(f);
	title->setAlignment(AlignCenter);
	title->setFrameStyle(QFrame::Panel | QFrame::Sunken);
	title->setFixedSize( title->sizeHint()+QSize(2*TBORDER, TBORDER) );
	title->setBackgroundMode( QWidget::PaletteMidlight );
	top->addWidget(title);
	top->addSpacing(2*BORDER); // some additional space

	QLabel *lab;
	f = font();
	f.setBold(TRUE);
	
/* Grid layout */
	gl = new QGridLayout(3, 9, BORDER);
	top->addLayout(gl);

	/* level names */
	for(uint k=0; k<3; k++) {
		if ( k==0 ) tmp = i18n("Easy");
		else if ( k==1 ) tmp = i18n("Normal");
		else tmp = i18n("Expert");
		tmp += " :";
		lab = new QLabel(tmp, this);
		lab->setMinimumSize( lab->sizeHint() );
		gl->addWidget(lab, k, 0);

		kconf->setGroup(HS_GRP[k]);
		
		if ( show || (k!=mode) ) {
			lab = new QLabel(kconf->readEntry(HS_NAME_KEY), this);
			lab->setAlignment(AlignCenter);
			lab->setFont(f);
			lab->setMinimumSize( lab->sizeHint() );
			gl->addWidget(lab, k, 2);
		} else {
			qle = new QLineEdit(this);
			qle->setMaxLength(10);
			qle->setFont(f);
			qle->setMinimumSize(qle->fontMetrics().maxWidth()*10,
								qle->sizeHint().height() );
			connect(qle, SIGNAL(returnPressed()), SLOT(writeName()));
			gl->addWidget(qle, k, 2);

			// [KDE1 Revival 2026] 新成绩先记在成员里，等名字输入后再连同名字一起写入配置，
			// 见 writeName 的说明（原来在这里就写时间，用户直接关框则旧名字配上新成绩）
			recMin = newMin;
			recSec = newSec;
		}

		lab = new QLabel(i18n("in"), this);
		lab->setAlignment(AlignCenter);
		lab->setMinimumSize( lab->sizeHint() );
		gl->addWidget(lab, k, 3);

		// ┌─ What : 取第 k 行要显示的分钟、秒数：新纪录行用刚打出的成绩，其余行读配置
		// │  Why  : 新成绩的时间不再在构造时就写入配置（见 writeName），所以不能再去读
		// │  Who  : WHighScores 构造函数
		// │  When : 显示名人堂（show）或破纪录后输入名字（!show 且 k == mode）时
		// │  Where: kmines/dialogs.cpp
		// │  How  : 伪代码——若是「破纪录输入名字」且当前行是所破的那一档 → 用 recMin/recSec；
		// │         否则读该档配置里的分钟、秒
		// └─ [KDE1 Revival 2026]
		bool newRecordRow = ( !show && (k == mode) );
		int min = newRecordRow ? recMin : kconf->readNumEntry(HS_MIN_KEY);
		int sec = newRecordRow ? recSec : kconf->readNumEntry(HS_SEC_KEY);
		// 数字标签的文本同理：新纪录行由数值生成，其余行照旧读配置里的原串
		QString minText = newRecordRow ? QString::number( min ) : kconf->readEntry( HS_MIN_KEY );
		QString secText = newRecordRow ? QString::number( sec ) : kconf->readEntry( HS_SEC_KEY );

		if (min) {
			lab = new QLabel(minText, this);
			lab->setFont(f);
			lab->setAlignment(AlignCenter);
			lab->setMinimumSize( lab->sizeHint() );
			gl->addWidget(lab, k, 4);

			tmp = i18n("minutes");
			if ( sec==0 ) tmp += '.';
			lab = new QLabel(tmp, this);
			lab->setAlignment(AlignCenter);
			lab->setMinimumSize( lab->sizeHint() );
			gl->addWidget(lab, k, 5);
		}

		if (sec) {
			if (min) {
				lab = new QLabel(i18n("and"), this);
				lab->setAlignment(AlignCenter);
				lab->setMinimumSize( lab->sizeHint() );
				gl->addWidget(lab, k, 6);
			}

			lab = new QLabel(secText, this);
			lab->setFont(f);
			lab->setAlignment(AlignCenter);
			lab->setMinimumSize( lab->sizeHint() );
			gl->addWidget(lab, k, 7);
			
			lab = new QLabel(i18n("seconds."), this);
			lab->setAlignment(AlignCenter);
			lab->setMinimumSize( lab->sizeHint() );
			gl->addWidget(lab, k, 8);
		}	
	}
	top->addSpacing(2*BORDER);

/* button */
	QHBoxLayout *hbl = new QHBoxLayout(BORDER);
	top->addLayout(hbl);
	pb = new QPushButton(i18n("Close"), this);
	pb->setFixedSize( pb->sizeHint() );
	connect(pb, SIGNAL(clicked()), SLOT(accept()));
	hbl->addStretch(1);
	hbl->addWidget(pb);
	hbl->addStretch(1);

	if ( !show ) pb->hide();

	top->activate();
	resize(0, 0);
	
	exec();
	res = 0;
}

void WHighScores::writeName()
{
	// ┌─ What : 把新纪录（名字 + 分钟 + 秒）一并写入配置
	// │  Why  : 原来时间在构造函数里就写了，名字要等按回车才写：用户不输名字直接关框（Esc 或
	// │         窗口关闭钮，此时「关闭」按钮尚未显示）→ 上一任的名字配上新的最好成绩，记录
	// │         错配。改为名字与时间同一次写入，关框不输名字则本条不作数（旧纪录保持可再破）
	// │         另外 TQt3 的 TQLineEdit::text() 对空输入返回空串而非空指针串，isNull()
	// │         恒为假，空名就被原样存进去，名人堂显示空白——按 Qt1 原意改判 isEmpty()
	// │  Who  : 名字输入框的 returnPressed 信号 → 本槽
	// │  When : 破纪录后在输入框按回车
	// │  Where: kmines/dialogs.cpp；配置组 HS_GRP[mode]（Easy/Normal/Expert level）
	// │  How  : 伪代码——取输入文本 → 为空则用「匿名」→ 在该档的组里依次写名字、分钟、秒
	// └─ [KDE1 Revival 2026]
	QString str = qle->text();
	if ( str.isEmpty() ) str = i18n("Anonymous");

	kconf->setGroup(HS_GRP[mode]);
	kconf->writeEntry(HS_MIN_KEY, recMin);
	kconf->writeEntry(HS_SEC_KEY, recSec);
	kconf->writeEntry(HS_NAME_KEY, str);
	
	/* show the entered highscore */
	qle->hide();
	QFont f( font() );
	f.setBold(TRUE);
	QLabel *lab = new QLabel(str, this);
	lab->setFont(f);
	lab->setAlignment(AlignCenter);
	lab->setMinimumSize( lab->sizeHint() );
	gl->addWidget(lab, mode, 2);
	top->activate();
	lab->show();

	pb->show();
}
