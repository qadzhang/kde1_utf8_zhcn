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

set(klipper_SRCS
    main.cpp toplevel.cpp
)

set(klipper_MOC
    toplevel.h
)

TQT3_WRAP_CPP(MOC_FILES ${klipper_MOC})

add_executable(klipper1 ${klipper_SRCS} ${MOC_FILES})
target_link_libraries(klipper1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS klipper1 RUNTIME DESTINATION ${KDE1_BINDIR})
install_icon(klipper.xpm "${KDE1_ICONDIR}")
install(FILES klipper.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/klipper → share/icons/mini（1 个）；kdeutils/klipper → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/klipper（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/klipper/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    klipper.xpm
    DESTINATION ${KDE1_MINIDIR})
#
install(FILES large-klipper.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME klipper.xpm)
