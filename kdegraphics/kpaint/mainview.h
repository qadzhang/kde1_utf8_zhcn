// -*- c++ -*-

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef MAINVIEW_H
#define MAINVIEW_H


#include <qwidget.h>

class View;
class QwViewport;
class Canvas;
class QBoxLayout;
class SideBar;
class ColorBar;

/**
 * view window for kpaint
 * just created for layout.
 */
/* [KDE1 Revival 2026-12] 这个类是主窗口里的视图容器，不是对话框。原来从 QDialog 派生：TQt3 里带父窗口的
   QDialog 一律是独立的顶层窗口，不会被父窗口带着显示、也不随父窗口布局——画布因此从来不出现
   （kpaint 打开后只有工具栏和状态栏，上机巡检的截图与窗口树实锤）。改回普通的子部件 */
class MainView : public QWidget
{
Q_OBJECT
public:
MainView(QWidget *parent=0, const char *name=0);

  inline QwViewport *getViewport() const;
  inline Canvas *getCanvas() const;
  inline SideBar * getSideBar() const;
  inline ColorBar *getDefaultColorBar() const;

private:

  // Child widgets
  View *view;
  QwViewport *v;
  Canvas *c;
  SideBar *side;
  ColorBar *dcb;

  // Layoutmanager
  QBoxLayout *lm;

};

QwViewport *
MainView::getViewport() const
{
  return v;
}

Canvas *
MainView::getCanvas() const
{
  return c;
}

SideBar *
MainView::getSideBar() const
{
  return side;
}

ColorBar *
MainView::getDefaultColorBar() const
{
  return dcb;
}

#endif // MAINVIEW_H
