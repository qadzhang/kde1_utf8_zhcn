#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
)

add_definitions(-Dlinux)

set(kfontmanager_SRCS
    main.cpp kfontmanager.cpp kfontlist.cpp kfontexplorer.cpp
)

set(kfontmanager_MOC
    kfontexplorer.h
    kfontlist.h
    kfontmanager.h
)

TQT3_WRAP_CPP(MOC_FILES ${kfontmanager_MOC})

add_executable(kfontmanager ${kfontmanager_SRCS} ${MOC_FILES})
target_link_libraries(kfontmanager
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS kfontmanager RUNTIME DESTINATION ${KDE1_BINDIR})
install_icon(kfontmanager.xpm "${KDE1_ICONDIR}")
