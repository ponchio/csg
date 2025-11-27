#pragma once

#include "scene.h"

#include <QString>

class CsgParser
{
public:
	CsgParser();

	Scene parseFile(const QString &filePath) const;
	Scene parseSource(const QString &csgSource, const QString &originLabel = QString()) const;

private:
	Scene parseInternal(const QString &csgSource, const QString &originLabel) const;
};
