#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(${KDE1_INCLUDE_DIR})
add_definitions(-Dlinux)

set(kiconedit_SRCS
    utils.cpp main.cpp kiconedit.cpp kicongrid.cpp kiconcolors.cpp kcolorgrid.cpp
    kiconfilebase.cpp kiconfiledlg.cpp kiconcombiview.cpp kiconfileview.cpp kicondetaillist.cpp
    kicontools.cpp kicon.cpp kresize.cpp knew.cpp debug.cpp properties.cpp
    kiconeditslots.cpp kiconconfig.cpp kdropsite.cpp kdragsource.cpp
)
set(kiconedit_MOC
    kiconedit.h kicongrid.h kiconcolors.h kcolorgrid.h kiconfilebase.h
    kiconfiledlg.h kiconcombiview.h kiconfileview.h kicondetaillist.h
    kicontools.h kicon.h kresize.h knew.h properties.h kiconconfig.h
    kdropsite.h kdragsource.h main.h
)
TQT3_WRAP_CPP(MOC_FILES ${kiconedit_MOC})

add_executable(kiconedit1 ${kiconedit_SRCS} ${MOC_FILES})
target_link_libraries(kiconedit1
    ${TQT3_LIBRARIES} ${X11_LIBRARIES}
    ${KDE1_KDECORE} ${KDE1_KDEUI} ${KDE1_KFILE} ${KDE1_KFM} ${KDE1_KIMGIO})

install(TARGETS kiconedit1 RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kiconedit.kdelnk DESTINATION ${KDE1_APPSDIR}/Graphics)
install(FILES pics/kiconedit.xpm DESTINATION ${KDE1_ICONDIR})
install(FILES pics/mini/kiconedit.xpm DESTINATION ${KDE1_ICONDIR}/mini RENAME kiconedit.xpm)

# 帮助正文装到 share/doc/kde1/HTML/<语言>/kiconedit/（en 为英文原文，da 是上游自带的丹麦语译本）：
# 「帮助」菜单请求的是 kiconedit/index.html
install(FILES
    doc/en/index-1.html
    doc/en/index-2.html
    doc/en/index-3.html
    doc/en/index-4.html
    doc/en/index.html
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kiconedit )
install(FILES
    doc/da/index-1.html
    doc/da/index-2.html
    doc/da/index-3.html
    doc/da/index-4.html
    doc/da/index.html
    doc/da/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/da/kiconedit )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdegraphics/kiconedit/pics/icons → share/apps/kiconedit/pics（7 个）；kdegraphics/kiconedit/pics/large → share/icons/large（1 个）；kdegraphics/kiconedit/pics/toolbar → share/apps/kiconedit/toolbar（22 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdegraphics/kiconedit（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdegraphics/kiconedit/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    pics/icons/compressed.xpm
    pics/icons/folder.xpm
    pics/icons/mini-folder.xpm
    pics/icons/mini-package.xpm
    pics/icons/package.xpm
    pics/icons/source.xpm
    pics/icons/standard.xpm
    DESTINATION ${KDE1_DATADIR}/kiconedit/pics)
#
install(FILES
    pics/large/kiconedit.xpm
    DESTINATION ${KDE1_ICONDIR}/large)
#
install(FILES
    pics/toolbar/aim.xpm
    pics/toolbar/areaselect.xpm
    pics/toolbar/circle.xpm
    pics/toolbar/ellipse.xpm
    pics/toolbar/eraser.xpm
    pics/toolbar/fileclose.xpm
    pics/toolbar/filledcircle.xpm
    pics/toolbar/filledellipse.xpm
    pics/toolbar/filledrectangle.xpm
    pics/toolbar/flood.xpm
    pics/toolbar/grayscale.xpm
    pics/toolbar/grid.xpm
    pics/toolbar/kdepalette.xpm
    pics/toolbar/line.xpm
    pics/toolbar/newwin.xpm
    pics/toolbar/paintbrush.xpm
    pics/toolbar/pointer.xpm
    pics/toolbar/rectangle.xpm
    pics/toolbar/selectcircle.xpm
    pics/toolbar/selectrect.xpm
    pics/toolbar/spraycan.xpm
    pics/toolbar/transform.xpm
    DESTINATION ${KDE1_DATADIR}/kiconedit/toolbar)
