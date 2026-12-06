//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef LEVEL_H
#define LEVEL_H

#include <qimage.h>


#include "board.h"

enum Img {Banner, Room, Intro, GameOver};


class Level {
public:
    Level  (Board *);
    void    up();
    void    set(int l);   // [KDE1 Revival 2026-12] 夹到 1..leV->max()，实现在 level.cpp
    int     get() { return lev; }
    void    create(Img);

private:
    Board  *board;
    QImage  makeImage(char *);
    void    makeImageFromData(const uchar *buf);
    void    doNumber(int beginAt, const uchar *buf);
    void    initBoard(QImage );
    void    createRoom();
    void    createBanner();

    int     lev;
};


#endif // LEVEL_H
