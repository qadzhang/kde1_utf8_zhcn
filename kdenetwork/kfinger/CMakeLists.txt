#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
add_subdirectory(toolbar)

include_directories(
    ${KDE1_INCLUDE_DIR}
)

set(KFINGER_SRCS finger.C kfinger.C)

set(KFINGER_MOC finger.h kfinger.h)

TQT3_WRAP_CPP(MOC_FILES ${KFINGER_MOC})

add_executable(kfinger ${KFINGER_SRCS} ${MOC_FILES})
target_link_libraries(kfinger
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
)

install(TARGETS kfinger RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kfinger.kdelnk DESTINATION ${KDE1_APPSDIR}/Internet)
install(FILES kfingerrc DESTINATION ${KDE1_CONFDIR})

# 帮助正文装到 share/doc/kde1/HTML/<语言>/kfinger/（en 为英文原文，it 是上游自带的意大利语译本）：
# 文档的首页是 index.html，「帮助」菜单请求的也是它
install(FILES
    doc/en/index.html
    doc/en/Kfingerset.html
    doc/en/formatex.gif
    doc/en/formatw.gif
    doc/en/mainw.gif
    doc/en/setupw.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kfinger )
install(FILES
    doc/it/index.html
    doc/it/Kfingerset.html
    doc/it/formatex.gif
    doc/it/formatw.gif
    doc/it/mainw.gif
    doc/it/setupw.gif
    DESTINATION ${KDE1_HTMLDIR}/it/kfinger )
