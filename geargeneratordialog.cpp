#include "geargeneratordialog.h"

#include "scadconversionservice.h"
#include "spanrenderer.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QSpinBox>
#include <QStringList>
#include <QTimer>

#include <algorithm>
#include <exception>

GearGeneratorDialog::GearGeneratorDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle("Gear Generator");
	configurePreviewPipeline();
	buildLayout();
	wireSignals();
	schedulePreviewUpdate();
}

GearGeneratorDialog::~GearGeneratorDialog() = default;

int GearGeneratorDialog::teethCount() const
{
	return teethSpin ? teethSpin->value() : 0;
}

QString GearGeneratorDialog::toothType() const
{
	return toothTypeBox ? toothTypeBox->currentText() : QString();
}

int GearGeneratorDialog::armsCount() const
{
	return armsBox ? armsBox->currentData().toInt() : 0;
}

double GearGeneratorDialog::armStart() const
{
	return armStartSpin ? armStartSpin->value() : 0.0;
}

double GearGeneratorDialog::armEnd() const
{
	return armEndSpin ? armEndSpin->value() : 0.0;
}

QString GearGeneratorDialog::centerDecoration() const
{
	return centerBox ? centerBox->currentText() : QString();
}

double GearGeneratorDialog::diameter() const
{
	return diameterSpin ? diameterSpin->value() : 0.0;
}

double GearGeneratorDialog::thickness() const
{
	return thicknessSpin ? thicknessSpin->value() : 0.0;
}

void GearGeneratorDialog::buildLayout()
{
	auto *layout = new QFormLayout(this);
	teethSpin = new QSpinBox(this);
	teethSpin->setRange(5, 512);
	teethSpin->setValue(32);
	teethSpin->setSuffix(tr(" teeth"));

	toothTypeBox = new QComboBox(this);
	toothTypeBox->addItems({tr("Triangular"), tr("Pin"), tr("Square")});

	armsBox = new QComboBox(this);
	armsBox->addItem(tr("No arms"), 0);
	for (int arms : {3, 4, 5, 6, 7, 8, 9}) {
		armsBox->addItem(tr("%1 arms").arg(arms), arms);
	}
	int defaultArmsIndex = armsBox->findData(4);
	if (defaultArmsIndex >= 0) {
		armsBox->setCurrentIndex(defaultArmsIndex);
	}

	armStartSpin = new QDoubleSpinBox(this);
	armStartSpin->setRange(0.0, 1.0);
	armStartSpin->setSingleStep(0.05);
	armStartSpin->setDecimals(2);
	armStartSpin->setValue(0.25);

	armEndSpin = new QDoubleSpinBox(this);
	armEndSpin->setRange(0.0, 1.0);
	armEndSpin->setSingleStep(0.05);
	armEndSpin->setDecimals(2);
	armEndSpin->setValue(0.85);

	centerBox = new QComboBox(this);
	centerBox->addItems({tr("Round hole"), tr("Square hole"), tr("Tube"), tr("Pin")});

	diameterSpin = new QDoubleSpinBox(this);
	diameterSpin->setRange(0.0, 1000.0);
	diameterSpin->setValue(2.0);
	diameterSpin->setDecimals(2);

	thicknessSpin = new QDoubleSpinBox(this);
	thicknessSpin->setRange(0.0, 100.0);
	thicknessSpin->setValue(0.1);
	thicknessSpin->setDecimals(2);

	layout->addRow(tr("Teeth"), teethSpin);
	layout->addRow(tr("Tooth shape"), toothTypeBox);
	layout->addRow(tr("Arms"), armsBox);
	layout->addRow(tr("Arm start"), armStartSpin);
	layout->addRow(tr("Arm end"), armEndSpin);
	layout->addRow(tr("Center"), centerBox);
	layout->addRow(tr("Diameter"), diameterSpin);
	layout->addRow(tr("Thickness"), thicknessSpin);

	initPreview(layout);

	buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	saveButton = buttons->addButton(tr("Save SCAD..."), QDialogButtonBox::ActionRole);
	layout->addRow(buttons);
}

void GearGeneratorDialog::wireSignals()
{
	if (buttons)
	{
		connect(buttons, &QDialogButtonBox::accepted, this, &GearGeneratorDialog::accept);
		connect(buttons, &QDialogButtonBox::rejected, this, &GearGeneratorDialog::reject);
	}
	if (saveButton)
	{
		connect(saveButton, &QPushButton::clicked, this, &GearGeneratorDialog::saveScadToDisk);
	}
	if (armStartSpin && armEndSpin)
	{
		armEndSpin->setMinimum(armStartSpin->value());
		armStartSpin->setMaximum(armEndSpin->value());
		connect(armStartSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
			if (armEndSpin)
			{
				armEndSpin->setMinimum(value);
			}
		});
		connect(armEndSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
			if (armStartSpin)
			{
				armStartSpin->setMaximum(value);
			}
		});
	}
	if (teethSpin)
	{
		connect(teethSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { schedulePreviewUpdate(); });
	}
	if (toothTypeBox)
	{
		connect(toothTypeBox, &QComboBox::currentTextChanged, this, [this](const QString &) { schedulePreviewUpdate(); });
	}
	if (armsBox)
	{
		connect(armsBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { schedulePreviewUpdate(); });
	}
	if (armStartSpin)
	{
		connect(armStartSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { schedulePreviewUpdate(); });
	}
	if (armEndSpin)
	{
		connect(armEndSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { schedulePreviewUpdate(); });
	}
	if (centerBox)
	{
		connect(centerBox, &QComboBox::currentTextChanged, this, [this](const QString &) { schedulePreviewUpdate(); });
	}
	if (diameterSpin)
	{
		connect(diameterSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { schedulePreviewUpdate(); });
	}
	if (thicknessSpin)
	{
		connect(thicknessSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { schedulePreviewUpdate(); });
	}
}

