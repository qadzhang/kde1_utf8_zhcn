#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
)

set(KEDIT_SRCS
    filldlg.cpp  keditcl1.cpp  keditcl2.cpp  kedit.cpp  mail.cpp  print.cpp  urldlg.cpp
)

set(KEDIT_MOC
    filldlg.h kedit.h keditcl.h mail.h print.h urldlg.h
)

TQT3_WRAP_CPP(MOC_FILES ${KEDIT_MOC})

add_executable(kedit ${KEDIT_SRCS} ${MOC_FILES})
target_link_libraries(kedit
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    ${KDE1_KFM}
    ${KDE1_KSPELL}
)

install(TARGETS kedit RUNTIME DESTINATION ${KDE1_BINDIR})

install(FILES KEdit.kdelnk DESTINATION ${KDE1_APPSDIR}/Applications)

add_subdirectory(pixmaps)

install(FILES
    docs/index.html
    docs/index-1.html
    docs/index-2.html
    docs/index-3.html
    docs/index-4.html
    docs/index-5.html
    docs/logotp3.gif
    DESTINATION ${KDE1_HTMLDIR}/en/kedit)
