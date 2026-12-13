#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
#add_subdirectory(icons)
#add_subdirectory(pics)

include_directories (
    ${KDE1_INCLUDE_DIR}
)

set(KPAT_SRCS main.cpp patience.cpp rnd.cpp cardmaps.cpp
    computation.cpp klondike.cpp grandf.cpp ten.cpp
    basiccard.cpp card.cpp napoleon.cpp idiot.cpp
    microsol.cpp pwidget.cpp freecell.cpp mod3.cpp)

set(KPAT_MOC patience.h computation.h klondike.h
    grandf.h basiccard.h card.h mod3.h
    ten.h napoleon.h idiot.h freecell.h
    microsol.h pwidget.h cardmaps.h)

TQT3_WRAP_CPP(MOC_FILES ${KPAT_MOC})

add_executable(kpat1 ${KPAT_SRCS} ${MOC_FILES})
target_link_libraries(kpat1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

# If you want to list 52 cards individually, go ahead
# Why thank you.
install(FILES
    pics/1.bmp pics/2.bmp pics/3.bmp pics/4.bmp pics/5.bmp pics/6.bmp
    pics/7.bmp pics/8.bmp pics/9.bmp pics/10.bmp pics/11.bmp pics/12.bmp
    pics/13.bmp pics/14.bmp pics/15.bmp pics/16.bmp pics/17.bmp pics/18.bmp
    pics/19.bmp pics/20.bmp pics/21.bmp pics/22.bmp pics/23.bmp pics/24.bmp
    pics/25.bmp pics/26.bmp pics/27.bmp pics/28.bmp pics/29.bmp pics/30.bmp
    pics/31.bmp pics/32.bmp pics/33.bmp pics/34.bmp pics/35.bmp pics/36.bmp
    pics/37.bmp pics/38.bmp pics/39.bmp pics/40.bmp pics/41.bmp pics/42.bmp
    pics/43.bmp pics/44.bmp pics/45.bmp pics/46.bmp pics/47.bmp pics/48.bmp
    pics/49.bmp pics/50.bmp pics/51.bmp pics/52.bmp
    pics/back1.bmp
    pics/back2.bmp
    pics/back3.bmp
        DESTINATION "${KDE1_DATADIR}/kpat/pics")

install(FILES
    index.html index-1.html index-2.html logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kpat
)

install(TARGETS kpat1 RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kpat.kdelnk DESTINATION ${KDE1_APPSDIR}/Games)
install_icon(icons/kpat.xpm)

install(FILES icons/kpat-lq.xpm DESTINATION ${KDE1_ICONDIR})

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdegames/kpat/icons → share/icons/mini（1 个）；kdegames/kpat/icons → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdegames/kpat（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdegames/kpat/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES icons/mini-kpat.xpm DESTINATION ${KDE1_MINIDIR} RENAME kpat.xpm)
#
install(FILES icons/large-kpat.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME kpat.xpm)
