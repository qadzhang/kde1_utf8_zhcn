#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
add_subdirectory(br)
add_subdirectory(cs)
add_subdirectory(da)
add_subdirectory(de)
add_subdirectory(es)
add_subdirectory(et)
add_subdirectory(fi)
add_subdirectory(fr)
add_subdirectory(hr)
add_subdirectory(is)
add_subdirectory(ja)
add_subdirectory(no)
add_subdirectory(pl)
add_subdirectory(pt)
add_subdirectory(pt_BR)
add_subdirectory(ro)
add_subdirectory(sk)
add_subdirectory(sl)
add_subdirectory(sv)
add_subdirectory(zh_CN.UTF-8)

install(FILES
    kmoon.pot
    kworldwatch.pot
DESTINATION ${KDE1_LOCALE})
