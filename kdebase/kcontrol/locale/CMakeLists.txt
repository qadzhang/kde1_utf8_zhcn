#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
add_subdirectory(pics)

include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(LOCALE_SRCS
main.cpp locale.cpp klangcombo.cpp
)

set(LOCALE_MOC
klocaleconfig.h klangcombo.h
)
TQT3_WRAP_CPP(MOC_FILES ${LOCALE_MOC})

add_executable(kcmlocale ${LOCALE_SRCS} ${MOC_FILES})
target_link_libraries(kcmlocale
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    )

install(TARGETS kcmlocale RUNTIME DESTINATION ${KDE1_BINDIR})

install(FILES kcmlocale.kdelnk DESTINATION ${KDE1_CONFDIR} RENAME kcmlocalerc)

install_icon(locale.xpm ${KDE1_ICONDIR})

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdebase/kcontrol/locale → share/icons/mini（1 个）；kdebase/kcontrol/locale → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdebase/kcontrol/locale（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdebase/kcontrol/locale/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES mini-locale.xpm DESTINATION ${KDE1_MINIDIR} RENAME locale.xpm)
#
install(FILES large-locale.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME locale.xpm)
