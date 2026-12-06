//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "gtboard.h"

#include <stdlib.h>
#include <qpainter.h>

GTBoard::GTBoard( KAccel * parentkacc, QWidget *p, const char *name )
: Board(parentkacc, p, name)
{}


void GTBoard::clearBoard()
{
	Board::clearBoard();
	for(int i = 0; i<Height; i++)
		filled[i] = 0;
}


void GTBoard::startGame()
{
	Board::startGame();
	nLinesRemoved = 0;
    updateRemoved(0);
}


void GTBoard::pieceDropped(int dropHeight)
{
	if (state==DropDown) {
		state = Playing;
		timer->start(timeoutTime);
	}
	
	gluePiece();
	updateScore( getScore()+dropHeight );
	
	if ( fullLines() ) waitAfterLine();
	else newPiece();
}

bool GTBoard::fullLines()
{
	for(int i=0; i<Height-nClearLines; i++)
		if ( filled[i]==Width ) return TRUE;
	return FALSE;
}

void GTBoard::gluePiece()
{
	int x,y;
	int min;
	
	if (currentLine == -1)
		return;
	for(int i = 0 ; i < 4 ; i++) {
		currentPiece.getCoords(i,x,y);
		board[currentPos + x][currentLine - y] = currentPiece.getColor(i);
		filled[currentLine - y]++;
	}
	
	min = currentPiece.getMinY();
	if (currentLine - min >= Height - nClearLines)
		nClearLines = Height - currentLine + min - 1;
}

void GTBoard::lightFullLines(bool on)
{
	uint k = 0;
	for(int i=0; i<Height-nClearLines; i++) {
		if ( filled[i]==Width ) { k++; continue; }
		if (k) { lightLines(i, k, on); k = 0; }
	}
}

void GTBoard::removeFullLines()
{
	/* when called there *are* full lines */
	int i, j, k = 0;
	int nFullLines = 0;

	// ┌─ What : 消行压缩时给源行下标 k 加上界 Height-nClearLines，源行越界时把目标行清空
	// │  Why  : 堆到最顶行（nClearLines==0）且第 Height-1 行恰好是满行时，循环走到 i=Height-1、
	// │         k=Height-1，while 条件再去读 filled[Height]——filled 只有 Height 项，这是越过
	// │         对象末尾的读；随后 board[j][k] 也跟着读到第 22 行（串进 nClearLines 等相邻成员）。
	// │         读到的垃圾若恰好等于 Width 还会继续累加 nFullLines，让后面的「清顶端」循环越界写。
	// │  Who  : Board::timeout 的消行闪烁收尾、pause 恢复、opponentGift 调用
	// │  When : 有满行时（调用前提），活动区是行 0..Height-nClearLines-1
	// │  Where: GTBoard::removeFullLines；filled[Height]、board[Width][Height]
	// │  How  : 伪代码——
	// │           对活动区每一行 i：
	// │             跳过满行：当 k 未越过活动区顶端 且 filled[k] 满行 → 计数、k++
	// │             若 k≠i：源行 k 仍在活动区内 → 把第 k 行搬到第 i 行（与原逻辑相同）
	// │                        源行已在顶端之外   → 第 i 行清空（它原本就是满行/待废弃的行）
	// │             k++
	// │         （k 越界只可能发生在最顶行是满行时；此时该行随后也会被「清顶端」循环清掉）
	for(i = 0; i < Height - nClearLines ; i++) {
		while (k < Height - nClearLines && filled[k] == Width) {
			nFullLines++;
			k++;
		}

		if (k != i) {
			if ( k < Height - nClearLines ) {
				for (j = 0 ; j < Width ; j++)
					if (board[j][i] != board[j][k]) {
						board[j][i] = board[j][k];
						draw(j, i, board[j][k]);
					}
				filled[i] = filled[k];
			} else {
				for (j = 0 ; j < Width ; j++)
					if (board[j][i] != 0) {
						board[j][i] = 0;
						draw(j, i, 0);
					}
				filled[i] = 0;
			}
		}
		k++;
	}
	
	nClearLines   = nClearLines + nFullLines;
	nLinesRemoved = nLinesRemoved + nFullLines;
	updateRemoved(nLinesRemoved);
	
	/* Assign score according to level and nb of lines (gameboy style) */
	switch (nFullLines) {
	 case 0: break;
	 case 1: updateScore( getScore() + 40*getLevel() ); break;
	 case 2: updateScore( getScore() + 100*getLevel() ); break;
	 case 3: updateScore( getScore() + 300*getLevel() ); break;
	 case 4: updateScore( getScore() + 1200*getLevel() ); break;
	}
		
	/* If we make a multiplum of ten lines, increase level */
	if ((nLinesRemoved / 10) != ((nLinesRemoved-nFullLines)/10))
		updateLevel(getLevel()+1);
	
	/* Clear the top */
	for (i = Height - nClearLines ;
		 i < Height - nClearLines + nFullLines ; i++) {
		filled[i] = 0;
		for(j = 0 ; j < Width ; j++)
			if (board[j][i] != 0) {
				draw(j,i,0);
				board[j][i] = 0;                
			}
	}
}


