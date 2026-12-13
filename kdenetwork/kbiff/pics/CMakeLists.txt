#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
install_icon(delete.xpm)
install_icon(mailbox.xpm)
install_icon(newmail.xpm)
install_icon(noconn.xpm)
install_icon(nomail.xpm)
install_icon(oldmail.xpm)
install_icon(playsound.xpm)


# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdenetwork/kbiff/pics → share/apps/kbiff/pics（11 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdenetwork/kbiff/pics（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdenetwork/kbiff/pics/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    delete.xpm
    mailbox.xpm
    mini-newmail.xpm
    mini-noconn.xpm
    mini-nomail.xpm
    mini-oldmail.xpm
    newmail.xpm
    noconn.xpm
    nomail.xpm
    oldmail.xpm
    playsound.xpm
    DESTINATION ${KDE1_DATADIR}/kbiff/pics)
