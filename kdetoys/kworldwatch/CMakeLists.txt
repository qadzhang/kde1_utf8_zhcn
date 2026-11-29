#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
add_subdirectory(pics)

include_directories (
    ${KDE1_INCLUDE_DIR}
)

set(KWORLDWATCH_SRCS  astro.c kinputline.cpp main.cpp sunclock.c toplevel.cpp world.cpp)

set(KWORLDWATCH_MOC kinputline.h toplevel.h world.h)

TQT3_WRAP_CPP(MOC_FILES ${KWORLDWATCH_MOC})

add_executable(kworldwatch ${KWORLDWATCH_SRCS} ${MOC_FILES})
target_link_libraries(kworldwatch
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
)

install(TARGETS kworldwatch RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES KWorldWatch.kdelnk DESTINATION ${KDE1_APPSDIR}/Utilities)
install_icon(kworldwatch.xpm)
