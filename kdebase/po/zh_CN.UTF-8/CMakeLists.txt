#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
# kcmkonsole / kfmexec / kfmwarn 三个目录是 2026-11-30 补建的：这三个程序（控制中心的「Konsole 设置」、
# kfm 的「是否保存」提示框与警告框）自 1999 年起没有任何语言的翻译，zh_CN 界面一直是英文；
# 补上 po 之后在此登记，构建才会把它们 msgfmt 并安装到 LC_MESSAGES/
set(GMOFILES zh_CN.UTF-8
kbgndwm.gmo
kcmbell.gmo
kcmdisplay.gmo
kcminfo.gmo
kcminput.gmo
kcmkonsole.gmo
kcmkeys.gmo
kcmkfm.gmo
kcmkpanel.gmo
kcmkwm.gmo
kcmlocale.gmo
kcmsamba.gmo
kcmsample.gmo
kcmsyssound.gmo
kcontrol.gmo
kdehelp.gmo
kdmconfig.gmo
kdm.gmo
kfind.gmo
kfm.gmo
kfmexec.gmo
kfmwarn.gmo
kfontmanager.gmo
kikbd.gmo
klock.gmo
kmenuedit.gmo
kthememgr.gmo
konsole.gmo
kpager.gmo
kpanel.gmo
krootwm.gmo
kspectacle.gmo
kstart.gmo
kvt.gmo
kwm.gmo
)

install_gmo(${GMOFILES})
