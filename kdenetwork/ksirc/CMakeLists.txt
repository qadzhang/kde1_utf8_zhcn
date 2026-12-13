#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# ┌─ What : ksirc(IRC 客户端)全家桶的 CMake 构建定义——2026-08 翻译自 Makefile.am
# │  Why  : 迁移 CMake 时未跟进被上层注释,现补齐接入。ksirc 工程为
# │         「主程序 + 7 静态子库 + puke 动态库 + pws 密码件 + 独立 ksticker」;
# │         Makefile.am 亦编 ksircgetdate(yacc 产物,仓库已含 getdate.c)
# │  Who  : 上层 kdenetwork/CMakeLists.txt add_subdirectory(ksirc)
# │  When : cmake 配置期生成构建规则
# │  Where: kdenetwork/ksirc/CMakeLists.txt(样板:kmail/CMakeLists.txt)
# │  How  : ① 先建各静态库(kplunger/KSProgress/KSTicker/KSCutDialog/KSPrefs/
# │         KSColourPicker/KSOpenkSirc/pws)→ ② puke 为 SHARED(ksirc 运行期
# │         dlopen 需要)→ ③ 主程序与 ksticker 链全部;各 Q_OBJECT 头经
# │         TQT3_WRAP_CPP 生成 .moc,由源内显式 include 并入编译单元
# ────────────────────────────────────────────────────────────────────
include_directories(
    ${KDE1_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/kplunger
)
# 系统路径 /usr/kde1/lib 有 Qt1 时代同名旧库,优先链接仓库 staging 同源新库
find_library(KSIRC_KFILE kfile ${CMAKE_SOURCE_DIR}/../staging/usr/kde1/lib ${KDE1_LIBRARIES})

add_definitions(-Dlinux -DKSIRC_APP)

# ── 静态子库(当年 ./sub/lib*.a,等价 STATIC 库);
#    各库先声明 moc 需求(TQT3_WRAP_CPP),库源里的显式 include "*.moc" 才有产物 ──
TQT3_WRAP_CPP(KPLUNGER_MOC kplunger/kplunger.h)
add_library(kplunger STATIC kplunger/new.cpp ${KPLUNGER_MOC})

TQT3_WRAP_CPP(KSPROGRESS_MOC ${CMAKE_CURRENT_SOURCE_DIR}/KSProgress/ksprogress.h ${CMAKE_CURRENT_SOURCE_DIR}/KSProgress/ksprogressdata.h)
add_library(ksprogress STATIC
    KSProgress/ksprogress.cpp KSProgress/ksprogressdata.cpp ${KSPROGRESS_MOC})

TQT3_WRAP_CPP(KSTICKERLIB_MOC ${CMAKE_CURRENT_SOURCE_DIR}/KSTicker/ksticker.h ${CMAKE_CURRENT_SOURCE_DIR}/KSTicker/speeddialog.h ${CMAKE_CURRENT_SOURCE_DIR}/KSTicker/speeddialogData.h)
add_library(kstickerlib STATIC
    KSTicker/ksticker.cpp KSTicker/speeddialog.cpp KSTicker/speeddialogData.cpp ${KSTICKERLIB_MOC})

TQT3_WRAP_CPP(KSCUTDIALOG_MOC ${CMAKE_CURRENT_SOURCE_DIR}/KSCutDialog/KSCutDialog.h ${CMAKE_CURRENT_SOURCE_DIR}/KSCutDialog/KSCutDialogData.h ${CMAKE_CURRENT_SOURCE_DIR}/KSCutDialog/cutmle.h)
add_library(kscutdialog STATIC
    KSCutDialog/KSCutDialog.cpp KSCutDialog/KSCutDialogData.cpp KSCutDialog/cutmle.cpp ${KSCUTDIALOG_MOC})

TQT3_WRAP_CPP(KSPREFS_MOC
    ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/ksprefs.h ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/general.h ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/generalData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/startup.h ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/startupdata.h
    ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/serverchannel.h ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/serverchanneldata.h
    ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/UserMenuRef.h ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/UserMenuRefData.h
    ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/defaultfilters.h ${CMAKE_CURRENT_SOURCE_DIR}/KSPrefs/defaultfiltersdata.h)
add_library(ksprefs STATIC
    KSPrefs/ksprefs.cpp
    KSPrefs/general.cpp KSPrefs/generalData.cpp
    KSPrefs/startup.cpp KSPrefs/startupdata.cpp
    KSPrefs/serverchannel.cpp KSPrefs/serverchanneldata.cpp
    KSPrefs/UserMenuRef.cpp KSPrefs/UserMenuRefData.cpp
    KSPrefs/defaultfilters.cpp KSPrefs/defaultfiltersdata.cpp ${KSPREFS_MOC})

TQT3_WRAP_CPP(KSCOLOURPICKER_MOC ${CMAKE_CURRENT_SOURCE_DIR}/KSColourPicker/kscolourpicker.h ${CMAKE_CURRENT_SOURCE_DIR}/KSColourPicker/kscolourpickerData.h)
add_library(kscolourpicker STATIC
    KSColourPicker/kscolourpicker.cpp KSColourPicker/kscolourpickerData.cpp ${KSCOLOURPICKER_MOC})

TQT3_WRAP_CPP(KSOPENKSIRC_MOC
    ${CMAKE_CURRENT_SOURCE_DIR}/KSOpenkSirc/open_ksirc.h ${CMAKE_CURRENT_SOURCE_DIR}/KSOpenkSirc/open_ksircData.h ${CMAKE_CURRENT_SOURCE_DIR}/KSOpenkSirc/enter_combo.h)
add_library(ksopenksirc STATIC
    KSOpenkSirc/open_ksirc.cpp
    KSOpenkSirc/open_ksircData.cpp
    KSOpenkSirc/serverFileParser.cpp
    KSOpenkSirc/enter_combo.cpp ${KSOPENKSIRC_MOC})

TQT3_WRAP_CPP(PWS_MOC
    ${CMAKE_CURRENT_SOURCE_DIR}/pws-0.5/pws/pws.h ${CMAKE_CURRENT_SOURCE_DIR}/pws-0.5/pws/pwswidget.h ${CMAKE_CURRENT_SOURCE_DIR}/pws-0.5/pws/pages.h
    ${CMAKE_CURRENT_SOURCE_DIR}/pws-0.5/pws/addwizard.h ${CMAKE_CURRENT_SOURCE_DIR}/pws-0.5/pws/server.h)
add_library(pws STATIC
    pws-0.5/pws/pws.cpp
    pws-0.5/pws/pwswidget.cpp
    pws-0.5/pws/typelayout.cpp
    pws-0.5/pws/tlform.cpp
    pws-0.5/pws/tlwidget.cpp
    pws-0.5/pws/pages.cpp
    pws-0.5/pws/kfileio.cpp
    pws-0.5/pws/addwizard.cpp
    pws-0.5/pws/server.cpp ${PWS_MOC})

# ── puke 动态库(Makefile.am 的 libpuke.la;仅 5 个核心源,
#    其余 p*.cpp 为未完成的实验代码,当年亦不编)──
TQT3_WRAP_CPP(PUKE_MOC
    ${CMAKE_CURRENT_SOURCE_DIR}/puke/controller.h ${CMAKE_CURRENT_SOURCE_DIR}/puke/pwidget.h ${CMAKE_CURRENT_SOURCE_DIR}/puke/pobject.h ${CMAKE_CURRENT_SOURCE_DIR}/puke/playout.h)
add_library(puke SHARED
    puke/controller.cpp
    puke/pwidget.cpp
    puke/pobject.cpp
    puke/playout.cpp
    puke/kdynlib.cpp ${PUKE_MOC})
set_target_properties(puke PROPERTIES VERSION 0.1.0 SOVERSION 0)
# puke 反向引用主程序符号(objFinder 等,运行期经主程序 -rdynamic 导出解析),
# 豁免模块级 --no-undefined(追加在后,覆盖全局)
set_target_properties(puke PROPERTIES LINK_FLAGS "-Wl,--allow-shlib-undefined")
# [2026-11-30] kdynlib.cpp 按 HAVE_DLFCN_H 选实现：缺此宏时 KDynamicLibrary::loadLibrary 编译成
# 不做任何事的空桩（返回 0），perl 脚本的每个 PUKE_WIDGET_LOAD 都失败、部件永远建不出来
# （上游 autoconf 的 config.h 有此定义，迁移 CMake 时丢失）。Debian 12 的 glibc 2.36 把 dlopen
# 并入 libc，无需额外链接 -ldl。
target_compile_definitions(puke PRIVATE HAVE_DLFCN_H)
target_link_libraries(puke
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI})
install(TARGETS puke LIBRARY DESTINATION ${KDE1_LIBDIR})

