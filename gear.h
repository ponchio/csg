#pragma once

#include <QString>

struct GearParameters {
	int teeth = 32;
	QString toothType = QStringLiteral("Square");
	int armCount = 4;
	double armStartRatio = 0.25;
	double armEndRatio = 0.85;
	QString centerDecoration = QStringLiteral("Round hole");
	double diameter = 2.0;
	double thickness = 0.1;
};

class Gear
{
public:
	explicit Gear(const GearParameters &parameters);

	const GearParameters &parameters() const { return params; }
	QString buildScad(const QString &prefix = QString()) const;
	QString modelCall(const QString &prefix = QString()) const;
	QString modelSymbol(const QString &prefix = QString()) const;

private:
	GearParameters params;
};
