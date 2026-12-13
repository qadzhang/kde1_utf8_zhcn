/* Yo Emacs, this -*- C++ -*-
 *******************************************************************
 *******************************************************************
 *
 *
 * KREVERSI
 *
 *
 *******************************************************************
 *
 * A Reversi (or sometimes called Othello) game
 *
 *******************************************************************
 *
 * created 1997 by Mario Weilguni <mweilguni@sime.com>
 *
 *******************************************************************
 *
 * This file is part of the KDE project "KREVERSI"
 *
 * KREVERSI is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * KREVERSI is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with KREVERSI; see the file COPYING.  If not, write to
 * the Free Software Foundation, 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 *
 *******************************************************************
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "misc.h"
#include "board.h"
#include <qpainter.h>
#include <qimage.h>
#include <qbitmap.h>
#include <kapp.h>
#include "Score.h"
#include "playsound.h"

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#ifdef HAVE_USLEEP
#include <unistd.h>
#endif

extern QString PICDIR;
extern QString SOUNDDIR;

const int HINT_BLINKRATE = 250000;
const int DEFAULT_ANIMATION_DELAY = 4;
const int ANIMATION_DELAY = 3000;
const int CHIP_BLACK	  = 1;
const int CHIP_WHITE      = 24;
const int CHIP_MAX	  = 25;

Board::Board(QWidget *parent) : QWidget(parent) {
  setAnimationSpeed(DEFAULT_ANIMATION_DELAY);
  setUpdatesEnabled(FALSE);

  // ensure that the first time adjustsize does
  // pixmap loading
  oldsizehint = -1;

  for(int i = 0; i < CHIP_MAX; i++)
    chip[i] = 0;

  allchips = 0;
  loadChips("chips.xpm");

  nopaint = FALSE;
  human = Score::BLACK;
  _size = 32;
  _zoom = 100;
  setStrength(4);

  connect(this, SIGNAL(signalFieldClicked(int, int)),
	  this, SLOT(slotFieldClicked(int, int)));

  scaleTimerID = -1;
  // ┌─ What : 补齐构造函数没初始化的状态成员
  // │  Why  : _status（getState() 的来源）与 initTimerID 原是未初始化的堆内存：start() 里第一次
  // │         updateBoard() 发 score 信号 → enableItems() 读 getState() 时拿到的还是随机值
  // │         （可能恰好等于 THINKING，工具栏短暂误显示「可停止思考」）；timerEvent 也拿 initTimerID
  // │         与定时器号比较。重入保护用的三个成员一并置初值。
  // │  Who  : Board 构造函数
  // │  When : 对象构造时
  // │  Where: board.cpp
  // │  How  : 伪代码——状态置 READY、initTimerID 置 -1（表示没有定时器）、搜索标志清零、对局代号置 0
  _status = READY;
  initTimerID = -1;
  searching = false;
  gameGeneration = 0;
  resumePending = false;
}


Board::~Board() {
  for(int i = 0; i < CHIP_MAX; i++) 
    if(chip[i])
      delete chip[i];
  delete allchips;
}

void Board::start() {
  // make sure a signal is emitted  
  setStrength(e.GetStrength());
  newGame();
  adjustSize();
  setUpdatesEnabled(TRUE);
}

void Board::loadChips(const char *filename) {
  // create the chips
  if(allchips) {
    delete allchips;
    allchips = 0; // just to be sure
  }

  allchips = new QPixmap((const char *)(PICDIR + filename));
  chipname = filename;
  loadPixmaps();
}

QString Board::chipsName() {
  return chipname;
}


int Board::getMoveNumber() {
  return g.GetMoveNumber();
}

// negative speed is allowed. if speed is negative,
// no animations are displayed
void Board::setAnimationSpeed(int speed) {
  if(speed <= 10)
    anim_speed = speed;
}

int Board::animationSpeed() {
  return anim_speed;
}

// ensure that signals at the beginning are emited if
// the parent has already setup it's connecions
void Board::timerEvent(QTimerEvent *t) {
  if(t->timerId() == initTimerID) {
    killTimer(t->timerId());
    initTimerID = -1;

  }

  // check if all chips are already scaled,
  // if not scale them. If all chips are
  // already scaled, kill the timer
  if(t->timerId() == scaleTimerID) {
    for(int i = 0; i < CHIP_MAX; i++)
      if(chip[i] == 0) {
	scaleOneChip(i);
	return;
      }

    killTimer(t->timerId());
    scaleTimerID = -1;
  }
}


/// takes back on move
void Board::undo() {
  if((getState() == READY) && (g.GetMoveNumber() != 0)) {
    g.TakeBackMove();
    g.TakeBackMove();
    update();
  }
}


/// interrupt thinking of game engine
void Board::interrupt() {
  e.SetInterrupt(TRUE);
}

bool Board::interrupted() {
  // ┌─ What : 「电脑轮到走子、却没有在思考」——即可以被「继续」接上的状态
  // │  Why  : 原判断要求状态是 THINKING，而搜索被打断后 computerMakeMove 已把状态置回 READY，
  // │         于是「停止思考」之后 interrupted() 永远为假：「继续」菜单项再也点不亮，只能由用户
  // │         替电脑走子（之后人机角色就错位了）；反过来搜索进行当中它却为真，「继续」在电脑思考时
  // │         可点，点了就嵌套再起一场搜索。改为按 READY 判断后两处都对了。
  // │  Who  : App::enableItems（「继续」是否可用）、Board::doContinue / requestResume、
  // │         App::loadGame 之后的接续
  // │  When : 每次刷新菜单与工具栏、每次请求电脑走子
  // │  Where: board.cpp
  // │  How  : 伪代码——轮到电脑且状态为 READY → 真；其余（思考中、提示闪烁中、轮到用户、终局）→ 假
  // 中文更正：原为 `getState() == THINKING`。
  return ((g.GetWhoseTurn() == computerIs()) && (getState() == READY));
}


/// continues a move if it was prior interrupted
void Board::doContinue() {
  if(interrupted())
    computerMakeMove();
}

// ┌─ What : 「若轮到电脑走子就让它开始想」的统一入口：没有搜索在栈上就立即开始，否则登记待其后处理
// │  Why  : 存盘、读档、新对局都可能发生在电脑思考期间（Engine::yield 让出事件循环时经菜单触发）。
// │         此时旧的搜索还压在调用栈上，如果在这里同步再起 computerMakeMove() 就是嵌套搜索：
// │         新搜索会把引擎的中断标志清掉，旧搜索醒来后一路搜到底，再把针对旧局面的着法落到
// │         刚换好的棋局上。改成只登记 resumePending，由旧搜索返回处（computerMakeMove）接着做。
// │  Who  : Board::saveGame / loadGame / newGame；菜单「继续」仍走 doContinue（READY 态下没有搜索在栈上）
// │  When : 任何需要电脑走子的时刻
// │  Where: board.cpp
// │  How  : 伪代码——
// │          搜索在栈上 → resumePending = true，返回
// │          否则 interrupted()（轮到电脑且 READY）→ computerMakeMove()
void Board::requestResume() {
  if(searching) {
    /* [KDE1 Revival 2026-12] 这里是「存档 / 读档 / 新对局发生在电脑思考期间」的唯一现场，输出一行诊断：
       这条路径在界面上没有任何可见痕迹（局面被重放、电脑接着想，结果与平时无异），回归测试与事后
       排查挂起 / 崩溃报告都要靠它确认确实走了这条路 */
    tqWarning("kreversi: 局面在电脑思考期间被替换（存档 / 读档 / 新对局），电脑的走子推迟到当前搜索返回之后");
    resumePending = true;
    return;
  }
  if(interrupted())
    computerMakeMove();
}


