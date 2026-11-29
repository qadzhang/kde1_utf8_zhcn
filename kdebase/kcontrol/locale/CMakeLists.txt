#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
add_subdirectory(pics)

include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(LOCALE_SRCS
main.cpp locale.cpp klangcombo.cpp
)

set(LOCALE_MOC
klocaleconfig.h klangcombo.h
)
TQT3_WRAP_CPP(MOC_FILES ${LOCALE_MOC})

add_executable(kcmlocale ${LOCALE_SRCS} ${MOC_FILES})
target_link_libraries(kcmlocale
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    )

install(TARGETS kcmlocale RUNTIME DESTINATION ${KDE1_BINDIR})

install(FILES kcmlocale.kdelnk DESTINATION ${KDE1_CONFDIR} RENAME kcmlocalerc)

install_icon(locale.xpm ${KDE1_ICONDIR})
