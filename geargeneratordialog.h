#pragma once

#include <QDialog>
#include <QString>

#include "scene.h"
#include "camera.h"
#include "gear.h"
#include <QJsonObject>

#include <memory>

class QSpinBox;
class QDoubleSpinBox;
class QDialogButtonBox;
class QLabel;
class QFormLayout;
class QComboBox;
class QTimer;
class QPushButton;
class GearConversionService;
class Renderer;

class GearGeneratorDialog : public QDialog {
	Q_OBJECT

public:
	explicit GearGeneratorDialog(QWidget *parent = nullptr);
	~GearGeneratorDialog() override;

	int teethCount() const;
	QString toothType() const;
	int armsCount() const;
	double armStart() const;
	double armEnd() const;
	QString centerDecoration() const;
	double diameter() const;
	double thickness() const;
	QString buildGearTemplate() const;

private:
	QSpinBox *teethSpin = nullptr;
	QComboBox *toothTypeBox = nullptr;
	QComboBox *armsBox = nullptr;
	QDoubleSpinBox *armStartSpin = nullptr;
	QDoubleSpinBox *armEndSpin = nullptr;
	QComboBox *centerBox = nullptr;
	QDoubleSpinBox *diameterSpin = nullptr;
	QDoubleSpinBox *thicknessSpin = nullptr;
	QDialogButtonBox *buttons = nullptr;
	QLabel *previewLabel = nullptr;
	QTimer *previewTimer = nullptr;
	std::unique_ptr<Renderer> previewRenderer;
	Scene previewScene;
	Camera previewCamera;
	bool previewActive = false;
	bool previewQueued = false;
	QPushButton *saveButton = nullptr;

	void buildLayout();
	void wireSignals();
	void initPreview(QFormLayout *layout);
	void updatePreviewPlaceholder();
	void schedulePreviewUpdate();
	void startPreviewRender();
	void updatePreview();
	void updatePreview(const Scene &scene, const QString &label);
	void saveScadToDisk();
	void configurePreviewPipeline();
	void resizeEvent(QResizeEvent *event) override;
};
