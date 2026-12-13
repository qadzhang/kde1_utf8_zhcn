//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "irclistbox.h"
#include <qtableview.h>  /* TQt3 迁移:TQtTableView(port 脚手架)声明 */
#include <iostream>
using std::cerr;  /* TQt3 迁移:老 C++ 头改标准头 */

#include <qevent.h>
#include <qregexp.h>
#include <kapp.h>
#include <qclipboard.h>
#include <qtimer.h>

#include "KSCutDialog/KSCutDialog.h"
#include "irclistitem.h"

extern KApplication *kApp;

static const int fudge = 5;

KSircListBox::KSircListBox(QWidget * parent, const char * name, WFlags f) : QListBox(parent,name,f) /*FOLD00*/
{
  setAutoScrollBar(FALSE);
  setAutoBottomScrollBar(FALSE);
  thDirty = TRUE;
  vertScroll = new  QScrollBar(this, "VertScrollBar");
  vertScroll->setOrientation(QScrollBar::Vertical);
  vertScroll->resize(16, this->height());
  vertScroll->move(this->width() - vertScroll->width(), 0);
  //  QRect frame = frameRect();
  //  frame.setRight(frame.right() - 17);
  //  setFrameRect(frame);
  updateScrollBars();
  connect(vertScroll, SIGNAL(sliderMoved(int)),
          SLOT(scrollTo(int)));
  connect(vertScroll, SIGNAL(nextLine()),
	  SLOT(lineDown()));
  connect(vertScroll, SIGNAL(prevLine()),
	  SLOT(lineUp()));
  connect(vertScroll, SIGNAL(nextPage()),
	  SLOT(pageDown()));
  connect(vertScroll, SIGNAL(prevPage()),
	  SLOT(pageUp()));
  vertScroll->show();
  ScrollToBottom = TRUE;
  selectMode = FALSE;
  waitForClear = FALSE;
  /* [KDE1 Revival 2026-12] selecting 一直没有初值：只有按下鼠标时才置 TRUE、松开时置 FALSE。堆上的对象里这一位是
     随机数——为真时鼠标只要划过列表就进了「拖动选择」：欢迎窗口一出来整页反白、行尾漏出选区标记 ~s，选中的内容
     还被送进剪贴板，并报「Row out of range」（上机截图与 stderr 实锤）。起点变量同样置成无效值 */
  selecting = FALSE;
  srow = sline = schar = lrow = -1;
}

KSircListBox::~KSircListBox() /*FOLD00*/
{
  delete vertScroll;
}

bool KSircListBox::scrollToBottom(bool force) /*FOLD00*/
{
  if(force == TRUE)
    ScrollToBottom = TRUE;

  int th = totalHeight();
  if(th > height()){
    if(ScrollToBottom == TRUE)
      setContentsPos(0, th - height() + fudge);  /* TQt3 迁移 */
    updateScrollBars();
  }
  else{
    if(ScrollToBottom == TRUE)
      setContentsPos(0, 0);  /* TQt3 迁移 */
    vertScroll->setRange(0, 0);
    repaint(FALSE);
  }

  if(ScrollToBottom == TRUE)
    return TRUE;
  else
    return FALSE;
}

void KSircListBox::updateScrollBars() /*FOLD00*/
{
  int wheight = height();
  int theight = totalHeight();
  if(wheight < theight){
    vertScroll->setRange(0, (theight - wheight));
    vertScroll->setValue(contentsY());  /* TQt3 迁移:yOffset → contentsY */
  }
  else{
    vertScroll->setRange(0, 0);
  }
}

void KSircListBox::resizeEvent(QResizeEvent *e) /*FOLD00*/
{
  QListBox::resizeEvent(e);
  vertScroll->resize(16, this->height());
  vertScroll->move(this->width() - vertScroll->width(), 0);

  // Dirty the buffer

  thDirty = TRUE;
  emit updateSize();
  
  updateTableSize();
  thDirty = TRUE;
  scrollToBottom(TRUE);
}

