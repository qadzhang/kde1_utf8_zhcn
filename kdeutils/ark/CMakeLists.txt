#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# ┌─ What : ark(归档管理器)的 CMake 构建定义——2026-08 从 Makefile.am 翻译而来
# │  Why  : kdeutils 迁移 CMake 时本应用未跟进而被上层注释,现补齐接入,
# │         使 ark 随构建产出并进入 staging/deb 交付(源清单取自 Makefile.am)
# │  Who  : 上层 kdeutils/CMakeLists.txt add_subdirectory(ark)
# │  When : cmake 配置期生成构建规则
# │  Where: kdeutils/ark/CMakeLists.txt(样板:kjots/CMakeLists.txt)
# │  How  : SRCS 照 Makefile.am 的 ark_SOURCES;MOC 为 METASOURCES 对应四头;
# │         安装 bin/图标/kdelnk/HTML 文档(doc/ 子树 HTML 文件逐项列出)
# ────────────────────────────────────────────────────────────────────
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(ark_SRCS
    main.cc
    arkwidget.cc
    arch.cc
    tar.cc
    zip.cc
    lha.cc
    ar.cc
    adddlg.cc
    extractdlg.cc
    arkprocess.cc
    karchive.cc
    text.c
)

# [2026-12] ArkProcess 加了 Q_OBJECT（接收 processExited 的槽），arkprocess.h 交 moc 处理
set(ark_MOC
    arkwidget.h
    arch.h
    adddlg.h
    extractdlg.h
    arkprocess.h
)

TQT3_WRAP_CPP(MOC_FILES ${ark_MOC})

add_executable(ark ${ark_SRCS} ${MOC_FILES})
target_link_libraries(ark
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    ${KDE1_KFM}
)

install(TARGETS ark RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES ark.xpm DESTINATION ${KDE1_ICONDIR})
install(FILES mini-ark.xpm DESTINATION ${KDE1_ICONDIR}/mini)
install(FILES ark.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)


# 帮助正文装到 share/doc/kde1/HTML/en/ark/：「帮助」菜单请求的是 ark/index.html
install(FILES
    doc/en/index-1.html
    doc/en/index-2.html
    doc/en/index-3.html
    doc/en/index-4.html
    doc/en/index.html
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/ark )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/ark → share/icons/mini（1 个）；kdeutils/ark → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/ark（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/ark/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES mini-ark.xpm DESTINATION ${KDE1_MINIDIR} RENAME ark.xpm)
#
install(FILES large-ark.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME ark.xpm)
