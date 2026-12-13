#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
add_subdirectory(kcontrol)
add_subdirectory(kdehelp)
add_subdirectory(kdisknav)
add_subdirectory(kdm)
add_subdirectory(kfind)
add_subdirectory(kfm)
add_subdirectory(kfontmanager)
add_subdirectory(kmenuedit)
add_subdirectory(kpager)
add_subdirectory(kpanel)
add_subdirectory(kvt)
add_subdirectory(kwm)

# ┌─ What : 安装简体中文帮助正文到 share/doc/kde1/HTML/zh_CN.UTF-8/（只收 .html）
# │  Why  : 帮助正文按语言分目录，帮助浏览器按当前界面语言找 HTML/<语言>/，找不到的页逐页退回 default（指向 en）。
# │         译文随语言包 kde1-l10n-zh-cn 交付（package.sh 把这个目录从 core 树拆进语言包），所以 Architecture: all
# │  Who  : 全部程序的帮助页都在这一个目录下（目录结构 = 安装树 HTML/zh_CN.UTF-8/ 之下的结构），不只 kdebase；
# │         放在 kdebase 是因为它是最先构建、且含有帮助浏览器本身的模块
# │  When : make install；页面由 tools/help-xlate.py assemble 从各程序的英文页生成，不手写
# │  Where: kdebase/doc/zh_CN.UTF-8/；门禁 tests/static/help_coverage.py
# │  How  : 图片等资源不复制——译文页里的相对路径已改指英文目录（../../en/…）下的同一文件
# └───────────────────────────────────────────────────────
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/zh_CN.UTF-8)
  install(DIRECTORY zh_CN.UTF-8/ DESTINATION ${KDE1_HTMLDIR}/zh_CN.UTF-8
          FILES_MATCHING PATTERN "*.html")
endif()