void GTBoard::opponentGift(int nb_cases)
{
	int i, j;
	bool reshow_piece = FALSE;
	
	if ( nClearLines==0 ) {
		gameOver();
		return;
	}
	
	/* we must be careful before lifting the lines : a moving piece could
	 * be low enough to be touch by the change */
	// ┌─ What : 判断落下的方块会不会被「整体上抬一行」碰到，按方块的实际最低行来比
	// │  Why  : 上抬只写第 1..Height-nClearLines 行，方块最低行 = currentLine - 最大 y 偏移。
	// │         原条件 currentLine <= Height-nClearLines+1 只对最大 y 偏移为 1 的方块成立；
	// │         竖放的长条（I 型）偏移是 2，停在 Height-nClearLines+2 时恰好漏判：
	// │         它的最低行正落在将要被抬进方块的那一行。之后落地 gluePiece 不查占用，
	// │         直接覆盖并给 filled[] 再加一次——该行计数超过实际方块数，永远凑不满 Width，
	// │         这一行就再也消不掉。改成按最低行比较，与 canMoveTo(下一格) 的判定范围一致。
	// │  Who  : GTBoard::checkOpponentGift（联机对局收到对方消行礼物时）
	// │  When : 对方一次消掉两行以上，本方每个计时周期收到一次礼物
	// │  Where: GTBoard::opponentGift；抬行之前的保护判断
	// │  How  : 伪代码——
	// │           若 方块最低行 <= Height-nClearLines（上抬能碰到的范围）：
	// │             不能下移一格 → 先落地（贴进棋盘），避免与抬上来的方块重叠
	// │             否则 → 抬完之后重画方块
	if ( currentLine - currentPiece.getMaxY() <= Height - nClearLines ) {
		if ( !canMoveTo(currentPos, currentLine-1) )
			pieceDropped(0);
		else 
			reshow_piece = TRUE;
	}
	
	/* lift all the cases of one line */
	for (i=Height-nClearLines; i>=1; i--) {
		for (j=0; j<Width; j++) {
			board[j][i] = board[j][i-1];
			draw(j, i, board[j][i]);
		}
		filled[i] = filled[i-1];
	}

	/* empty the first line */
	for (j=0; j<Width; j++) {
		board[j][0] = 0;
		draw(j, 0, 0);
	}
	
	/* empty the emptied low line with garbage :) */
	int nb = nb_cases;
	do {
		j = random() % Width;
		if ( board[j][0]==0 ) {
			board[j][0] = 8;
			draw(j, 0, board[j][0]);
			nb--;
		}
	} while ( nb!=0);
	filled[0] = nb_cases;
	nClearLines--;
		
	/* re show piece if necessary */
	if ( reshow_piece )
		showPiece();
}


void GTBoard::checkOpponentGift()
{
	int nb = net_obj->getOpponentGift();
	
	for (int i=2; i<=nb; i++)
		opponentGift(10-i);
}