/// adjusts the size
void Board::adjustSize() {
  // do only resize if size has really change to avoid a flickering display
  if(sizeHint().width() != oldsizehint) {
    loadPixmaps();
    resize(sizeHint());
    emit sizeChange();
    oldsizehint = sizeHint().width();
  }
}


/// returns which color the human plays
int  Board::humanIs() {
  return human;
}


/// returns which color the computer plays
int  Board::computerIs() {
  if(human == Score::BLACK)
    return Score::WHITE;
  else
    return Score::BLACK;
}


/// starts a new game
void Board::newGame() {
  // ┌─ What : 新开一局前先打断正在进行的搜索，并把对局代号加一
  // │  Why  : 「新对局」可能在电脑思考期间经菜单触发（见 requestResume 的说明）。打断让旧搜索
  // │         在最近的检查点退出；代号变化让它在返回处作废自己的结果，不把旧局面的着法落到新局上。
  // │  Who  : App::processEvent（ID_GNEW）、Board::start
  // │  When : 每次新开一局
  // │  Where: board.cpp
  // │  How  : 伪代码——interrupt() → gameGeneration++ → 其余照旧
  interrupt();
  gameGeneration++;

  //  return;
  g.Reset();
  updateBoard(TRUE);
  setState(READY);

  emit turn(Score::BLACK);
  
  // computer makes first move
  if(human == Score::WHITE)
    computerMakeMove();
}


