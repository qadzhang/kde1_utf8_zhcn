#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
add_subdirectory(Themes)

include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(THEMES_SRCS
theme.cpp installer.cpp main.cpp kwmcom.cpp options.cpp widgetcanvas.cpp about.cpp groupdetails.cpp themecreator.cpp newthemedlg.cpp
)

set(THEMES_MOC
theme.h installer.h colors.h widgetcanvas.h options.h about.h groupdetails.h themecreator.h
)
TQT3_WRAP_CPP(MOC_FILES ${THEMES_MOC})

add_executable(kthememgr ${THEMES_SRCS} ${MOC_FILES})
target_link_libraries(kthememgr
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    ${KDE1_KFM}
    ${KDE1_KIMGIO}
    )

install(TARGETS kthememgr RUNTIME DESTINATION ${KDE1_BINDIR})

install_icon(kthememgr.xpm "")
install(FILES kthememgr.kdelnk DESTINATION ${KDE1_APPSDIR}/Settings/Desktop)
install(FILES theme.mappings DESTINATION ${KDE1_DATADIR}/kthememgr)
