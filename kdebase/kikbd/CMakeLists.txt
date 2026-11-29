#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
add_subdirectory(doc)
add_subdirectory(maps)

include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(KIKBD_SRCS kikbd.cpp keytrans.cpp keymap.cpp kikbdconf.cpp
    kobjconf.cpp kconfobjs.cpp)

set(KIKBD_MOC kconfobjs.h kobjconf.h keymap.h kikbd.h kikbdconf.h widgets.h)

TQT3_WRAP_CPP(MOC_FILES ${KIKBD_MOC})

add_executable(kikbd ${KIKBD_SRCS} ${MOC_FILES})
target_link_libraries(kikbd
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    )

install(TARGETS kikbd RUNTIME DESTINATION ${KDE1_BINDIR})

set(KCMIKBD_SRCS widgets.cpp kcmikbd.cpp kikbdconf.cpp kobjconf.cpp kconfobjs.cpp)

add_executable(kcmikbd ${KCMIKBD_SRCS} ${MOC_FILES})
target_link_libraries(kcmikbd
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    )

install(TARGETS kcmikbd RUNTIME DESTINATION ${KDE1_BINDIR})

install_icon(kikbd.xpm)
install(FILES kikbd.kdelnk DESTINATION ${KDE1_APPSDIR}/System)
install(FILES kcmikbd.kdelnk DESTINATION ${KDE1_APPSDIR}/Settings/Input_Devices)
install(FILES kikbdrc DESTINATION ${KDE1_CONFDIR})
