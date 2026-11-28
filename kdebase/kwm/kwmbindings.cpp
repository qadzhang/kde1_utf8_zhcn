
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] 新增 Print 键全局快捷键「截图」（拉起 kspectacle）

 keys->insertItem(i18n("Task manager"),   "Task manager"  ,"CTRL+Escape");
 keys->insertItem(i18n("Kill window mode"), "Kill window mode"    ,"CTRL+ALT+Escape");
 keys->insertItem(i18n("Execute command"),   "Execute command"  ,"ALT+F2");
 // [KDE1 Revival 2026] Print 键启动 Spectacle 截图工具（Plasma 的 Print 键同样默认给截图工具；
 // 键名可经「全局快捷键」设置改动）
 keys->insertItem(i18n("Screenshot"), "Screenshot"  ,"Print");
 keys->insertItem(i18n("Window operations menu"),  "Pop-up window operations menu"   ,"ALT+F3");
 keys->insertItem(i18n("Pop-up system menu"),  "Pop-up system menu"   ,"ALT+F1");

 keys->insertItem(i18n("Window raise"),"Window raise"     ,"");
 keys->insertItem(i18n("Window lower"),"Window lower"     ,"");
 keys->insertItem(i18n("Window close"),"Window close"     ,"ALT+F4");
 keys->insertItem(i18n("Window iconify"), "Window iconify"    ,"");
 keys->insertItem(i18n("Window resize"),  "Window resize"  ,"");
 keys->insertItem(i18n("Window move"),  "Window move"   ,"");
 keys->insertItem(i18n("Window toggle sticky"),  "Window toggle sticky"   ,"");
	
 keys->insertItem(i18n("Switch to desktop 1"),  "Switch to desktop 1"   ,"CTRL+F1");
 keys->insertItem(i18n("Switch to desktop 2"),  "Switch to desktop 2"   ,"CTRL+F2");
 keys->insertItem(i18n("Switch to desktop 3"),  "Switch to desktop 3"   ,"CTRL+F3");
 keys->insertItem(i18n("Switch to desktop 4"),  "Switch to desktop 4"   ,"CTRL+F4");
 keys->insertItem(i18n("Switch to desktop 5"),  "Switch to desktop 5"   ,"CTRL+F5");
 keys->insertItem(i18n("Switch to desktop 6"),  "Switch to desktop 6"   ,"CTRL+F6");
 keys->insertItem(i18n("Switch to desktop 7"),  "Switch to desktop 7"   ,"CTRL+F7");
 keys->insertItem(i18n("Switch to desktop 8"),  "Switch to desktop 8"   ,"CTRL+F8");

 keys->insertItem(i18n("Switch one desktop to the right"),  "Switch one desktop to the right"   ,"");
 keys->insertItem(i18n("Switch one desktop to the left"),  "Switch one desktop to the left"   ,"");
 keys->insertItem(i18n("Switch one desktop up"),  "Switch one desktop up" ,"");
 keys->insertItem(i18n("Switch one desktop down"),  "Switch one desktop down"  ,"");
