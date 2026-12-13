cmake_minimum_required (VERSION 3.0)

project (kdebase)

#   Modified for the KDE1 Revival Project, 2026（TQt3 迁移）
#   注：源目录内与系统头同名的文件（kcontrol/locale/locale.h 会劫持
#   <stdio.h> 链上的 <locale.h>）已改名为 klocaleconfig.h 规避
#   Modifications written with GLM-5.3 (Z.ai)（2026-08 TQt3 迁移）
#   Modifications written with GLM-5.4 (Z.ai)（2026-11：增建 kcompmgr 会话合成器与 kspectacle 截图工具两个子目录）
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)

# [KDE1 Revival 2026] rpath：把最终安装前缀的库目录烧进 ELF（DT_RUNPATH），
# 用户在任意桌面（如 XFCE）直接运行 /usr/kde1/bin 下程序不再报
# "libtqt-mt.so.3: cannot open shared object file"——无需手设
# LD_LIBRARY_PATH。开发期 staging 树不受影响（LD_LIBRARY_PATH 优先于 rpath）。
set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/lib" "${CMAKE_INSTALL_PREFIX}/tqt3/lib")

# additional cmake files
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

find_package(TQt3 REQUIRED)
find_package(KDE1 REQUIRED)

include(TQt3Macros)

include(kde1-configure)

option(ENABLE_COMPAT "Enable changes improving compatibility with modern systems" ON)

set(KDEBASE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

set(BOOTSTRAP OFF)

include_directories(common ${CMAKE_CURRENT_BINARY_DIR})

set(KDE1_XDMDIR "${KDE1_CONFDIR}/kdm")
set(KDE1_UTMPPATH "/var/run/utmp") ## todo, don't hardcode

find_package(PAM)

if (PAM_FOUND)
    add_definitions(-DHAVE_PAM)
    add_definitions(-DUSE_PAM)

    # kcheckpass1 请求的 PAM 服务名。原来写的是 system-auth——那是 Red Hat 系发行版的通用服务文件，Debian 12 没有，
    # libpam 退回 /etc/pam.d/other：管理员若把 other 配成一律拒绝，屏幕保护程序就解不开。
    # [KDE1 Revival 2026-12] 改用自带的 kde1 服务：与 kcheckpass/pam.d/kde1 一起安装到 /etc/pam.d/（kde1-core 的 conffile）
    add_definitions(-DKDE_PAM_SERVICE=\"kde1\")
else()
    message(STATUS "Assuming you have shadow support")
    add_definitions(-DHAVE_SHADOW)
    add_definitions(-DUSE_SHADOW)
    add_definitions(-DUSESHADOW)
endif()

add_definitions( -DHAVE_CONFIG_H )

if(CMAKE_COMPILER_IS_GNUCXX)
    set(CMAKE_C_FLAGS  "${CMAKE_C_FLAGS} -Wno-write-strings")
    set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -Wno-write-strings")  # TQt3 迁移：基底用 CXX（保住 FindTQt3 的 -include 注入，勿用 C_FLAGS）
    set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -fpermissive -std=c++98 -Wno-write-strings")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,--no-undefined")
endif()

find_package(OpenSSL REQUIRED)

option(ENABLE_SANITIZERS "Enable runtime sanitizing (for development)")
if (ENABLE_SANITIZERS)
    message("Enabling asan and ubsan")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=undefined")
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(CURSES ncurses)

if (CMAKE_SYSTEM_NAME MATCHES "NetBSD")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -lcrypt")
    set(CMAKE_C_FLAGS  "${CMAKE_C_FLAGS} -I/usr/X11R7/include -I/usr/pkg/include -I/usr/local/include -I/usr/kde1/include")
    set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -I/usr/X11R7/include -I/usr/pkg/include -I/usr/local/include -I/usr/kde1/include")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -L/usr/X11R7/lib -L/usr/pkg/lib -L/usr/local/lib -L/usr/kde1/lib -R/usr/X11R7/lib -R/usr/pkg/lib -R/usr/local/lib -R/usr/kde1/lib")
    add_definitions( -DHAVE_CRYPT_H )
elseif (CMAKE_SYSTEM_NAME MATCHES "FreeBSD")
    set(CMAKE_C_FLAGS  "${CMAKE_C_FLAGS} -I/usr/local/include -I/usr/kde1/include")
    set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -I/usr/local/include -I/usr/kde1/include -std=c++98")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -L/usr/local/lib -L/usr/kde1/lib -R/usr/local/lib -R/usr/kde1/lib")
    add_definitions( -DHAVE_CRYPT_H )
else()
	pkg_check_modules(libcrypt IMPORTED_TARGET libcrypt)
endif()

create_kde1_config_header()

if(ENABLE_COMPAT)
    find_package(PulseAudio)
    add_subdirectory(compat)
endif()

add_subdirectory(kcheckpass)
add_subdirectory(kfm)
# [KDE1 Revival 2026] kfm 新内核视图（WebKit2GTK）
add_subdirectory(kfmweb)
add_subdirectory(mimetypes)
add_subdirectory(kdehelp)
add_subdirectory(kfontmanager)
add_subdirectory(kfind)
if(CURSES_FOUND)
add_subdirectory(kvt)
endif()
add_subdirectory(kwm)
add_subdirectory(kcompmgr)   # [KDE1 Revival 2026] 会话合成器（kwm 之后启动）
add_subdirectory(kpanel)
add_subdirectory(kwmcom)
add_subdirectory(kwmmodules)
add_subdirectory(krootwm)
add_subdirectory(kdm)
add_subdirectory(kscreensaver)
add_subdirectory(kmenuedit)
add_subdirectory(kspectacle)   # [KDE1 Revival 2026] Spectacle 截图工具（取代 ksnapshot）
add_subdirectory(kaudio)
add_subdirectory(kcontrol)
add_subdirectory(kappfinder)
add_subdirectory(pics)
add_subdirectory(applnk)
add_subdirectory(doc)
add_subdirectory(config)
add_subdirectory(kstart)
add_subdirectory(kikbd)
add_subdirectory(konsole)
add_subdirectory(po)
