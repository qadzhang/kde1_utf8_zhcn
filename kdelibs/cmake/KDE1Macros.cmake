#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
#
# This file is included by FindKDE11.cmake, don't include it directly.

#=============================================================================
# Copyright 2016 Helio Chissini de Castro <helio@kde.org>
#
# Distributed under the OSI-approved BSD License (the "License");
# see accompanying file Copyright.txt for details.
#
# This software is distributed WITHOUT ANY WARRANTY; without even the
# implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
# See the License for more information.
#=============================================================================


######################################
#
# Macros for building KDE1 files
#
######################################

function (install_kdegmo)
    foreach (it ${ARGN})
        # [KDE1 Revival 2026] 原 get_filename_component(NAME_WE) 会剥掉最长扩展，
        # "zh_CN.UTF-8.gmo" 被误剥成 "zh_CN"；改为仅去掉 .gmo 后缀，
        # 使 UTF-8 语言目录名（zh_CN.UTF-8）原样保留
        string(REGEX REPLACE "\\.gmo$" "" language "${it}")
        set(infile "${CMAKE_CURRENT_SOURCE_DIR}/${language}.po")
        add_custom_command(
            OUTPUT ${language}.gmo
            COMMAND ${GETTEXT_MSGFMT_EXECUTABLE}
            ARGS ${infile} -o ${language}.gmo
            MAIN_DEPENDENCY ${infile} VERBATIM)
        add_custom_target(gmo_${language} ALL DEPENDS ${language}.gmo)
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${language}.gmo"
            DESTINATION ${KDE1_LOCALE}/${language}/LC_MESSAGES
            RENAME kde.mo)
    endforeach ()
endfunction ()

function (install_gmo)
    set(language ${ARGV0})
    set(list_var "${ARGN}")
    list(REMOVE_AT list_var 0)
    foreach (it IN LISTS list_var)
        get_filename_component(module ${it} NAME_WE)
        set(infile "${CMAKE_CURRENT_SOURCE_DIR}/${module}.po")
        add_custom_command(
            OUTPUT ${module}.gmo
            COMMAND ${GETTEXT_MSGFMT_EXECUTABLE}
            ARGS ${infile} -o ${module}.gmo
            MAIN_DEPENDENCY ${infile} VERBATIM)
        list(APPEND elements ${module}.gmo)
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${module}.gmo"
            DESTINATION ${KDE1_LOCALE}/${language}/LC_MESSAGES
            RENAME ${module}.mo)
    endforeach ()
    add_custom_target(gmo_${language}_${module} ALL DEPENDS ${elements})
endfunction ()

# ┌─ What : 把一份 TQt 翻译目录（.ts，TQt3 库自带界面文字的译文）编译成 qt.qm，装进语言目录的 LC_MESSAGES/
# │  Why  : TQt 库内部的界面文字（打印对话框、输入框右键菜单、颜色/字体对话框……）走 TQt 自己的翻译器
# │        （TQTranslator，只读 .qm），不经过 gettext 的 .mo——各程序的 po 管不到它们。
# │        译文随语言放在语言目录下：没装这种语言就没有这个文件，照常显示英文
# │  Who  : kdelibs/po/<语言>/ 的 CMakeLists
# │  When : cmake 配置期登记；构建期用 tqlrelease 编译；安装期落盘
# │  Where: 源文件 kdelibs/po/<语言>/tqt3_<语言>.ts；产物 <语言目录>/LC_MESSAGES/qt.qm，
# │         由 KApplication 构造时装进翻译器（见 kdelibs/kdecore/kapp.cpp）
# │  How  : install_tqt_qm(<语言目录名> <ts 文件路径>)；tqlrelease 由 FindTQt3.cmake 找到（暂存区的 TQt3 工具）
function (install_tqt_qm language tsfile)
    if (NOT TQT3_LRELEASE_EXECUTABLE)
        message(FATAL_ERROR
            "install_tqt_qm：找不到 tqlrelease（TQt3 的翻译编译工具），${tsfile} 无法编译——"
            "它随 TQt3 底座装进暂存区，请先跑 ./build.sh")
    endif ()
    get_filename_component(_ts "${tsfile}" ABSOLUTE)
    set(_qm "${CMAKE_CURRENT_BINARY_DIR}/qt_${language}.qm")
    add_custom_command(
        OUTPUT ${_qm}
        COMMAND ${TQT3_LRELEASE_EXECUTABLE}
        ARGS ${_ts} -qm ${_qm}
        MAIN_DEPENDENCY ${_ts} VERBATIM)
    add_custom_target(qm_${language}_tqt ALL DEPENDS ${_qm})
    install(FILES ${_qm}
        DESTINATION ${KDE1_LOCALE}/${language}/LC_MESSAGES
        RENAME qt.qm)
endfunction ()

function (install_charsets)
    foreach (it ${ARGN})
        get_filename_component(language ${it} NAME_WE)
        install(FILES ${it}
            DESTINATION ${KDE1_LOCALE}/${language}/
            RENAME charset)
    endforeach ()
endfunction ()

function (install_potfiles languages potfiles)
    foreach(pot "${potfiles}")
        foreach(ln "${languages}")
            get_filename_component(potfile ${pot} NAME_WE)
            set(infile "${CMAKE_CURRENT_SOURCE_DIR}/${pot}.pot")
            set(basefile "${CMAKE_CURRENT_SOURCE_DIR}/i${ln}/${pot}.po")
            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${basefile}")
                add_custom_command(
                    OUTPUT ${pot}.po
                    COMMAND ${GETTEXT_MSGMERGE_EXECUTABLE}
                    ARGS ${infile} -o ${pot}.po ${basefile} ${infile}
                    MAIN_DEPENDENCY ${infile} VERBATIM)
                add_custom_target(pot_${pot} ALL DEPENDS ${pot}.po)
            endif()
        endforeach ()
    endforeach ()
endfunction ()

function (install_icon)
    set(icon_list ${ARGN})
    list(LENGTH icon_list SIZE)
    set(icon ${ARGV0})
    if( "${SIZE}" EQUAL 2 )
        install(FILES ${icon} DESTINATION ${ARGV1})
    else()
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${icon}")
            install(FILES ${icon} DESTINATION ${KDE1_ICONDIR}/${targetdir})
        endif()
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/mini-${icon}")
            install(FILES mini-${icon} DESTINATION ${KDE1_MINIDIR}/${targetdir} RENAME ${icon})
        endif()
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/large-${icon}")
            install(FILES large-${icon} DESTINATION ${KDE1_ICONDIR}/${targetdir}/large/ RENAME ${icon})
        endif()
    endif()
endfunction ()
