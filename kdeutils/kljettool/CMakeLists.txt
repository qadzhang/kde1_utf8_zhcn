#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# ┌─ What : kljettool(HP LaserJet 打印机工具)的 CMake 构建定义——2026-08 翻译自 Makefile.am
# │  Why  : 迁移 CMake 时未跟进被上层注释,现补齐接入(源清单取自 Makefile.am;
# │         其 LIB_KDECORE-only 链接在 CMake 侧对应 kdecore+kdeui+kfile 全家桶)
# │  Who  : 上层 kdeutils/CMakeLists.txt add_subdirectory(kljettool)
# │  When : cmake 配置期生成构建规则
# │  Where: kdeutils/kljettool/CMakeLists.txt(样板:kjots/CMakeLists.txt)
# │  How  : SRCS/MOC 照 Makefile.am;docs 子树为纯 HTML 文档不再挂载
# ────────────────────────────────────────────────────────────────────
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(kljettool_SRCS
    main.cpp
    Paper.cpp
    PaperData.cpp
    Fonts.cpp
    FontsData.cpp
    Printer.cpp
    PrinterData.cpp
    Misc.cpp
    MiscData.cpp
    Data.cpp
    about.cpp
)

set(kljettool_MOC
    main.h
    Paper.h
    PaperData.h
    Fonts.h
    FontsData.h
    Printer.h
    PrinterData.h
    Misc.h
    MiscData.h
    Data.h
    about.h
)

TQT3_WRAP_CPP(MOC_FILES ${kljettool_MOC})

add_executable(kljettool ${kljettool_SRCS} ${MOC_FILES})
target_link_libraries(kljettool
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    m
)

install(TARGETS kljettool RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kljettool.xpm DESTINATION ${KDE1_ICONDIR})
install(FILES mini-kljettool.xpm DESTINATION ${KDE1_ICONDIR}/mini)
install(FILES KLJetTool.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/kljettool → share/icons（1 个）；kdeutils/kljettool → share/icons/mini（1 个）；kdeutils/kljettool → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/kljettool（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/kljettool/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    kljetlogo.xpm
    DESTINATION ${KDE1_ICONDIR})
#
install(FILES mini-kljettool.xpm DESTINATION ${KDE1_MINIDIR} RENAME kljettool.xpm)
#
install(FILES large-kljettool.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kljettool.xpm)
