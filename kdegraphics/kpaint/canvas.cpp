// $Id: canvas.cpp,v 1.16.2.2 1999/04/08 21:23:47 dfaure Exp $

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kdebug.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <strings.h>
#include <qpainter.h>
#include <qimage.h>
#include <qwmatrix.h>
#include <klocale.h>
#include <kapp.h>
#include <math.h>
#include "canvas.h"
#include "tool.h"

#define CUT_FILL_RGB 0xFFFFFF //white

// static initialisers
// can't construct a pixmap before qapplication
QPixmap *Canvas::clipboardPix = NULL;
int Canvas::inst = 0;

Canvas::Canvas(int width, int height,
	       QWidget *parent, const char *name)
  : QWidget(parent, name)
{
  currentTool= 0;
  s= INACTIVE;
  matrix= new QWMatrix;
  zoomed= 0;

  // Create pixmap
  pix= new QPixmap(width, height);
  if (!pix) {
    KDEBUG(KDEBUG_INFO, 3000, "Canvas::Canvas(): Cannot create pixmap\n");
    exit(1);
  }

  pix->fill(QColor("white"));

  setZoom(100);

  // Set keyboard focus policy
  setFocusPolicy(QWidget::StrongFocus);
  emit sizeChanged();
  
  if ((0 == inst) && (NULL == Canvas::clipboardPix)) {
    // debug("install clipboard");
    Canvas::clipboardPix = new QPixmap;
  }
  Canvas::inst++;
  
}

Canvas::Canvas(const char *filename, QWidget *parent, const char *name)
  : QWidget(parent, name)
{
  currentTool= 0;
  s= INACTIVE;
  zoomed= 0;
  matrix= new QWMatrix;

  // Create pixmap
  pix= new QPixmap(filename);
  if (!pix) {
    KDEBUG(KDEBUG_INFO, 3000, "Canvas::Canvas(): Cannot create pixmap\n");
    exit(1);
  }

  resize(pix->width(), pix->height());

  setZoom(100);

  emit sizeChanged();

  // Set keyboard focus policy
  setFocusPolicy(QWidget::StrongFocus);
  
  if ((0 == inst) && (NULL == Canvas::clipboardPix)) {
    // debug("install clipboard");
    Canvas::clipboardPix = new QPixmap;
  }
  Canvas::inst++;
  
}

Canvas::~Canvas()
{
  /*
  inst--;
  if ((0 == inst) && (NULL != Canvas::clipboardPix)) {
    delete Canvas::clipboardPix;
    Canvas::clipboardPix = NULL;
  }
  */
  /* [KDE1 Revival 2026-11-30] 释放自己 new 出来的三块资源：原来一个都不释放，每关一个窗口就漏掉
   * 整幅像素图、它的缩放副本和坐标矩阵。静态的 clipboardPix 全部窗口共用，不在这里删（见上方旧逻辑） */
  delete zoomed;
  delete pix;
  delete matrix;
}   

bool Canvas::isModified()
{
  return modified_;
}

void Canvas::clearModified()
{
  modified_= false;
}

void Canvas::markModified()
{
  if (!modified_) {
    modified_= true;
    KDEBUG(KDEBUG_INFO, 3000, "Canvas: emitting modified()\n");
  }
  emit modified();
}

void Canvas::setSelection(const QRect &rect)
{
  /* [KDE1 Revival 2026-11-30] 选区夹到图像范围内：拖出图像边界的选区原来原样保留，
     复制时按它去原图上取像素（越界部分未定义）、剪切时往边界外贴。空选区当作没有选区 */
  selection_= rect.intersect(pix->rect());
  haveSelection_= !selection_.isEmpty();
  if (!haveSelection_) {
    selection_= QRect(0,0,0,0);
    emit selection(false);
    return;
  }
  emit selection(true);
}

const QRect &Canvas::selection()
{
  return selection_;
}

void Canvas::clearSelection()
{
  haveSelection_= false;
  selection_= QRect(0,0,0,0);
  emit selection(false);
}

