#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(klipper_SRCS
    main.cpp toplevel.cpp
)

set(klipper_MOC
    toplevel.h
)

TQT3_WRAP_CPP(MOC_FILES ${klipper_MOC})

add_executable(klipper1 ${klipper_SRCS} ${MOC_FILES})
target_link_libraries(klipper1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS klipper1 RUNTIME DESTINATION ${KDE1_BINDIR})
install_icon(klipper.xpm "${KDE1_ICONDIR}")
install(FILES klipper.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)
