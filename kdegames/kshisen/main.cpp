/* Yo Emacs, this is -*- C++ -*-
 *******************************************************************
 *******************************************************************
 *
 *
 * KSHISEN
 *
 *
 *******************************************************************
 *
 * A japanese game similar to mahjongg
 *
 *******************************************************************
 *
 * created 1997 by Mario Weilguni <mweilguni@sime.com>
 *
 *******************************************************************
 *
 * This file is part of the KDE project "KSHISEN"
 *
 * KSHISEN is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * KSHISEN is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with KSHISEN; see the file COPYING.  If not, write to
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
#include "kapp.h"
#include "app.h"

QString PICDIR;

int main(int argc, char **argv) {
  KApplication a(argc, argv, "kshisen");  /* TQt3 迁移:CMake 可执行名带 1 后缀,catalog 名须显式传,否则找不到 kshisen.mo */

  PICDIR = a.kde_datadir() + "/kshisen/pics/";

  App *app = new App();
  app->resize(800, 500);
  app->show();
  a.setMainWidget(app);
  a.getConfig()->sync();
  int rc = a.exec();
  /* ┌─ What: 事件循环返回后删除主窗口
     │ Why  : 原代码从不删除 App（退出命令原先在槽里 delete this，那条路径已改掉，
     │         见 App::menuCallback 的「退出」分支）；由窗口管理器关闭主窗口的路径
     │         本来就不删除，对象在进程退出时遗落。现在两条路径都在这里析构
     │ Who  : kshisen 的 main()
     │ When : 事件循环结束之后、KApplication 析构之前
     │ Where: kshisen/main.cpp
     │ How  : delete app；此时不在任何槽的调用栈里，子对象随之上树析构 */
  delete app;
  return rc;
}
