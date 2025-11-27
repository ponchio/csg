#include "mainwindow.h"
#include "renderer.h"
#include "spanrenderer.h"
#include "sdfrenderer.h"
#include "geargeneratordialog.h"
#include "scadconversionservice.h"
#include "randomgeardialog.h"

#include <exception>
#include <algorithm>
#include <QCheckBox>
#include <QComboBox>
#include <QAction>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <QDebug>
#include <QLabel>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QEvent>
#include <QtConcurrent/QtConcurrent>
#include <cmath>
#include <utility>
#include <utility>

MainWindow::MainWindow() {
	renderer = std::make_unique<SpanRenderer>(camera, scene);
	turntable.attach(&camera);
	turntable.setTarget(Vec3 {0.0f, 0.0f, 0.0f});
	turntable.setDistance(8.0f);
	turntable.setElevation(15.0f);
	renderer->setCamera(camera);
	renderer->setScene(scene);
	renderer->setAntialiasingSamples(antialiasingSamples);
	renderer->setAntialiasingEnabled(antialiasingEnabled);

	QWidget *central = new QWidget(this);
	setCentralWidget(central);

	QMenu *createMenu = menuBar()->addMenu(tr("&Create"));
	QAction *gearAction = createMenu->addAction(tr("Gear..."));
	connect(gearAction, &QAction::triggered, this, &MainWindow::openGearGenerator);
	QAction *randomFieldAction = createMenu->addAction(tr("Random Gear Field..."));
	connect(randomFieldAction, &QAction::triggered, this, &MainWindow::openRandomGearField);

	QHBoxLayout *split = new QHBoxLayout;
	central->setLayout(split);

	QVBoxLayout *buttons = new QVBoxLayout;
	split->addLayout(buttons);

	QPushButton *load = new QPushButton("Load...", this);
	buttons->addWidget(load);

	QLabel *recentLabel = new QLabel("Recent Models", this);
	recentLabel->setContentsMargins(0, 12, 0, 0);
	buttons->addWidget(recentLabel);
	recentList = new QListWidget(this);
	recentList->setSelectionMode(QAbstractItemView::SingleSelection);
	recentList->setUniformItemSizes(true);
	recentList->setMaximumHeight(200);
	recentList->setAlternatingRowColors(true);
	buttons->addWidget(recentList);

	antialiasCheck = new QCheckBox("Antialiasing", this);
	antialiasCheck->setChecked(antialiasingEnabled);
	buttons->addWidget(antialiasCheck);

	rendererModeBox = new QComboBox(this);
	rendererModeBox->addItem("Span CSG");
	rendererModeBox->addItem("SDF Ray March");
	rendererModeBox->setCurrentIndex(0);
	buttons->addWidget(rendererModeBox);

	buttons->addStretch(1);

	connect(load, &QPushButton::clicked, this, &MainWindow::loadScene);
	connect(antialiasCheck, &QCheckBox::stateChanged, this, [this](int state) {
		antialiasingEnabled = (state == Qt::Checked);
		render();
	});
	connect(rendererModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::setRendererMode);
	connect(recentList, &QListWidget::itemActivated, this, &MainWindow::loadRecentItem);

	image = new QLabel(this);
	image->setMinimumSize(1200, 800);
	image->setMouseTracking(true);
	image->setFocusPolicy(Qt::StrongFocus);
	image->installEventFilter(this);
	QImage img;
	img.load("empty.png");
	image->setPixmap(QPixmap::fromImage(img));
	split->addWidget(image);

	loadRecentFiles();
}

MainWindow::~MainWindow() {
	if (cancelToken) {
		cancelToken->store(true);
	}
	renderFuture.waitForFinished();
}

void MainWindow::loadScene() {
	const QString fileName = QFileDialog::getOpenFileName(
		this,
		tr("Open Scene"),
		QString(),
		tr("CSG files (*.csg);;Scene JSON (*.json);;All files (*)"));

	loadSceneFromFile(fileName);
}