/// handles mouse clicks
void Board::mousePressEvent(QMouseEvent *e) {
  if(getState() == READY) {
    int px = (e->pos().x()-2) / ((_size *5 / 4) * _zoom / 100);
    int py = (e->pos().y()-2) / ((_size *5 / 4) * _zoom / 100);
    emit signalFieldClicked(py, px);
  } else if(getState() == HINT)
    setState(READY);
  else
    emit illegalMove();
}


/// handles piece settings
void Board::slotFieldClicked(int row, int col) {
  // ┌─ What : 点击位置换算出的行列不在 0..7 之内就丢弃这次点击
  // │  Why  : 下面的着法直接拿 col+1 / row+1 去查棋盘，而 Position 的越界保护只有一圈
  // │         （下标 0 和 9）；部件是对着 sizeHint() 定死的尺寸，正常点击换算出的行列本就在 0..7，
  // │         这里只是把「正常」变成「保证」。
  // │  Who  : Board::mousePressEvent → signalFieldClicked → 本槽
  // │  When : 每次点击棋盘
  // │  Where: board.cpp
  // │  How  : 伪代码——isField(row, col) 为假 → 返回；否则照旧
  if(!isField(row, col))
    return;

  if(getState() == READY) {
    int color = g.GetWhoseTurn();

    /// makes a human move
    Move m(col + 1, row + 1, color);
    if(g.MoveIsLegal(m)) {
      //      playSound("click.wav");
      g.MakeMove(m);
      animateChanged(m);

      if(!g.MoveIsAtAllPossible()) {
	updateBoard();
	setState(READY);
	gameEnded();
	return;
      }

      updateBoard();

      if(color != g.GetWhoseTurn())
	computerMakeMove();
    } else 
      emit illegalMove();
  }
}


