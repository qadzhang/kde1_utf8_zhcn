//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef KTETRIS_DI_H
#define KTETRIS_DI_H

#include "defines.h"
#include "net.h"

#include <qlabel.h>
#include <qdialog.h>
#include <qlined.h>
#include <qtimer.h>
#include <qpushbt.h>

#include <kconfig.h>

/* high scores struture */
typedef struct
{
	int score;
	char name[10];
} hscore;

/* highscores dialog */
class WHighScores : public QDialog
{
 Q_OBJECT
		
 public:
	WHighScores(bool show, int score, QWidget *parent=0, const char *name=0);

 private slots:
	void writeName();
	
 private:
	KConfig *kconf;
	int range;
	QLineEdit *qle;
	QPushButton *pb;
	QLabel *lb;
	
	void showHS(bool show, int score);
};

/* options dialog */
class Options : public QDialog
{
 Q_OBJECT
		
 public:
	Options( QWidget *parent=0, const char *name=0 );
};

/* net defines */
#define ASK_MODE     0
#define ASK_ADD      1
#define RE_ASK_ADD   2
#define CONNECT      3
#define WAIT_PLAYERS 4

#define NET_TIMEOUT 500

/* network game dialog */
class NetDialog : public QDialog
{
 Q_OBJECT
		
 public:
	NetDialog( QWidget *parent=0, const char *name=0 );
	~NetDialog();

	// ┌─ What : 把网络对象交出去（交出后对话框不再负责释放它）
	// │  Why  : 对话框只在「接受」时才把 net_obj 交给 Field；其余出口（取消、出错 reject、
	// │         窗口管理器关闭）都得由对话框自己释放。取走的同时把成员置空，析构函数就知道
	// │         这一个已经不归自己管了。
	// │  Who  : Field::multiGame 在 exec() 返回「接受」后调用
	// │  When : 对话框以接受退出时
	// │  Where: NetDialog::netObject
	// │  How  : 伪代码——o = net_obj；net_obj = 0；返回 o
	NetObject *netObject() { NetObject *o = net_obj; net_obj = 0; return o; };
	
 private slots:
	void server() { createNetObject(TRUE); }
	void client() { createNetObject(FALSE); }
	void connecting();
	void timeout();
	void cancel();
	void play();
	
 private:
	int state;
	
	NetObject *net_obj;
	QTimer *timer;
	
	QString serror;
	int oldNbPlayers;
	
	QLabel *labTitle, *labName, *labAdd, *labPort, *labState, 
		   *labNameE, *labAddE, *labPortE;
	QPushButton *butServer, *butClient, *butConnect, *butCancel, *butPlay;
	QLineEdit *edAdd, *edPort, *edName;
	
	void showConnect(int state);
	void createNetObject(bool server);
};


#endif 