# ── puke 部件插件（当年 Makefile.am 的 ksirclib_LTLIBRARIES → $(libdir)/ksirc/）──
# [2026-11-29] 迁移 CMake 时漏掉：PukeController::messageHandler 收到 PUKE_WIDGET_LOAD 时按
#   `$KDE_BINDIR/../lib/ksirc/lib<名字>.so` 用 KDynamicLibrary 动态加载并取其 createWidget
#   符号；没有这些库，perl 脚本（dcc_status.pm 等）创建任何部件都报 "Widget Create Failed!"。
#   每个 .cpp 自带 #include "<名>.moc"，头文件经 TQT3_WRAP_CPP 生成；基类 PWidget/PObject
#   的符号由进程内已加载的 libpuke 提供，故豁免模块级 --no-undefined。
#   plistbox/ppopmenu（及其派生 palistbox/ksirclistbox）原继承 PTableView（包装 port/ 的 Qt1
#   兼容类 TQtTableView），与 TQt3 的 TQListBox/TQPopupMenu 不构成协变返回——已改挂 PFrame
#   （见各头文件注释）；palistbox/ksirclistbox 引用主程序符号（objFinder 等），同样靠 -rdynamic 解析。
set(ksirc_puke_WIDGETS
    pframe plined pbutton ppushbt pprogress ptablevw plistbox plabel
    pmenudta ppopmenu palistbox ptabdialog ksirclistbox pkfiledialog pobjfinder)
