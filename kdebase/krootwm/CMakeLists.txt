#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(KROOTWM_SRCS krootwm.C)

set(KROOTWM_MOC krootwm.h)

TQT3_WRAP_CPP(MOC_FILES ${KROOTWM_MOC})

add_executable(krootwm ${KROOTWM_SRCS} ${MOC_FILES})
target_link_libraries(krootwm
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFM}
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    )

install(TARGETS krootwm RUNTIME DESTINATION ${KDE1_BINDIR})
