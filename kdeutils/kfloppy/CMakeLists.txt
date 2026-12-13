#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# FIXME: at least use `uname -r`
#set(KERNEL_INCLUDE_DIR /usr/src/kernels/4.8.3-300.fc25.x86_64)

include_directories(
    ${KDE1_INCLUDE_DIR}
#    ${KERNEL_INCLUDE_DIR}/include
#    ${KERNEL_INCLUDE_DIR}/arch/x86/include/
)

set(KFLOPPY_SRCS
    main.cpp about.cpp floppy.cpp mount.c
)

set(KFLOPPY_MOC
    about.h floppy.h
)

TQT3_WRAP_CPP(KFLOPPY_MOC_FILES ${KFLOPPY_MOC})

add_executable(kfloppy1 ${KFLOPPY_SRCS} ${KFLOPPY_MOC_FILES})
target_link_libraries(kfloppy1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS kfloppy1 RUNTIME DESTINATION ${KDE1_BINDIR})

install(FILES KFloppy.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)



install_icon(kfloppy.xpm "${KDE1_ICONDIR}")
install_icon(kfloppylogo.xpm "${KDE1_DATADIR}/kfloppy")

install(FILES
    doc/kfloppy-1.html
    doc/kfloppy-2.html
    doc/kfloppy-3.html
    doc/kfloppy-4.html
    doc/kfloppy-5.html
    doc/kfloppy.html
    doc/kfloppy.nif
    doc/kfloppy.sgml
    doc/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kfloppy)

######################### Next target ########################

# kfloppy 运行期依赖的三个辅助程序(floppy.cpp 探测 kde_bindir 下可执行):
# kfdformat(格式化内核)/kmkdosfs(DOS 文件系统)——kmke2fs 无源码(外部 e2fsprogs)
set(KMKDOSFS_SRCS kmkdosfs.c)
add_executable(kmkdosfs ${KMKDOSFS_SRCS})
install(TARGETS kmkdosfs RUNTIME DESTINATION ${KDE1_BINDIR})

set(KFDFORMAT_SRCS kfdformat.c)
add_executable(kfdformat ${KFDFORMAT_SRCS})
install(TARGETS kfdformat RUNTIME DESTINATION ${KDE1_BINDIR})

######################## Next target ########################




# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdeutils/kfloppy → share/apps/kfloppy/pics（1 个）；kdeutils/kfloppy → share/icons/mini（1 个）；kdeutils/kfloppy → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdeutils/kfloppy（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdeutils/kfloppy/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    kfloppylogo.xpm
    DESTINATION ${KDE1_DATADIR}/kfloppy/pics)
#
install(FILES mini-kfloppy.xpm DESTINATION ${KDE1_MINIDIR} RENAME kfloppy.xpm)
#
install(FILES large-kfloppy.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kfloppy.xpm)
