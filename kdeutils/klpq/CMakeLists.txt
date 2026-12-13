#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# ┌─ What : klpq(打印队列查看器)的 CMake 构建定义——2026-08 翻译自 Makefile.am
# │  Why  : 迁移 CMake 时未跟进被上层注释,现补齐接入(源清单取自
# │         Makefile.am 的 klpq_SOURCES;该应用用 -ktranslate 提取翻译)
# │  Who  : 上层 kdeutils/CMakeLists.txt add_subdirectory(klpq)
# │  When : cmake 配置期生成构建规则
# │  Where: kdeutils/klpq/CMakeLists.txt(样板:kjots/CMakeLists.txt)
# │  How  : 链接 kdecore/kdeui/kfile;安装 bin/图标/kdelnk
# ────────────────────────────────────────────────────────────────────
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(klpq_SRCS
    main.cpp
    klpq.cpp
    ConfAutoUpdate.cpp
    ConfAutoUpdateData.cpp
    krowtable.cpp
    kheader.cpp
    queueview.cpp
    klpqspooler.cpp
    FirstStart.cpp
    FirstStartData.cpp
    SpoolerConfig.cpp
    SpoolerConfigData.cpp
)

set(klpq_MOC
    klpq.h
    ConfAutoUpdate.h
    krowtable.h
    kheader.h
    queueview.h
    FirstStart.h
    FirstStartData.h
    SpoolerConfig.h
    SpoolerConfigData.h
)

TQT3_WRAP_CPP(MOC_FILES ${klpq_MOC})

add_executable(klpq1 ${klpq_SRCS} ${MOC_FILES})
target_link_libraries(klpq1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    ${KDE1_KFM}
)

install(TARGETS klpq1 RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES klpq.xpm DESTINATION ${KDE1_ICONDIR})
install(FILES mini-klpq.xpm DESTINATION ${KDE1_ICONDIR}/mini)
install(FILES KLpq.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

# 帮助正文装到 share/doc/kde1/HTML/en/klpq/：「帮助」菜单请求的是 klpq/index.html
install(FILES
    doc/en/index-1.html
    doc/en/index-2.html
    doc/en/index-3.html
    doc/en/index-4.html
    doc/en/index-5.html
    doc/en/index-6.html
    doc/en/index-7.html
    doc/en/index.html
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/klpq )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/klpq → share/icons/mini（1 个）；kdeutils/klpq → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/klpq（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/klpq/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES mini-klpq.xpm DESTINATION ${KDE1_MINIDIR} RENAME klpq.xpm)
#
install(FILES large-klpq.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME klpq.xpm)
