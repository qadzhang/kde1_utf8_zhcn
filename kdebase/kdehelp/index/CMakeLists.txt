#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${KDE1_INCLUDE_DIR}
    )

add_executable(helpindex kdeindex.cpp)
target_link_libraries(helpindex
    ${KDE1_KDECORE}
    ${TQT3_LIBRARIES}
    )

install(TARGETS helpindex RUNTIME DESTINATION ${KDE1_CGIDIR})