foreach(_pw ${ksirc_puke_WIDGETS})
    TQT3_WRAP_CPP(${_pw}_MOC ${CMAKE_CURRENT_SOURCE_DIR}/puke/${_pw}.h)
    add_library(${_pw} MODULE puke/${_pw}.cpp ${${_pw}_MOC})
    set_target_properties(${_pw} PROPERTIES PREFIX "lib" LINK_FLAGS "-Wl,--allow-shlib-undefined")
    target_link_libraries(${_pw} ${TQT3_LIBRARIES} ${X11_LIBRARIES} ${KDE1_KDECORE} ${KDE1_KDEUI})
    install(TARGETS ${_pw} LIBRARY DESTINATION ${KDE1_LIBDIR}/ksirc)
endforeach()

# ── moc:全部 Q_OBJECT 头经 TQT3_WRAP_CPP 生成 .moc;
#    ${*_MOC} 保留在各目标源列表——CMake 不编译 .moc 后缀,此引用仅作
#    custom_command 的生成触发器;实际编译经各 cpp 的 #include "*.moc" 并入 ──
set(ksirc_MOC
    toplevel.h
    servercontroller.h
    ksircprocess.h
    iocontroller.h
    messageReceiver.h
    FilterRuleEditor.h
    FilterRuleEditorData.h
    KSircColour.h
    KSircColourData.h
    ahistlineedit.h
    alistbox.h
    dccDialog.h
    dccDialogData.h
    ioBroadcast.h
    ioDCC.h
    ioDiscard.h
    ioLAG.h
    ioNotify.h
    irclistbox.h
    irclistitem.h
    kpopupmenu.h
    objFinder.h
    open_top.h
    open_topData.h
    ssfeprompt.h
    ssfepromptdata.h
    KMDIMgr.h
    KMDIMgrBase.h
    welcomeWin.h
    welcomeWinData.h
)
TQT3_WRAP_CPP(MOC_FILES ${ksirc_MOC})