/// makes a computer move
void Board::computerMakeMove() {
  // ┌─ What : 已有一场搜索压在调用栈上时不嵌套再搜，只登记「轮到电脑走子」
  // │  Why  : Engine::yield() 在搜索途中处理事件，菜单上的「新对局 / 读档 / 存档 / 继续」都可能在
  // │         这里被重入调用。嵌套搜索会清掉引擎的中断标志，旧搜索醒来后一路搜到底，再把针对
  // │         旧局面的着法落到刚换好的棋局上（详见 requestResume 的说明）。
  // │  Who  : 所有调用 computerMakeMove 的入口
  // │  When : 仅当 searching 为真（搜索在栈上）
  // │  Where: board.cpp
  // │  How  : 伪代码——searching → resumePending = true，返回
  if(searching) {
    resumePending = true;
    return;
  }

  // check if the computer can move
  int color = g.GetWhoseTurn();
  int opponent = g.GetWhoseTurnOpponent();

  emit turn(color);

  if(g.MoveIsPossible(color)) {
    setState(THINKING);
    do {
      Move m;

      if(!g.MoveIsAtAllPossible()) {
	setState(READY);
	gameEnded();
	return;
      }

      // ┌─ What : 同步跑一场搜索；返回后先核对对局代号，再处理被打断与被推迟的走子请求
      // │  Why  : 搜索期间事件循环照常运转：局面可能已被「新对局 / 读档」整个换掉（代号变了，
      // │         这一步的结果必须作废，否则旧局面的着法会落到新局上）；搜索也可能被「停止思考」
      // │         或存盘打断；思考期间被挡下的走子请求（resumePending）要在这里接着做。
      // │  Who  : Board::computerMakeMove / hint 的搜索返回处
      // │  When : 每次 ComputeMove 返回之后
      // │  Where: board.cpp
      // │  How  : 伪代码——
      // │          1. 记下当前对局代号 gen；searching = true；m = ComputeMove(g)；searching = false
      // │          2. 代号变了 → 局面已被替换（新对局 / 读档 / 存盘后的重放）：这步作废，跳到第 4 步
      // │          3. m 无效（被「停止思考」或存盘打断）→ 跳到第 4 步
      // │          4. 状态一律置回 READY：此刻已没有任何搜索在跑，而存盘的重放并不会改状态
      // │             （否则会停在 THINKING：点击只蜂鸣、「继续」也点不亮）
      // │          5. 若有被推迟的走子请求：清掉标志，仍轮到电脑且 READY → 重新 computerMakeMove()
      // │          6. 到此 return，不再落子、不再改状态栏
      int gen = gameGeneration;
      searching = true;
      m = e.ComputeMove(g);
      searching = false;

      if(gen != gameGeneration || m.GetX() == -1) {
	setState(READY);
	if(resumePending) {
	  resumePending = false;
	  if(interrupted())
	    computerMakeMove();
	}
	return;
      }

      //playSound("click.wav");
      g.MakeMove(m);
      animateChanged(m);
      updateBoard();
    } while(!g.MoveIsPossible(opponent));
    // 搜索期间登记的走子请求到这里已经过时（电脑刚走完；若仍轮到它，上面的循环已接着走）
    resumePending = false;
    emit turn(opponent);
    setState(READY);

    if(!g.MoveIsAtAllPossible()) {
      setState(READY);
      gameEnded();
      return;
    }
  }
}


/// returns the current score
void Board::getScore(int &black, int &white) {
  black = g.GetScore(Score::BLACK);
  white = g.GetScore(Score::WHITE);
} 


/// calculate final score
void Board::gameEnded() {
  int b, w;

  getScore(b, w);
  if(b > w)
    emit gameWon(Score::BLACK);
  else if(b < w)
    emit gameWon(Score::WHITE);
  else
    emit gameWon(Score::NOBODY);
  emit turn(Score::NOBODY);
}


void Board::switchSides() {
  if(getState() == READY) {
    if(human == Score::WHITE)
      human = Score::BLACK;
    else
      human = Score::WHITE;
    emit score();
    computerMakeMove();
  }
}


int  Board::getState() {
  return _status;
}

void Board::setState(int nstatus) {
  _status = nstatus;
  emit statusChange(_status);
}


void Board::setStrength(int st) {
  if((st > 1) && (st <= 10)) {
    e.SetStrength(st);
    emit strengthChanged(e.GetStrength());
  }
}


int Board::getStrength() {
  return e.GetStrength();
}


