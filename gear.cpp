#include "gear.h"

#include <QStringList>

#include <algorithm>
#include <cmath>

namespace {
QString fmt(double value)
{
	return QString::number(value, 'f', 4);
}

QString sym(const QString &prefix, const QString &base)
{
	return prefix.isEmpty() ? base : prefix + "_" + base;
}
}

Gear::Gear(const GearParameters &parameters)
	: params(parameters)
{
}

QString Gear::buildScad(const QString &prefix) const
{
	const double safeThickness = std::max(params.thickness, 0.1);
	const double safeRadius = std::max(params.diameter * 0.5, 1.0);
	const double startRatio = std::clamp(params.armStartRatio, 0.0, 1.0);
	const double endRatio = std::clamp(params.armEndRatio, 0.0, 1.0);
	double innerCutRadius = std::max(params.diameter * 0.5 * startRatio, 0.0);
	double outerCutRadius = std::max(params.diameter * 0.5 * endRatio, 0.0);
	if (outerCutRadius < innerCutRadius)
	{
		std::swap(outerCutRadius, innerCutRadius);
	}
	const int armCount = std::max(params.armCount, 0);
	const bool hasRingCut = armCount > 0 && outerCutRadius > innerCutRadius + 1e-4;
	double armStartRadius = innerCutRadius;
	double armEndRadius = outerCutRadius;
	const double extension = (outerCutRadius - innerCutRadius) * 0.1;
	armStartRadius = std::max(armStartRadius - extension, 0.0);
	armEndRadius = std::min(armEndRadius + extension, safeRadius);
	const double armLength = std::max(armEndRadius - armStartRadius, 0.0);
	const double armWidth = std::max(params.diameter * 0.1, 0.01);
	const int teeth = std::max(params.teeth, 0);
	const double circumference = 2.0 * M_PI * safeRadius;
	const double toothWidth = (teeth > 0) ? circumference / (2.0 * static_cast<double>(teeth)) : 0.0;
	const double pinRadius = toothWidth * 0.5;
	const double toothRadialOffset = safeRadius + pinRadius * 0.5;
	const QString toothStyle = params.toothType.trimmed().toLower();
	const bool toothIsPin = toothStyle.contains(QStringLiteral("pin"));
	const bool toothIsTriangular = toothStyle.contains(QStringLiteral("triang"));
	const QString toothModule = toothIsPin ? sym(prefix, "gear_tooth_pin")
		: (toothIsTriangular ? sym(prefix, "gear_tooth_triangle") : sym(prefix, "gear_tooth_square"));
	const double pinCylinderShift = toothIsPin ? pinRadius * 0.5 : 0.0;
	const double cubeThickness = safeThickness;

	QStringList lines;

	const QString bodyModule = sym(prefix, "gear_body");
	lines << QString("module %1() {").arg(bodyModule);
	lines << QString("    difference() {");
	lines << QString("        cylinder(h = %1, r1 = %2, r2 = %2, center = true);")
		.arg(fmt(safeThickness), fmt(safeRadius));
	if (hasRingCut)
	{
		lines << QString("        difference() {");
		lines << QString("            cylinder(h = %1, r1 = %2, r2 = %2, center = true);")
			.arg(fmt(safeThickness + 0.01), fmt(outerCutRadius));
		lines << QString("            cylinder(h = %1, r1 = %2, r2 = %2, center = true);")
			.arg(fmt(safeThickness + 0.02), fmt(innerCutRadius));
		lines << QString("        }");
	} else {
        lines << QString("            cylinder(h = %1, r1 = %2, r2 = %2, center = true);")
			.arg(fmt(safeThickness + 0.01), fmt(outerCutRadius));
    }
	lines << QString("    }");
	lines << QString("}");
	lines << QString();

	const QString armsModule = sym(prefix, "gear_arms");
	lines << QString("module %1() {").arg(armsModule);
	lines << QString("    if (%1 > 0 && %2 > 0)").arg(armCount).arg(fmt(armLength));
	lines << QString("        for (a = [0:%1])").arg(std::max(armCount - 1, 0));
	lines << QString("            rotate([0, 0, a * 360 / %1])").arg(std::max(armCount, 1));
	lines << QString("                translate([%1, 0, 0])").arg(fmt(armStartRadius + armLength * 0.5));
	lines << QString("                    cube([%1, %2, %3], center = true);")
		.arg(fmt(armLength), fmt(armWidth), fmt(safeThickness * 0.5));
	lines << QString("}");
	lines << QString();

	const QString toothSquare = sym(prefix, "gear_tooth_square");
	lines << QString("module %1(angle) {").arg(toothSquare);
	lines << QString("    rotate([0, 0, angle])");
	lines << QString("        translate([%1, 0, 0])").arg(fmt(toothRadialOffset));
	lines << QString("            cube([%1, %1, %2], center = true);")
		.arg(fmt(toothWidth), fmt(cubeThickness));
	lines << QString("}");
	lines << QString();

	const QString toothTriangle = sym(prefix, "gear_tooth_triangle");
	lines << QString("module %1(angle) {").arg(toothTriangle);
	lines << QString("    rotate([0, 0, angle])");
	lines << QString("        translate([%1, 0, 0])").arg(fmt(toothRadialOffset));
	lines << QString("            rotate([0, 0, 45])");
	lines << QString("                cube([%1, %1, %2], center = true);")
		.arg(fmt(toothWidth), fmt(cubeThickness));
	lines << QString("}");
	lines << QString();

	const QString toothPin = sym(prefix, "gear_tooth_pin");
	lines << QString("module %1(angle) {").arg(toothPin);
	lines << QString("    rotate([0, 0, angle])");
	lines << QString("        translate([%1, 0, 0]) {").arg(fmt(toothRadialOffset));
	lines << QString("            translate([%1, 0, 0])").arg(fmt(pinCylinderShift));
	lines << QString("                cylinder(h = %1, r1 = %2, r2 = %2, center = true);")
		.arg(fmt(safeThickness), fmt(pinRadius));
	lines << QString("            cube([%1, %1, %2], center = true);")
		.arg(fmt(toothWidth), fmt(cubeThickness));
	lines << QString("        }");
	lines << QString("}");
	lines << QString();

	const QString teethModule = sym(prefix, "gear_teeth");
	lines << QString("module %1() {").arg(teethModule);
	if (teeth > 0)
	{
		lines << QString("    for (t = [0:%1]) %2(t * 360 / %3);")
			.arg(teeth - 1)
			.arg(toothModule)
			.arg(teeth);
	}
	lines << QString("}");
	lines << QString();

	const QString modelModule = sym(prefix, "gear_model");
	lines << QString("module %1() {").arg(modelModule);
	lines << QString("    union() {");
	lines << QString("        %1();").arg(bodyModule);
	if (armCount > 0)
	{
		lines << QString("        %1();").arg(armsModule);
	}
	lines << QString("        %1();").arg(teethModule);
	lines << QString("    }");
	lines << QString("}");

	return lines.join('\n');
}

QString Gear::modelCall(const QString &prefix) const
{
	return modelSymbol(prefix) + QStringLiteral("();");
}

QString Gear::modelSymbol(const QString &prefix) const
{
	return sym(prefix, "gear_model");
}
