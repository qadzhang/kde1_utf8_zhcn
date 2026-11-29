#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

set(KFMWARN_SRCS main.cpp)

add_executable(kfmwarn ${KFMWARN_SRCS})
target_link_libraries(kfmwarn
    ${X11_LIBRARIES}
    ${KDE1_KDECORE}
    ${TQT3_LIBRARIES}
    )

install(TARGETS kfmwarn RUNTIME DESTINATION ${KDE1_BINDIR})