void Board::hint() {
  if(getState() == READY) {
    // ┌─ What : 提示用的搜索同样登记 searching 并核对对局代号
    // │  Why  : 这场搜索也会经 Engine::yield 处理事件，期间同样可能被「新对局 / 读档 / 存档」重入：
    // │         局面换掉之后不能再按旧着法闪烁；搜索在栈上时被挡下的走子请求要在返回处接着做。
    // │  Who  : App::processEvent（ID_HHINT）
    // │  When : 用户请求提示时
    // │  Where: board.cpp
    // │  How  : 伪代码——
    // │          1. 记下对局代号 gen；searching = true；m = ComputeMove(g)；searching = false
    // │          2. 代号没变且 m 有效 → 按原逻辑闪烁（期间点击棋盘或换局会让状态离开 HINT 而提前结束）
    // │          3. 状态置回 READY；有被推迟的走子请求 → 仍轮到电脑且 READY 则 computerMakeMove()
    int gen = gameGeneration;
    setState(THINKING);
    searching = true;
    Move m = e.ComputeMove(g);
    searching = false;
    setState(HINT);
    if(gen == gameGeneration && m.GetX() != -1) {
      for(int flash = 0; (flash < 100) && (getState() != READY); flash++) {
	if(flash & 1)
	  drawOnePiece(m.GetY() - 1, m.GetX() - 1, Score::NOBODY);
	else
	  drawOnePiece(m.GetY() - 1, m.GetX() - 1, g.GetWhoseTurn());

	// keep GUI alive while waiting
	for(int dummy = 0; dummy < 5; dummy++) {
	  usleep(HINT_BLINKRATE/5);
	  qApp->processEvents();
	}
      }

      drawOnePiece(m.GetY() - 1, m.GetX() - 1,
		   g.GetSquare(m.GetX(), m.GetY()));
    }
    setState(READY);
    if(resumePending) {
      resumePending = false;
      if(interrupted())
	computerMakeMove();
    }
  }
}


// ********************************************************
// ********************************************************
//
// functions related to drawing/painting
//
// ********************************************************
// ********************************************************

// flash all pieces which are turned
// NOTE: this code is white a hack. Should make it better
void Board::animateChanged(Move m) {
  if(animationSpeed() <= 0)
    return;

  // since now all chips are needed, ensure that all of them
  // are loaded
  for(int i = 0; i < CHIP_MAX; i++) 
    if(chip[i] == 0)
      scaleOneChip(i);

  // draw the new piece

  drawOnePiece(m.GetY()-1, m.GetX()-1, m.GetPlayer());
  soundSync();

  for(int dx = -1; dx < 2; dx++)
    for(int dy = -1; dy < 2; dy++)
      if((dx != 0) || (dy != 0))
	animateChangedRow(m.GetY()-1, m.GetX()-1, dy, dx);
}


bool Board::isField(int row, int col) {
  return (bool)((row > -1) && (row < 8) && (col > -1) && (col < 8));
}


void Board::animateChangedRow(int row, int col, int dy, int dx) {
  row = row + dy;
  col = col + dx;
  while(isField(row, col)) {
    if(g.wasTurned(col+1, row+1)) {
      playSound("click.wav");
      rotateChip(row, col);
      soundSync();
   } else
      return;

    col += dx;
    row += dy;
  }
}

// NOTE: this code is S**T
void Board::rotateChip(int row, int col) {
  // check which direction the chip has to be rotated
  // if the new chip is white, the chip was black first,
  // so lets begin at index 1, otherwise it was white
  int color = g.GetSquare(col+1, row+1);
  int from, end, delta;
  if(color == Score::WHITE) {
    from = CHIP_BLACK + 2;
    end  = CHIP_WHITE - 2;
    delta = 1;
  } else if(color == Score::BLACK) {
    from = CHIP_WHITE -2;
    end  = CHIP_BLACK + 2;
    delta = -1;
  } else
    return;

  int px = (col * (_size / 4) + col * _size + 3) * _zoom / 100 + 2;
  int py = (row * (_size / 4) + row * _size + 3) * _zoom / 100 + 2;
  
  // copy the background of an empty square
  drawOnePiece(row, col, Score::NOBODY);
  QPixmap saveunder;
  int p_width = (sizeHint().width())/8;
  int p_height = (sizeHint().height())/8;
  saveunder.resize(p_width, p_height);
  bitBlt(&saveunder, 0, 0, this, p_width * col, p_height * row,
	 p_width, p_height, CopyROP);

  for(int i = from; i != end; i += delta) {
    // copy the piece over a copy of the saveunder, this will reduce flicker
    QPixmap tmp = saveunder;
    bitBlt(&tmp, px % p_width, py % p_height, chip[i], 0, 0, 
	   chip[i]->width(), chip[i]->height(), CopyROP);

    QPainter p;
    p.begin(this);
    p.drawPixmap(p_width * col, p_height * row, tmp);
    //p.drawPixmap(p_width * col, p_height * row, saveunder);
    //p.drawPixmap(px, py, *chip[i]);    
    p.flush();
    p.end();
    usleep(ANIMATION_DELAY * anim_speed);
  }
  
  QPainter p;
  p.begin(this);
  p.drawPixmap(p_width * col, p_height * row, saveunder);  
  p.flush();
  p.end();
  drawOnePiece(row, col, color);
}

