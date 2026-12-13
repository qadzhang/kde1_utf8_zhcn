#!/usr/bin/env python3
# tests/static/help_coverage.py — 帮助正文中文化门禁
# Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
#
# ┌─ What : 核对英文帮助页是否都有简体中文页，且中文页结构完好：每一页都对得上、骨架一致、每个单元的行内
# │          标签不增不减、没有成句未翻译的英文、没有不合规的术语写法
# │  Why  : 界面字符串有翻译覆盖率门禁把守，帮助正文此前没有门禁——新增一个程序、改一页英文帮助，中文页
# │          缺了、坏了都没人知道。严格模式（--strict）下，「疑似未翻译」与「术语变体」也判不通过，
# │          免得豁免与警告把整批漏译合法化
# │  Who  : 发版前的静态门禁之一；与另外三道（语义扫描、信号/槽名核对、翻译覆盖率）并列
# │  When : 改动帮助页或译文之后、每次发版前
# │  Where: 只读仓库源码——英文页的位置从各模块的 CMake 安装规则清点，中文页在 kdebase/doc/zh_CN.UTF-8/
# │  How  : 实现全部在 tools/help-xlate.py（切页、校验、豁免表都在那边），本脚本只是以 check --strict 调用它
# │          并把退出码原样交出去；整页豁免登记在 tools/help-keep.txt
# 用法：python3 tests/static/help_coverage.py        退出码：0=通过  1=有不通过的页
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, '..', '..', 'tools', 'help-xlate.py')

sys.exit(subprocess.call([sys.executable, TOOL, 'check', '--strict'] + sys.argv[1:]))
