XCOMM   Modified for the KDE1 Revival Project, 2026
XCOMM   Maintainer: <维护者姓名> <邮箱>
XCOMM   Modifications written with GLM-5.3 (Z.ai)
XCOMM $XConsortium: Xserv.ws.cpp,v 1.3 93/09/28 14:30:30 gildea Exp $
XCOMM $Id: Xserv.ws.cpp,v 1.2 1998/09/30 21:20:28 bieker Exp $
XCOMM Xservers file, workstation prototype
XCOMM This file should contain an entry to start the server on the
XCOMM local display; if you have more than one display (not screen),
XCOMM you can add entries to the list (one per line).  If you also
XCOMM have some X terminals connected which do not support XDMCP,
XCOMM you can add them here as well.  Each X terminal line should
XCOMM look like:
XCOMM	XTerminalName:0 foreign
:0 local BINDIR/X
