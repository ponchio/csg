#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
	QApplication a(argc, argv);
	MainWindow mainwindow;
	mainwindow.camera.lookAt(Eigen::Vector3f(0, 0, 8), Eigen::Vector3f(0, 0, 0), Camera::UpAxis::Y);
	QImage env;
	env.load("spruit_sunrise_panorama.jpeg");
	mainwindow.renderer->setEnvironmentMap(env);
	if (argc > 1) {
		mainwindow.scene = Scene::fromFile(QString::fromUtf8(argv[1]));
		mainwindow.render();
	}

	mainwindow.show();
	return a.exec();
}