void MainWindow::render() {
	if (cancelToken) {
		cancelToken->store(true);
	}
	if (renderFuture.isRunning()) {
		renderFuture.waitForFinished();
	}

	if (!renderer) {
		return;
	}
	renderer->setScene(scene);
	renderer->setCamera(camera);
	renderer->setAntialiasingSamples(antialiasingSamples);
	renderer->setAntialiasingEnabled(antialiasingEnabled);
	const quint64 requestId = ++renderSequence;
	cancelToken = std::make_shared<std::atomic<bool>>(false);
	const auto token = cancelToken;
	const QVector<int> steps = progressiveSteps;
	Renderer *rendererPtr = renderer.get();

	qDebug() << "Rendering scene with" << scene.nodes.size() << "nodes" << "progressive" << steps;

	auto deliverFrame = [this, requestId](QImage frame) {
		QMetaObject::invokeMethod(this, [this, requestId, frame = std::move(frame)]() mutable {
			if (requestId != renderSequence) {
				return;
			}
			if (!image) {
				return;
			}
			const QPixmap pixmap = QPixmap::fromImage(frame).scaled(image->size(), Qt::KeepAspectRatio, Qt::FastTransformation);
			image->setPixmap(pixmap);
		}, Qt::QueuedConnection);
	};

	renderFuture = QtConcurrent::run([rendererPtr, steps, token, deliverFrame]() mutable {
		for (int factor : steps) {
			if (token->load()) {
				break;
			}
			QImage img;
			if (!rendererPtr->render(img, factor, token.get(), 0)) {
				break;
			}
			if (token->load()) {
				break;
			}
			deliverFrame(std::move(img));
		}
	});
}

void MainWindow::zoomIn() {
	turntable.zoom(0.8f);
	render();
}

void MainWindow::zoomOut() {
	turntable.zoom(1.25f);
	render();
}

void MainWindow::rotateLeft() {
	turntable.rotateAzimuth(-15.0f);
	render();
}

void MainWindow::rotateRight() {
	turntable.rotateAzimuth(15.0f);
	render();
}

void MainWindow::viewTop() {
	turntable.setElevation(89.0f);
	render();
}

void MainWindow::viewBottom() {
	turntable.setElevation(-89.0f);
	render();
}

void MainWindow::resetView() {
	turntable.setTarget(Vec3 {0.0f, 0.0f, 0.0f});
	turntable.setAzimuth(0.0f);
	turntable.setElevation(20.0f);
	turntable.setDistance(8.0f);
	render();
}

void MainWindow::setRendererMode(int index) {
	std::unique_ptr<Renderer> newRenderer;
	if (index == 1) {
		newRenderer = std::make_unique<SdfRenderer>(camera, scene);
	} else {
		newRenderer = std::make_unique<SpanRenderer>(camera, scene);
	}

	if (renderer) {
		newRenderer->setBackground(renderer->backgroundColor());
		if (renderer->hasEnvironmentMap()) {
			newRenderer->setEnvironmentMap(renderer->environment());
		}
	}

	newRenderer->setCamera(camera);
	newRenderer->setScene(scene);
	newRenderer->setAntialiasingEnabled(antialiasingEnabled);
	newRenderer->setAntialiasingSamples(antialiasingSamples);
	renderer = std::move(newRenderer);
	render();
}

void MainWindow::loadRecentItem(QListWidgetItem *item) {
	if (!item) {
		return;
	}
	const QString path = item->data(Qt::UserRole).toString();
	loadSceneFromFile(path);
}

void MainWindow::loadSceneFromFile(const QString &fileName) {
	if (fileName.isEmpty()) {
		return;
	}

	try {
		const QFileInfo info(fileName);
		const QString suffix = info.suffix().toLower();
		if (suffix == QStringLiteral("json"))
		{
			scene = Scene::fromFile(fileName);
		}
		else if (suffix == QStringLiteral("csg"))
		{
			scene = Scene::fromCsgFile(fileName);
		}
		else
		{
			Scene loadedScene;
			bool loaded = false;
			QString csgError;
			try
			{
				loadedScene = Scene::fromCsgFile(fileName);
				loaded = true;
			}
			catch (const std::exception &error)
			{
				csgError = QString::fromUtf8(error.what());
			}
			if (!loaded)
			{
				try
				{
					loadedScene = Scene::fromFile(fileName);
					loaded = true;
				}
				catch (const std::exception &jsonError)
				{
					const QString message = tr("Failed to load %1 as CSG (%2) or JSON (%3)")
						.arg(info.fileName(), csgError, QString::fromUtf8(jsonError.what()));
					throw std::runtime_error(message.toStdString());
				}
			}
			scene = loadedScene;
		}
		if (renderer) {
			renderer->setScene(scene);
		}
		addRecentFile(fileName);
		resetView();
	} catch (const std::exception &error) {
		QMessageBox::critical(
			this,
			"Failed to load scene",
			QString::fromUtf8(error.what()));
	}
}