void KSircListBox::setTopItem(int index) /*FOLD00*/
{
  QListBox::setTopItem(index);
  updateScrollBars();
}

void KSircListBox::scrollTo(int index) /*fold00*/
{
   setContentsPos(0, index + fudge);  /* TQt3 迁移:setYOffset → setContentsPos */
   if((index + 100) > (totalHeight() - height()))
     ScrollToBottom = TRUE;
   else
     ScrollToBottom = FALSE;
   //   setYOffset(yoff);
}

void KSircListBox::pageUp() /*FOLD00*/
{
  setContentsPos(0, QMAX(0, contentsY()-height()));  /* TQt3 迁移:同上 */
  updateScrollBars();
  ScrollToBottom = FALSE;
  
}

void KSircListBox::pageDown() /*FOLD00*/
{
  setContentsPos(0, imin(totalHeight()-height()+fudge, contentsY()+height()));  /* TQt3 迁移 */
  updateScrollBars();
}

void KSircListBox::lineUp() /*FOLD00*/
{
  setContentsPos(0, QMAX(0, contentsY()-itemHeight(topItem())));  /* TQt3 迁移 */
  updateScrollBars();
  ScrollToBottom = FALSE;
}

void KSircListBox::lineDown() /*FOLD00*/
{
  setContentsPos(0, imin(totalHeight()-height()+fudge, contentsY()+itemHeight(topItem())));  /* TQt3 迁移 */
  updateScrollBars();
}

//void KSircListBox::scrollBarUpdates(bool update)
//{
//  verticalScrollBar()->setUpdatesEnabled(update);
//}


int KSircListBox::imin(int max, int offset){ /*fold00*/
  if(max < offset){
    ScrollToBottom = TRUE;
    return max;
  }
  else{
    ScrollToBottom = FALSE;
    return offset;
  }
      
}

int KSircListBox::totalHeight ()  /*fold00*/
{
  if(thDirty == FALSE)
    return theightCache;
  
  thDirty = FALSE;
  theightCache = QListBox::totalHeight();
  return theightCache;
}

void KSircListBox::insertItem ( const QListBoxItem *lbi, int index ) /*fold00*/
{
  QListBox::insertItem(lbi, index);
  theightCache += lbi->height(this);
  //  thDirty = TRUE;
}

void KSircListBox::insertItem ( const char * text, int index ) /*fold00*/
{
  QListBox::insertItem(text, index);
  thDirty = TRUE;
}

void KSircListBox::insertItem ( const QPixmap & pixmap, int index ) /*fold00*/
{
  QListBox::insertItem(pixmap, index);
  thDirty = TRUE;
}

void KSircListBox::removeItem ( int index )  /*fold00*/
{
  theightCache -= item(index)->height(this);
  thDirty = TRUE;
  QListBox::removeItem(index);
  //  thDirty = TRUE;
}


void KSircListBox::clear() /*fold00*/
{
  thDirty = TRUE;
  QListBox::clear();
  
}

void KSircListBox::updateTableSize() /*fold00*/
{
  /* TQt3 迁移:Qt1 的 QListBox 继承 QTableView(此处上调基类);TQListBox 已无
   * 该祖先,仅保留脏标记,尺寸由 TQScrollView 的布局路径自然重算 */
  thDirty = TRUE;
}

void KSircListBox::viewportMousePressEvent(QMouseEvent *me){ /*FOLD00*/

  if(me->button() == LeftButton){
    selecting = TRUE; // We're set to select, starting watching the action
    selectMode = FALSE; // We're not going to show anything until they move though
    spoint.setX(me->x());
    spoint.setY(me->y());
    ScrollToBottom = FALSE; // Lock window
    if(waitForClear == TRUE) // clean up any prior selections
      clearSelection();
  }
}

