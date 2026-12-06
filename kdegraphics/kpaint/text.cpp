
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "text.moc"

#include <qpainter.h>
#include <qkeycode.h>
#include <qfontinfo.h> /* [KDE1 Revival 2026-11-30] 落图时按缩放比例换算字号 */
#include "app.h"

#define TIMER_INTERVALL 500
#define CURSOR_WIDTH 9 // has to be odd number
#define CURSOR_HEIGHT 15

Text::Text()
  : Tool(),
    startx(0), // starty(0),
    cursorH(CURSOR_HEIGHT),
    lastx(0), lasty(0),
    drawing(false), showingC(false),
    charBuffer(0)
{
  lineStack.setAutoDelete(true);  
}

Text::Text(const char *toolname)
  : Tool(toolname),
    startx(0), // starty(0),
    cursorH(CURSOR_HEIGHT),
    lastx(0), lasty(0),
    drawing(false), showingC(false),
    charBuffer(0)
{
  lineStack.setAutoDelete(true);  
}

void 
Text::mousePressEvent(QMouseEvent *e)
{
  killTimers();
  if (showingC) {
    paintC();
  }
  if (drawing) {
    // save your work
    paintBuffer();
    drawing = false;
  }
  lastx = e->x();
  lasty = e->y();
}

void 
Text::mouseReleaseEvent(QMouseEvent *e)
{
  if (abs(e->x()-lastx)<3 && abs(e->y()-lasty)<3) {
    int *i;
    drawing = true;
    charBuffer = "";
    startx = lastx = e->x();
    starty = lasty = e->y();
    //    debug("linestack count %i",lineStack.count());
    // clear stack
    while ((i=lineStack.pop()) != NULL)
      delete i;
    //    debug("linestack count %i",lineStack.count());
    // here paint a blinking textmarker
    //    debug("text enabled");
    cursorH = canvas->fontMetrics().ascent();
    cursorW = (cursorH/2)+1;
    paintC();
    startTimer(TIMER_INTERVALL);
  }
}

void 
Text::keyPressEvent(QKeyEvent *e)
{
  // FIXME !!!!!!!!!!!!
  // maybe a bit long time to work this function
  // next time implement a queue with chars, working asynchron

  QPainter paint;
  paint.begin(canvas->zoomedPixmap());

  int key = e->key();
  //  debug("keycode %i",key);
  if ( Key_Return == key || Key_Enter == key ) { //  "return" 
    if (showingC) {
      paintC(&paint);
    }
    // goto next line marked with startx
    lineStack.push(new int(lastx));
    lastx = startx;
    lasty += paint.fontMetrics().height();
    if (showingC) {
      paintC(&paint);
    }
    paint.end();
    canvas->repaint();
    charBuffer += '\n';
    return;    
  }

  if (Key_Backspace == key || Key_Delete == key ) { // one char back
    char lastc;
    if (charBuffer.length() == 0) {
      paint.end();
      return;
    }
    if (showingC) {
      paintC(&paint);
    }
    /* [KDE1 Revival 2026-11-30] 最后一个字符按 UTF-16 码元取（汉字也是删一格）。原来转成单个 Latin-1 字符：
       汉字变成 0，被当成一个宽度为 0 的普通字符——缓冲里删掉了，光标却退不回去 */
    QString lastTxt= charBuffer.mid(charBuffer.length()-1, 1);
    lastc = lastTxt.at(0).latin1();
    // debug("remove %c", lastc);
    if (lastc == '\n') {
      charBuffer.remove(charBuffer.length()-1,1);
      // goto previous line
      int *i = lineStack.pop();
      lasty -= paint.fontMetrics().height();
      lastx = *i;
      delete i;
    }
    else {
      /* [KDE1 Revival 2026-11-30] 擦除 / 退格都按取出的那个字符做（见上方 lastTxt） */
      int w = paint.fontMetrics().width(lastTxt);
      QRect r = paint.fontMetrics().boundingRect(lastTxt);
      lastx -= w;
      paint.setRasterOp(NotROP);
      paint.drawText(lastx, lasty, lastTxt);
      charBuffer.remove(charBuffer.length()-1,1);
      canvas->repaint(r);
    }
    if (showingC) {
      paintC(&paint);
    }
    paint.end();
    return;
  }
  
  /* ┌─ [KDE1 Revival 2026-11-30] 按字符处理按键
  // │  What : 把这次按键输入的文字画到预览上、推进光标、追加进缓冲
  // │  Why  : 原来只取 e->ascii()：汉字的按键文本是 UTF-8 的多字节串（「中」三个字节），ascii() 为 0——
  // │        画出来的是空字符，缓冲里加进去的也是 '\0'，文字工具根本输不进中文
  // │  How  : 伪代码：
  // │            文本为空（方向键、Shift 这类不带文字的键）→ 什么都不做
  // │            在光标处画这段文本（按键的 text() 就是完整的字符）→ 光标右移它的宽度 → 追加进缓冲 */
  QString txt= e->text();
  if (txt.isEmpty()) {
    paint.end();
    return;
  }

  // draw char
  paint.drawText(lastx, lasty, txt);
  int w = paint.fontMetrics().width(txt);
  QRect r = paint.fontMetrics().boundingRect(txt);
  // set cursor one left
  if (showingC) {
    paintC(&paint);
    lastx += w;
    paintC(&paint);
  }
  else {
    lastx += w;
  }
  paint.end();
  canvas->repaint(r);
  charBuffer += txt;
}

