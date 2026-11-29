
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#ifndef __KAST_TOPLEVEL_H__
#define __KAST_TOPLEVEL_H__

#include <kstatusbar.h>
#include <ktoolbar.h>
#include <ktopwidget.h>
#include <qlcdnum.h>
#include <qdict.h>
#include <kmenubar.h>

#include "kfixedtopwidget.h"
#include "view.h"

class KAudio;

class KAstTopLevel : public KFixedTopWidget
{
    Q_OBJECT
public:
    KAstTopLevel();
    virtual ~KAstTopLevel();

private:
    void createMenuBar();
    void readSettings();
    void playSound( const char *snd );
    void readSoundMapping();

protected:
    virtual void keyPressEvent( QKeyEvent *event );
    virtual void keyReleaseEvent( QKeyEvent *event );
    virtual void focusInEvent( QFocusEvent *event );
    virtual void focusOutEvent( QFocusEvent *event );

private slots:
    void slotNewGame();
    void slotQuit();

    void slotShipKilled();
    void slotRockHit( int size );
    void slotRocksRemoved();

private:
    KAsteroidsView *view;
    KMenuBar *menu;
    QLCDNumber *scoreLCD;
    QLCDNumber *levelLCD;
    QLCDNumber *shipsLCD;

    bool   sound;
    KAudio *kas;
    /* [2026-08-31] 深拷贝字符串字典：autoDelete 负责退出时统一释放
       （原存 TQString 悬垂指针，见 toplevel.cpp readSettings 注释） */
    QDict<char> soundDict;

    // waiting for user to press Enter to launch a ship
    bool waitShip;

    int shipsRemain;
    int score;
    int level;
};

#endif

