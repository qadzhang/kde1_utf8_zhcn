#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
add_executable(bin2c images/bin2c.c)

function(add_resource generated_source filedir)
    set(resource_file "${CMAKE_CURRENT_SOURCE_DIR}/${ARGV1}")
    set(outfile "${CMAKE_CURRENT_BINARY_DIR}/${ARGV1}")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${filedir}")
    add_custom_command(
        OUTPUT "${filedir}/data.c"
        COMMAND bin2c ${ARGN}
        DEPENDS bin2c ${ARGN}
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${filedir}"
        COMMENT "Generating code for resource ${resource_file}"
        VERBATIM
        )
    set(${generated_source} "${filedir}/data.c" PARENT_SCOPE)
endfunction()

add_resource(IMG_RES images "${CMAKE_CURRENT_SOURCE_DIR}/images/background.bmp")

add_resource(IMG_20_RES
    images/20
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/eastwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/floor.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/goal.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/horizwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/man.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/object.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/saveman.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/treasure.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/vertiwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/20/westwall.ppm
)
add_resource(IMG_32_RES
    images/32
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/eastwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/floor.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/goal.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/horizwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/man.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/object.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/saveman.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/treasure.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/vertiwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/32/westwall.ppm
)
add_resource(IMG_40_RES
    images/40
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/eastwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/floor.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/goal.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/horizwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/man.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/object.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/saveman.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/treasure.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/vertiwall.ppm
    ${CMAKE_CURRENT_SOURCE_DIR}/images/40/westwall.ppm
)
add_resource(LEVELS_RES
    levels
    ${CMAKE_CURRENT_SOURCE_DIR}/levels/level.data
    )

include_directories (
    ${KDE1_INCLUDE_DIR}
)

set(ksokoban_SRCS
    # shouldn't really build it, but I can't be arsed to fuck more around with cmake
    ${IMG_RES}
    ${IMG_40_RES}
    ${IMG_32_RES}
    ${IMG_20_RES}
    ${LEVELS_RES}
    Bookmark.C
    HiRes.C
    History.C
    HtmlPrinter.C
    LevelMap.C
    LowRes.C
    main.C
    MainWindow.C
    Map.C
    MapDelta.C
    MedRes.C
    ModalLabel.C
    Move.C
    MoveSequence.C
    PathFinder.C
    PlayField.C
    StaticImage.C
)

set(ksokoban_MOC
    MainWindow.h
    ModalLabel.h
    PlayField.h
)

set(ksokoban_HTML
    data/index-1.html
    data/index-2.html
    data/index-3.html
    data/index.html
    )

TQT3_WRAP_CPP(MOC_FILES ${ksokoban_MOC})

add_executable(ksokoban ${ksokoban_SRCS} ${MOC_FILES})
target_link_libraries(ksokoban
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS ksokoban RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES data/ksokoban.kdelnk DESTINATION ${KDE1_APPSDIR}/Games)
install_icon(data/ksokoban.xpm)
install(FILES ${ksokoban_HTML} DESTINATION ${KDE1_HTMLDIR}/en/ksokoban)

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdegames/ksokoban/data → share/icons/mini（1 个）；kdegames/ksokoban/data → share/icons/large（1 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdegames/ksokoban（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdegames/ksokoban/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES data/mini-ksokoban.xpm DESTINATION ${KDE1_MINIDIR} RENAME ksokoban.xpm)
#
install(FILES data/large-ksokoban.xpm DESTINATION ${KDE1_ICONDIR}/large RENAME ksokoban.xpm)
