#pragma once

#include <QDialog>
#include <QString>

class QSpinBox;
class QDoubleSpinBox;
class QDialogButtonBox;

class RandomGearDialog : public QDialog
{
	Q_OBJECT

public:
	explicit RandomGearDialog(QWidget *parent = nullptr);

	QString buildScene() const;

private:
	QSpinBox *gearCountSpin = nullptr;
	QDoubleSpinBox *areaXSpin = nullptr;
	QDoubleSpinBox *areaYSpin = nullptr;
	QDoubleSpinBox *areaZSpin = nullptr;
	QDialogButtonBox *buttons = nullptr;

	void buildLayout();
	void wireSignals();
	QString generateGearFieldScad(int count, double sizeX, double sizeY, double sizeZ) const;
};
