#   Modified for the KDE1 Revival Project, 2026
#   Maintainer: <维护者姓名> <邮箱>
#   Modifications written with GLM-5.3 (Z.ai)
include_directories(
    ${TQT3_INCLUDE_DIRS}
    ${KDELIBS_SOURCE_DIR}/kdecore
    ${KDELIBS_SOURCE_DIR}/kdeui
    ${KDELIBS_SOURCE_DIR}/kfmlib
    )

set(KFILE_SRCS
    kfilebookmark.cpp kfiledialogconf.cpp kcombiview.cpp
	kdir.cpp kfileinfo.cpp kremotefile.cpp kdirlistbox.cpp
	kfiledetaillist.cpp kfiledialog.cpp booktoken.cpp
	kfileinfocontents.cpp kfilesimpleview.cpp kpreview.cpp
	kfilepreview.cpp xview.cpp kfilefilter.cpp
    )

set(KFILE_MOC
    kcombiview.h kdir.h kdirlistbox.h
	kfilebookmark.h kfiledetaillist.h kfiledialog.h
	kfiledialogconf.h kfilefilter.h kfileinfocontents.h
	kfilepreview.h kfilesimpleview.h kpreview.h
    )

TQT3_WRAP_CPP(MOC_FILES ${KFILE_MOC})

add_library(kfile SHARED ${KFILE_SRCS} ${MOC_FILES})
set_target_properties(kfile PROPERTIES VERSION 2.0.0 SOVERSION 2)
target_link_libraries(kfile kdecore kdeui kfm ${TQT3_LIBRARIES} ${X11_LIBRARIES})
install(TARGETS kfile LIBRARY DESTINATION ${KDE1_LIBRARIES})

install(FILES kfiledialog.h kfileinfo.h kfilebookmark.h
	kremotefile.h kdir.h kdirlistbox.h kfileinfocontents.h
	booktoken.h kfiledetaillist.h kcombiview.h kpreview.h kfilepreview.h
    xview.h kfilesimpleview.h kfilefilter.h
    DESTINATION ${KDE1_INCLUDES})

install(FILES configure.xpm DESTINATION ${KDE1_TOOLBARDIR})