void GearGeneratorDialog::initPreview(QFormLayout *layout)
{
	previewLabel = new QLabel(this);
	previewLabel->setMinimumSize(320, 240);
	previewLabel->setFrameShape(QFrame::StyledPanel);
	previewLabel->setAlignment(Qt::AlignCenter);
	previewLabel->setWordWrap(true);
	previewLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	layout->addRow(tr("Preview"), previewLabel);
	updatePreviewPlaceholder();
}

void GearGeneratorDialog::updatePreviewPlaceholder()
{
	if (!previewLabel)
	{
		return;
	}
	QImage img;
	img.load("empty.png");
	if (img.isNull())
	{
		img = QImage(320, 240, QImage::Format_RGBA8888);
		img.fill(Qt::black);
	}
	previewLabel->setPixmap(QPixmap::fromImage(img).scaled(previewLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
	previewLabel->setText(tr("Preview pending..."));
}

void GearGeneratorDialog::schedulePreviewUpdate() {
	if (previewActive) {
		previewQueued = true;
		return;
	}
	previewTimer->start();
}

void GearGeneratorDialog::startPreviewRender()
{
	if (previewActive)
	{
		previewQueued = previewQueued || previewActive;
		return;
	}
	previewActive = true;
	previewQueued = false;
	const QString scad = buildGearTemplate();

	try {
		qDebug() << "convertscad";
		previewScene = ScadConversionService::convertScadToScene(scad);
	} catch(QString e) {
		QMessageBox::critical(this, "Error converting scad", e);
		return;
	}
	updatePreview();
}

void GearGeneratorDialog::updatePreview() {

	previewCamera.width = std::max(previewLabel->width(), 64);
	previewCamera.height = std::max(previewLabel->height(), 64);
	previewRenderer->setCamera(previewCamera);
	previewRenderer->setScene(previewScene);
	QImage frame;
	if (!previewRenderer->render(frame, 1, nullptr, 1))
	{
		QMessageBox::critical(this, "Error rendering scad", "Reason unknown");
		return;
	}
	previewLabel->setPixmap(QPixmap::fromImage(frame).scaled(previewLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
	previewLabel->setText(QString());
	if (previewQueued)
	{
		previewQueued = false;
		schedulePreviewUpdate();
	} else {
		previewActive = false;
	}
}


void GearGeneratorDialog::saveScadToDisk()
{
	const QString filePath = QFileDialog::getSaveFileName(this, tr("Save SCAD File"), QStringLiteral("gear.scad"), tr("OpenSCAD (*.scad);;All files (*)"));
	if (filePath.isEmpty())
	{
		return;
	}
	QString errorMessage;
	if (!ScadConversionService::saveScadToFile(buildGearTemplate(), filePath, &errorMessage))
	{
		QMessageBox::critical(this, tr("Save failed"), errorMessage);
		return;
	}
	QMessageBox::information(this, tr("Saved"), tr("Saved SCAD to %1").arg(filePath));
}

void GearGeneratorDialog::configurePreviewPipeline()
{
	if (!previewTimer)
	{
		previewTimer = new QTimer(this);
		previewTimer->setSingleShot(true);
		previewTimer->setInterval(400);
		connect(previewTimer, &QTimer::timeout, this, &GearGeneratorDialog::startPreviewRender);
	}

	previewCamera.width = 640;
	previewCamera.height = 480;
	previewCamera.fov = 35.0f;
	previewCamera.lookAt(Eigen::Vector3f {0.0f, -6.0f, 3.0f}, Eigen::Vector3f {0.0f, 0.0f, 0.0f}, Camera::UpAxis::Z);
	previewRenderer = std::make_unique<SpanRenderer>(previewCamera, previewScene);
	previewRenderer->setCamera(previewCamera);
	previewRenderer->setScene(previewScene);
}

QString GearGeneratorDialog::buildGearTemplate() const
{
	GearParameters params;
	params.teeth = teethCount();
	params.toothType = toothType();
	params.armCount = armsCount();
	params.armStartRatio = armStart();
	params.armEndRatio = armEnd();
	params.centerDecoration = centerDecoration();
	params.diameter = diameter();
	params.thickness = thickness();
	Gear gear(params);
	QStringList lines;
	lines << gear.buildScad();
	lines << gear.modelCall();
	return lines.join('\n');
}

void GearGeneratorDialog::resizeEvent(QResizeEvent *event)
{
	QDialog::resizeEvent(event);
	schedulePreviewUpdate();
}