bool Board::canZoomIn() {
  return (bool)(width() < 640);
}


bool Board::canZoomOut() {
  return (bool)(width() > 200);
}


void Board::setZoom(int _new) {
  // ┌─ What : 只接受 20%..200% 的缩放比例
  // │  Why  : 这个值也从配置读回（App 构造函数的 "Zoom" 条目）。缩放比例 ≤ 2% 时 mousePressEvent 里
  // │         把像素换算成格子的除数 (32*5/4) * zoom / 100 等于 0，点一下棋盘就是 SIGFPE；比例离谱地大
  // │         则是一次巨大的像素图缩放。菜单给的固定比例是 50%..200%，工具栏步进 ±20% 在 60%..200%，
  // │         界面上本来到不了 20% 以下，这个下界只是挡坏数据。
  // │  Who  : App 构造函数（配置）、缩放菜单与工具栏
  // │  When : 每次设置缩放
  // │  Where: board.cpp
  // │  How  : 伪代码——超出 [20, 200] → 忽略；否则照旧（受 canZoomIn / canZoomOut 约束）
  if(_new < 20 || _new > 200)
    return;

  if(((_new < _zoom) && canZoomOut()) ||
     ((_new > _zoom) && canZoomIn())) {
    if(_new != _zoom) {
      _zoom = _new;
      adjustSize();
      emit sizeChange();
    }
  }
}


int Board::getZoom() const {
  return _zoom;
}


void Board::zoomIn() {
  setZoom(_zoom + 20);
}


void Board::zoomOut() {
  setZoom(_zoom - 20);
}


void Board::scaleOneChip(int i) {
  if((i >= 0) && (i < CHIP_MAX)) {
    // free pixmap if any
    if(chip[i] != 0)
      delete chip[i];

    int w = allchips->width()/5;
    int h = allchips->height()/5;
    
    // make new pixmap
    chip[i] = new QPixmap;
    chip[i]->resize(30, 30);
    chip[i]->fill();		// thanks to Stephan Kulow
    
    // easy to understand, isn't it :-)
    bitBlt(chip[i], 0, 0, allchips, (i % 5) * w + 10, (i / 5) * h + 10, 
	   30, 30, CopyROP);

    // scale to final size
    chip[i]->setMask(chip[i]->createHeuristicMask());
    QWMatrix wm;
    wm.scale((float)(0.01 * _zoom * _size) / 30,
 	     (float)(0.01 * _zoom * _size) / 30);
    *chip[i] = chip[i]->xForm(wm);    
  }
}


void Board::loadPixmaps() {
  // the chips CHIP_BLACK and CHIP_WHITE
  // are needed immidiatly, so scale them. All other chips
  // are scaled in the background (timerEvent) to make the
  // program react faster to size events
  for(int i = 0; i < CHIP_MAX; i++)
    if(chip[i] != 0) {
      delete chip[i];
      chip[i] = 0;
    }
  scaleOneChip(CHIP_WHITE);
  scaleOneChip(CHIP_BLACK);  
  
  // scale background (if any)
  if(bg.width() != 0) {
    QWMatrix wm3;
    wm3.scale((float)(sizeHint().width()-4)/8.0/bg.width(),
	      (float)(sizeHint().height()-4)/8.0/bg.height());
    setBackgroundPixmap(bg.xForm(wm3));
  }

  // start the timer to begin scaling of pixmaps (if needed)
  if(scaleTimerID == -1)
    scaleTimerID = startTimer(0);
}


