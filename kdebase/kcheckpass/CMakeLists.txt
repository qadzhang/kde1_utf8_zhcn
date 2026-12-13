#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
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
    # PAM 服务 kde1 的配置（见 kcheckpass/pam.d/kde1）。DESTDIR 重定向时落在 <DESTDIR>/etc/pam.d/，
    # [KDE1 Revival 2026-12] 随 kde1-core 包以 conffile 交付—— Debian 12 没有 1999 年写死的 system-auth
    install(FILES pam.d/kde1 DESTINATION /etc/pam.d)
else()
    message(WARNING "Did not find PAM, kcheckpass needs to be SUID")
    target_compile_definitions(kcheckpass1 PRIVATE HAVE_SHADOW)

    install(TARGETS kcheckpass1 RUNTIME
        DESTINATION ${KDE1_BINDIR}
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE SETUID
        )
endif()
