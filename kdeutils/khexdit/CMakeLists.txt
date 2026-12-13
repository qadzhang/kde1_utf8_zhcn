#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
)

set(KHEXDIT_SRCS
    hexdata.cpp
    hexfile.cpp
    hexwidget.cpp
)

set(KHEXDIT_MOC
    hexdata.h
    hexfile.h
    hexwidget.h
)

TQT3_WRAP_CPP(MOC_FILES ${KHEXDIT_MOC})

add_executable(khexdit ${KHEXDIT_SRCS} ${MOC_FILES})
target_link_libraries(khexdit
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFM}
    ${KDE1_KFILE}
)

install(TARGETS khexdit RUNTIME DESTINATION ${KDE1_BINDIR})

install(FILES khexdit.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

install_icon(khexdit.xpm "${KDE1_ICONDIR}")

install(FILES doc/en/index.html DESTINATION ${KDE1_HTMLDIR}/en/khexdit)
install(FILES doc/it/index.html DESTINATION ${KDE1_HTMLDIR}/it/khexdit)
install(FILES doc/no/index.html DESTINATION ${KDE1_HTMLDIR}/no/khexdit)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/khexdit → share/icons/mini（1 个）；kdeutils/khexdit → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/khexdit（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/khexdit/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES mini-khexdit.xpm DESTINATION ${KDE1_MINIDIR} RENAME khexdit.xpm)
#
install(FILES large-khexdit.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME khexdit.xpm)
