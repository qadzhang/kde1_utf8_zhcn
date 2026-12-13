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

set(KTOP_SRCS ktop.cpp MainMenu.cpp ProcessMenu.cpp TaskMan.cpp ProcListPage.cpp
    IconList.cpp ProcessList.cpp OSProcessList.cpp OSProcess.cpp
    PerfMonPage.cpp FancyPlotter.cpp MultiMeter.cpp SignalPlotter.cpp
    OSStatus.cpp ReniceDlg.cpp
)

set(KTOP_MOC ktop.h MainMenu.h ProcessMenu.h TaskMan.h ProcListPage.h
    ProcessList.h PerfMonPage.h FancyPlotter.h MultiMeter.h
    SignalPlotter.h ReniceDlg.h
)

TQT3_WRAP_CPP(MOC_FILES ${KTOP_MOC})

add_executable(ktop ${KTOP_SRCS} ${MOC_FILES})
target_link_libraries(ktop
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFM}
)

install(TARGETS ktop RUNTIME DESTINATION ${KDE1_BINDIR})

install(FILES ktop.kdelnk DESTINATION ${KDE1_APPSDIR}/System)

install_icon(ktop.xpm "${KDE1_ICONDIR}")

install(FILES
    doc/en/index.html
    doc/en/index-1.html
    doc/en/index-2.html
    doc/en/index-3.html
    doc/en/index-4.html
    doc/en/index-5.html
    doc/en/ProcessList.gif
    doc/en/ProcessTree.gif
    doc/en/Perfmeter.gif
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/ktop)

install(FILES
    pics/X.xpm
    pics/bash.xpm
    pics/bsh.xpm
    pics/c++.xpm
    pics/cc.xpm
    pics/console.xpm
    pics/csh.xpm
    pics/emacs.xpm
    pics/g++.xpm
    pics/gbd.xpm
    pics/gcc.xpm
    pics/gdb.xpm
    pics/init.xpm
    pics/kaudioserver.xpm
    pics/kbgndwm.xpm
    pics/kioslave.xpm
    pics/kpanel.xpm
    pics/krootwm.xpm
    pics/ksh.xpm
    pics/login.xpm
    pics/lpd.xpm
    pics/maudio.xpm
    pics/nxterm.xpm
    pics/sh.xpm
    pics/startkde.xpm
    pics/startx.xpm
    pics/tcsh.xpm
    pics/xconsole.xpm
    pics/xemacs.xpm
    pics/xinit.xpm
    pics/xload.xpm
    pics/xterm.xpm
    pics/xxgbd.xpm
    pics/xxgdb.xpm
    DESTINATION ${KDE1_DATADIR}/ktop/pics)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/ktop → share/icons/mini（1 个）；kdeutils/ktop → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/ktop（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/ktop/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES mini-ktop.xpm DESTINATION ${KDE1_MINIDIR} RENAME ktop.xpm)
#
install(FILES large-ktop.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME ktop.xpm)
