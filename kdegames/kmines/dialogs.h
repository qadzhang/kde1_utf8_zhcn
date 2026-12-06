//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef DIALOGS_H
#define DIALOGS_H

#include <qlabel.h>
#include <qdialog.h>
#include <qscrbar.h>
#include <qlined.h>
#include <qlcdnum.h>
#include <qlayout.h>

#include <kconfig.h>

/**** digital clock widget ***************************************************/
class DigitalClock : public QLCDNumber
{
 Q_OBJECT
	
 public:
	DigitalClock(QWidget *parent);
	
 protected:
	void timerEvent( QTimerEvent * );
	
 public slots:
	void zero();
	void freeze();
	void start();
	void getTime(int *, int *);
	
 private:
	int  time_sec, time_min;
	int  stop;      /* state */
	
	void showTime();
};

/**** custom dialog **********************************************************/
class Custom : public QDialog
{
 Q_OBJECT
	  
 public:
	Custom(uint *w, uint *h, uint *nb, QWidget *parent);
  
 private slots:
	void widthChanged(int);
	void heightChanged(int);
	void nbMinesChanged(int);
  
 private:
	QScrollBar *sw, *sh, *sm;
	QLabel *lw, *lh, *lm;
  
	uint  *nbW, *nbH, *nbM;
};


/**** highscores dialog ******************************************************/
class WHighScores : public QDialog
{
 Q_OBJECT
	  
 public:
	WHighScores(bool show, int sec, int min, uint mode, int &res,
				QWidget *parent);

 private slots:
	void writeName();
  
 private:
	uint mode;
	int recMin, recSec;	// [KDE1 Revival 2026] 破纪录时刚打出的分钟、秒，随名字一起写入（见 writeName）
	KConfig *kconf;
	QLineEdit *qle;
	QPushButton *pb;
	QGridLayout *gl;
	QVBoxLayout *top;
};

#endif // DIALOGS_H