void KSircListBox::viewportMouseReleaseEvent(QMouseEvent *me){ /*FOLD00*/

  if(me->button() == LeftButton){
    disconnect(kApp->clipboard(), SIGNAL(dataChanged()),
	       this, SLOT(clearSelection()));
    int erow; // End row

    selecting = FALSE; // We're done stop listning to related mouse events

    ScrollToBottom = TRUE; // Unlock window THIS HAS TO BE FIRST SINCE THE WINDOW IS LOCKED ON A MOUSE CLICK

    if(selectMode == FALSE) // If they just clicked and didn't move, bug out
      return;

    selectMode = FALSE; // We're done selecting
    int row, line, rchar;
    ircListItem *it;
    if(!xlateToText(me->x(), me->y(), &row, &line, &rchar, &it)){
      erow = lrow;
      row = erow;
      it = (ircListItem *) item(erow);
      if(it == 0x0){
	tqWarning("Row out of range: %d", row);
	return;
      }
    }
    else{
      erow = row;
    }
    if(erow == srow){
      tqDebug("Selected: %s", KSPainter::stripColourCodes(it->getRev()).data());
      kApp->clipboard()->setText(KSPainter::stripColourCodes(it->getRev()));
      viewport()->repaint(itemRect(item(row)));  /* TQt3 迁移:updateItem(int) 已删,重绘该行 */
    }
    else {
      int trow, brow; // Top row, Bottom row
      QString selected;

      if(erow < srow){
	trow = erow;
	brow = srow;
      }
      else{
	trow = srow;
	brow = erow;
      }
      for(int crow = trow; crow <= brow; crow ++){
	ircListItem *cit = (ircListItem *) item(crow);
	if(cit == 0x0){
	  tqWarning("Row out of range: %d", crow);
	  return;
	}
	selected.append(KSPainter::stripColourCodes(cit->getRev()));
	selected.append("\n");
      }
      selected.truncate(selected.length()-1); // Remove the last \n
      kApp->clipboard()->setText(selected);
      tqDebug("selected: %s", selected.data());
    }
    waitForClear = TRUE;
    connect(kApp->clipboard(), SIGNAL(dataChanged()),
	    this, SLOT(clearSelection()));
    QTimer::singleShot(1000, this, SLOT(clearSelection()));
  }
  else if(me->button() == MidButton){
    emit pasteReq();
  }
}

void KSircListBox::clearSelection() { /*FOLD00*/
  for(int i = 0; i < (int) count(); i++){ // Start one prior and one back to just really make sure
    ircListItem *it = (ircListItem *) item(i);
    if(it == 0x0){
      continue;
    }
    it->setRevOne(-1);
    it->setRevTwo(-1);
    it->updateSize();
    viewport()->repaint(itemRect(item(i)));  /* TQt3 迁移 */
  }
  min = 1; // Turns off repeated clears
  max = 0;  /* TQt3 迁移 */
  waitForClear = FALSE;
//  cerr << "Got clear\n";
}