set(ksirc_SRCS
    toplevel.cpp
    ksirc.cpp
    irclistbox.cpp
    irclistitem.cpp
    alistbox.cpp
    ahistlineedit.cpp
    iocontroller.cpp
    open_top.cpp open_topData.cpp
    messageReceiver.cpp
    ioBroadcast.cpp
    ksircprocess.cpp
    servercontroller.cpp
    KSircColour.cpp KSircColourData.cpp
    FilterRuleEditor.cpp FilterRuleEditorData.cpp
    ioDiscard.cpp
    ioDCC.cpp dccDialog.cpp dccDialogData.cpp
    linelistitem.cpp
    ioLAG.cpp
    ioNotify.cpp
    ssfeprompt.cpp ssfepromptdata.cpp
    usercontrolmenu.cpp
    kspainter.cpp
    baserules.cpp
    estring.cpp
    chanparser.cpp
    objFinder.cpp
    KMDIMgr.cpp KMDIMgrBase.cpp
    displayMgr.cpp displayMgrMDI.cpp displayMgrSDI.cpp
    welcomeWin.cpp welcomeWinData.cpp
    kpopupmenu.cpp
    ${MOC_FILES})  # getdate.c 已移除:其自带 yacc 测试壳 main 与 ksirc 冲突,且 ksirc 未引用其函数

add_executable(ksirc ${ksirc_SRCS} ${MOC_FILES})
# puke 共享库反向引用主程序符号(objFinder 等),需导出动态符号表
# (当年 Makefile.am 的 -export-dynamic 等价物)
set_target_properties(ksirc PROPERTIES ENABLE_EXPORTS ON)
target_link_options(ksirc PRIVATE -rdynamic)
target_link_libraries(ksirc
    # 静态子库在前(其成员的未解析符号由后面的共享库满足;ld 单遍扫描)
    kplunger ksprogress kstickerlib kscutdialog ksprefs
    kscolourpicker ksopenksirc pws puke
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KSIRC_KFILE}
    ${KDE1_KFM}
    ${CMAKE_DL_LIBS}
)

install(TARGETS ksirc RUNTIME DESTINATION ${KDE1_BINDIR})

# ┌─ What : 安装 IRC 协议引擎 dsirc（perl 脚本，ksirc 的「服务端」进程）
# │  Why  : ksircprocess.cpp 以 `perl $KDE1_BINDIR/dsirc -8 -r -s <server>` 拉起子进程，
# │         Makefile.am 的 `bin_SCRIPTS = dsirc` 迁移 CMake 时漏掉——未安装则 perl 立即退出，
# │         ksirc 显示 "DSIRC IS DEAD"，任何服务器都连不上
# │  How  : install(PROGRAMS) 保留可执行位
# └─ [2026-11-29] KDE1 Revival 复核补齐
install(PROGRAMS dsirc DESTINATION ${KDE1_BINDIR})