QPixmap *Canvas::selectionData()
{
  QPixmap *p;

  if (haveSelection_) {
    p= new QPixmap(selection_.width(), selection_.height());
    bitBlt(p, 0, 0, pix,
	   selection_.left(), selection_.top(),
	   selection_.width(), selection_.height(),
	   CopyROP, true);
  }
  else
    p= 0;

  return p;
}

// -------- CUT / COPY / PASTE ------------

/* currently not implemented */
/* ┌─ [KDE1 Revival 2026-11-30] 剪切
// │  What : 把选区复制进剪贴板，再把选区填成 CUT_FILL_RGB
// │  Why  : 原实现「剪切」等于「复制」：copy() 的结尾会 clearSelection()，选区矩形被清成 (0,0,0,0)，
// │        紧接着却还拿这个矩形去定位、定大小——往 (0,0) 贴一张 0×0 的图，画布上什么都没擦掉。
// │        另：源矩形应相对填充用的临时图（左上角是 0,0），原来传的是画布坐标下的选区左上角
// │  Who  : KPaint::editCut；How  : 伪代码：
// │            有选区 → 先把选区矩形存下来 → copy()（会清选区）→ 用存下的矩形做白色填充块，
// │            贴到画布的同一位置（源矩形取填充块的 0,0,宽,高）→ 标记已修改 */
void 
Canvas::cut()
{
  if (haveSelection_) {
    // copy the selection and fill the 
    // copied rect with CUT_FILL_RGB, mostly white, see definition above
    const QRect cutRect= selection_;
    copy();
    const QColor c((QRgb)CUT_FILL_RGB);
    QPixmap p(cutRect.size());
    p.fill(c);
    bitBlt(pix, cutRect.topLeft(), &p, QRect(0, 0, cutRect.width(), cutRect.height()), CopyROP);
    markModified();
  }
}


void 
Canvas::copy()
{
  if (haveSelection_) {
    Canvas::clipboardPix->resize(selection_.size());
    const QPoint p(0,0);
    bitBlt(Canvas::clipboardPix, p, pix, selection_, CopyROP);
    clearSelection();
    emit clipboard(true);
  }
}

void
Canvas::paste()
{
// #warning "paste not implemented"
  tqWarning("paste from clipboard not implemented");
  
  clearSelection();
}


// ---------- ZOOM ------------------------

void Canvas::setZoom(int z)
{
  QPainter p;
  int w, h;

  zoomFactor= z;
  matrix->reset();
  matrix->scale((float) z/100, (float) z/100);

  if (zoomed != 0)
    delete zoomed;

  w= (int) (pix->width()* ((float) zoomFactor/100));
  h= (int) (pix->height()*((float) zoomFactor/100));

  zoomed= new QPixmap(w, h);
  zoomed->fill(QColor("white"));

  p.begin(zoomed);
  p.setWorldMatrix(*matrix);
  p.drawPixmap(0,0,*pix);
  p.end();

  if ((w != width()) || (h != height())) {
    resize(w,h);
    emit sizeChanged();
  }
  repaint(0);
}

void Canvas::updateZoomed()
{
  QPainter p;
/*  int w, h; */

  zoomed->fill(QColor("white"));

  p.begin(zoomed);
  p.setWorldMatrix(*matrix);
  p.drawPixmap(0,0,*pix);
  p.end();

  repaint(0);
}

int Canvas::zoom()
{
  return zoomFactor;
}

void Canvas::activate(Tool *t)
{
  assert(!isActive());
  currentTool= t;
  s= ACTIVE;
}

void Canvas::deactivate()
{
  assert(isActive());
  s= INACTIVE;
  currentTool= 0;
}

QPixmap *Canvas::pixmap()
{
  return pix;
}

QPixmap *Canvas::zoomedPixmap()
{
  return zoomed;
}

void Canvas::setPixmap(QPixmap *px)
{
  QPainter p;
  int w, h;

  *pix= *px;
  emit pixmapChanged(pix);

  delete zoomed;

  w= (int) (px->width()* ((float) zoomFactor/100));
  h= (int) (px->height()*((float) zoomFactor/100));

  zoomed= new QPixmap(w, h);

  p.begin(zoomed);
  p.setWorldMatrix(*matrix);
  p.drawPixmap(0,0,*pix);
  p.end();

  if ((w != width()) || (h != height())) {
    resize(w,h);
    emit sizeChanged();
  }
  repaint(0);
}

