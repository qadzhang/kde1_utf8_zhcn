/*
 * kbiffurl.cpp
 * Copyright (C) 1999 Kurt Granroth <granroth@kde.org>
 *
 * This file contains the implementation of KBiffURL and
 *
 * $Id$
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include "kbiffurl.h"

KBiffURL::KBiffURL()
	: KURL()
{
}

KBiffURL::KBiffURL(const QString& _url)
	: KURL(_url)
{
}

void KBiffURL::encodeURLStrict(QString& _url)
{
	int old_length = _url.length();

	if (!old_length)
		return;

	// a worst case approximation
	char *new_url = new char[old_length * 3 + 1];
	int new_length = 0;

	for (int i = 0; i < old_length; i++)
	{
		static char *safe = "$-._!*(),"; /* RFC 1738 */

		char t = _url[i].latin1();  /* TQt3 迁移 */

		if ( (( t >= 'A') && ( t <= 'Z')) ||
				(( t >= 'a') && ( t <= 'z')) ||
				(( t >= '0') && ( t <= '9')) ||
				(strchr(safe, t))
			)
		{
			new_url[new_length++] = _url[i].latin1();
		}
		else
		{
			new_url[new_length++] = '%';

			unsigned char c = ((unsigned char)_url[i].latin1()) / 16;  /* TQt3 迁移 */
			c += (c > 9) ? ('A' - 10) : '0';
			new_url[new_length++] = c;

			c = ((unsigned char)_url[i].latin1()) % 16;  /* TQt3 迁移 */
			c += (c > 9) ? ('A' - 10) : '0';
			new_url[new_length++] = c;
		}
	}

	new_url[new_length]=0;
	_url = new_url;
	delete [] new_url;
}
