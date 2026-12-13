#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# ┌─ What : karm(计时任务管理器)的 CMake 构建定义——2026-08 翻译自 Makefile.am
# │  Why  : 迁移 CMake 时未跟进被上层注释,现补齐接入(源清单取自
# │         Makefile.am 的 karm_SOURCES;AUTOMOC 时代全部含 Q_OBJECT 的头入 MOC)
# │  Who  : 上层 kdeutils/CMakeLists.txt add_subdirectory(karm)
# │  When : cmake 配置期生成构建规则
# │  Where: kdeutils/karm/CMakeLists.txt(样板:kjots/CMakeLists.txt)
# │  How  : 链接 kdecore/kdeui/kfile;安装 bin/图标/support 下的 kdelnk
# ────────────────────────────────────────────────────────────────────
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(karm_SRCS
    main.cpp
    karm.cpp
    task.cpp
    top.cpp
    adddata.cpp
    adddlg.cpp
    kaccelmenuwatch.cpp
)

set(karm_MOC
    karm.h
    task.h
    top.h
    adddata.h
    adddlg.h
    kaccelmenuwatch.h
)

TQT3_WRAP_CPP(MOC_FILES ${karm_MOC})

add_executable(karm1 ${karm_SRCS} ${MOC_FILES})
target_link_libraries(karm1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
)

install(TARGETS karm1 RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES karm.xpm DESTINATION ${KDE1_ICONDIR})
install(FILES mini-karm.xpm DESTINATION ${KDE1_ICONDIR}/mini)
install(FILES support/KArm.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/karm → share/icons/mini（1 个）；kdeutils/karm → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/karm（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/karm/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES mini-karm.xpm DESTINATION ${KDE1_MINIDIR} RENAME karm.xpm)
#
install(FILES large-karm.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME karm.xpm)
