#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${PNG_INCLUDE_DIR}
    )

set(KCHECKPASS_SRCS kcheckpass.c)

if (PAM_FOUND)
    set(KCHECKPASS_SRCS ${KCHECKPASS_SRCS} checkpass_pam.c)
else()
    set(KCHECKPASS_SRCS ${KCHECKPASS_SRCS} checkpass_shadow.c)
endif()
# checkpass_etcpasswd.c checkpass_shadow.c checkpass_osfc2passwd.c

add_executable(kcheckpass1 ${KCHECKPASS_SRCS})
target_link_libraries(kcheckpass1 crypt ${TQT3_LIBRARIES})

if (PAM_FOUND)
    target_link_libraries(kcheckpass1 ${PAM_LIBRARIES})

    install(TARGETS kcheckpass1 RUNTIME DESTINATION ${KDE1_BINDIR})
else()
    message(WARNING "Did not find PAM, kcheckpass needs to be SUID")
    target_compile_definitions(kcheckpass1 PRIVATE HAVE_SHADOW)

    install(TARGETS kcheckpass1 RUNTIME
        DESTINATION ${KDE1_BINDIR}
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE SETUID
        )
endif()
