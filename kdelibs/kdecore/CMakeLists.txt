#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)（2026-08 TQt3 迁移）
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)（2026-11：会话合成器库 kcomposite 加入源文件清单与安装头文件清单；
#     2026-12：安全保存 KSaveFile 加入源文件清单与安装头文件清单）
set(KDECORE_SRCS
        kconfig.cpp
        kconfigbase.cpp
        ksimpleconfig.cpp
        kcolorgroup.cpp
        kapp.cpp
        kurl.cpp
        ksock.cpp
        drag.cpp
        kprocess.cpp
        ksavefile.cpp
        kprocctrl.cpp
        klocale.cpp
        libintl.cpp
        fakes.cpp
        kiconloader.cpp
        kdebug.cpp
        kstdaccel.cpp
        kwm.cpp
        krootprop.cpp
        kcharsets.cpp
        kcharsetsdata.cpp
        kchartables.cpp
        kstring.cpp
        kpixmap.cpp
        dither.cpp
        kckey.cpp
        kaccel.cpp
        kglobalaccel.cpp
        kclipboard.cpp
        krect.cpp
        ksize.cpp
        kpoint.cpp
        kcomposite.cpp
    )

set(KDECORE_MOC
    drag.h
    kapp.h
    kclipboard.h
    kconfig.h
    kconfigbase.h
    kdebugdialog.h
    kglobalaccel.h
    kiconloader.h
    kprocctrl.h
    kprocess.h
    ksimpleconfig.h
    ksock.h
   )

TQT3_WRAP_CPP(MOC_FILES ${KDECORE_MOC})

add_library(kdecore SHARED ${KDECORE_SRCS} ${MOC_FILES})
set_target_properties(kdecore PROPERTIES VERSION 2.0.0 SOVERSION 2)
target_link_libraries(kdecore ${TQT3_LIBRARIES} ${X11_LIBRARIES})
install(TARGETS kdecore LIBRARY DESTINATION ${KDE1_LIBRARIES})

install(FILES charsets.config DESTINATION ${KDE1_CONFDIR} RENAME "charsets")

install(FILES kdebug.areas DESTINATION "${KDE1_CONFDIR}")

install(FILES
	kconfig.h kconfigdata.h ksimpleconfig.h kconfigbase.h
    kcolorgroup.h kapp.h kcharsets.h
    kurl.h ksock.h drag.h  ckey.h kmisc.h
    kprocess.h kprocctrl.h klocale.h kiconloader.h kdebug.h ksavefile.h
    kstdaccel.h kwm.h krootprop.h kstring.h kpixmap.h dither.h
    kaccel.h kglobalaccel.h kckey.h kclipboard.h krect.h ksize.h
    kpoint.h kcomposite.h
	DESTINATION ${KDE1_INCLUDES})