void 
Text::activating()
{
  canvas->setCursor(crossCursor);
}

void
Text::deactivating()
{
  killTimers();
  paintBuffer();
  // erase the selector frame
  if (showingC) {
    paintC();
  }
}

QPixmap *
Text::pixmap()
{
  QString pixdir;

  // [KDE1 Revival 2026] 图标路径修正：原指全局 toolbar 目录的
  // largetext.xpm（该文件从未安装，KDE1 时代即缺——文本工具按钮
  // 一直是空位/乱色块）。改与其它工具一致指向 kpaint/toolbar，
  // largetext.xpm 由 CMake 从 kdvi/pix 安装过来（同属 kdegraphics）
  pixdir= myapp->kde_datadir().copy();
  pixdir.append("/kpaint/toolbar/largetext.xpm");
  return new QPixmap(pixdir);
}

void 
Text::timerEvent(QTimerEvent *)
{
  paintC();
}

void
Text::paintC(QPainter *p)
{
  // draw textcursor
  QRect pr(lastx-cursorW/2, lasty-cursorH,
	   cursorW, cursorH+1); // paint area

  QPainter *paint;
  if (NULL==p) {
    paint = new QPainter();
    paint->begin(canvas->zoomedPixmap());
  } else {
    paint = p;
  }
  //  paint.setPen(QPen(green, 0, DashLine));
  paint->setRasterOp(DEFAULT_RASTER_OP);
  paint->drawLine(pr.topLeft(), pr.topRight());
  paint->drawLine(pr.bottomLeft(), pr.bottomRight());
  paint->drawLine(lastx, pr.y(), lastx, lasty);
  //  paint.drawRect(startx, starty, lastx-startx, lasty-starty);
  if (NULL==p) {
    paint->end();
    delete paint;
  }
  canvas->repaint(pr);
  showingC = !showingC;
}

void
Text::paintBuffer()
{
  if ( !charBuffer.isEmpty()) {
    QRect r;
    QPainter paint;
    paint.begin(canvas->pixmap());
    /* [KDE1 Revival 2026-11-30] 落到原图上：工具记的 startx / starty 是缩放视图上的坐标，原来直接拿去画在
     * 原尺寸的图上——缩放不是 100% 时，字落在错误的位置，大小也和输入时的预览对不上。
     * 现在位置和字号都按 缩放比例 换算回原图（预览画在放大 / 缩小的视图上，字在视图上占多少像素，
     * 换算回原图才是它在图里的真实大小） */
    const int zoom= canvas->zoom() > 0 ? canvas->zoom() : 100;
    const int sx= (startx * 100 + zoom/2) / zoom;
    const int sy= (starty * 100 + zoom/2) / zoom;
    QFont fnt= paint.font();
    QFontInfo fi(fnt);
    fnt.setPixelSize(QMAX(1, (fi.pixelSize() * 100 + zoom/2) / zoom));
    paint.setFont(fnt);
    // paint text
    //    paint.drawText(startx, starty, charBuffer);
    paint.drawText(sx, sy - paint.fontMetrics().ascent(),
		   10,10, (DontClip|ExpandTabs),
		   charBuffer, -1, &r );
    paint.end();
    canvas->updateZoomed();
    canvas->repaint(r);    
    emit modified();
  }
}
