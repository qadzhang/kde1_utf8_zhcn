#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(KPANEL_SRCS
main.cpp panel.cpp desktops.cpp options.cpp disknav.cpp
)

set(KPANEL_MOC
panel.h desktops.h options.h disknav.h
)
TQT3_WRAP_CPP(MOC_FILES ${KPANEL_MOC})

add_executable(kcmkpanel ${KPANEL_SRCS} ${MOC_FILES})
target_link_libraries(kcmkpanel
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    )

install(TARGETS kcmkpanel RUNTIME DESTINATION ${KDE1_BINDIR})

install_icon(kcmkpanel.xpm "")
