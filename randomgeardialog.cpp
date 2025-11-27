#include "randomgeardialog.h"

#include "gear.h"

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QList>
#include <QRandomGenerator>
#include <QSpinBox>

#include <QStringList>

#include <algorithm>

namespace {
QString fmt(double value)
{
	return QString::number(value, 'f', 4);
}

double randomRange(QRandomGenerator *rng, double minValue, double maxValue)
{
	if (!rng)
	{
		return minValue;
	}
	const double span = maxValue - minValue;
	if (span <= 0.0)
	{
		return minValue;
	}
	return minValue + span * rng->generateDouble();
}

GearParameters randomParameters(QRandomGenerator *rng)
{
	GearParameters params;
	params.teeth = rng->bounded(12, 60);
	const QStringList toothStyles {QStringLiteral("Triangular"), QStringLiteral("Pin"), QStringLiteral("Square")};
	params.toothType = toothStyles.at(rng->bounded(toothStyles.size()));
	const QList<int> armOptions {0, 0, 3, 4, 5, 6};
	params.armCount = armOptions.at(rng->bounded(armOptions.size()));
	params.armStartRatio = randomRange(rng, 0.05, 0.4);
	params.armEndRatio = randomRange(rng, 0.6, 0.95);
	params.diameter = randomRange(rng, 0.8, 2.2);
	params.thickness = randomRange(rng, 0.05, 0.2);
	return params;
}
}

RandomGearDialog::RandomGearDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle(tr("Random Gear Field"));
	buildLayout();
	wireSignals();
}

void RandomGearDialog::buildLayout()
{
	auto *layout = new QFormLayout(this);
	gearCountSpin = new QSpinBox(this);
	gearCountSpin->setRange(1, 64);
	gearCountSpin->setValue(8);

	areaXSpin = new QDoubleSpinBox(this);
	areaXSpin->setRange(0.5, 100.0);
	areaXSpin->setValue(6.0);
	areaXSpin->setDecimals(2);

	areaYSpin = new QDoubleSpinBox(this);
	areaYSpin->setRange(0.5, 100.0);
	areaYSpin->setValue(6.0);
	areaYSpin->setDecimals(2);

	areaZSpin = new QDoubleSpinBox(this);
	areaZSpin->setRange(0.1, 20.0);
	areaZSpin->setValue(2.0);
	areaZSpin->setDecimals(2);

	layout->addRow(tr("Number of gears"), gearCountSpin);
	layout->addRow(tr("Area width (X)"), areaXSpin);
	layout->addRow(tr("Area depth (Y)"), areaYSpin);
	layout->addRow(tr("Area height (Z)"), areaZSpin);

	buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	layout->addRow(buttons);
}

void RandomGearDialog::wireSignals()
{
	if (!buttons)
	{
		return;
	}
	connect(buttons, &QDialogButtonBox::accepted, this, &RandomGearDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &RandomGearDialog::reject);
}

QString RandomGearDialog::buildScene() const
{
	const int count = gearCountSpin ? gearCountSpin->value() : 0;
	const double sizeX = areaXSpin ? areaXSpin->value() : 0.0;
	const double sizeY = areaYSpin ? areaYSpin->value() : 0.0;
	const double sizeZ = areaZSpin ? areaZSpin->value() : 0.0;
	return generateGearFieldScad(count, sizeX, sizeY, sizeZ);
}

QString RandomGearDialog::generateGearFieldScad(int count, double sizeX, double sizeY, double sizeZ) const
{
	if (count <= 0)
	{
		return QString();
	}
	QRandomGenerator *rng = QRandomGenerator::global();
	QStringList definitions;
	QStringList placements;
	definitions << QString("// Random gear field generated with %1 gears").arg(count);
	const double halfX = sizeX * 0.5;
	const double halfY = sizeY * 0.5;
	const double halfZ = sizeZ * 0.5;

	for (int i = 0; i < count; ++i)
	{
		GearParameters params = randomParameters(rng);
		params.diameter = std::min(params.diameter, std::max(0.5, std::min(sizeX, sizeY) / 3.0));
		Gear gear(params);
		const QString prefix = QStringLiteral("gearfield_%1").arg(i);
		definitions << gear.buildScad(prefix);

		double tx = randomRange(rng, -halfX, halfX);
		double ty = randomRange(rng, -halfY, halfY);
		double tz = randomRange(rng, -halfZ, halfZ);
		double tiltX = randomRange(rng, -8.0, 8.0);
		double tiltY = randomRange(rng, -8.0, 8.0);
		double rotZ = randomRange(rng, 0.0, 360.0);
		double colorR = randomRange(rng, 0.4, 0.95);
		double colorG = randomRange(rng, 0.4, 0.95);
		double colorB = randomRange(rng, 0.4, 0.95);

		const QString call = QString("color([%1, %2, %3, 1.0]) translate([%4, %5, %6]) rotate([%7, %8, %9]) %10();")
			.arg(fmt(colorR))
			.arg(fmt(colorG))
			.arg(fmt(colorB))
			.arg(fmt(tx))
			.arg(fmt(ty))
			.arg(fmt(tz))
			.arg(fmt(tiltX))
			.arg(fmt(tiltY))
			.arg(fmt(rotZ))
			.arg(gear.modelSymbol(prefix));
		placements << call;
	}

	QStringList result = definitions;
	result << QString();
	result << QString("union() {");
	for (const QString &placement : placements)
	{
		result << QString("    %1").arg(placement);
	}
	result << QString("};");
	return result.join('\n');
}
