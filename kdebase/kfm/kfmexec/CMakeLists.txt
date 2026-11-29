#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(KFMWARN_SRCS main.cpp)

TQT3_WRAP_CPP(MOC_FILES main.h)

add_executable(kfmexec ${KFMWARN_SRCS} ${MOC_FILES})
target_link_libraries(kfmexec
    ${KDE1_KDECORE}
    ${KDE1_KFM}
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    )

install(TARGETS kfmexec RUNTIME DESTINATION ${KDE1_BINDIR})

