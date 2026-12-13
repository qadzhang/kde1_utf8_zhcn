#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
)

set(KCALC_SRCS
    kcalc.cpp kcalc_core.cpp configdlg.cpp fontdlg.cpp dlabel.cpp stats.cpp
)

set(KCALC_MOC
    kcalc.h configdlg.h fontdlg.h dlabel.h
)

TQT3_WRAP_CPP(MOC_FILES ${KCALC_MOC})

add_executable(kcalc1 ${KCALC_SRCS} ${MOC_FILES})
target_link_libraries(kcalc1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS kcalc1 RUNTIME DESTINATION ${KDE1_BINDIR})

install(FILES kcalc.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

install_icon(kcalc.xpm "${KDE1_ICONDIR}")
install_icon(kcalclogo.xpm "${KDE1_DATADIR}/kcalc")

install(FILES
    doc/index-1.html
    doc/index-2.html
    doc/index-3.html
    doc/index-4.html
    doc/index-5.html
    doc/index-6.html
    doc/index-7.html
    doc/index-8.html
    doc/index-9.html
    doc/index.html
    doc/logotp3.gif
    doc/kcalc_on_Aix.txt
    doc/kcalc_on_OSF.txt
    DESTINATION ${KDE1_HTMLDIR}/en/kcalc)

install(FILES
    doc/de/index-1.html
    doc/de/index-2.html
    doc/de/index-3.html
    doc/de/index-4.html
    doc/de/index-5.html
    doc/de/index-6.html
    doc/de/index-7.html
    doc/de/index-8.html
    doc/de/index-9.html
    doc/de/index.html
    doc/de/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/de/kcalc)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/kcalc → share/apps/kcalc/pics（1 个）；kdeutils/kcalc → share/icons/mini（1 个）；kdeutils/kcalc → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/kcalc（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/kcalc/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    kcalclogo.xpm
    DESTINATION ${KDE1_DATADIR}/kcalc/pics)
#
install(FILES mini-kcalc.xpm DESTINATION ${KDE1_MINIDIR} RENAME kcalc.xpm)
#
install(FILES large-kcalc.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kcalc.xpm)
