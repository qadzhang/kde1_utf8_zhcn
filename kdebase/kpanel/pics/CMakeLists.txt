#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
install_icon(exit.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(go.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(key.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(window_list.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(shared.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(personal.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(pers_applnk.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(kfm_home.xpm "${KDE1_DATADIR}/kpanel/pics")
install_icon(kdisknav.xpm "${KDE1_DATADIR}/kpanel/pics")


# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdebase/kpanel/pics → share/apps/kpanel/pics/large（5 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdebase/kpanel/pics（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdebase/kpanel/pics/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES large-go.xpm DESTINATION ${KDE1_DATADIR}/kpanel/pics/large RENAME go.xpm)
install(FILES large-kdisknav.xpm DESTINATION ${KDE1_DATADIR}/kpanel/pics/large RENAME kdisknav.xpm)
install(FILES large-kfm_home.xpm DESTINATION ${KDE1_DATADIR}/kpanel/pics/large RENAME kfm_home.xpm)
install(FILES large-pers_applnk.xpm DESTINATION ${KDE1_DATADIR}/kpanel/pics/large RENAME pers_applnk.xpm)
install(FILES large-window_list.xpm DESTINATION ${KDE1_DATADIR}/kpanel/pics/large RENAME window_list.xpm)
