# kspectacle — KDE 1 版 Spectacle（截图工具）
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 把 kspectacle 编成 $KDEDIR/bin/kspectacle，装图标、K 菜单项，随 kde1-core 安装
# │ Why  : 替换 1999 年的 ksnapshot（其源码与菜单项已移除）；对外行为对齐 KDE Spectacle 6.8.3
# │ How  : 直接用系统现行库：DBus 用 libdbus-1（org.kde.Spectacle 接口，与 kpanel 同一路数），
# │        多屏几何用 libXrandr，指针图像用 libXfixes；均为 pkg-config 探测。
# │        翻译在 kdebase/po/zh_CN.UTF-8/kspectacle.po。
pkg_check_modules(DBUS1 REQUIRED dbus-1)
pkg_check_modules(XRANDR REQUIRED xrandr)
pkg_check_modules(XFIXES REQUIRED xfixes)

include_directories(
    ${KDE1_INCLUDE_DIR}
    ${DBUS1_INCLUDE_DIRS}
    ${XRANDR_INCLUDE_DIRS}
    ${XFIXES_INCLUDE_DIRS}
    )

set(KSPECTACLE_SRCS
    kspectacle.cpp
    regionselect.cpp
    spectacledbus.cpp
    )

set(KSPECTACLE_MOC
    kspectacle.h
    regionselect.h
    spectacledbus.h
    )

TQT3_WRAP_CPP(MOC_FILES ${KSPECTACLE_MOC})

add_executable(kspectacle ${KSPECTACLE_SRCS} ${MOC_FILES})
target_link_libraries(kspectacle
    ${KDE1_KDECORE}
    ${KDE1_KDEUI}
    ${KDE1_KFILE}
    ${TQT3_LIBRARIES}
    ${X11_LIBRARIES}
    ${DBUS1_LIBRARIES}
    ${XRANDR_LIBRARIES}
    ${XFIXES_LIBRARIES}
    )

install(TARGETS kspectacle RUNTIME DESTINATION ${KDE1_BINDIR})

# K 菜单：图形 → Spectacle 截图工具
install(FILES kspectacle.kdelnk DESTINATION ${KDE1_APPSDIR}/Graphics)
install_icon(kspectacle.xpm "")
