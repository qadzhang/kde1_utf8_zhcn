#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
set(GMOFILES
    de.gmo fr.gmo sv.gmo cs.gmo es.gmo ru.gmo
	hu.gmo da.gmo it.gmo nl.gmo pt.gmo no.gmo pl.gmo
	el.gmo fi.gmo hr.gmo ro.gmo zh_TW.UTF-8.gmo zh_CN.UTF-8.gmo
	sk.gmo ca.gmo sl.gmo en_UK.gmo mk.gmo pt_BR.gmo eo.gmo
	is.gmo ko.gmo tr.gmo th.gmo he.gmo et.gmo br.gmo ja.gmo)

set(CHARSETFILES
    de.charset cs.charset pl.charset ru.charset fr.charset
    hu.charset ro.charset fi.charset da.charset pt.charset
    sk.charset es.charset sv.charset eo.charset no.charset
    is.charset hr.charset sl.charset ca.charset he.charset
    et.charset it.charset pt_BR.charset br.charset hs.charset)


# [KDE1 Revival 2026-12] TQt 库自带界面文字的简体中文译文（打印对话框、输入框右键菜单……）：
# 源文件 zh_CN.UTF-8/tqt3_zh_CN.ts，编成 zh_CN.UTF-8/LC_MESSAGES/qt.qm，随简体中文语言包交付
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/zh_CN.UTF-8/tqt3_zh_CN.ts)
    install_tqt_qm(zh_CN.UTF-8 zh_CN.UTF-8/tqt3_zh_CN.ts)
endif()

install(FILES kde.pot DESTINATION ${KDE1_LOCALE})
install_kdegmo(${GMOFILES})
install_charsets(${CHARSETFILES})
