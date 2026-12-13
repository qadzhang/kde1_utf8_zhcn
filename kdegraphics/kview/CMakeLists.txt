#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(${KDE1_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/layout)
add_definitions(-Dlinux)

# layout 静态库（baglayout/bagconst）
set(layout_SRCS layout/bagconst.cpp layout/baglayout.cpp layout/typolayout.cpp)
# [KDE1 Revival 2026] 传绝对路径：TQT3_WRAP_CPP 的 -p 前缀按头自身目录
# 解析 include（相对名会把前缀错指到 kview/ 顶层）
set(layout_MOC \${CMAKE_CURRENT_SOURCE_DIR}/layout/baglayout.h \${CMAKE_CURRENT_SOURCE_DIR}/layout/typolayout.h)
TQT3_WRAP_CPP(layout_MOC_FILES ${layout_MOC})
add_library(kviewlayout STATIC ${layout_SRCS} ${layout_MOC_FILES})

set(kview_SRCS
    canvas.cpp kview.cpp main.cpp viewer.cpp
    filter.cpp filtlist.cpp colour.cpp filtmenu.cpp ilistdlg.cpp
    numdlg.cpp kcproc.cpp khelpidx.cpp prefdlg.cpp kaccelmenuwatch.cpp
)
set(kview_MOC
    canvas.h kview.h viewer.h filter.h filtlist.h colour.h filtmenu.h
    ilistdlg.h numdlg.h kcproc.h khelpidx.h prefdlg.h kaccelmenuwatch.h
)
TQT3_WRAP_CPP(MOC_FILES ${kview_MOC})

add_executable(kview1 ${kview_SRCS} ${MOC_FILES})
target_link_libraries(kview1 kviewlayout
    ${TQT3_LIBRARIES} ${KDE1_KFM} ${X11_LIBRARIES}
    ${KDE1_KDECORE} ${KDE1_KDEUI} ${KDE1_KFILE} ${KDE1_KIMGIO})

install(TARGETS kview1 RUNTIME DESTINATION ${KDE1_BINDIR})
install_icon(kview.xpm "${KDE1_ICONDIR}")
install(FILES mini-kview.xpm DESTINATION ${KDE1_ICONDIR}/mini RENAME kview.xpm)
install(FILES kview.kdelnk DESTINATION ${KDE1_APPSDIR}/Graphics)

# 帮助正文装到 share/doc/kde1/HTML/en/kview/：「帮助」菜单请求的是 kview/kview.html
install(FILES
    doc/en/kview-1.html
    doc/en/kview-2.html
    doc/en/kview-3.html
    doc/en/kview-4.html
    doc/en/kview-5.html
    doc/en/kview.html
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kview )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdegraphics/kview → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdegraphics/kview（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdegraphics/kview/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES large-kview.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kview.xpm)