void KSircListBox::viewportMouseMoveEvent(QMouseEvent *me){ /*FOLD00*/

  if(selecting == TRUE){
    int row = -2, line = -2, rchar = -2;
    ircListItem *it;
    if(!xlateToText(me->x(), me->y(), &row, &line, &rchar, &it))
        return;
    if(selectMode == FALSE){
      int xoff, yoff;
      xoff = me->x() - spoint.x() > 0 ? me->x() - spoint.x() : spoint.x() - me->x();
      yoff = me->y() - spoint.y() > 0 ? me->y() - spoint.y() : spoint.y() - me->y();
      if(!(xoff > 5 || yoff > 5))
	return;
      if(!xlateToText(spoint.x(), spoint.y(),&srow, &sline, &schar, &sit)){
	spoint.setX(me->x());
	spoint.setY(me->y());

	return;
      }
//      clearSelection();
      max = min = sline; // start setting max and min info for clean up
      sit->setRevOne(schar);
      selectMode = TRUE;
    }
    //  if(schar == rchar)
    //    rchar++;
    if(row == srow){
      it->setRevTwo(rchar);
      it->updateSize();
      viewport()->repaint(itemRect(item(row)));  /* TQt3 迁移 */
    }
    else if(row > srow){
      sit->setRevTwo(strlen(sit->text()));
      sit->updateSize();
      viewport()->repaint(itemRect(item(srow)));  /* TQt3 迁移 */
      for(int crow = srow + 1; crow < row; crow++){
	ircListItem *cit = (ircListItem *) item(crow);
	if(cit == 0x0){
	  tqWarning("Row out of range: %d", crow);
	  return;
	}
	cit->setRevOne(0);
	cit->setRevTwo(strlen(cit->text()));
	cit->updateSize();
	viewport()->repaint(itemRect(item(crow)));  /* TQt3 迁移 */
      }
      it->setRevOne(0);
      it->setRevTwo(rchar);
      it->updateSize();
      viewport()->repaint(itemRect(item(row)));  /* TQt3 迁移 */
    }
    else if(row < srow){
      sit->setRevTwo(0);
      sit->updateSize();
      viewport()->repaint(itemRect(item(srow)));  /* TQt3 迁移 */
      for(int crow = srow - 1; crow > row; crow--){
	ircListItem *cit = (ircListItem *) item(crow);
	if(cit == 0x0){
	  tqWarning("Row out of range: %d", crow);
	  return;
	}
	cit->setRevOne(0);
	cit->setRevTwo(strlen(cit->text()));
	cit->updateSize();
	viewport()->repaint(itemRect(item(crow)));  /* TQt3 迁移 */
      }
      it->setRevOne(rchar);
      it->setRevTwo(strlen(it->text()));
      it->updateSize();
      viewport()->repaint(itemRect(item(row)));  /* TQt3 迁移 */
    }
    if(lrow > row && lrow > srow){
      int trow = row > srow ? row : srow;
      for(int crow = lrow; crow > trow; crow --){
	ircListItem *cit = (ircListItem *) item(crow);
	if(cit == 0x0){
	  tqWarning("Row out of range: %d", crow);
	  return;
	}
	cit->setRevOne(-1);
	cit->setRevTwo(-1);
	cit->updateSize();
	viewport()->repaint(itemRect(item(crow)));  /* TQt3 迁移 */
      }
    }
    else if(lrow < row && lrow < srow){
      int brow = row < srow ? row : srow;
      for(int crow = lrow; crow < brow; crow++){
	ircListItem *cit = (ircListItem *) item(crow);
	if(cit == 0x0){
	  tqWarning("Row out of range: %d", crow);
	  return;
	}
	cit->setRevOne(-1);
	cit->setRevTwo(-1);
	cit->updateSize();
	viewport()->repaint(itemRect(item(crow)));  /* TQt3 迁移 */
      }
    }
    if(row > max)
      max = row;
    else if(row < min)
      min = row;

    lrow = row;
  }

}
bool KSircListBox::xlateToText(int x, int y, /*FOLD00*/
                               int *rrow, int *rline, int *rchar, ircListItem **rit){
  int row, line;
  int top; // Index of top item in list box.
  int lineheight; // Height in Pixels for each line
  QString sline; // s line == sample line
  QList<int> c2noc; // Conversion table for colour numbers to "no colour" numbers

  // Bring the cursor positions to within sane ranges
  // If it's beyond the top scroll up and same if it's too far down
  if(x < 0)
    x = 0;  /* TQt3 迁移 */
  else if(x > width())
    x = width();
  if(y < 0){
    mouseSelScrollUp();
    y = 0;  /* TQt3 迁移 */
  }
  else if(y > height()){
    mouseSelScrollDown();
    y = height();
  }

  // Now we find the offset of the time item.  We use this offset to
  // calculate the line offset within each item.
  
  int ttotal = 0;
  for(top = topItem()-1; top >= 0; top--){
    ttotal += item(top)->height(this);
  }

  // We've found our offset, now we get which irc item we're looking for.
  
  top = topItem();
  if(top < 0)
    return FALSE;
  lineheight = fontMetrics().lineSpacing();

  // yOffset return the top pixel and ttotal holds the pixels upto to the top item.  The diffrence between the two is the offset of the top item
  
  int yoff = y + (contentsY() - ttotal);  /* TQt3 迁移:yOffset → contentsY */
  if(item(top) == 0x0)
    return FALSE;
  for(row = top; yoff > item(row)->height(this); row++) {
    yoff -= item(row)->height(this);
    if((row+1 >= (int) count()) || item(row+1) == 0x0)
      return FALSE;
  }

  // We have our row, let's figure which line it is
  
  for(line = 0; yoff > lineheight; line++) {
    yoff -= lineheight;
  }

  // Let's fetch the row we've found.

  if(row < 0 || row >= (int) count())
    return FALSE;

  ircListItem *it = (ircListItem *) item(row);
  if(it == 0x0){
    tqWarning("Row out of range: %d", row);
    return FALSE;
  }

  // Check line status to make sure it's in range
  // Bail if the line doesn't exist
  // Casting to int should'nt hurt assuming there's < 2 million lines in 1 entry :)
  
  if(line < 0 || line >= (int) it->paintText()->count())
    return FALSE;

  // Go get the right line and strip the colour codes.  (Colour codes
  // aren't displayed so they don't affet spacing on the display)
  
  sline = KSPainter::stripColourCodes(it->paintText()->at(line), &c2noc);
  if(sline.isNull()){
    tqWarning("No such line: %d", line);
    return FALSE;
  }

  // Now we go looking for which character the cursor was clicked over.
  
  QFontMetrics fm = fontMetrics();
  int xoff = x, cchar = 0;
  if(it->pixmap() != 0x0) // Makes adjustments for pixmaps
    xoff -= (it->pixmap()->width() + 5);

  for(;  xoff > fm.width(sline[0]); cchar++){
    xoff -= fm.width(sline[0]);
    sline.remove(0, 1);
    if(sline.isEmpty()){
      break; // End of line, don't give up!
    }
  }

  if(!c2noc.at(cchar))
    return FALSE;

  cchar = *(c2noc.at(cchar)); // Convert to character offset with colour codes.

  if(sline.isEmpty()) // Adjust for end of line
    cchar += 1;
    
  // Give abolute pos from start of the line
  for(int l = line-1;  l >= 0; l --){
    cchar += strlen(it->paintText()->at(l));
  }
  
  *rrow = row;
  *rchar = cchar;
  *rline = line;
  *rit = it;
  return TRUE;
}

