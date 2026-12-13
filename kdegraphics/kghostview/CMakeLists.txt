#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(${KDE1_INCLUDE_DIR})
add_definitions(-Dlinux)

set(kghostview_SRCS
    marklist.cpp copyright.cpp interpreter.cpp messages.cpp
    info.cpp print.cpp goto.cpp viewcontrol.cpp main.cpp kghostview.cpp
    kpswidget.cpp ps.c zoom.cpp
)
set(kghostview_MOC
    marklist.h copyright.h interpreter.h messages.h info.h print.h goto.h
    viewcontrol.h kghostview.h kpswidget.h zoom.h
)
TQT3_WRAP_CPP(MOC_FILES ${kghostview_MOC})

add_executable(kghostview1 ${kghostview_SRCS} ${MOC_FILES})
target_link_libraries(kghostview1
    ${TQT3_LIBRARIES} ${X11_LIBRARIES}
    ${KDE1_KDECORE} ${KDE1_KDEUI} ${KDE1_KFILE} ${KDE1_KFM})

install(TARGETS kghostview1 RUNTIME DESTINATION ${KDE1_BINDIR})
install_icon(kghostview.xpm "${KDE1_ICONDIR}")
install(FILES mini-kghostview.xpm DESTINATION ${KDE1_ICONDIR}/mini RENAME kghostview.xpm)
install(FILES kghostview.kdelnk DESTINATION ${KDE1_APPSDIR}/Graphics)

# 帮助正文装到 share/doc/kde1/HTML/en/kghostview/：「帮助」菜单请求的是 kghostview/index.html
install(FILES
    doc/en/index-1.html
    doc/en/index-2.html
    doc/en/index-3.html
    doc/en/index-4.html
    doc/en/index-5.html
    doc/en/index-6.html
    doc/en/index.html
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kghostview )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdegraphics/kghostview → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdegraphics/kghostview（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdegraphics/kghostview/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES large-kghostview.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kghostview.xpm)
