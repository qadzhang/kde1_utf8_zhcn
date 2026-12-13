#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.4 (Z.ai)
add_subdirectory(wallpapers)

# [KDE1 Revival 2026] 五个 kdelnk 引用落空的图标补齐（Help/advanced/
# properties 引用 kdehelp.xpm、winprops.xpm；smbstatus、background 同理）
install_icon(kdehelp.xpm "")
install_icon(winprops.xpm "")
install_icon(smbstatus.xpm "")
install_icon(background.xpm "")
install_icon(3floppy_mount.xpm "")
install_icon(3floppy_unmount.xpm "")
install_icon(5floppy_mount.xpm "")
install_icon(5floppy_unmount.xpm "")
install_icon(applications_package.xpm "")
install_icon(audiovol.xpm "")
install_icon(binary.xpm "")
install_icon(blockdevice.xpm "")
install_icon(cdrom_mount.xpm "")
install_icon(cdrom_unmount.xpm "")
install_icon(chardevice.xpm "")
install_icon(core.xpm "")
install_icon(c_src.xpm "")
install_icon(desktop.xpm "")
install_icon(document.xpm "")
install_icon(dvi.xpm "")
install_icon(editors_package.xpm "")
install_icon(exec.xpm "")
install_icon(folder_blue.xpm "")
install_icon(folder_cyan.xpm "")
install_icon(folder_green.xpm "")
install_icon(folder_open.xpm "")
install_icon(folder_red.xpm "")
install_icon(folder.xpm "")
install_icon(folder_yellow.xpm "")
install_icon(font.xpm "")
install_icon(f_src.xpm "")
install_icon(ftp.xpm "")
install_icon(games_package.xpm "")
install_icon(gf.xpm "")
install_icon(graphics_package.xpm "")
install_icon(harddrive_mount.xpm "")
install_icon(harddrive_unmount.xpm "")
install_icon(h_src.xpm "")
install_icon(html.xpm "")
install_icon(image.xpm "")
install_icon(info.xpm "")
install_icon(java_src.xpm "")
install_icon(kfm_fulltrash.xpm "")
install_icon(kfm_home.xpm "")
install_icon(kfm_refresh.xpm "")
install_icon(kfm_trash.xpm "")
install_icon(kfm.xpm "")
install_icon(library.xpm "")
install_icon(lockedfolder.xpm "")
install_icon(locked.xpm "")
install_icon(log.xpm "")
install_icon(l_src.xpm "")
install_icon(make.xpm "")
install_icon(man.xpm "")
install_icon(metafont.xpm "")
install_icon(midi.xpm "")
install_icon(mini-bx2.xpm "")
install_icon(mini-single_doc.xpm "")
install_icon(mini-source.xpm "")
install_icon(moc_src.xpm "")
install_icon(multimedia_package.xpm "")
install_icon(network_package.xpm "")
install_icon(o_src.xpm "")
install_icon(package.xpm "")
install_icon(pci.xpm "")
install_icon(pdf.xpm "")
install_icon(pipe.xpm "")
install_icon(pk.xpm "")
install_icon(postscript.xpm "")
install_icon(printer.xpm "")
install_icon(p_src.xpm "")
install_icon(readme.xpm "")
install_icon(resource.xpm "")
install_icon(script.xpm "")
install_icon(settings_package.xpm "")
install_icon(socket.xpm "")
install_icon(sound.xpm "")
install_icon(s_src.xpm "")
install_icon(system_package.xpm "")
install_icon(tablet.xpm "")
install_icon(terminal.xpm "")
install_icon(tex.xpm "")
install_icon(tgz.xpm "")
install_icon(trash.xpm "")
install_icon(txt.xpm "")
install_icon(unknown.xpm "")
install_icon(utilities_package.xpm "")
install_icon(video.xpm "")
install_icon(www.xpm "")
install_icon(x.xpm "")
install_icon(y_src.xpm "")
install_icon(zip_mount.xpm "")
install_icon(zip_unmount.xpm "")

# ┌─ [KDE1 Revival 2026-12] 上游 Makefile.am 声明、此前 CMake 漏装的数据文件
# │  What : kdebase/pics → share/icons（12 个）
# │  Why  : CMake 的安装规则是对着 Makefile.am 重写的，漏掉数据文件不会有任何编译期或运行期报错——
# │         界面上只是少图（空白的工具栏按钮、默认图标、不出现的信箱状态图）。2026-12 上机巡检各程序的
# │         启动画面时才发现；此后由 tests/static/data_files.py 对照上游清单逐个核对，缺口过不了门禁
# │  Who  : kdebase/pics（安装规则的落点）；核对它的门禁 tests/static/data_files.py
# │  When : 构建后安装（make install / dpkg-buildpackage）
# │  Where: kdebase/pics/CMakeLists.txt
# │  How  : install(FILES 源文件… DESTINATION 安装目录)；上游改名安装的（mini-kcalc.xpm → mini/kcalc.xpm）
# │         加 RENAME
#
install(FILES
    binary2.xpm
    cdwriter_mount.xpm
    cdwriter_unmount.xpm
    kmultiple.xpm
    locked_file.xpm
    magneto-optical_mount.xpm
    magneto-optical_unmount.xpm
    misc.xpm
    perl.xpm
    readonly.xpm
    shredder.xpm
    single_doc.xpm
    DESTINATION ${KDE1_ICONDIR})
