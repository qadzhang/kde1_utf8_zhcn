/**********************************************************************

	--- Qt Architect generated file ---

	File: speeddialog.cpp
	Last generated: Sun Dec 21 08:52:31 1997

 *********************************************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "speeddialog.h"

#include <kapp.h>  /* [KDE1 Revival 2026-12] i18n 宏（kapp.h 定义）：窗口标题经翻译目录交付 */

#define Inherited speeddialogData

SpeedDialog::SpeedDialog
(
 int tick,
 int step,
 QWidget* parent,
 const char* name
)
  : Inherited( parent, name )
{
  /* [KDE1 Revival 2026-12] What：跑马灯速度设置框的标题改为经翻译目录交付。
   * Why：原来写死英文、没送交翻译，中文界面里这个对话框的标题是英文。When：每次构造本对话框时 */
  setCaption(i18n("Speed setup"));
  connect(sliderTick, SIGNAL(valueChanged(int)),
	  lcdTick, SLOT(display(int)));
  connect(sliderStep, SIGNAL(valueChanged(int)),
	  lcdStep, SLOT(display(int)));
  lcdTick->display(tick);
  sliderTick->setValue(tick);
  lcdStep->display(step);
  sliderStep->setValue(step);
}


SpeedDialog::~SpeedDialog()
{
}


void SpeedDialog::updateTick(int tick)
{
  emit stateChange(tick, sliderStep->value());
}

void SpeedDialog::updateStep(int step)
{
  emit stateChange(sliderTick->value(), step);
}

void SpeedDialog::terminate()
{
  delete this;
}

void SpeedDialog::setLimit(int tmin, int tmax, int smin, int smax)
{
  sliderTick->setRange(tmin, tmax);
  sliderStep->setRange(smin, smax);
}

#include "speeddialog.moc"
