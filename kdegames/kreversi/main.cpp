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
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "misc.h"
#include <kapp.h>
#include "app.h"

QString PICDIR;

int main(int argc, char **argv) {
  KApplication a(argc, argv, "kreversi");

  // locate the picture directory
  PICDIR = KApplication::kde_datadir();
  PICDIR.append("/kreversi/pics/");

  App *app = new App;

  app->show();
  a.setMainWidget(app);
  a.setTopWidget(app);

  // ┌─ What : 事件循环返回后再删除主窗口
  // │  Why  : 主窗口不再在菜单槽里 delete this（见 App::processEvent 的 ID_FQUIT），改由这里统一释放，
  // │         此时没有任何信号发射或电脑搜索还压在这个对象的调用栈上。
  // │  Who  : main()；配合 App::processEvent 的退出分支
  // │  When : exec() 返回之后、main 返回之前
  // │  Where: kreversi 的 main()
  // │  How  : 伪代码——取 exec() 的返回码 → delete app（子部件随 TQObject 父子关系一并释放）→ 返回
  int res = a.exec();
  delete app;
  return res;
}
