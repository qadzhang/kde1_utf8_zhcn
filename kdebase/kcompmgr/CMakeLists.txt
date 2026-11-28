# kcompmgr — KDE1 Revival 会话合成器
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 把 kcompmgr.c 编成 $KDEDIR/bin/kcompmgr 并随 kde1-core 安装
# │ Why  : KDE1 会话自带的 X11 合成管理器（根因与设计见 kcompmgr.c 头注释）——
# │        窗口画面由服务器保存在离屏像素图、屏幕统一由合成器绘制，不再依赖
# │        服务器经典的暴露重填路径（用户真机 VirtualBox VMSVGA 上该路径不可靠，
# │        表现为菜单关后背景不刷新、拖窗留影）
# │ How  : 依赖全部是 Xorg 标准扩展库（Debian 12：libxcomposite1 libxdamage1
# │        libxfixes3 libxrender1 libxrandr2 libxext6），经 pkg-config 探测；
# │        C 源文件，不链 TQt3/kdelibs
pkg_check_modules(KCOMPMGR_X REQUIRED xcomposite xdamage xfixes xrender xrandr xext)

add_executable(kcompmgr kcompmgr.c)
target_include_directories(kcompmgr PRIVATE ${KCOMPMGR_X_INCLUDE_DIRS})
target_link_libraries(kcompmgr ${KCOMPMGR_X_LIBRARIES} ${X11_LIBRARIES})

install(TARGETS kcompmgr RUNTIME DESTINATION ${KDE1_BINDIR})
