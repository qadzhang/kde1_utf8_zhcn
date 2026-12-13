#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
add_subdirectory(pics)

include_directories(
    ${KDE1_INCLUDE_DIR}
)

set(KBIFF_SRCS
    setupdlg.cpp kbiff.cpp main.cpp kbiffmonitor.cpp notify.cpp  Trace.cpp
    kbiffurl.cpp status.cpp
)

set(KBIFF_MOC
    kbiffmonitor.h setupdlg.h kbiff.h notify.h status.h
)

TQT3_WRAP_CPP(MOC_FILES ${KBIFF_MOC})

add_executable(kbiff ${KBIFF_SRCS} ${MOC_FILES})
target_link_libraries(kbiff
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFM}
    ${KDE1_KFILE}
    ${KDE1_MEDIATOOL}
)

install(TARGETS kbiff RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES kbiff.kdelnk DESTINATION ${KDE1_APPSDIR}/Internet)

install_icon(kbiff.xpm)

# 帮助正文装到 share/doc/kde1/HTML/en/kbiff/：「帮助」菜单请求的是 kbiff/kbiff.html
install(FILES
    doc/en/kbiff-1.html
    doc/en/kbiff-2.html
    doc/en/kbiff-3.html
    doc/en/kbiff-4.html
    doc/en/kbiff-5.html
    doc/en/kbiff-6.html
    doc/en/kbiff.html
    doc/en/kbiff.gif
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kbiff )
