#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
add_subdirectory(html)
add_subdirectory(toolbar)

include_directories (
    ${KDE1_INCLUDE_DIR}
)

set(KABALONE_SRCS AbTop.cpp Board.cpp BoardWidget.cpp Move.cpp Spy.cpp kabalone.cpp)

set(KABALONE_MOC AbTop.h Board.h BoardWidget.h)

TQT3_WRAP_CPP(MOC_FILES ${KABALONE_MOC})

add_executable(kabalone ${KABALONE_SRCS} ${MOC_FILES})
target_link_libraries(kabalone
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS kabalone RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kabalone.kdelnk DESTINATION ${KDE1_APPSDIR}/Games)
install_icon(kabalone.xpm)