void Board::updateBoard(bool force) {
  for(int row = 0; row < 8; row++)
    for(int col = 0; col < 8; col++) 
      drawPiece(row, col, force);

  emit score();
}


void Board::drawOnePiece(int row, int col, int color) {
  int px = (col * (_size / 4) + col * _size + 3) * _zoom / 100 + 2;
  int py = (row * (_size / 4) + row * _size + 3) * _zoom / 100 + 2;

  // ensure that the chips are loaded
  if((chip[CHIP_BLACK] == 0) || (chip[CHIP_WHITE] == 0))
    loadPixmaps();
  
  QPainter p;
  p.begin(this);
  if(color == Score::NOBODY) {
    nopaint = TRUE;
    repaint(px, py, chip[CHIP_BLACK]->width(), chip[CHIP_BLACK]->height());
    nopaint = FALSE;
  } else if(color == Score::BLACK)
    p.drawPixmap(px, py, *chip[CHIP_BLACK]);
  else if(color == Score::WHITE)
    p.drawPixmap(px, py, *chip[CHIP_WHITE]);
  p.flush();
  p.end();  
}


void Board::drawPiece(int row, int col, bool force) {
  if(g.squareModified(col+1, row+1) || force) {
    int color = g.GetSquare(col + 1, row + 1);
    drawOnePiece(row, col, color);
  }
}


void Board::paintEvent(QPaintEvent *) {
  int i, w = sizeHint().width() - 2;
  
  if(!nopaint) {
    QPainter p;
    
    p.begin(this);
    p.setPen(QPen(QColor("black"), 2));
    
    // draw vertical lines
    for(i = 1; i < 8; i++) {
      int x = (i*(5 * _size / 4)) * _zoom / 100 + 2;
      p.drawLine(x, 0, x, w);
    }
    
    // draw horizontal lines
    for(i = 1; i < 8; i++) {
      int y = (i*(5 * _size / 4)) * _zoom / 100 + 2;
      p.drawLine(0, y, w, y);
    }

    p.drawRect(1, 1, w+1, w+1);
    
    p.end();
    updateBoard(TRUE);
  }
}


QSize Board::sizeHint() const {
  int w = (8 * (_size/4) + 8 * _size) * _zoom / 100;
  return QSize(w+2, w+2);
}

void Board::setPixmap(QPixmap &pm) {
  bg = pm;
  // scale background (if any)
  if(bg.width() != 0) {
    QWMatrix wm3;
    wm3.scale((float)(sizeHint().width()-4)/8.0/bg.width(),
	      (float)(sizeHint().height()-4)/8.0/bg.height());
    setBackgroundPixmap(bg.xForm(wm3));
  }
}

void Board::setColor(const QColor &c) {
  setBackgroundColor(c);
  bg.resize(0, 0);
} 

// saves the game. Only one game at a time can be saved
void Board::saveGame(KConfig *config) {
  interrupt(); // stop thinking
  config->writeEntry("NumberOfMoves", g.GetMoveNumber());
  int nmoves = g.GetMoveNumber();
  config->writeEntry("State", getState());
  for(int i = nmoves; i > 0; i--) {    
    Move m = g.GetLastMove();
    g.TakeBackMove();
    QString s, idx;
    s.sprintf("%d %d %d", m.GetX(), m.GetY(), m.GetPlayer());
    idx.sprintf("Move_%d", i);
    config->writeEntry(idx, s);
  }
  
  // save whose turn it is
  config->writeEntry("WhoseTurn", human);

  // all moves must be redone
  loadGame(config, TRUE);
  // 中文更正：原为 doContinue()——搜索在栈上时它要么无事发生、要么（旧语义下）嵌套起搜索；
  // 现由 requestResume() 统一处理「仍轮到电脑则接着想」。
  requestResume(); // continue possible move
}

