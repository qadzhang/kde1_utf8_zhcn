//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef KTETRIS_B_H
#define KTETRIS_B_H

#include "gtetris.h"
#include "net.h"

#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <qframe.h>
#include <qtimer.h>
#include <qdialog.h>
#include <qlabel.h>
#include <qpushbt.h>
#include <qsocknot.h>

#include <kconfig.h>
#include <kaccel.h>

#define SINGLE 1
#define MULTI  2

class Board : public QFrame, public GenericTetris
{
 Q_OBJECT

 public:
    Board( KAccel * parentkaccel, QWidget *parent=0, const char *name=0 );
    virtual ~Board();

    void initMultiGame(NetObject *net_obj);

    // ┌─ What : 结束联机对局并放掉对 NetObject 的引用（不再解引用它）
    // │  Why  : Field::multiGame 会先 delete 掉旧的 NetObject；而联机对局期间本板的定时器
    // │         每个周期都经 net_obj 收发消息。棋盘若不先放手，下一个周期就是对已释放对象的
    // │         调用（use-after-free）。顺带清掉 multiGame 标志，让之后开的新局回到单人模式。
    // │  Who  : Field::multiGame 在释放 NetObject 之前调用
    // │  When : 联机对局进行中或已散场时，用户再次打开「多人游戏」对话框
    // │  Where: Board；net_obj 成员置空，状态回到 NoGame
    // │  How  : 伪代码——
    // │           若正在联机：对局未结束 → 按 gameOver 收场（不记高分）；否则只停表
    // │           multiGame = FALSE；net_obj = 0
    void endMultiGame();

 public slots:
    void updateNext()       { GenericTetris::updateNext(); }
    void key(QKeyEvent *e)  { keyPressEvent(e); }
    void start()            { startGame(); }
    void pause();
    void showHighScores();
    void options();
    void pMoveLeft() { if ( !(state==WaitingAfterLine) ) moveLeft(); }
    void pMoveRight() { if ( !(state==WaitingAfterLine) ) moveRight(); }
    void pDropDown();
    void pOneLineDown() { if ( !(state==WaitingAfterLine) ) oneLineDown(); }
    void pRotateLeft() { if ( !(state==WaitingAfterLine) ) rotateLeft(); }
    void pRotateRight() { if ( !(state==WaitingAfterLine) ) rotateRight(); }
    void buttonClick();
    
 private slots:
    void timeout();
    
 signals:
    void gameOverSignal();
    void drawNextSquareSignal(int x,int y,QColor *color1);
    void updateRemovedSignal(int noOfLines);
    void updateScoreSignal(int score);
    void updateLevelSignal(int level);
    void showOpponents();
    void updateOpponents();

 protected:    
    virtual void startGame();
    void gameOver();
    void updateRemoved(int noOfLines);
    void updateScore(int newScore);
    void updateLevel(int newLlevel);
    void waitAfterLine();
    void lightLines(int y, int nb, bool on);
    virtual void lightFullLines(bool on) = 0;
    virtual void removeFullLines() = 0;
    
    NetObject *net_obj;

    QTimer   *timer;
    int  timeoutTime;
    
    enum State { NoGame, Playing, Paused, WaitingAfterLine, DropDown };
    State state;
    uint loop;
    
 private:
    void paintEvent(QPaintEvent *e);
    void drawSquare(int x,int y,int value);
    void drawNextSquare(int x,int y,int value);
    void updateTimeoutTime();
    void midbutton(bool); 
    void setHighScore(int);
    void setPieceMovingKeys( bool activate );
    void showBoard();
    void stopGame();

    QLabel   *msg;
    QPushButton *pb;
    QPainter *paint;
    
    int gameType;
    QColor    colors[9];
    QString serror;

    int removedLines, oldFullLines;
    bool multiGame;

    /* [2026-12] 暂停那一刻是否处在消行闪烁阶段（WaitingAfterLine），见 pause() */
    bool wasWaitingAfterLine;
    
    bool isConfigWritable;
    KConfig *kconf;
    KAccel *kacc;
};

#endif
