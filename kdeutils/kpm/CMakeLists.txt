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

set(kpmdocked_SRCS
    docked.C
    )

set(kpm_SRCS
    dialogs.C
    infobar.C
    pstable.C
    svec.C
    wchan.C
    fieldsel.C
    prefs.C
    qps.C
    ttystr.C
    details.C
    htable.C
    proc.C
    scheddlg.C
    uidstr.C
    moc.C
    buttongroup.C
)

set(kpm_MOC
    details.h
    dialogs.h
    fieldsel.h
    htable.h
    infobar.h
    prefs.h
    pstable.h
    qps.h
    scheddlg.h
)

set(kpm_DOC
    docs/en/kpm.html
    docs/en/kpm-1.html
    docs/en/kpm-2.html
    docs/en/kpm-3.html
    docs/en/kpm-4.html
    docs/en/logotp3.gif
)

TQT3_WRAP_CPP(MOC_FILES ${kpm_MOC})
TQT3_WRAP_CPP(DOCKED_MOC_FILES docked.h)

add_executable(kpmdocked ${kpmdocked_SRCS} ${DOCKED_MOC_FILES})

add_executable(kpm ${kpm_SRCS} ${MOC_FILES})
target_link_libraries(kpm
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)
target_link_libraries(kpmdocked
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS kpm RUNTIME DESTINATION ${KDE1_BINDIR})
install_icon(icons/kpm.xpm "${KDE1_ICONDIR}")
install(FILES kpm.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)

install(FILES ${kpm_DOC} DESTINATION ${KDE1_HTMLDIR}/en/kpm)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/kpm/icons → share/icons/mini（1 个）；kdeutils/kpm/icons → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/kpm（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/kpm/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES icons/mini-kpm.xpm DESTINATION ${KDE1_MINIDIR} RENAME kpm.xpm)
#
install(FILES icons/large-kpm.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kpm.xpm)