void Canvas::setDepth(int d)
{
  QImage i;
  QPixmap *px;

  assert((d == 1) || (d == 4) || (d == 8) || 
	 (d == 15) || (d == 16) ||
	 (d == 24) || (d == 32));

  if (d != pix->depth()) {
    /* [KDE1 Revival 2026-11-30] 两处迁移遗留：
     * ① TQt3 的 convertDepth 返回转换后的新图、不改自身（Qt1 是原地修改）——原来丢弃返回值，
     *    深度其实没变；② setPixmap(px) 内部已经发出 pixmapChanged(pix)（成员像素图，内容已拷过来），
     *    这里却又把栈上临时的 px 指针发给监听者再 delete——侧栏的导航小图存下的就是这个指针，
     *    下一次重绘即释放后使用。现在只留 setPixmap 的那一次通知，并在最后释放临时图 */
    i= pix->convertToImage();
    i= i.convertDepth(d);
    px= new QPixmap(pix->width(), pix->height(), d);
    *px= i;
    setPixmap(px);
    delete px;
    markModified();
  }
}

void Canvas::resizeImage(int w, int h)
{
  QWMatrix matrix;
  QPainter p;

  if ((w != pix->width()) || (h != pix->height())) {
    QPixmap *newpix= new QPixmap(w, h);
    matrix.scale((float) w/pix->width(), (float) h/pix->height());
    p.begin(newpix);
    p.setWorldMatrix(matrix);
    p.drawPixmap(0,0,*pix);
    p.end();

    delete pix;
    pix= newpix;
    setZoom(zoom());
    emit pixmapChanged(pix);
  }
  repaint(0);
}

void Canvas::paintEvent(QPaintEvent *)
{
  bitBlt(this, 0, 0, zoomed);
}

void Canvas::mousePressEvent(QMouseEvent *e)
{
KDEBUG(KDEBUG_INFO, 3000, "Canvas::mousePressEvent() redirector called\n");
  if (isActive())
    currentTool->mousePressEvent(e);
} 

void Canvas::mouseMoveEvent(QMouseEvent *e)
{
  if (isActive())
    currentTool->mouseMoveEvent(e);
}

void Canvas::mouseReleaseEvent(QMouseEvent *e)
{
KDEBUG(KDEBUG_INFO, 3000, "Canvas::mouseReleaseEvent() redirector called\n");
  if (isActive())
    currentTool->mouseReleaseEvent(e);
}

bool Canvas::isActive()
{
  if (s == ACTIVE)
    return true;
  else
    return false;
}

bool Canvas::load(const char *filename, const char *format)
{
  bool s;
  QPixmap p;
  QPixmap q; // Fix UMR when reading transparent pixels (they hold junk)

  if (!format) { // format == NULL
    s= p.load(filename);
  } else {
    s= p.load(filename, format);
  }

  if (s) {
    q.resize(p.size());
    q.fill(QColor("white"));
    bitBlt(&q, 0, 0, &p);
    setPixmap(&q);
    emit pixmapChanged(pix);
  }

  repaint(0);

  return s;
}

bool Canvas::save(const char *filename, const char *format)
{
  bool s;

KDEBUG2(KDEBUG_INFO, 3000, "Canvas::save() file= %s, format= %s\n", filename, format);

  s= pix->save(filename, format);

KDEBUG1(KDEBUG_INFO, 3000, "Canvas::save() returning %d\n", s);

  return s;
}

void Canvas::keyPressEvent(QKeyEvent *e)
{
  //KDEBUG(KDEBUG_INFO, 3000, "Canvas::keyPressEvent() redirector called\n");
  if (isActive())
    currentTool->keyPressEvent(e);
}


void Canvas::keyReleaseEvent(QKeyEvent *e)
{
  //KDEBUG(KDEBUG_INFO, 3000, "Canvas::keyReleaseEvent() redirector called\n");
  if (isActive())
    currentTool->keyReleaseEvent(e);
}


#include "canvas.moc"