void KSircListBox::mouseSelScrollUp(){
  if(selecting == TRUE){
    QPoint pos = mapFromGlobal(QCursor::pos());
    if(pos.y() < 0){
      lineUp();
      QTimer::singleShot(250, this, SLOT(mouseSelScrollUp())); // carefull this could lead to a "recursive" type pattern
    }
  }
}

void KSircListBox::mouseSelScrollDown(){
  if(selecting == TRUE){
    QPoint pos = mapFromGlobal(QCursor::pos());
    if(pos.y() > height()){
      lineDown();
      QTimer::singleShot(250, this, SLOT(mouseSelScrollDown()));  // carefull this could lead to a "recursive" type pattern
    }
  }
}

void KSircListBox::paintEvent(QPaintEvent *e){
  if(kSircConfig->transparent == true && kSircConfig->BackgroundPix == true){
    static QString file;
    static QPixmap bg;
    static int skip = 0;

    if((bg.isNull()) || (kSircConfig->BackgroundFile != file)){
      bg.load(kSircConfig->BackgroundFile);
      file = kSircConfig->BackgroundFile;
    }
    if(skip == 0){
      setBackgroundPixmap(bg);
      skip++;
    }
    else{
      //      skip = skip > 10 ? 0 : skip+1;
      skip = 0;  /* TQt3 迁移 */
    }
    QListBox::paintEvent(e);
  }
  else
    QListBox::paintEvent(e);

}

#include "irclistbox.moc"
