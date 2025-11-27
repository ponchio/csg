#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "scene.h"
#include "camera.h"
#include "turntable.h"
#include "renderer.h"

#include <QMainWindow>
#include <QPoint>
#include <QFuture>
#include <QVector>
#include <QStringList>
#include <QString>

#include <atomic>
#include <memory>

class QLabel;
class QCheckBox;
class QComboBox;
class QListWidget;
class QListWidgetItem;
class QJsonObject;
class GearConversionService;

class MainWindow : public QMainWindow {
	Q_OBJECT

public:
	Scene scene;
	Camera camera;
	std::unique_ptr<Renderer> renderer;
	Turntable turntable;
	QLabel *image = nullptr;
	QCheckBox *antialiasCheck = nullptr;
	class QComboBox *rendererModeBox = nullptr;
	QListWidget *recentList = nullptr;
	QStringList recentFiles;
	static constexpr int MaxRecentFiles = 8;
	bool rotating = false;
	QPoint lastMousePos;
	bool antialiasingEnabled = false;
	int antialiasingSamples = 2;

	MainWindow();
	~MainWindow();

public slots:
	void loadScene();
	void render();
	void zoomIn();
	void zoomOut();
	void rotateLeft();
	void rotateRight();
	void viewTop();
	void viewBottom();
	void resetView();
	void setRendererMode(int index);
	void loadRecentItem(QListWidgetItem *item);
	void openGearGenerator();
	void openRandomGearField();

protected:
	bool eventFilter(QObject *object, QEvent *event) override;

private:
	QFuture<void> renderFuture;
	std::shared_ptr<std::atomic<bool>> cancelToken;
	quint64 renderSequence = 0;
	QVector<int> progressiveSteps {64, 32, 16, 8, 4, 2, 1};

	void loadSceneFromFile(const QString &fileName);
	void addRecentFile(const QString &path);
	void loadRecentFiles();
	void saveRecentFiles() const;
	void updateRecentList();
	void applySceneJson(const QJsonObject &object, const QString &sourceLabel);

};

#endif // MAINWINDOW_H