# [2026-08-31] 运行时数据文件（对应 Makefile.am 的 misc_DATA →
# $(kde_datadir)/ksirc/）：relnotes（欢迎窗读取，缺失则报
# "Unable to open release notes file!!"）、ksirc.pl/filters.pl
# （IRC 功能脚本）、sirc.help.gz（帮助）
# [2026-11-29] 补 puke/ 下的 perl 脚本与模块（清单同上游 puke/Makefile.am 的 data_DATA，
#              同样装进 $(kde_datadir)/ksirc）：ksircprocess.cpp 启动时 /load puke.pl 与
#              dcc_status.pm，二者又 require 其余 *.pl/*.pm——缺任何一个都报
#              "*E* xxx: File not found" 并中止加载（puke 是 ksirc 的 perl-Qt 绑定：
#              servercontroller.cpp 起 PukeController 监听 unix socket，perl 脚本经它
#              在 ksirc 内创建 Qt 部件），此前整个清单漏装
set(ksirc_puke_DATA
    puke/commands-handler.pl puke/commands-perl.pl puke/convert_commands.pl
    puke/puke.pl puke/small.pl puke/test.pl puke/tester.pl
    puke/dcc_progress.pm puke/dcc_status.pm puke/ksirclistbox.pm puke/load_all.pm
    puke/palistbox.pm puke/pbase.pm puke/pboxlayout.pm puke/pbutton.pm puke/pframe.pm
    puke/pkfiledialog.pm puke/plabel.pm puke/plined.pm puke/plistbox.pm
    puke/pmenudta.pm puke/ppopmenu.pm puke/pprogress.pm puke/ppushbt.pm
    puke/ptabdialog.pm puke/ptablevw.pm puke/pwidget.pm puke/pobjfinder.pm)
install(FILES relnotes ksirc.pl filters.pl sirc.help.gz ${ksirc_puke_DATA}
    DESTINATION ${KDE1_DATADIR}/ksirc)

# [2026-11-29] K 菜单入口（上游 Makefile.am `apps_DATA = ksirc.kdelnk`，
#              appsdir = $(kde_appsdir)/Internet），迁移 CMake 时漏装
install(FILES ksirc.kdelnk DESTINATION ${KDE1_APPSDIR}/Internet)

# ── ksticker 独立跑马灯程序(当年 bin_PROGRAMS)──
TQT3_WRAP_CPP(KSTICKER_MOC ${CMAKE_CURRENT_SOURCE_DIR}/KSTicker/main.h)
add_executable(ksticker KSTicker/main.cpp KSTicker/kspainter.cpp ${KSTICKER_MOC})
target_link_libraries(ksticker
    kplunger kstickerlib
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI})
install(TARGETS ksticker RUNTIME DESTINATION ${KDE1_BINDIR})

# 帮助正文装到 share/doc/kde1/HTML/en/ksirc/：「帮助」菜单请求的是 ksirc/index.html
install(FILES
    doc/en/index.html
    doc/en/colours.html
    doc/en/filters.html
    doc/en/keys.html
    doc/en/ksirc.gif
    DESTINATION ${KDE1_HTMLDIR}/en/ksirc )

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdenetwork/ksirc/KSOpenkSirc → share/apps/ksirc（2 个）；kdenetwork/ksirc/img → share/apps/ksirc/icons（17 个）；kdenetwork/ksirc/pws-0.5/pws → share/icons/mini（1 个）；kdenetwork/ksirc/pws-0.5/pws/pics → share/apps/ksirc/pics（2 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdenetwork/ksirc（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdenetwork/ksirc/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    KSOpenkSirc/servers.ini
    KSOpenkSirc/servers.txt
    DESTINATION ${KDE1_DATADIR}/ksirc)
#
install(FILES
    img/arrow.gif
    img/blueball.gif
    img/bluepin.gif
    img/channel.xpm
    img/channels.xpm
    img/greenpin.gif
    img/info.gif
    img/info1.gif
    img/ksirc.gif
    img/ksirc_a.xpm
    img/ksirc_b.xpm
    img/ksirc_dock.xpm
    img/madsmiley.gif
    img/mini-run.gif
    img/server.xpm
    img/smiley.gif
    img/star.gif
    DESTINATION ${KDE1_DATADIR}/ksirc/icons)
#
install(FILES pws-0.5/pws/mini-pws.xpm DESTINATION ${KDE1_MINIDIR} RENAME pws.xpm)
#
install(FILES
    pws-0.5/pws/pics/pws_general.xpm
    pws-0.5/pws/pics/pws_www.xpm
    DESTINATION ${KDE1_DATADIR}/ksirc/pics)
