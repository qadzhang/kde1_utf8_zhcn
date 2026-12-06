#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
add_subdirectory(el)
add_subdirectory(pt)
add_subdirectory(fi)
add_subdirectory(ca)
add_subdirectory(da)
add_subdirectory(is)
add_subdirectory(ru)
add_subdirectory(et)
add_subdirectory(pt_BR)
add_subdirectory(no)
add_subdirectory(it)
add_subdirectory(cs)
add_subdirectory(hu)
add_subdirectory(sk)
add_subdirectory(pl)
add_subdirectory(fr)
add_subdirectory(es)
add_subdirectory(he)
add_subdirectory(ja)
add_subdirectory(ro)
add_subdirectory(eo)
add_subdirectory(br)
add_subdirectory(tr)
add_subdirectory(de)
add_subdirectory(hr)
add_subdirectory(hs)
add_subdirectory(zh_CN.UTF-8)
add_subdirectory(nl)
add_subdirectory(sl)
add_subdirectory(mk)
add_subdirectory(sv)
add_subdirectory(ko)

# [2026-11-30] 不再把 *.pot 装进运行时 locale 目录（KDE1 Revival，打包口径对齐）：.pot 是源码期的
# 翻译模板而非运行时数据，package.sh 的既定口径是「.pot 不进任何二进制包」——核心树那边由脚本
# 删除，应用包这边却随本安装规则进了 kde1-network。模板文件保留在源码树（本目录）供翻译用。
# 各语言的 .mo（含未交付程序 ktalkd/kcmktalkd/kppplogview 的）由各语言子目录编译安装，其归属
# （搬入 kde1-l10n-* 语言包）属 package.sh 的拆包逻辑。
