#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(knotes_SRCS
    knotes.cpp
    configdlg.cpp
    fontdlg.cpp
    mail.cpp
    alarm.cpp
    bwdatetime.cpp
    spin.cpp
    timer.cpp
    savealarm.cpp
    renamedlg.cpp
    docking.cpp
)

set(knotes_MOC
    alarm.h
    configdlg.h
    docking.h
    fontdlg.h
    knotes.h
    mail.h
    renamedlg.h
    spin.h
)

TQT3_WRAP_CPP(MOC_FILES ${knotes_MOC})

add_executable(knotes1 ${knotes_SRCS} ${MOC_FILES})
target_link_libraries(knotes1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFM}
)

install(TARGETS knotes1 RUNTIME DESTINATION ${KDE1_BINDIR})
install_icon(knotes.xpm "${KDE1_ICONDIR}")
# 停靠程序从 kde_icondir()/mini/knotes.xpm 载入小图标(docking.cpp:43),
# mini 图标须随装(改名去 mini- 前缀),否则启动即弹“无法载入 knotes.xpm”并退出
install(FILES mini-knotes.xpm DESTINATION ${KDE1_ICONDIR}/mini RENAME knotes.xpm)
install_icon(knoteslogo.xpm "${KDE1_DATADIR}/knotes")
install(FILES knotes.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

install(FILES
    docs/index.html
    docs/index-1.html
    docs/index-2.html
    docs/index-3.html
    docs/index-4.html
    docs/index-5.html
    docs/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/knotes)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/knotes → share/apps/knotes/pics（2 个）；kdeutils/knotes → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/knotes（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/knotes/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    knotesclose.xpm
    knoteslogo.xpm
    DESTINATION ${KDE1_DATADIR}/knotes/pics)
#
install(FILES large-knotes.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME knotes.xpm)
