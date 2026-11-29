#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

add_executable(krdb1 krdb.cpp)
target_link_libraries(krdb1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    )

install(TARGETS krdb1 RUNTIME DESTINATION ${KDE1_BINDIR})
install(FILES
AAAAAAGeneral.ad AAAMotif.ad AAATk.ad AAAXaw.ad Editres.ad
	Emacs.ad ML.ad Nedit.ad Netscape.ad XCalc.ad XTerm.ad XV.ad
	XWp.ad RVPlayer.ad 
    DESTINATION ${KDE1_DATADIR}/kdisplay/app-defaults)
