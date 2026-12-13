#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(${KDE1_INCLUDE_DIR} ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
add_definitions(-Dlinux)
# [KDE1 Revival 2026] 1999 C 源用 tentative definition 共享全局（gcc10 前
# 默认 -fcommon）；现代 gcc 默认 -fno-common 会多重定义链接错误
add_compile_options(-fcommon)
find_package(KPathsea REQUIRED)

# squeeze 工具：把 psheader.txt 压成 C 数组 psheader.c（上游 BUILT_SOURCES）
add_executable(squeeze squeeze.c)
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/psheader.c
    COMMAND squeeze ${CMAKE_CURRENT_SOURCE_DIR}/psheader.txt ${CMAKE_CURRENT_BINARY_DIR}/psheader.c
    DEPENDS squeeze ${CMAKE_CURRENT_SOURCE_DIR}/psheader.txt VERBATIM)

set(kdvi_SRCS
    dviwin.cpp kdvi.cpp marklist.cpp prefs.cpp print.cpp
    printData.cpp printSetup.cpp printSetupData.cpp pushbutton.cpp
    scrbox.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/psheader.c dvi_draw.c dvi_init.c font-open.c gf.c new.c pk.c psgs.c
    special.c util.c vf.c
)
set(kdvi_MOC
    prefs.h printData.h scrbox.h kdvi.h printSetup.h print.h marklist.h
    dviwin.h pushbutton.h printSetupData.h
)
TQT3_WRAP_CPP(MOC_FILES ${kdvi_MOC})

add_executable(kdvi1 ${kdvi_SRCS} ${MOC_FILES})
target_link_libraries(kdvi1
    ${TQT3_LIBRARIES} ${X11_LIBRARIES} ${KPATHSEA_LIBRARY} m
    ${KDE1_KDECORE} ${KDE1_KDEUI} ${KDE1_KFILE} ${KDE1_KFM})

install(TARGETS kdvi1 RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kdvi.kdelnk DESTINATION ${KDE1_APPSDIR}/Graphics)
# [KDE1 Revival 2026] 图标位于 pix/ 子目录，install_icon 宏只扫当前目录——
# 显式安装三个尺寸变体（菜单/指示栏/大图标），kdelnk 的 Icon=kdvi.xpm 才有着落
install(FILES pix/kdvi.xpm DESTINATION ${KDE1_ICONDIR})
install(FILES pix/mini-kdvi.xpm DESTINATION ${KDE1_MINIDIR} RENAME kdvi.xpm)
install(FILES pix/large-kdvi.xpm DESTINATION ${KDE1_ICONDIR}/large/ RENAME kdvi.xpm)

# 帮助正文装到 share/doc/kde1/HTML/en/kdvi/：「帮助」菜单请求的是 kdvi/index.html
install(FILES
    doc/en/index.html
    DESTINATION ${KDE1_HTMLDIR}/en/kdvi )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdegraphics/kdvi/pix → share/apps/kdvi/toolbar（3 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdegraphics/kdvi（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdegraphics/kdvi/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    pix/forwpage.xpm
    pix/largetext.xpm
    pix/smalltext.xpm
    DESTINATION ${KDE1_DATADIR}/kdvi/toolbar)