void MainWindow::addRecentFile(const QString &path) {
	if (path.isEmpty()) {
		return;
	}
	QFileInfo info(path);
	QString normalized = info.exists() ? info.canonicalFilePath() : info.absoluteFilePath();
	if (normalized.isEmpty()) {
		normalized = path;
	}
	recentFiles.removeAll(normalized);
	recentFiles.prepend(normalized);
	while (recentFiles.size() > MaxRecentFiles) {
		recentFiles.removeLast();
	}
	saveRecentFiles();
	updateRecentList();
}

void MainWindow::loadRecentFiles() {
	QSettings settings("CGS", "Viewer");
	recentFiles = settings.value("recentFiles").toStringList();
	updateRecentList();
}

void MainWindow::saveRecentFiles() const {
	QSettings settings("CGS", "Viewer");
	settings.setValue("recentFiles", recentFiles);
}

void MainWindow::updateRecentList() {
	if (!recentList) {
		return;
	}
	recentList->clear();
	for (const QString &path : recentFiles) {
		QFileInfo info(path);
		QString label = info.fileName();
		if (label.isEmpty()) {
			label = path;
		}
		auto *item = new QListWidgetItem(label, recentList);
		item->setToolTip(path);
		item->setData(Qt::UserRole, path);
	}
	recentList->setEnabled(!recentFiles.isEmpty());
}

void MainWindow::openGearGenerator() {
	GearGeneratorDialog dialog(this);
	if (dialog.exec() != QDialog::Accepted) {
		return;
	}

	const QString scad = dialog.buildGearTemplate();

	scene = ScadConversionService::convertScadToScene(scad);
	renderer->setScene(scene);
	render();
}

void MainWindow::openRandomGearField()
{
	RandomGearDialog dialog(this);
	if (dialog.exec() != QDialog::Accepted)
	{
		return;
	}
	const QString scad = dialog.buildScene();

	scene = ScadConversionService::convertScadToScene(scad);
	renderer->setScene(scene);
	render();
}


void MainWindow::applySceneJson(const QJsonObject &object, const QString &sourceLabel) {
	try {
		scene = Scene::fromJson(object);
		if (renderer) {
			renderer->setScene(scene);
		}
		resetView();
		if (statusBar()) {
			statusBar()->showMessage(tr("Loaded %1").arg(sourceLabel), 3000);
		}
	} catch (const std::exception &error) {
		QMessageBox::critical(this, tr("Load failed"), QString::fromUtf8(error.what()));
	}
}

bool MainWindow::eventFilter(QObject *object, QEvent *event) {
	if (object == image) {
		switch (event->type()) {
			case QEvent::MouseButtonPress: {
				auto *mouse = static_cast<QMouseEvent *>(event);
				if (mouse->button() == Qt::LeftButton) {
					rotating = true;
					lastMousePos = mouse->pos();
					return true;
				}
				break;
			}
			case QEvent::MouseMove: {
				if (rotating) {
					auto *mouse = static_cast<QMouseEvent *>(event);
					const QPoint delta = mouse->pos() - lastMousePos;
					lastMousePos = mouse->pos();
					const float rotationSpeed = 0.3f;
					turntable.rotateAzimuth(delta.x() * rotationSpeed);
					turntable.rotateElevation(delta.y() * rotationSpeed);
					render();
					return true;
				}
				break;
			}
			case QEvent::MouseButtonRelease: {
				auto *mouse = static_cast<QMouseEvent *>(event);
				if (mouse->button() == Qt::LeftButton) {
					rotating = false;
					return true;
				}
				break;
			}
			case QEvent::Wheel: {
				auto *wheel = static_cast<QWheelEvent *>(event);
				const float delta = static_cast<float>(wheel->angleDelta().y()) / 120.0f;
				const float factor = std::pow(0.9f, delta);
				turntable.zoom(factor);
				render();
				return true;
			}
			default:
				break;
		}
	}
	return QMainWindow::eventFilter(object, event);
}
