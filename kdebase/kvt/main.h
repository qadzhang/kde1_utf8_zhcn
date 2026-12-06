//
// kvt. Part of the KDE project.
//
// Copyright (C) 1996 Matthias Ettrich
//
// (C) 1999 Leon Widdershoven

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef MAIN_H
#define MAIN_H

#include <qwidget.h>
#include <qmenubar.h>
#include <qlabel.h>
#include <qpushbt.h>
#include <qfiledlg.h>
#include <qscrbar.h>
#include <qwindefs.h>
#include <qframe.h>
#include <qpixmap.h>
#include <qcombo.h>
#include <qstrlist.h>
#include <kmenubar.h>
#include <klocale.h>

enum KvtScrollbar{kvt_right, kvt_left};
enum KvtSize{kvt_normal, kvt_tiny, kvt_small, kvt_medium, kvt_large, kvt_huge};
typedef struct {
  char *text;
  int x, y;
} Kvt_Dimen;

class kVt : public QWidget
{
    Q_OBJECT

public:
    kVt( KConfig* sessionconfig, const QStrList& args,
	 QWidget *parent=0, const char *name=0 );
   ~kVt();

  // public because this need to be set from old rxvt-C-code
    QScrollBar* scrollbar;
  void ResizeToVtWindow();
  /* [KDE1 Revival 2026] 恢复会话时是否按保存的几何摆好了窗口；为假时 main() 按缺省尺寸重设 */
  bool restoredGeometry() const { return restored_geometry; }
  void setMenubar(bool);
  void setScrollbar(bool);
  void ResizeToDimen(int width, int height);
  void do_some_stuff(KConfig* kvtconfig);//temporary (Matthias)
  void saveOptions(KConfig*);

public slots:
  void select_foreground_color();
  void select_background_color();
  void application_signal();
  /* [KDE1 Revival 2026] pty 可写：把 send_string 因 EAGAIN 排队的剩余字节续发出去（command.c kvt_flush_pending） */
  void pty_writable();
  void options_menu_activated( int );
  void scrollbar_menu_activated( int );
  void size_menu_activated( int );
  void dimen_menu_activated(int);
  void color_menu_activated( int );
  void file_menu_activated(int);
  void scrolling(int);
  void onDrop( KDNDDropZone* _zone );

  void menubarMoved();
  void quit();

  void saveYourself();
  void toggleHotkeys();
  void shutDown();

  void clipboard_changed();

  /* [KDE1 Revival 2026] 编辑菜单 / 右键菜单的复制、粘贴（快捷键在 command.c 的 lookup_key） */
  void editCopy();
  void editPaste();

protected:
    void    resizeEvent( QResizeEvent * );
    bool eventFilter( QObject *, QEvent * );
	void styleChange( GUIStyle );
    /* [KDE1 Revival 2026] XIM 输入法提交事件：kvt 是自绘终端（不经
       TQt3 文本部件），TQt3 把 fcitx5/fcitx 的 XIM 提交文本经 IMEnd
       送达焦点部件——在此把提交串按 UTF-8 字节写入 pty，实现终端
       中文键入（验收目标 8：任何文本交互处感知不到单字节时代） */
    void    imEndEvent( TQIMEvent * );

private:

  void doGeometry();
  KMenuBar *menubar;
  QFrame *frame;
  QPopupMenu *m_file;
  QPopupMenu *m_edit;		/* [KDE1 Revival 2026] 编辑：复制 / 粘贴 */
  QPopupMenu *m_context;	/* [KDE1 Revival 2026] 右键菜单：复制 / 粘贴 / 选项 ▸ */
  QPopupMenu *colors;
  QPopupMenu *m_options;
  QPopupMenu *m_scrollbar;
  QPopupMenu *m_size;
  QPopupMenu *m_dimen;
  QPopupMenu *m_color;
  QPopupMenu *m_help;
  QWidget *rxvt;
  // weird flags
  bool setting_to_vt_window;
  bool keyboard_secured;
  bool enableHotkeys;
  bool restored_geometry;		/* [KDE1 Revival 2026] 见 restoredGeometry() */
  
  // options
  
  KConfig* kvtconfig;
  QStrList kvtarguments;

  QString fg_string;
  QString bg_string;
  bool menubar_visible;
  bool scrollbar_visible;
  KvtScrollbar kvt_scrollbar;
  KvtSize kvt_size;
  KDNDDropZone    *dropZone;
};

class OptionDialog : public QDialog {
  Q_OBJECT
public:
  QComboBox *colormode;
  QLineEdit *chars;
  QComboBox *backspace;
  QComboBox *keyset;

  OptionDialog(QWidget *parent, const char *name );

public slots:
  void update_bs(int);
  
private:
};


#endif // MAIN_H