// loads the game. Only one game at a time can be saved
void Board::loadGame(KConfig *config, bool noupdate) {
  interrupt(); // stop thinking
  int nmoves = config->readNumEntry("NumberOfMoves", -1);
  if(nmoves > 0) {
    // ┌─ What : 重放存档里的着法，逐条校验；遇到坏数据就地停住
    // │  Why  : 原实现不查 sscanf 的返回值：条目缺失时 readEntry() 返回空指针，直接喂给
    // │         sscanf(s.data(), ...) 就是段错误；条目内容残缺时 x/y/pl 是未初始化的栈值，
    // │         而 Position::MoveIsLegal 直接拿它们做 m_board[x][y] 的下标（只有一圈越界保护），
    // │         乱值即越界读写。着数也不设上限（正常一局最多 60 步）。
    // │  Who  : App::processEvent（ID_FLOAD）、会话恢复 readProperties、Board::saveGame 的重放
    // │  When : 每次读档
    // │  Where: ~/.kderc 的 [Savegame] 组 NumberOfMoves / Move_N / WhoseTurn 条目
    // │  How  : 伪代码——
    // │          1. 着数夹到 60 以内；g.Reset()
    // │          2. 逐条：条目为空、或 sscanf 读不足三个整数、或坐标不在 1..8、或颜色不是红蓝之一、
    // │             或 MakeMove 判定这步不合法 → 中文告警并停止重放（已重放的前缀保留）
    // │          3. 对局代号加一（让栈上旧搜索的结果作废）；noupdate（存盘后的复原）到此返回
    // │          4. 人类执子颜色不是红蓝之一 → 回缺省的蓝；重画；状态一律按 READY
    // │             （存盘时的「思考中 / 提示中」没有对应的搜索或动画在跑）
    // │          5. 已终局 → 结算；否则刷新走子方，再按「仍轮到电脑」决定是否接着想
    if(nmoves > 60)
      nmoves = 60;
    g.Reset();
    int movenumber = 1;
    bool badMove = FALSE;
    while(nmoves-- && !badMove) {
      // read one move
      QString idx;
      idx.sprintf("Move_%d", movenumber++);
      QString s = config->readEntry(idx);

      int x, y, pl;
      if(s.isNull() ||
	 sscanf(s.data(), "%d %d %d", &x, &y, &pl) != 3 ||
	 x < 1 || x > 8 || y < 1 || y > 8 ||
	 (pl != Score::WHITE && pl != Score::BLACK) ||
	 !g.MakeMove(Move(x, y, pl))) {
	tqWarning("kreversi: 存档的 %s 不是一步合法着法，其后的着法不再重放", idx.data());
	badMove = TRUE;
      }
    }

    gameGeneration++;

    if(noupdate)
      return;

    human = config->readNumEntry("WhoseTurn");
    if(human != Score::WHITE && human != Score::BLACK)
      human = Score::BLACK;

    updateBoard(TRUE);
    // 中文更正：原为 setState(config->readNumEntry("State"))——读回的可能是动画/思考的中间态或
    // 任意数字，而此刻并没有搜索在跑，按中间态恢复会让棋盘卡死（点击只是蜂鸣）。一律按 READY。
    setState(READY);

    if(g.GetWhoseTurn() == Score::NOBODY) {
      gameEnded();
      return;
    }

    // 中文更正：原为 emit turn(Score::BLACK)（人执红时要轮到谁走子显示反了），现按实际轮到的一方刷新。
    emit turn(g.GetWhoseTurn());
    // 中文更正：原为 if(interrupted()) doContinue(); else if(human == WHITE) computerMakeMove();
    // 现统一走 requestResume()：搜索在栈上时登记，否则轮到电脑就让它开始想。
    requestResume();
  }
}

bool Board::canLoad(KConfig *config) {
  int nmoves = config->readNumEntry("NumberOfMoves", -1);
  return (bool)(nmoves > 0);
}

#include "board.moc"
