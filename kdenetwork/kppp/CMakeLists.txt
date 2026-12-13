#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# ┌─ What : kppp(拨号网络工具)的 CMake 构建定义——2026-08 翻译自 Makefile.am
# │  Why  : 迁移 CMake 时未跟进被上层注释,现补齐接入(源清单/METASOURCES
# │         均取自 Makefile.am;当年安装含 setuid root 步骤,CMake 侧不做——
# │         现代系统拨号已由 NetworkManager 承担,kppp 作为历史功能保留)
# │  Who  : 上层 kdenetwork/CMakeLists.txt add_subdirectory(kppp)
# │  When : cmake 配置期生成构建规则
# │  Where: kdenetwork/kppp/CMakeLists.txt(样板:kbiff/CMakeLists.txt)
# │  How  : GUI 全家桶链接 kdeui+kfile;安装 bin/kdelnk
# ────────────────────────────────────────────────────────────────────
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(kppp_SRCS
    main.cpp
    accounts.cpp
    connect.cpp
    conwindow.cpp
    debug.cpp
    edit.cpp
    general.cpp
    iplined.cpp
    modem.cpp
    modemcmds.cpp
    pppdargs.cpp
    pppdata.cpp
    scriptedit.cpp
    pwentry.cpp
    modeminfo.cpp
    pppstatdlg.cpp
    pppstats.cpp
    miniterm.cpp
    accounting.cpp
    acctselect.cpp
    ruleset.cpp
    docking.cpp
    runtests.cpp
    loginterm.cpp
    ppplog.cpp
    log.cpp
    groupbox.cpp
    newwidget.cpp
    requester.cpp
    opener.cpp
    modemdb.cpp
)

set(kppp_MOC
    main.h
    accounting.h
    accounts.h
    acctselect.h
    connect.h
    conwindow.h
    debug.h
    docking.h
    edit.h
    general.h
    groupbox.h
    loginterm.h
    miniterm.h
    modem.h
    modemcmds.h
    modemdb.h
    modeminfo.h
    pppdargs.h
    pppstatdlg.h
    pwentry.h
    scriptedit.h
)

TQT3_WRAP_CPP(MOC_FILES ${kppp_MOC})

add_executable(kppp ${kppp_SRCS} ${MOC_FILES})
target_link_libraries(kppp
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    m
)

install(TARGETS kppp RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES Kppp.kdelnk DESTINATION ${KDE1_APPSDIR}/Internet)

# [KDE1 Revival 2026-08-31] 运行时资源随包安装（对应 1999 Makefile.am 的
# pixmaps/Rules 两个 SUBDIRS 安装规则，此前 CMake 化时遗漏——kppp 启动
# 即因加载 share/apps/kppp/pics/modemboth.xpm 失败弹"Could not load"错误框）：
# ① pixmaps → share/apps/kppp/pics（docking/pppstatdlg/acctselect 等按名加载）
# ② Rules 各国计费规则 → share/apps/kppp/Rules/<国家>（计费引擎按目录检索）
install(FILES
    pixmaps/Terminal.xpm pixmaps/back.xpm pixmaps/exit.xpm pixmaps/fileopen.xpm
    pixmaps/finish.xpm pixmaps/help.xpm pixmaps/kppplogo.xpm pixmaps/modemboth.xpm
    pixmaps/modemleft.xpm pixmaps/modemnone.xpm pixmaps/modemright.xpm pixmaps/phone.xpm
    pixmaps/start.xpm pixmaps/terminal_both.xpm pixmaps/terminal_left.xpm
    pixmaps/terminal_right.xpm pixmaps/dock_none.xpm pixmaps/dock_left.xpm
    pixmaps/dock_right.xpm pixmaps/dock_both.xpm pixmaps/exclamation.xpm
    DESTINATION ${KDE1_DATADIR}/kppp/pics)
file(GLOB_RECURSE KPPP_RULES "Rules/*")
foreach(rule ${KPPP_RULES})
    if(IS_DIRECTORY ${rule})
        install(DIRECTORY ${rule} DESTINATION ${KDE1_DATADIR}/kppp/Rules)
    endif()
endforeach()

# 帮助正文装到 share/doc/kde1/HTML/en/kppp/：「帮助」菜单请求的是 kppp/kppp.html（这个程序的首页不叫 index.html，
# KApplication::invokeHTMLHelp 在 index.html 不存在时改试 <程序>/<程序>.html）
install(FILES
    docs/en/kppp-1.html
    docs/en/kppp-2.html
    docs/en/kppp-3.html
    docs/en/kppp-4.html
    docs/en/kppp-5.html
    docs/en/kppp-6.html
    docs/en/kppp-7.html
    docs/en/kppp-8.html
    docs/en/kppp-9.html
    docs/en/kppp-10.html
    docs/en/kppp-11.html
    docs/en/kppp.html
    docs/en/hayes.html
    docs/en/BackGround.gif
    docs/en/costsgraphs.gif
    docs/en/next.gif
    docs/en/prev.gif
    docs/en/toc.gif
    docs/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kppp )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kppp 的各国电话费率规则（Rules/ 下逐国逐套餐的 .rst）与模板；kdenetwork/kppp/icons → share/icons/mini（1 个）；kdenetwork/kppp/icons → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdenetwork/kppp（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdenetwork/kppp/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES icons/mini-kppp.xpm DESTINATION ${KDE1_MINIDIR} RENAME kppp.xpm)
#
install(FILES icons/large-kppp.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kppp.xpm)
#

# 电话费率规则：伪代码：递归收出 Rules 下全部 .rst → 按它们在 Rules 里的相对子目录逐个装到
# share/apps/kppp/Rules/<子目录>（HongKong、SouthAfrika 两个源码目录名上游装成带下划线的名字）→ 模板单独装一条
file(GLOB_RECURSE _kppp_rules RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/Rules" "Rules/*.rst")
foreach(_rule ${_kppp_rules})
    get_filename_component(_dir "${_rule}" DIRECTORY)
    string(REPLACE "HongKong" "Hong_Kong" _dir "${_dir}")
    string(REPLACE "SouthAfrika" "South_Afrika" _dir "${_dir}")
    install(FILES "Rules/${_rule}" DESTINATION "${KDE1_DATADIR}/kppp/Rules/${_dir}")
endforeach()
install(FILES Rules/TEMPLATE DESTINATION ${KDE1_DATADIR}/kppp/Rules)
