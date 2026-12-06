//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kdebug.h>
#include <qpen.h>
#include <qbrush.h>
#include <kcolordlg.h>
#include <klocale.h>
#include <kapp.h>
#include <stdio.h>
#include "palette.h"

paletteWidget::paletteWidget(QPixmap *p, QWidget *parent, const char *name)
  : QTableView(parent, name)
{
  img= NULL;
  setPixmap(p);

  setTableFlags( Tbl_autoScrollBars | Tbl_cutCells | Tbl_snapToGrid );
  setCellWidth(20);
  setCellHeight(15);
}

paletteWidget::paletteWidget(QWidget *parent, const char *name)
  : QTableView(parent, name)
{
  setTableFlags( Tbl_autoScrollBars | Tbl_cutCells | Tbl_snapToGrid );
  image= NULL;
  img= NULL;
  numColours= 0;
}

void paletteWidget::setPixmap(QPixmap *p)
{
  // [KDE1 Revival 2026-11-30] 原局部变量 d（像素图深度）不再单独保存：判断见下方

  image= p;

  if (img != NULL)
    delete img;

  img= NULL;
  numColours= 0;

  /* [KDE1 Revival 2026-11-30] 空指针、或不是 8 位色图：TQt3 的像素图一律是真彩色（24 / 32 位），
   * 所以实际上总是走到这里。原来只把 image 置空，img（一张 32 位图）却留着——之后点一下色格
   * 会拿它按调色板去改颜色（越界），而且每次 setPixmap 都漏掉上一张 */
  if ((image == NULL) || (image->depth() != 8)) {
    if (image != NULL)
      KDEBUG(KDEBUG_INFO, 3000, "paletteWidget：像素图色深无效\n");
    image= NULL;
    return;
  }

  img= new QImage();

  *img= image->convertToImage();
  numColours= img->numColors();

  setNumRows(16);
  setNumCols(16);
}

QPixmap *paletteWidget::pixmap()
{
  if (!image)
    return NULL;

  return image;
}

void paletteWidget::paintCell(QPainter *p, int row, int col)
{
  int i;

  i= row*numCols()+col;

  p->setPen(QPen(black));
  p->drawRect(0,0, cellWidth()-1, cellHeight()-1);

  if (i < numColours) {
    p->setPen(QPen(img->color(i)));
    p->setBrush(QBrush(img->color(i)));
    p->drawRect(1,1, cellWidth()-2, cellHeight()-2);
  }
  else {
    p->setPen(QPen(darkGray));
    p->setBrush(QBrush(darkGray));
    p->drawRect(1,1, cellWidth()-2, cellHeight()-2);
  }
}

void paletteWidget::mousePressEvent(QMouseEvent *e)
{
  int i;

  // Convert coordinates to colour index
  i= findRow(e->y())*numCols()+findCol(e->x());

KDEBUG1(KDEBUG_INFO, 3000, "paletteWidget:: Colour Selected (%d)\n", i);

  emit colourSelected(i);
}

void paletteWidget::editColour(int index)
{
  /* [KDE1 Revival 2026-11-30] 没有调色板（真彩色图）或下标越界时不改：原来直接 img->color(index)，
   * 对 32 位图 numColors() 为 0，越界读 */
  if ((img == NULL) || (index < 0) || (index >= (int)img->numColors()))
    return;

  KColorDialog dlg(this, klocale->translate("Edit Colour"), TRUE);

  dlg.setColor(img->color(index));
  dlg.exec();
  img->setColor(index, dlg.color().rgb());
  image->convertFromImage(*img);
  repaint(0);
}


#include "palette.moc"

