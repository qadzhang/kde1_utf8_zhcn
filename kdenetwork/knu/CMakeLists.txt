#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
)

set(KNU_SRCS CommandDlg.cpp FingerDlg.cpp HostDlg.cpp knu.cpp
    MtrDlg.cpp OptionsDlg.cpp PingDlg.cpp TracerouteDlg.cpp
)

set(KNU_MOC CommandDlg.h FingerDlg.h HostDlg.h knu.h
    MtrDlg.h OptionsDlg.h PingDlg.h TracerouteDlg.h
)

TQT3_WRAP_CPP(MOC_FILES ${KNU_MOC})

add_executable(knu ${KNU_SRCS} ${MOC_FILES})
target_link_libraries(knu
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    ${KDE1_KFM}
)

install(TARGETS knu RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES knu.kdelnk DESTINATION ${KDE1_APPSDIR}/Internet)
install_icon(knu.xpm)

# 帮助正文装到 share/doc/kde1/HTML/en/knu/：「帮助」菜单请求的是 knu/index.html
install(FILES
    doc/en/index-1.html
    doc/en/index-2.html
    doc/en/index-3.html
    doc/en/index-4.html
    doc/en/index-5.html
    doc/en/index-6.html
    doc/en/index-7.html
    doc/en/index.html
    doc/en/knu-config.gif
    doc/en/knu-finger.gif
    doc/en/knu-host.gif
    doc/en/knu-ping.gif
    doc/en/knu-traceroute.gif
    doc/en/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/knu )
