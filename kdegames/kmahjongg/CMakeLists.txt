#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories (
    ${KDE1_INCLUDE_DIR}
)

set(KMAHJONGG_SRCS kmahjongg.cpp static.cpp)

set(KMAHJONGG_MOC kmahjongg.h)

TQT3_WRAP_CPP(MOC_FILES ${KMAHJONGG_MOC})

add_executable(kmahjongg1 ${KMAHJONGG_SRCS} ${MOC_FILES})
target_link_libraries(kmahjongg1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS kmahjongg1 RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kmahjongg.kdelnk DESTINATION ${KDE1_APPSDIR}/Games)
install_icon(kmahjongg.xpm)
install_icon(kmahjongg.bmp "${KDE1_DATADIR}/kmahjongg/pics")
install_icon(kmahjongg_bgnd.bmp "${KDE1_DATADIR}/kmahjongg/pics")

install(FILES
    index.html index-1.html index-2.html logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kmahjongg )
