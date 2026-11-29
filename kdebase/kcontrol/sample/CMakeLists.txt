#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(SAMPLE_SRCS
    main.cpp bell.cpp kslidercontrol.cpp
)

set(SAMPLE_MOC
    bell.h kslidercontrol.h
)
TQT3_WRAP_CPP(MOC_FILES ${SAMPLE_MOC})

add_executable(kcmbell ${SAMPLE_SRCS} ${MOC_FILES})
target_link_libraries(kcmbell
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    )

install(TARGETS kcmbell RUNTIME DESTINATION ${KDE1_BINDIR})

install_icon(sample.xpm "")
