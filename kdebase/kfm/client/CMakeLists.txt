#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(KFMCLINET_SRCS kfmclient.cpp ../debug.cpp)

add_executable(kfmclient1 ${KFMCLINET_SRCS} ${MOC_FILES})
target_link_libraries(kfmclient1
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFM}
    ${KDE1_KFILE}
    )

install(TARGETS kfmclient1 RUNTIME DESTINATION ${KDE1_BINDIR})
